#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <cmath>

// PLACEHOLDER for v0.1 only: a band-limited saw through a low-pass filter and an
// amp envelope, so the plugin plays in Cubase and every Shape parameter is audible.
// Phase 2 replaces this with the real engine; the parameter IDs it reads stay.

namespace elementary::dsp
{

// Read-only views of the parameters the voice needs, shared by all voices.
struct PlaceholderVoiceParameters
{
    const std::atomic<float>* cutoffHz = nullptr;
    const std::atomic<float>* resonance = nullptr;
    const std::atomic<float>* attackMs = nullptr;
    const std::atomic<float>* decayMs = nullptr;
    const std::atomic<float>* sustain = nullptr;
    const std::atomic<float>* releaseMs = nullptr;
};

struct PlaceholderSound final : juce::SynthesiserSound
{
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

class PlaceholderVoice final : public juce::SynthesiserVoice
{
public:
    explicit PlaceholderVoice(const PlaceholderVoiceParameters& parametersToUse)
        : parameters(parametersToUse)
    {
    }

    void prepare(double sampleRate, int maximumBlockSize)
    {
        filter.prepare({sampleRate, static_cast<juce::uint32>(maximumBlockSize), 1});
        filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        envelope.setSampleRate(sampleRate);
        cutoff.reset(sampleRate, 0.02);
        cutoff.setCurrentAndTargetValue(parameters.cutoffHz->load());
    }

    bool canPlaySound(juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<PlaceholderSound*>(sound) != nullptr;
    }

    void startNote(int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override
    {
        noteHz = juce::MidiMessage::getMidiNoteInHertz(midiNote);
        level = 0.25f * (0.4f + 0.6f * velocity);
        pitchWheelMoved(pitchWheel);

        if (!envelope.isActive())
        {
            phase = 0.0;
            filter.reset();
            cutoff.setCurrentAndTargetValue(parameters.cutoffHz->load());
        }

        updateEnvelope();
        envelope.noteOn();
    }

    void stopNote(float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            envelope.noteOff();
            return;
        }

        envelope.reset();
        clearCurrentNote();
    }

    void pitchWheelMoved(int value) override
    {
        bendRatio = std::exp2(2.0 * (value - 8192) / 8192.0 / 12.0); // +/- 2 semitones
    }

    void controllerMoved(int, int) override {}

    using juce::SynthesiserVoice::renderNextBlock;

    void renderNextBlock(juce::AudioBuffer<float>& output, int startSample, int numSamples) override
    {
        if (!isVoiceActive())
            return;

        updateEnvelope();

        const double sampleRate = getSampleRate();
        const double increment = juce::jmin(0.45, noteHz * bendRatio / sampleRate);
        const float maxCutoff = static_cast<float>(sampleRate * 0.45);
        const float resonance = parameters.resonance->load();

        filter.setResonance(0.707f + resonance * resonance * 10.0f);
        cutoff.setTargetValue(parameters.cutoffHz->load());

        for (int i = startSample; i < startSample + numSamples; ++i)
        {
            filter.setCutoffFrequency(juce::jlimit(20.0f, maxCutoff, cutoff.getNextValue()));

            const float raw = static_cast<float>(2.0 * phase - 1.0) - polyBlep(phase, increment);
            phase += increment;
            if (phase >= 1.0)
                phase -= 1.0;

            const float sample = filter.processSample(0, raw) * envelope.getNextSample() * level;

            for (int channel = 0; channel < output.getNumChannels(); ++channel)
                output.addSample(channel, i, sample);

            if (!envelope.isActive())
            {
                clearCurrentNote();
                break;
            }
        }
    }

private:
    static float polyBlep(double t, double dt) noexcept
    {
        if (t < dt)
        {
            t /= dt;
            return static_cast<float>(t + t - t * t - 1.0);
        }
        if (t > 1.0 - dt)
        {
            t = (t - 1.0) / dt;
            return static_cast<float>(t * t + t + t + 1.0);
        }
        return 0.0f;
    }

    void updateEnvelope()
    {
        envelope.setParameters({parameters.attackMs->load() / 1000.0f, parameters.decayMs->load() / 1000.0f,
                                parameters.sustain->load(), parameters.releaseMs->load() / 1000.0f});
    }

    const PlaceholderVoiceParameters& parameters;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::ADSR envelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff{1000.0f};
    double phase = 0.0;
    double noteHz = 440.0;
    double bendRatio = 1.0;
    float level = 0.25f;
};

} // namespace elementary::dsp
