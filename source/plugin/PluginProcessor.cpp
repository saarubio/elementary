#include "plugin/PluginProcessor.h"

#include "core/ParameterIds.h"
#include "core/ParameterLayout.h"
#include "core/StateSerializer.h"
#include "plugin/PluginEditor.h"

namespace elementary
{
PluginProcessor::PluginProcessor()
    // v1.8 (Saar): one output. The Kick is an element of its own, on its own track; output 2
    // ("Kick", v1.0 to v1.7) is gone (docs/DAW_COMPATIBILITY.md).
    : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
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

    // v1.8.0-rc.2: an engine for each element, for Jam (the one in front uses the main engine).
    for (int e = 0; e < numElements; ++e)
    {
        auto& slot = jam[static_cast<size_t>(e)];
        slot = std::make_unique<JamSlot>(parameters);
        for (int d = 1; d < modulation::numDestinations; ++d)
            if (const auto* id = modulation::destinationAt(d).parameterId)
                if (const auto* parameter = parameters.getParameter(id))
                    slot->engine.setDestinationRange(d, parameter->getNormalisableRange());
        slot->player.setBank(&patternBank);
        jamGainDb[static_cast<size_t>(e)].store(0.0f);
        elementOctave[static_cast<size_t>(e)].store(4); // C2
    }
}

void PluginProcessor::loadJamState()
{
    const auto& state = parameters.state;
    for (int e = 0; e < numElements; ++e)
    {
        const auto key = [e](const char* what)
        { return juce::Identifier("ui.jam." + juce::String(what) + "." + juce::String(e)); };
        jamOn[static_cast<size_t>(e)].store(static_cast<bool>(state.getProperty(key("on"), false)));
        jamGainDb[static_cast<size_t>(e)].store(static_cast<float>(state.getProperty(key("gain"), 0.0f)));
        elementOctave[static_cast<size_t>(e)].store(
            juce::jlimit(3, 6, static_cast<int>(state.getProperty(key("octave"), 4))));
    }
}

void PluginProcessor::setJamSound(int element, const juce::ValueTree& sound)
{
    auto& slot = *jam[static_cast<size_t>(juce::jlimit(0, numElements - 1, element))];
    slot.store.load(sound);
    slot.loaded.store(true);
}

// v1.8.0-rc.2: the other ticked elements, each from its kept sound, added into main with the
// mixer's levels; the one in front gets its own level too. Only while Cubase is stopped.
void PluginProcessor::renderJam(juce::AudioBuffer<float>& main, const juce::MidiBuffer& keys,
                                const dsp::Transport& transport)
{
    const int front = static_cast<int>(settings.element);
    const int numSamples = main.getNumSamples();
    std::array<bool, numElements> plays{};
    bool any = false;
    for (int e = 0; e < numElements; ++e)
    {
        auto& slot = *jam[static_cast<size_t>(e)];
        plays[static_cast<size_t>(e)] = !transport.playing && e != front &&
                                        jamOn[static_cast<size_t>(e)].load() && slot.loaded.load() &&
                                        numSamples <= slot.buffer.getNumSamples();
        any = any || plays[static_cast<size_t>(e)];
    }
    jamming.store(any);
    if (any) // the element in front, at its own level in the mix
        main.applyGain(0, numSamples,
                       juce::Decibels::decibelsToGain(jamGainDb[static_cast<size_t>(front)].load(), -60.0f));
    for (int e = 0; e < numElements; ++e)
    {
        auto& slot = *jam[static_cast<size_t>(e)];
        if (!plays[static_cast<size_t>(e)])
        {
            if (slot.wasPlaying) // it stops at once, and starts clean next time
            {
                slot.engine.reset();
                slot.player.reset();
                slot.clock.reset();
                slot.wasPlaying = false;
            }
            continue;
        }
        slot.wasPlaying = true;
        // The same keys, at this element's octave (against the one in front).
        const int shift = 12 * (elementOctave[static_cast<size_t>(e)].load() -
                                elementOctave[static_cast<size_t>(front)].load());
        slot.in.clear();
        for (const auto metadata : keys)
        {
            auto message = metadata.getMessage();
            if (message.isNoteOnOrOff())
                message.setNoteNumber(juce::jlimit(0, 127, message.getNoteNumber() + shift));
            slot.in.addEvent(message, metadata.samplePosition);
        }
        slot.snapshot.read(slot.settings, transport.bpm, transport.ppqAtStart);
        slot.settings.element = static_cast<choices::Element>(e);
        const dsp::KickTriggers* hits = nullptr;
        if (e == static_cast<int>(choices::Element::kick))
        {
            slot.clock.process(slot.in, numSamples, transport.ppqAtStart, transport.bpm, sampleRate, false,
                               slot.settings.kickFromMidi, slot.hits);
            slot.out.clear();
            hits = &slot.hits;
        }
        else
        {
            slot.player.process(slot.in, slot.out, numSamples, transport, slot.settings);
            hits = &slot.player.kickTriggers();
        }
        juce::AudioBuffer<float> view(slot.buffer.getArrayOfWritePointers(), 2, numSamples);
        view.clear();
        slot.engine.process(view, slot.out, slot.settings, transport, *hits, nullptr);
        const float gain = juce::Decibels::decibelsToGain(jamGainDb[static_cast<size_t>(e)].load(), -60.0f);
        for (int c = 0; c < main.getNumChannels(); ++c)
            main.addFrom(c, 0, view, juce::jmin(c, 1), 0, numSamples, gain);
    }
}

