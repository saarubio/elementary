#include "dsp/Engine.h"

namespace elementary::dsp
{

void Engine::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;

    voices.prepare(sampleRate);
    for (auto& lfo : lfos)
        lfo.setSampleRate(sampleRate);

    drive.prepare(sampleRate);
    mobile.prepare(sampleRate);
    chorus.prepare({sampleRate, static_cast<juce::uint32>(chunkSize), 2});
    chorus.setCentreDelay(7.0f);
    chorus.setFeedback(0.0f);
    delay.prepare(sampleRate, 6.0);
    reverb.prepare(sampleRate);
    ducker.prepare(sampleRate, chunkSize);
    equaliser.prepare(sampleRate);
    lowMono.prepare(sampleRate);
    gate.prepare(sampleRate);
    duck.prepare(sampleRate);
    masterGain.reset(sampleRate, 0.05);

    for (auto* v :
         {&left, &right, &dryLeft, &dryRight, &modCutoff, &modPitch, &modOscMix, &modWidth, &modVolume})
        v->assign(chunkSize, 0.0f);

    reset();
}

void Engine::reset() noexcept
{
    voices.reset();
    noteStartPpq = 0.0;
    drive.reset();
    mobile.reset();
    chorus.reset();
    delay.reset();
    reverb.reset();
    ducker.reset();
    equaliser.reset();
    lowMono.reset();
    gate.reset();
    duck.reset();
}

void Engine::process(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                     const EngineSettings& settings, const Transport& transport) noexcept
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    const double ppqPerSample = transport.bpm / 60.0 / sampleRate;

    masterGain.setTargetValue(
        juce::Decibels::decibelsToGain(settings.gainDb + settings.factorTrimDb, -48.0f));
    voices.update(settings);

    auto event = midi.cbegin();
    for (int chunkStart = 0; chunkStart < numSamples; chunkStart += chunkSize)
    {
        const int length = juce::jmin(chunkSize, numSamples - chunkStart);
        const double ppqAtChunk = transport.ppqAtStart + chunkStart * ppqPerSample;

        std::fill(left.begin(), left.begin() + length, 0.0f);
        std::fill(right.begin(), right.begin() + length, 0.0f);
        computeModulation(length, ppqAtChunk, ppqPerSample, settings, midi, chunkStart);

        VoiceContext context;
        context.settings = &settings;
        context.modulation = {modCutoff.data(), modPitch.data(), modOscMix.data(), modWidth.data(),
                              modVolume.data()};

        // Render voices between MIDI events, so every note starts on its exact sample.
        int position = 0;
        for (; event != midi.cend() && (*event).samplePosition < chunkStart + length; ++event)
        {
            const int eventPosition = juce::jlimit(0, length, (*event).samplePosition - chunkStart);
            context.pitchBendSemitones = voices.pitchBendSemitones();
            context.modWheel = voices.modWheelValue();
            voices.render(left.data(), right.data(), position, eventPosition - position, context);
            voices.handle((*event).getMessage());
            position = eventPosition;
        }
        context.pitchBendSemitones = voices.pitchBendSemitones();
        context.modWheel = voices.modWheelValue();
        voices.render(left.data(), right.data(), position, length - position, context);

        // Gate before the effects, so delay and reverb tails ring through the gaps.
        gate.process(left.data(), right.data(), length, ppqAtChunk, ppqPerSample, settings.gate);
        applyEffects(length, transport.bpm, settings);
        duck.process(left.data(), right.data(), length, ppqAtChunk, ppqPerSample, settings.duckAmount,
                     settings.duckOffsetMs);

        for (int i = 0; i < length; ++i)
        {
            const float gain = masterGain.getNextValue();
            if (numChannels >= 2)
            {
                buffer.setSample(0, chunkStart + i, left[static_cast<size_t>(i)] * gain);
                buffer.setSample(1, chunkStart + i, right[static_cast<size_t>(i)] * gain);
            }
            else if (numChannels == 1)
            {
                buffer.setSample(0, chunkStart + i,
                                 0.5f * (left[static_cast<size_t>(i)] + right[static_cast<size_t>(i)]) *
                                     gain);
            }
        }
    }

    // Any MIDI left (positioned past the block end) is still applied, never dropped.
    for (; event != midi.cend(); ++event)
        voices.handle((*event).getMessage());
}

