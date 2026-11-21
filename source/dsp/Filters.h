#pragma once

#include "core/Choices.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>

namespace elementary::dsp
{

// Zero-delay-feedback cascade of N one-pole low-passes with soft-clipped global
// feedback. N = 4 gives the classic 24 dB ladder, N = 3 an 18 dB diode-style
// response that squelches without self-oscillating, in the spirit of the TB-303.
template <int Poles>
class CascadeFilter
{
public:
    void reset() noexcept
    {
        for (auto& s : state)
            s = 0.0f;
    }

    // g: one-pole TPT gain for the cutoff; k: feedback amount.
    float process(float input, float g, float k, float compensation) noexcept
    {
        const float G = g / (1.0f + g);
        const float oneMinusG = 1.0f - G;

        // Solve the feedback loop for the current output (linearised).
        float gPower = 1.0f;
        float sigma = 0.0f;
        for (int stage = Poles - 1; stage >= 0; --stage)
        {
            sigma += gPower * state[static_cast<size_t>(stage)];
            gPower *= G;
        }
        sigma *= oneMinusG;
        const float estimate = (gPower * input + sigma) / (1.0f + k * gPower);

        float x = std::tanh(input - k * estimate);
        for (auto& s : state)
        {
            const float v = (x - s) * G;
            const float y = v + s;
            s = y + v;
            x = y;
        }
        return x * compensation;
    }

private:
    std::array<float, static_cast<size_t>(Poles)> state{};
};

// One filter channel that can switch between all Elementary filter types.
class MultiFilter
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        svf.prepare({sampleRate, 1, 1});
        reset();
    }

    void reset() noexcept
    {
        ladder.reset();
        diode.reset();
        svf.reset();
    }

    void setType(choices::FilterType newType) noexcept
    {
        if (newType == type)
            return;
        type = newType;
        switch (type)
        {
        case choices::FilterType::svfLowPass:
            svf.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
            break;
        case choices::FilterType::svfBandPass:
            svf.setType(juce::dsp::StateVariableTPTFilterType::bandpass);
            break;
        case choices::FilterType::svfHighPass:
            svf.setType(juce::dsp::StateVariableTPTFilterType::highpass);
            break;
        case choices::FilterType::ladder24:
        case choices::FilterType::diode18:
            break;
        }
    }

    // resonance 0..1, drive 0..1
    float process(float input, float cutoffHz, float resonance, float drive) noexcept
    {
        const float driveGain = 1.0f + drive * 7.0f;
        const float g = std::tan(juce::MathConstants<float>::pi * cutoffHz / static_cast<float>(sampleRate));

        switch (type)
        {
        case choices::FilterType::ladder24:
        {
            const float k = resonance * 3.95f;
            return ladder.process(input * driveGain, g, k, (1.0f + k * 0.3f) / std::sqrt(driveGain));
        }
        case choices::FilterType::diode18:
        {
            const float k = resonance * 7.2f;
            return diode.process(input * driveGain, g, k, (1.0f + k * 0.15f) / std::sqrt(driveGain));
        }
        case choices::FilterType::svfLowPass:
        case choices::FilterType::svfBandPass:
        case choices::FilterType::svfHighPass:
            break;
        }

        svf.setCutoffFrequency(cutoffHz);
        svf.setResonance(0.707f + resonance * resonance * 12.0f);
        const float driven = drive > 0.001f ? std::tanh(input * driveGain) / std::sqrt(driveGain) : input;
        return svf.processSample(0, driven);
    }

private:
    double sampleRate = 44100.0;
    choices::FilterType type = choices::FilterType::ladder24;
    CascadeFilter<4> ladder;
    CascadeFilter<3> diode;
    juce::dsp::StateVariableTPTFilter<float> svf;
};

} // namespace elementary::dsp