void PluginProcessor::patternsEdited()
{
    // Saved inside the parameter tree, so getStateInformation carries it; the host is told the
    // project changed although no parameter did.
    patternBank.writeTo(parameters.state);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void PluginProcessor::prepareToPlay(double newSampleRate, int maximumBlockSize)
{
    sampleRate = newSampleRate;
    engine.prepare(sampleRate);
    patternPlayer.prepare(sampleRate);
    patternMidi.ensureSize(8192);
    for (auto& slot : jam)
    {
        slot->engine.prepare(newSampleRate);
        slot->player.prepare(newSampleRate);
        slot->player.setBank(&patternBank);
        slot->clock.reset();
        slot->buffer.setSize(2, juce::jmax(1, maximumBlockSize));
        slot->in.ensureSize(4096);
        slot->out.ensureSize(8192);
    }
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
    return layouts.outputBuses.size() == 1;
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

    // v1.8: the Kick element plays only its kick, from the beat or from the notes; no voice hears
    // the keys. The others: the play strip turns held keys into its pattern before the engine
    // hears them, and Bassline and Acid dip their lows on each beat (Cubase's, or the pattern's).
    const auto* hits = &patternPlayer.kickTriggers();
    if (settings.element == choices::Element::kick)
    {
        kickClock.process(midi, numSamples, transport.ppqAtStart, transport.bpm, sampleRate,
                          transport.playing, settings.kickFromMidi, beatTriggers);
        hits = &beatTriggers;
        patternMidi.clear();
    }
    else
    {
        patternPlayer.process(midi, patternMidi, numSamples, transport, settings);
        if (!auditionMidi.isEmpty())
            patternMidi.addEvents(auditionMidi, 0, numSamples, 0);
        if (settings.dip.on && transport.playing)
        {
            kickClock.process({}, numSamples, transport.ppqAtStart, transport.bpm, sampleRate, true, false,
                              beatTriggers);
            hits = &beatTriggers;
        }
    }
#if ELEMENTARY_IS_DEV
    const double renderStart = juce::Time::getMillisecondCounterHiRes();
#endif
    auto main = getBusBuffer(buffer, false, 0);
    engine.process(main, patternMidi, settings, transport, *hits, nullptr);
    renderJam(main, midi, transport);
    hostIsPlaying.store(transport.playing);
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
        loadJamState();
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
