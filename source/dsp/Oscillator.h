#pragma once

#include "core/Choices.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace elementary::dsp
{

// Band-limited oscillator. Saw and square use PolyBLEP to suppress aliasing;
// triangle and sine are naturally soft enough without it.
class Oscillator
{
public:
    void reset(double startPhase) noexcept { phase = startPhase - std::floor(startPhase); }

    // increment = frequency / sampleRate, clamped below Nyquist.
    void setIncrement(double newIncrement) noexcept { increment = juce::jlimit(0.0, 0.45, newIncrement); }

    float next(choices::OscWave wave) noexcept
    {
        float out = 0.0f;
        switch (wave)
        {
        case choices::OscWave::saw:
        case choices::OscWave::supersaw:
            out = static_cast<float>(2.0 * phase - 1.0) - polyBlep(phase);
            break;
        case choices::OscWave::square:
            out = phase < 0.5 ? 1.0f : -1.0f;
            out += polyBlep(phase);
            out -= polyBlep(std::fmod(phase + 0.5, 1.0));
            break;
        case choices::OscWave::triangle:
            out = static_cast<float>(4.0 * std::abs(phase - 0.5) - 1.0);
            break;
        case choices::OscWave::sine:
            out = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * phase));
            break;
        }

        phase += increment;
        if (phase >= 1.0)
            phase -= 1.0;
        return out;
    }

private:
    float polyBlep(double t) const noexcept
    {
        const double dt = increment;
        if (dt <= 0.0)
            return 0.0f;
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

    double phase = 0.0;
    double increment = 0.0;
};

// Maps a sub-oscillator wave to the matching oscillator shape.
inline choices::OscWave toOscWave(choices::SubWave wave) noexcept
{
    switch (wave)
    {
    case choices::SubWave::square:
        return choices::OscWave::square;
    case choices::SubWave::triangle:
        return choices::OscWave::triangle;
    case choices::SubWave::sine:
        break;
    }
    return choices::OscWave::sine;
}

// White or pink noise with a one-pole high-pass, deterministic per voice.
class NoiseSource
{
public:
    void reset(juce::uint32 seed) noexcept
    {
        state = seed | 1u;
        b0 = b1 = b2 = 0.0f;
        highPassState = 0.0f;
        lastInput = 0.0f;
    }

    void setHighPass(float cutoffHz, double sampleRate) noexcept
    {
        const float rc = 1.0f / (juce::MathConstants<float>::twoPi * cutoffHz);
        const float dt = 1.0f / static_cast<float>(sampleRate);
        highPassCoefficient = rc / (rc + dt);
    }

    float next(choices::NoiseType type) noexcept
    {
        float white = nextWhite();
        if (type == choices::NoiseType::pink)
        {
            // Paul Kellet's economy pink filter.
            b0 = 0.99765f * b0 + white * 0.0990460f;
            b1 = 0.96300f * b1 + white * 0.2965164f;
            b2 = 0.57000f * b2 + white * 1.0526913f;
            white = (b0 + b1 + b2 + white * 0.1848f) * 0.25f;
        }

        highPassState = highPassCoefficient * (highPassState + white - lastInput);
        lastInput = white;
        return highPassState;
    }

private:
    float nextWhite() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state) / 2147483648.0f - 1.0f;
    }

    juce::uint32 state = 1u;
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
    float highPassCoefficient = 0.99f;
    float highPassState = 0.0f;
    float lastInput = 0.0f;
};

} // namespace elementary::dsp
