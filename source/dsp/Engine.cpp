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
    delay.prepare(sampleRate, 4.0);
    reverb.prepare(sampleRate, chunkSize);
    equaliser.prepare(sampleRate);
    gate.prepare(sampleRate);
    duck.prepare(sampleRate);
    masterGain.reset(sampleRate, 0.05);

    for (auto* v : {&left, &right, &modCutoff, &modPitch, &modOscMix, &modWidth, &modVolume})
        v->assign(chunkSize, 0.0f);

    reset();
}

void Engine::reset() noexcept
{
    voices.reset();
    drive.reset();
    mobile.reset();
    chorus.reset();
    delay.reset();
    reverb.reset();
    equaliser.reset();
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
        computeModulation(length, ppqAtChunk, ppqPerSample, settings);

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
        duck.process(left.data(), right.data(), length, ppqAtChunk, ppqPerSample, settings.duckAmount);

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
                               const EngineSettings& settings) noexcept
{
    std::fill(modCutoff.begin(), modCutoff.begin() + length, 0.0f);
    std::fill(modPitch.begin(), modPitch.begin() + length, 0.0f);
    std::fill(modOscMix.begin(), modOscMix.begin() + length, 0.0f);
    std::fill(modWidth.begin(), modWidth.begin() + length, 0.0f);
    std::fill(modVolume.begin(), modVolume.begin() + length, 1.0f);

    for (size_t l = 0; l < lfos.size(); ++l)
    {
        const auto& lfo = settings.lfos[l];
        for (int i = 0; i < length; ++i)
        {
            // Always advance the LFO so its smoothing stays continuous.
            const float raw = lfos[l].valueAt(ppqAtChunk + i * ppqPerSample, lfo.beats, lfo.shape);
            if (lfo.depth < 0.0005f)
                continue;

            const float value = raw * lfo.depth;
            const auto index = static_cast<size_t>(i);
            switch (lfo.target)
            {
            case choices::LfoTarget::cutoff:
                modCutoff[index] += value * 3.0f; // up to +/- 3 octaves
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

    const double delaySeconds = settings.delayBeats * 60.0 / juce::jmax(20.0, bpm);
    delay.process(l, r, length, delaySeconds, settings.delayFeedback, settings.delayMix);
    reverb.process(l, r, length, settings.reverbSize, settings.reverbDamping, settings.reverbPreDelayMs,
                   settings.reverbMix);
    equaliser.process(l, r, length, settings.eqLowDb, settings.eqMidDb, settings.eqHighDb);
}

double Engine::tailSeconds(const EngineSettings& settings) const noexcept
{
    double tail = settings.ampReleaseMs / 1000.0;
    if (settings.delayMix > 0.0005f)
        tail += 4.0;
    if (settings.reverbMix > 0.0005f)
        tail += 3.0 + 7.0 * settings.reverbSize;
    return tail;
}

} // namespace elementary::dsp
