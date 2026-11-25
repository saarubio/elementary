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

// How resonance maps to each filter (v0.11.1), shared with the Perform view's graph.
// Up to 90% the knob is the classic range, ending just under the point where the filter
// starts to sing on its own (a 4-pole loop at feedback 4, a 3-pole one at 8). The last 10%
// is the squeak: the feedback climbs well past that point, so the filter whistles at its
// cutoff over the note even with drive on. A 3-pole cascade peaks at sqrt(3) x its pole
// frequency, so the diode's poles sit lower to put its peak on the cutoff.
namespace resonance
{
inline constexpr float classicTop = 0.9f;              // the knob position where the squeak zone starts
inline constexpr float diodeCutoffScale = 0.57735027f; // 1 / sqrt(3)

// classic (feedback at 90%) and squeak (feedback at 100%)
inline float feedback(float amount, float classic, float squeak) noexcept
{
    const float a = juce::jlimit(0.0f, 1.0f, amount);
    if (a <= classicTop)
        return classic * a / classicTop;
    return classic + (squeak - classic) * (a - classicTop) / (1.0f - classicTop);
}

inline float ladderFeedback(float amount) noexcept
{
    return feedback(amount, 3.9f, 6.0f);
}
inline float diodeFeedback(float amount) noexcept
{
    return feedback(amount, 7.8f, 11.0f);
}
inline float svfQ(float amount) noexcept
{
    return 0.707f + amount * amount * 19.0f;
}
// A linear SVF's peak grows with Q: pull its level back as the ladders' passband falls.
inline float svfLevel(float q) noexcept
{
    return 1.0f / (1.0f + 0.05f * (q - 0.707f));
}
} // namespace resonance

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
        // Drive saturates before the filter and is levelled back (v0.11.1). Before, the gain
        // went into the loop's own saturation and crushed the resonance: at 33% drive a full
        // resonance ladder at 1 kHz peaked +1 dB instead of +22 dB.
        driveGain = 1.0f + drive * 7.0f;
        driveLevel = 1.0f / std::tanh(driveGain);
        driven = drive > 0.001f;
        const float pole =
            type == choices::FilterType::diode18 ? cutoffHz * resonance::diodeCutoffScale : cutoffHz;
        g = std::tan(juce::MathConstants<float>::pi * pole / static_cast<float>(sampleRate));
        switch (type)
        {
        case choices::FilterType::ladder24:
            k = resonance::ladderFeedback(resonance);
            compensation = 1.0f + k * 0.3f;
            break;
        case choices::FilterType::diode18:
            k = resonance::diodeFeedback(resonance);
            compensation = 1.0f + k * 0.15f;
            break;
        case choices::FilterType::svfLowPass:
        case choices::FilterType::svfBandPass:
        case choices::FilterType::svfHighPass:
        {
            // Topology-preserving state variable filter (the same maths as juce::dsp's).
            const float q = resonance::svfQ(resonance);
            svfLevel = resonance::svfLevel(q);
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
            left = ladderLeft.process(saturate(left), g, k, compensation);
            right = ladderRight.process(saturate(right), g, k, compensation);
            return;
        case choices::FilterType::diode18:
            left = diodeLeft.process(saturate(left), g, k, compensation);
            right = diodeRight.process(saturate(right), g, k, compensation);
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

    // The drive stage: a soft clip whose output stays at about the input's level.
    float saturate(float input) const noexcept
    {
        return driven ? std::tanh(input * driveGain) * driveLevel : input;
    }

    float svf(SvfState& state, float input) noexcept
    {
        const float x = saturate(input);
        const float highPass = (x - (r2 + g) * state.s1 - state.s2) * h;
        const float bandPass = g * highPass + state.s1;
        state.s1 = g * highPass + bandPass;
        const float lowPass = g * bandPass + state.s2;
        state.s2 = g * bandPass + lowPass;
        switch (type)
        {
        case choices::FilterType::svfBandPass:
            return bandPass * svfLevel;
        case choices::FilterType::svfHighPass:
            return highPass * svfLevel;
        case choices::FilterType::svfLowPass:
        case choices::FilterType::ladder24:
        case choices::FilterType::diode18:
            break;
        }
        return lowPass * svfLevel;
    }

    double sampleRate = 88200.0;
    choices::FilterType type = choices::FilterType::ladder24;
    CascadeFilter<4> ladderLeft, ladderRight;
    CascadeFilter<3> diodeLeft, diodeRight;
    SvfState svfLeft, svfRight;
    float g = 0.1f, k = 0.0f, compensation = 1.0f, r2 = 1.414f, h = 1.0f;
    float driveGain = 1.0f, driveLevel = 1.0f, svfLevel = 1.0f;
    bool driven = false;
};

} // namespace elementary::dsp
