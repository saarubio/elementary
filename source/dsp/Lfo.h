#pragma once

#include "core/Choices.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace elementary::dsp
{

// Tempo-locked LFO. Its phase is derived from the musical position, so it stays
// in time with Cubase, and a bounce sounds exactly like real-time playback. With
// retrigger on, the engine measures that position from the latest note start instead.
class Lfo
{
public:
    void setSampleRate(double sampleRate) noexcept
    {
        smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sampleRate))); // ~2 ms de-click
    }

    // ppq: position in quarter notes; beats: cycle length; phase: offset, 0..1 of a cycle.
    // Returns -1..1.
    float valueAt(double ppq, double beats, choices::LfoShape shape, double phase) noexcept
    {
        const double cycles = ppq / beats + phase;
        const double whole = std::floor(cycles);
        const auto position = static_cast<float>(cycles - whole);

        float raw = 0.0f;
        switch (shape)
        {
        case choices::LfoShape::sine:
            raw = std::sin(juce::MathConstants<float>::twoPi * position);
            break;
        case choices::LfoShape::triangle:
            raw = 1.0f - 4.0f * std::abs(position - 0.5f);
            break;
        case choices::LfoShape::sawUp:
            raw = 2.0f * position - 1.0f;
            break;
        case choices::LfoShape::sawDown:
            raw = 1.0f - 2.0f * position;
            break;
        case choices::LfoShape::square:
            raw = position < 0.5f ? 1.0f : -1.0f;
            break;
        case choices::LfoShape::sampleAndHold:
            raw = 2.0f * hash(static_cast<juce::int64>(whole)) - 1.0f;
            break;
        }

        if (snap)
            smoothed = raw;
        snap = false;
        smoothed += (raw - smoothed) * smoothing;
        return smoothed;
    }

    // The next value starts the cycle cleanly instead of gliding from the old one (a retrigger
    // happens at a note start, where the new note's own attack hides the step).
    void restart() noexcept { snap = true; }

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
    bool snap = false;
};

} // namespace elementary::dsp
