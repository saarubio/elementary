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
        slot->player.setGridLocked(true); // rc.4: every jamming element on one grid
        jamGainDb[static_cast<size_t>(e)].store(0.0f);
        elementOctave[static_cast<size_t>(e)].store(4); // C2
    }
}

void PluginProcessor::loadJamState()
{
    const auto& state = parameters.state;
    jamMode.store(static_cast<bool>(state.getProperty("ui.jam.mode", false)));
    for (int e = 0; e < numElements; ++e)
    {
        const auto key = [e](const char* what)
        { return juce::Identifier("ui.jam." + juce::String(what) + "." + juce::String(e)); };
        jamOn[static_cast<size_t>(e)].store(
            static_cast<bool>(state.getProperty(key("on"), true))); // rc.3: all on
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

void PluginProcessor::renderJam(juce::AudioBuffer<float>& main, const juce::MidiBuffer& keys,
                                const dsp::Transport& transport)
{
    // Every ticked element plays: the one in front from the live knobs and the keys (plus the
    // pattern editor's KEYS), the others from their kept sounds, with no keys (their latched keys
    // keep their patterns going). During a tab change (front -1) nobody is in front for a moment.
    const int front = jamFront.load() == static_cast<int>(settings.element) ? jamFront.load() : -1;
    const int numSamples = main.getNumSamples();
    main.clear();
    bool any = false;

    // rc.4 (Saar: an element started late must join where the loop is): every jamming element runs
    // on one grid, the jam's clock. The first key when nothing runs starts it (its bar 1, beat 1);
    // an element started later joins at the place the loop has reached.
    bool anyRunning = false;
    for (const auto& slot : jam)
        anyRunning = anyRunning || (slot->player.isRunning() && !slot->player.hasKeysWaiting());
    if (!anyRunning &&
        std::any_of(jam.begin(), jam.end(), [](const auto& slot) { return slot->player.hasKeysWaiting(); }))
        jamOrigin = transport.ppqAtStart; // rc.15: a loaded or resumed jam plays from its bar 1, now
    else if (!anyRunning)
        for (const auto metadata : keys)
            if (metadata.getMessage().isNoteOn())
            {
                jamOrigin =
                    transport.ppqAtStart + metadata.samplePosition * transport.bpm / 60.0 / sampleRate;
                break;
            }
    auto jamTransport = transport;
    jamTransport.ppqAtStart -= jamOrigin;

    // rc.4 (Saar): a note on an unticked element in front ticks it, and it plays.
    if (front >= 0 && !jamOn[static_cast<size_t>(front)].load())
        for (const auto metadata : keys)
            if (metadata.getMessage().isNoteOn())
            {
                jamOn[static_cast<size_t>(front)].store(true);
                break;
            }
    for (int e = 0; e < numElements; ++e)
    {
        auto& slot = *jam[static_cast<size_t>(e)];
        if (!jamOn[static_cast<size_t>(e)].load() || numSamples > slot.buffer.getNumSamples() ||
            (e != front && !slot.loaded.load()))
        {
            // rc.4: ticked off, it falls silent but keeps its keys: ticked again, it plays on from
            // where the loop is (its player re-locks to the grid).
            slot.pause();
            continue;
        }
        any = true;
        slot.in.clear();
        if (e == front)
        {
            // The keys play the element in front (the keyboard is at its own octave).
            slot.in.addEvents(keys, 0, numSamples, 0);
            slot.settings = settings;
        }
        else
        {
            slot.snapshot.read(slot.settings, transport.bpm, jamTransport.ppqAtStart);
            slot.settings.element = static_cast<choices::Element>(e);
        }
        const bool kick = e == static_cast<int>(choices::Element::kick);
        const dsp::KickTriggers* hits = nullptr;
        if (kick && slot.settings.kickFromMidi)
        {
            slot.clock.process(slot.in, numSamples, jamTransport.ppqAtStart, transport.bpm, sampleRate, false,
                               true, slot.hits);
            slot.out.clear();
            hits = &slot.hits;
        }
        else
        {
            slot.player.process(slot.in, slot.out, numSamples, jamTransport, slot.settings);
            if (kick)
                slot.out.clear();
            else if (e == front && !auditionMidi.isEmpty())
                slot.out.addEvents(auditionMidi, 0, numSamples, 0);
            hits = &slot.player.kickTriggers();
        }
        juce::AudioBuffer<float> view(slot.buffer.getArrayOfWritePointers(), 2, numSamples);
        view.clear();
        slot.engine.process(view, slot.out, slot.settings, jamTransport, *hits, nullptr);
        slot.playing = true;
        const float gain = juce::Decibels::decibelsToGain(jamGainDb[static_cast<size_t>(e)].load(), -60.0f);
        for (int c = 0; c < main.getNumChannels(); ++c)
            main.addFrom(c, 0, view, juce::jmin(c, 1), 0, numSamples, gain);
    }
    jamming.store(any);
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

    auto main = getBusBuffer(buffer, false, 0);
#if ELEMENTARY_IS_DEV
    const double renderStart = juce::Time::getMillisecondCounterHiRes();
#endif
    // v1.8.0-rc.3, Jam (Cubase stopped): every element on its own player and engine, the one in
    // front from the live knobs and the keys; nothing stops when you change tabs.
    const bool jamNow = jamMode.load() && !transport.playing;
    if (jamNow != wasJamMode)
    {
        // Into Jam or out of it (Saar: Jam off, everything stops): start clean either way.
        engine.reset();
        patternPlayer.reset();
        kickClock.reset();
        for (auto& slot : jam)
            slot->reset();
        wasJamMode = jamNow;
    }
    if (jamNow)
    {
        renderJam(main, midi, transport);
    }
    else
    {
        jamming.store(false);
        // v1.8: the Kick element plays only its kick; no voice hears the keys. rc.3: from its
        // pattern (SEQ, or Beat with Cubase stopped: every beat while a key is held or latched),
        // from the notes (MIDI), or every beat with Cubase playing (Beat). The others: the play
        // strip turns held keys into its pattern, and Bassline and Acid dip on each beat.
        const auto* hits = &patternPlayer.kickTriggers();
        const bool kick = settings.element == choices::Element::kick;
        if (kick && (settings.kickFromMidi || (settings.kickBeat && transport.playing)))
        {
            kickClock.process(midi, numSamples, transport.ppqAtStart, transport.bpm, sampleRate,
                              transport.playing, settings.kickFromMidi, beatTriggers);
            hits = &beatTriggers;
            patternMidi.clear();
        }
        else
        {
            patternPlayer.process(midi, patternMidi, numSamples, transport, settings);
            if (kick)
                patternMidi.clear(); // the kick's pattern makes hits, never notes
            else if (!auditionMidi.isEmpty())
                patternMidi.addEvents(auditionMidi, 0, numSamples, 0);
            if (settings.dip.on && transport.playing)
            {
                kickClock.process({}, numSamples, transport.ppqAtStart, transport.bpm, sampleRate, true,
                                  false, beatTriggers);
                hits = &beatTriggers;
            }
        }
        engine.process(main, patternMidi, settings, transport, *hits, nullptr);
    }
    hostIsPlaying.store(transport.playing);
#if ELEMENTARY_IS_DEV
    labTap.push(main, patternMidi, sampleRate,
                (juce::Time::getMillisecondCounterHiRes() - renderStart) / 1000.0);
#endif
    // What the UI shows: the element in front (in Jam, its own player and engine).
    const auto frontIndex =
        static_cast<size_t>(juce::jlimit(0, numElements - 1, static_cast<int>(settings.element)));
    auto& shownPlayer = jamNow ? jam[frontIndex]->player : patternPlayer;
    auto& shownEngine = jamNow ? jam[frontIndex]->engine : engine;
    shownScope.store(&shownEngine.kickScope());
    playStep.store(shownPlayer.currentStep());
    patternRunning.store(shownPlayer.isRunning());
    playedRoot.store(shownPlayer.playedRoot());
    gateStep.store(shownEngine.gateStep());
    filterEnvelopeNow.store(shownEngine.filterEnvelopeNow());
    for (size_t i = 0; i < modulatorNow.size(); ++i)
    {
        modulatorNow[i].store(shownEngine.modulatorNow(static_cast<int>(i)));
        modulatorPhaseNow[i].store(shownEngine.modulatorPhaseNow(static_cast<int>(i)));
    }
    pitchWheelShown.store(shownEngine.pitchBend());
    modWheelShown.store(shownEngine.modWheel());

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
