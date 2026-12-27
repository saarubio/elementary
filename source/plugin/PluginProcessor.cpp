#include "plugin/PluginProcessor.h"

#include "core/ParameterIds.h"
#include "core/ParameterLayout.h"
#include "core/StateSerializer.h"
#include "plugin/PluginEditor.h"

namespace elementary
{
PluginProcessor::PluginProcessor()
    // Output 2 ("Kick") is declared from v1.0, off and silent, so the outputs stored in a
    // Cubase project never change when the Kick element arrives (docs/DAW_COMPATIBILITY.md).
    : juce::AudioProcessor(BusesProperties()
                               .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                               .withOutput("Kick", juce::AudioChannelSet::stereo(), false))
    , parameters(*this, nullptr, parametersType, createParameterLayout())
    , snapshot(parameters)
{
    internalTempo = parameters.getRawParameterValue(ids::internalTempo);

    // v1.1: the engine moves knobs along their own travel, so it needs each one's range.
    for (int d = 1; d < modulation::numDestinations; ++d)
        if (const auto* id = modulation::destinationAt(d).parameterId)
            if (const auto* parameter = parameters.getParameter(id))
                engine.setDestinationRange(d, parameter->getNormalisableRange());
    patternPlayer.setBank(&patternBank);
}

void PluginProcessor::patternsEdited()
{
    // Saved inside the parameter tree, so getStateInformation carries it; the host is told the
    // project changed although no parameter did.
    patternBank.writeTo(parameters.state);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void PluginProcessor::prepareToPlay(double newSampleRate, int)
{
    sampleRate = newSampleRate;
    engine.prepare(sampleRate);
    patternPlayer.prepare(sampleRate);
    patternMidi.ensureSize(8192);
    listenedMidi.ensureSize(8192);
    auditionMidi.ensureSize(2048);
}

void PluginProcessor::releaseResources()
{
    engine.reset();
    patternPlayer.reset();
}

void PluginProcessor::reset()
{
    // Hosts call this on transport jumps and before offline renders: silence everything.
    engine.reset();
    patternPlayer.reset();
    keyboardState.reset();
}

bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo())
        return false;
    // The Kick output: off, or stereo.
    if (layouts.outputBuses.size() > 1)
    {
        const auto kick = layouts.getChannelSet(false, 1);
        return kick.isDisabled() || kick == juce::AudioChannelSet::stereo();
    }
    return true;
}

void PluginProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (numSamples == 0) // Some hosts send empty blocks to flush parameter changes.
        return;

    keyboardState.processNextMidiBuffer(midi, 0, numSamples, true);

    // rc.9: the pattern editor is listening: note-ons go to it (note-offs still pass, so a key
    // held from before ends as usual). rc.10 (Saar: "it draws well, there is no sound"): the key
    // is heard too, straight to the engine, around the pattern (so it does not move the pattern's
    // root), until you let go of it.
    auditionMidi.clear();
    const bool listening = seqListening.load();
    if (listening || auditioning.any())
    {
        listenedMidi.clear();
        for (const auto metadata : midi)
        {
            const auto message = metadata.getMessage();
            const auto note = static_cast<size_t>(message.getNoteNumber());
            if (listening && message.isNoteOn())
            {
                seqKeys.write(1).forEach(
                    [&](int index) { seqKeyNotes[static_cast<size_t>(index)] = message.getNoteNumber(); });
                auditioning.set(note);
                auditionMidi.addEvent(message, metadata.samplePosition);
            }
            else if (message.isNoteOff() && auditioning.test(note))
            {
                auditioning.reset(note);
                auditionMidi.addEvent(message, metadata.samplePosition);
            }
            else
                listenedMidi.addEvent(message, metadata.samplePosition);
        }
        midi.swapWith(listenedMidi);
    }

    // On-screen wheels: only changes are sent, so a controller's own wheels keep working.
    if (const float pitch = screenPitch.load(); std::abs(pitch - sentPitch) > 1.0e-4f)
    {
        sentPitch = pitch;
        midi.addEvent(juce::MidiMessage::pitchWheel(
                          1, juce::jlimit(0, 16383, juce::roundToInt(8192.0f + pitch * 8191.0f))),
                      0);
    }
    if (const float mod = screenMod.load(); mod >= 0.0f && std::abs(mod - sentMod) > 1.0e-4f)
    {
        sentMod = mod;
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, juce::roundToInt(mod * 127.0f)), 0);
    }
    // Musical time: Cubase's position while it plays, our own running clock otherwise.
    dsp::Transport transport;
    transport.bpm = juce::jlimit(20.0, 999.0, static_cast<double>(internalTempo->load()));
    bool hostPlaying = false;
    bool hostTempo = false;
    if (auto* hostPlayHead = getPlayHead())
        if (const auto position = hostPlayHead->getPosition())
        {
            if (const auto bpm = position->getBpm(); bpm && *bpm > 0.0)
            {
                transport.bpm = *bpm;
                hostTempo = true;
            }
            if (const auto ppq = position->getPpqPosition(); ppq && position->getIsPlaying())
            {
                transport.ppqAtStart = *ppq;
                transport.playing = true;
                hostPlaying = true;
            }
        }
    if (!hostPlaying)
    {
        if (freeBpm > 0.0 && std::abs(transport.bpm - freeBpm) > 1.0e-9)
        {
            // A tempo change restarts the count from where the clock is.
            freeOriginPpq += static_cast<double>(freeSamples) * freeBpm / 60.0 / sampleRate;
            freeSamples = 0;
        }
        freeBpm = transport.bpm;
        transport.ppqAtStart =
            freeOriginPpq + static_cast<double>(freeSamples) * transport.bpm / 60.0 / sampleRate;
    }

    // After the tempo (Slide is tempo-synced) and the position (Acid's Evolve follows the song).
    snapshot.read(settings, transport.bpm, transport.ppqAtStart);
    currentPpq.store(transport.ppqAtStart);

    // The play strip turns held keys into its pattern before the engine hears them.
    patternPlayer.process(midi, patternMidi, numSamples, transport, settings);
    if (!auditionMidi.isEmpty())
        patternMidi.addEvents(auditionMidi, 0, numSamples, 0);
