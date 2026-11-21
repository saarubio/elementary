#pragma once

#include "core/Choices.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace elementary::dsp
{

// Tempo-locked LFO. Its phase is derived from the musical position, so it stays
// in time with Cubase, and a bounce sounds exactly like real-time playback.
class Lfo
{
public:
    void setSampleRate(double sampleRate) noexcept
    {
        smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sampleRate))); // ~2 ms de-click
    }

    // ppq: position in quarter notes; beats: cycle length. Returns -1..1.
    float valueAt(double ppq, double beats, choices::LfoShape shape) noexcept
    {
        const double cycles = ppq / beats;
        const double whole = std::floor(cycles);
        const auto phase = static_cast<float>(cycles - whole);

        float raw = 0.0f;
        switch (shape)
        {
        case choices::LfoShape::sine:
            raw = std::sin(juce::MathConstants<float>::twoPi * phase);
            break;
        case choices::LfoShape::triangle:
            raw = 1.0f - 4.0f * std::abs(phase - 0.5f);
            break;
        case choices::LfoShape::sawUp:
            raw = 2.0f * phase - 1.0f;
            break;
        case choices::LfoShape::sawDown:
            raw = 1.0f - 2.0f * phase;
            break;
        case choices::LfoShape::square:
            raw = phase < 0.5f ? 1.0f : -1.0f;
            break;
        case choices::LfoShape::sampleAndHold:
            raw = 2.0f * hash(static_cast<juce::int64>(whole)) - 1.0f;
            break;
        }

        smoothed += (raw - smoothed) * smoothing;
        return smoothed;
    }

private:
    static float hash(juce::int64 n) noexcept
    {
        auto x = static_cast<juce::uint32>(n * 2654435761LL);
        x ^= x >> 15;
        x *= 0x2c1b3c6dU;
        x ^= x >> 12;
        x *= 0x297a2d39U;
        x ^= x >> 15;
        return static_cast<float>(x & 0xffffff) / 16777215.0f;
    }

    float smoothing = 0.01f;
    float smoothed = 0.0f;
};

} // namespace elementary::dsp