void Engine::computeModulation(int length, double ppqAtChunk, double ppqPerSample,
                               const EngineSettings& settings, const juce::MidiBuffer& midi,
                               int chunkStart) noexcept
{
    // Note starts in this chunk, for retriggered LFOs (a few per chunk at most; extras are skipped).
    std::array<int, 16> noteStarts{};
    int numNoteStarts = 0;
    for (auto it = midi.findNextSamplePosition(chunkStart); it != midi.cend(); ++it)
    {
        const auto metadata = *it;
        const int position = metadata.samplePosition - chunkStart;
        if (position >= length)
            break;
        if (position >= 0 && metadata.getMessage().isNoteOn() &&
            numNoteStarts < static_cast<int>(noteStarts.size()))
            noteStarts[static_cast<size_t>(numNoteStarts++)] = position;
    }
    const double startPpqBefore = noteStartPpq;
    if (numNoteStarts > 0)
        noteStartPpq = ppqAtChunk + noteStarts[static_cast<size_t>(numNoteStarts - 1)] * ppqPerSample;

    std::fill(modCutoff.begin(), modCutoff.begin() + length, 0.0f);
    std::fill(modPitch.begin(), modPitch.begin() + length, 0.0f);
    std::fill(modOscMix.begin(), modOscMix.begin() + length, 0.0f);
    std::fill(modWidth.begin(), modWidth.begin() + length, 0.0f);
    std::fill(modVolume.begin(), modVolume.begin() + length, 1.0f);

    const float knobPosition = choices::cutoffKnob::toNormal(settings.cutoffHz);
    for (size_t l = 0; l < lfos.size(); ++l)
    {
        const auto& lfo = settings.lfos[l];
        double anchor = startPpqBefore;
        int nextStart = 0;
        for (int i = 0; i < length; ++i)
        {
            const double ppq = ppqAtChunk + i * ppqPerSample;
            for (; nextStart < numNoteStarts && noteStarts[static_cast<size_t>(nextStart)] <= i; ++nextStart)
            {
                anchor = ppq;
                if (lfo.retrigger)
                    lfos[l].restart();
            }
            // Always advance the LFO so its smoothing stays continuous.
            const float raw =
                lfos[l].valueAt(lfo.retrigger ? ppq - anchor : ppq, lfo.beats, lfo.shape, lfo.phase);
            if (lfo.depth < 0.0005f)
            {
                lfoSwing[l] = lfo.unipolar ? 0.5f + 0.5f * raw : raw;
                continue;
            }

            // Unipolar swings one way, from the knob up; bipolar both ways around it.
            const float swing = lfo.unipolar ? 0.5f + 0.5f * raw : raw;
            lfoSwing[l] = swing;
            const float value = swing * lfo.depth;
            const auto index = static_cast<size_t>(i);
            switch (lfo.target)
            {
            case choices::LfoTarget::cutoff:
                // On the Cutoff knob's travel, Serum-style: 100% reaches the end of the knob.
                modCutoff[index] += choices::cutoffKnob::offset(knobPosition, value, 1.0f);
                break;
            case choices::LfoTarget::pitch:
                modPitch[index] += value * 2.0f; // up to +/- 2 semitones
                break;
            case choices::LfoTarget::oscMix:
                modOscMix[index] += value;
                break;
            case choices::LfoTarget::width:
                modWidth[index] += value;
                break;
            case choices::LfoTarget::volume:
                modVolume[index] *= 1.0f - lfo.depth * (0.5f - 0.5f * raw); // dips, never boosts
                break;
            }
        }
    }
}

void Engine::applyEffects(int length, double bpm, const EngineSettings& settings) noexcept
{
    float* l = left.data();
    float* r = right.data();

    drive.process(l, r, length, settings.driveType, settings.driveAmount);
    mobile.process(l, r, length, settings.mobileAmount);

    if (settings.chorusMix > 0.0005f)
    {
        chorus.setRate(settings.chorusRateHz);
        chorus.setDepth(settings.chorusDepth);
        chorus.setMix(settings.chorusMix);
        float* channels[] = {l, r};
        juce::dsp::AudioBlock<float> block(channels, 2, static_cast<size_t>(length));
        chorus.process(juce::dsp::ProcessContextReplacing<float>(block));
    }

    // Delay and reverb are parallel sends from the same dry signal, ducked by it.
    std::copy(l, l + length, dryLeft.begin());
    std::copy(r, r + length, dryRight.begin());
    ducker.analyse(dryLeft.data(), dryRight.data(), length, settings.spaceDuck);
    const double delaySeconds = settings.delayBeats * 60.0 / juce::jmax(20.0, bpm);
    delay.process(dryLeft.data(), dryRight.data(), l, r, length, delaySeconds, settings.delayFeedback,
                  settings.delayMix, settings.delayPingPong, ducker.data());
    reverb.process(dryLeft.data(), dryRight.data(), l, r, length, settings.reverbSize, settings.reverbDamping,
                   settings.reverbPreDelayMs, settings.reverbMix, ducker.data());
    equaliser.process(l, r, length, settings.eqLowDb, settings.eqMidDb, settings.eqHighDb);
    lowMono.process(l, r, length, settings.lowMonoHz);
}

double Engine::tailSeconds(const EngineSettings& settings) const noexcept
{
    double tail = settings.ampReleaseMs / 1000.0;
    double effects = 0.0;
    if (settings.delayMix > 0.0005f)
        // The tempo is not known here: assume a slow 80 BPM so the tail is never cut short.
        effects = EchoDelay::tailSeconds(settings.delayBeats * 60.0 / 80.0, settings.delayFeedback);
    if (settings.reverbMix > 0.0005f)
        effects = juce::jmax(effects, settings.reverbPreDelayMs / 1000.0 +
                                          choices::reverbSeconds(settings.reverbSize));
    return tail + effects;
}

} // namespace elementary::dsp