#if ELEMENTARY_IS_DEV
    const double renderStart = juce::Time::getMillisecondCounterHiRes();
#endif
    // Everything plays on the main output. v1.7: the kick plays on output 2 when the host has it
    // on, else on the main output with the rest.
    auto main = getBusBuffer(buffer, false, 0);
    if (auto* kickBus = getBus(false, 1); kickBus != nullptr && kickBus->isEnabled())
    {
        auto kickOutput = getBusBuffer(buffer, false, 1);
        engine.process(main, patternMidi, settings, transport, patternPlayer.kickTriggers(), &kickOutput);
    }
    else
        engine.process(main, patternMidi, settings, transport, patternPlayer.kickTriggers(), nullptr);
#if ELEMENTARY_IS_DEV
    labTap.push(main, patternMidi, sampleRate,
                (juce::Time::getMillisecondCounterHiRes() - renderStart) / 1000.0);
#endif
    playStep.store(patternPlayer.currentStep());
    patternRunning.store(patternPlayer.isRunning());
    playedRoot.store(patternPlayer.playedRoot());
    gateStep.store(engine.gateStep());
    filterEnvelopeNow.store(engine.filterEnvelopeNow());
    for (size_t i = 0; i < modulatorNow.size(); ++i)
    {
        modulatorNow[i].store(engine.modulatorNow(static_cast<int>(i)));
        modulatorPhaseNow[i].store(engine.modulatorPhaseNow(static_cast<int>(i)));
    }
    pitchWheelShown.store(engine.pitchBend());
    modWheelShown.store(engine.modWheel());

    if (hostPlaying)
    {
        freeOriginPpq = transport.ppqAtStart + numSamples * transport.bpm / 60.0 / sampleRate;
        freeSamples = 0;
        freeBpm = transport.bpm;
    }
    else
    {
        freeSamples += numSamples;
    }
    currentBpm.store(transport.bpm);
    tempoFromHost.store(hostTempo);
}

double PluginProcessor::getTailLengthSeconds() const
{
    dsp::EngineSettings current; // read fresh: this is called from the host's thread, not the audio thread
    snapshot.read(current, currentBpm.load());
    return engine.tailSeconds(current);
}

void PluginProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (auto xml = state::wrap(parameters.copyState()).createXml())
        copyXmlToBinary(*xml, destination);
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr)
        return;

    if (auto restored = state::unwrap(juce::ValueTree::fromXml(*xml), parametersType))
    {
        parameters.replaceState(*restored);
        patternBank.readFrom(*restored); // no edits saved = the factory patterns
    }
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor(*this);
}

} // namespace elementary

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new elementary::PluginProcessor();
}
