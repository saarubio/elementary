#pragma once

#include "core/Choices.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace elementary::dsp
{

// Band-limited oscillator. Saw and square use PolyBLEP to suppress aliasing;
// triangle and sine are naturally soft enough without it. Voices run it at twice the
// host rate and decimate (HalfBandDecimator), which pushes aliasing down another ~18 dB.
class Oscillator
{
public:
    void reset(double startPhase) noexcept { phase = startPhase - std::floor(startPhase); }
    double phaseNow() const noexcept { return phase; }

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

// Halves the rate of a 2x-oversampled signal (v0.9). A 39-tap half-band FIR: flat to
// 20 kHz, at least 59 dB down from 28 kHz at a 48 kHz host rate. Only the centre tap and
// the taps an odd distance from it are non-zero. Delay: 9.5 output samples.
class HalfBandDecimator
{
public:
    static constexpr int length = 39;
    static constexpr int centre = length / 2;

    void reset() noexcept
    {
        history.fill(0.0f);
        position = 0;
    }

    // Takes two consecutive input samples (older first) and returns one output sample.
    float process(float first, float second) noexcept
    {
        push(first);
        push(second);

        // window[j] = history[position + j], oldest first; the copy at +length keeps it contiguous.
        const float* window = history.data() + position;
        float out = centreTap * window[centre];
        for (size_t k = 0; k < sideTaps.size(); ++k)
        {
            const auto offset = static_cast<int>(2 * k + 1);
            out += sideTaps[k] * (window[centre - offset] + window[centre + offset]);
        }
        return out;
    }

private:
    void push(float sample) noexcept
    {
        history[static_cast<size_t>(position)] = sample;
        history[static_cast<size_t>(position + length)] = sample;
        position = position + 1 == length ? 0 : position + 1;
    }

    static constexpr float centreTap = 0.5005095691f;
    static constexpr std::array<float, 10> sideTaps = {
        0.3168701155f,  -0.1010074180f, 0.0553677174f,  -0.0344294040f, 0.0221346215f,
        -0.0141179433f, 0.0087051198f,  -0.0050498376f, 0.0026682817f,  -0.0013960377f};
    std::array<float, 2 * length> history{};
    int position = 0;
};

// Where a wave crosses zero going up, as a phase: the Phase knob's 0 degrees, so a note that
// starts at 0 degrees starts from silence instead of with a step. (Square has no zero
// crossing; it starts at the top.)
inline double zeroCrossingPhase(choices::OscWave wave) noexcept
{
    switch (wave)
    {
    case choices::OscWave::saw:
    case choices::OscWave::supersaw:
        return 0.5;
    case choices::OscWave::triangle:
        return 0.75;
    case choices::OscWave::square:
    case choices::OscWave::sine:
        break;
    }
    return 0.0;
}

// Maps a sub-oscillator wave to the matching oscillator shape.
inline choices::OscWave toOscWave(choices::SubWave wave) noexcept
{
    switch (wave)
    {
    case choices::SubWave::square:
        return choices::OscWave::square;
    case choices::SubWave::triangle:
        return choices::OscWave::triangle;
    case choices::SubWave::saw:
        return choices::OscWave::saw;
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
