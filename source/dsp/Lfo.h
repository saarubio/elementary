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

    void reset() noexcept
    {
        lastPosition = smoothed = 0.0f;
        snap = true;
    }

    // ppq: position in quarter notes; beats: cycle length; phase: offset, 0..1 of a cycle.
    // Returns -1..1.
    float valueAt(double ppq, double beats, choices::LfoShape shape, double phase, bool flow,
                  size_t slot) noexcept
    {
        const float raw = rawAt(ppq, beats, shape, phase, flow, slot, &lastPosition);
        if (snap)
            smoothed = raw;
        snap = false;
        smoothed += (raw - smoothed) * smoothing;
        return smoothed;
    }

    // A fresh phrase can snap. With other notes held, restart the phase but let
    // the de-click filter bridge the change for those voices.
    void restart() noexcept { snap = true; }

    // The LFO's value at a song position, before the de-click smoothing (v1.6: the SEQ reads
    // Length with it at each step, exactly where the running LFO is).
    static float rawAt(double ppq, double beats, choices::LfoShape shape, double phase, bool flow = false,
                       size_t slot = 0, float* position = nullptr) noexcept
    {
        const double cycles = ppq / beats + phase;
        const double whole = std::floor(cycles);
        const auto at = static_cast<float>(cycles - whole);
        if (position != nullptr)
            *position = at;
        switch (shape)
        {
        case choices::LfoShape::sine:
            return std::sin(juce::MathConstants<float>::twoPi * at);
        case choices::LfoShape::triangle:
            return 1.0f - 4.0f * std::abs(at - 0.5f);
        case choices::LfoShape::sawUp:
            return 2.0f * at - 1.0f;
        case choices::LfoShape::sawDown:
            return 1.0f - 2.0f * at;
        case choices::LfoShape::square:
            return at < 0.5f ? 1.0f : -1.0f;
        case choices::LfoShape::sampleAndHold:
        {
            // Keep original steps intact. Flow adds an independent, seekable stream
            // per slot and meets the next point with zero slope on both sides.
            const auto index = static_cast<juce::uint32>(static_cast<juce::int64>(whole));
            if (!flow)
                return 2.0f * hash(index) - 1.0f;
            const auto key = index + static_cast<juce::uint32>(slot) * 0x85ebca6bu;
            const float a = hash(key), b = hash(key + 1u);
            const float t = at * at * (3.0f - 2.0f * at);
            return 2.0f * (a + t * (b - a)) - 1.0f;
        }
        }
        return 0.0f;
    }

    // Where in its cycle the LFO was at the last value (0..1), for the UI's scope (v1.1.1).
    float position() const noexcept { return lastPosition; }

    // One cycle's shape for drawing: the value at a position 0..1 (S&H: a fixed example).
    static float shapeAt(choices::LfoShape shape, float position, bool flow, size_t slot) noexcept
    {
        switch (shape)
        {
        case choices::LfoShape::sine:
            return std::sin(juce::MathConstants<float>::twoPi * position);
        case choices::LfoShape::triangle:
            return 1.0f - 4.0f * std::abs(position - 0.5f);
        case choices::LfoShape::sawUp:
            return 2.0f * position - 1.0f;
        case choices::LfoShape::sawDown:
            return 1.0f - 2.0f * position;
        case choices::LfoShape::square:
            return position < 0.5f ? 1.0f : -1.0f;
        case choices::LfoShape::sampleAndHold:
            return rawAt(3.0 + position * 8.0, 1.0, shape, 0.0, flow, slot);
        }
        return 0.0f;
    }

private:
    static float hash(juce::uint32 n) noexcept
    {
        auto x = n * 2654435761u;
        x ^= x >> 15;
        x *= 0x2c1b3c6dU;
        x ^= x >> 12;
        x *= 0x297a2d39U;
        x ^= x >> 15;
        return static_cast<float>(x & 0xffffff) / 16777215.0f;
    }

    float smoothing = 0.01f;
    float smoothed = 0.0f;
    float lastPosition = 0.0f;
    bool snap = false;
};

} // namespace elementary::dsp
