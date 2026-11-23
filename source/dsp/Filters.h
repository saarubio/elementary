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

// A stereo filter that can switch between all Elementary filter types. Voices run it at
// twice the host rate (v0.9), so the ladder's saturation does not alias: setCoefficients()
// once per host sample, then process() once per oversampled sample.
class StereoFilter
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() noexcept
    {
        for (auto* f : {&ladderLeft, &ladderRight})
            f->reset();
        for (auto* f : {&diodeLeft, &diodeRight})
            f->reset();
        svfLeft = svfRight = {};
    }

    void setType(choices::FilterType newType) noexcept { type = newType; }

    // cutoffHz below sampleRate / 4; resonance and drive 0..1.
    void setCoefficients(float cutoffHz, float resonance, float drive) noexcept
    {
        driveGain = 1.0f + drive * 7.0f;
        driveCompensation = 1.0f / std::sqrt(driveGain);
        driven = drive > 0.001f;
        g = std::tan(juce::MathConstants<float>::pi * cutoffHz / static_cast<float>(sampleRate));
        switch (type)
        {
        case choices::FilterType::ladder24:
            k = resonance * 3.95f;
            compensation = (1.0f + k * 0.3f) * driveCompensation;
            break;
        case choices::FilterType::diode18:
            k = resonance * 7.2f;
            compensation = (1.0f + k * 0.15f) * driveCompensation;
            break;
        case choices::FilterType::svfLowPass:
        case choices::FilterType::svfBandPass:
        case choices::FilterType::svfHighPass:
        {
            // Topology-preserving state variable filter (the same maths as juce::dsp's).
            const float q = 0.707f + resonance * resonance * 12.0f;
            r2 = 1.0f / q;
            h = 1.0f / (1.0f + r2 * g + g * g);
            break;
        }
        }
    }

    void process(float& left, float& right) noexcept
    {
        switch (type)
        {
        case choices::FilterType::ladder24:
            left = ladderLeft.process(left * driveGain, g, k, compensation);
            right = ladderRight.process(right * driveGain, g, k, compensation);
            return;
        case choices::FilterType::diode18:
            left = diodeLeft.process(left * driveGain, g, k, compensation);
            right = diodeRight.process(right * driveGain, g, k, compensation);
            return;
        case choices::FilterType::svfLowPass:
        case choices::FilterType::svfBandPass:
        case choices::FilterType::svfHighPass:
            left = svf(svfLeft, left);
            right = svf(svfRight, right);
            return;
        }
    }

private:
    struct SvfState
    {
        float s1 = 0.0f, s2 = 0.0f;
    };

    float svf(SvfState& state, float input) noexcept
    {
        const float x = driven ? std::tanh(input * driveGain) * driveCompensation : input;
        const float highPass = (x - (r2 + g) * state.s1 - state.s2) * h;
        const float bandPass = g * highPass + state.s1;
        state.s1 = g * highPass + bandPass;
        const float lowPass = g * bandPass + state.s2;
        state.s2 = g * bandPass + lowPass;
        switch (type)
        {
        case choices::FilterType::svfBandPass:
            return bandPass;
        case choices::FilterType::svfHighPass:
            return highPass;
        case choices::FilterType::svfLowPass:
        case choices::FilterType::ladder24:
        case choices::FilterType::diode18:
            break;
        }
        return lowPass;
    }

    double sampleRate = 88200.0;
    choices::FilterType type = choices::FilterType::ladder24;
    CascadeFilter<4> ladderLeft, ladderRight;
    CascadeFilter<3> diodeLeft, diodeRight;
    SvfState svfLeft, svfRight;
    float g = 0.1f, k = 0.0f, compensation = 1.0f, r2 = 1.414f, h = 1.0f;
    float driveGain = 1.0f, driveCompensation = 1.0f;
    bool driven = false;
};

} // namespace elementary::dsp
