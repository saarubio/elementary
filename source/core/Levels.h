#pragma once

#include "core/Choices.h"

#include <juce_core/juce_core.h>

#include <cmath>

// What the Level knobs of Osc 1, Osc 2 and the Sub mean (v1.8.0-rc.15, Saar: one saw is fine, a
// square all the way up and you hardly hear the saw).
//
// - Equal loudness: at the same swing a square carries three times a saw's power (4.8 dB more),
//   a sine 1.8 dB more. Each wave is trimmed to the saw's, so two oscillators at the same Level are
//   equally loud whatever their waves.
// - The knob is a fader: its gain is the square of its travel (50% = -12 dB), so the range that
//   blends one sound under another is spread over the knob, not squeezed into its first quarter.
namespace elementary::levels
{

inline float waveTrim(choices::OscWave wave) noexcept
{
    switch (wave)
    {
    case choices::OscWave::square:
        return 0.57735f; // 1 / sqrt(3)
    case choices::OscWave::sine:
        return 0.81650f; // sqrt(2 / 3)
    case choices::OscWave::saw:
    case choices::OscWave::triangle:
    case choices::OscWave::supersaw:
        break;
    }
    return 1.0f;
}

inline float taper(float knob) noexcept
{
    const float k = juce::jlimit(0.0f, 1.0f, knob);
    return k * k;
}

// The knob position that gives a wave this plain gain: how the built-in sounds are written.
inline float knobFor(float gain, choices::OscWave wave = choices::OscWave::saw) noexcept
{
    return juce::jmin(1.0f, std::sqrt(juce::jmax(0.0f, gain) / waveTrim(wave)));
}

} // namespace elementary::levels
