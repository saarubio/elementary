#pragma once

#include "core/Choices.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <vector>

// All effects process stereo float arrays in place and never allocate after prepare().

namespace elementary::dsp
{

// RBJ cookbook biquad, transposed direct form II. Coefficients are plain floats,
// so recalculating them on the audio thread is safe (no allocation).
class Biquad
{
public:
    void reset() noexcept { z1 = z2 = 0.0f; }

    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setLowPass(double sampleRate, float hz, float q) noexcept
    {
        design(sampleRate, hz, q, 0.0f, Kind::lowPass);
    }
    void setBandPass(double sampleRate, float hz, float q) noexcept
    {
        design(sampleRate, hz, q, 0.0f, Kind::bandPass);
    }
    void setLowShelf(double sampleRate, float hz, float gainDb) noexcept
    {
        design(sampleRate, hz, 0.707f, gainDb, Kind::lowShelf);
    }
    void setPeak(double sampleRate, float hz, float q, float gainDb) noexcept
    {
        design(sampleRate, hz, q, gainDb, Kind::peak);
    }
    void setHighShelf(double sampleRate, float hz, float gainDb) noexcept
    {
        design(sampleRate, hz, 0.707f, gainDb, Kind::highShelf);
    }

private:
    enum class Kind
    {
        lowPass,
        bandPass,
        lowShelf,
        peak,
        highShelf
    };

    void design(double sampleRate, float hz, float q, float gainDb, Kind kind) noexcept
    {
        const double w0 = juce::MathConstants<double>::twoPi * hz / sampleRate;
        const double cosW = std::cos(w0);
        const double sinW = std::sin(w0);
        const double alpha = sinW / (2.0 * q);
        const double A = std::pow(10.0, gainDb / 40.0);
        double nb0 = 1, nb1 = 0, nb2 = 0, na0 = 1, na1 = 0, na2 = 0;

        switch (kind)
        {
        case Kind::lowPass:
            nb0 = (1 - cosW) / 2, nb1 = 1 - cosW, nb2 = (1 - cosW) / 2;
            na0 = 1 + alpha, na1 = -2 * cosW, na2 = 1 - alpha;
            break;
        case Kind::bandPass:
            nb0 = alpha, nb1 = 0, nb2 = -alpha;
            na0 = 1 + alpha, na1 = -2 * cosW, na2 = 1 - alpha;
            break;
        case Kind::peak:
            nb0 = 1 + alpha * A, nb1 = -2 * cosW, nb2 = 1 - alpha * A;
            na0 = 1 + alpha / A, na1 = -2 * cosW, na2 = 1 - alpha / A;
            break;
        case Kind::lowShelf:
        {
            const double s = 2 * std::sqrt(A) * alpha;
            nb0 = A * ((A + 1) - (A - 1) * cosW + s), nb1 = 2 * A * ((A - 1) - (A + 1) * cosW);
            nb2 = A * ((A + 1) - (A - 1) * cosW - s);
            na0 = (A + 1) + (A - 1) * cosW + s, na1 = -2 * ((A - 1) + (A + 1) * cosW);
            na2 = (A + 1) + (A - 1) * cosW - s;
            break;
        }
        case Kind::highShelf:
        {
            const double s = 2 * std::sqrt(A) * alpha;
            nb0 = A * ((A + 1) + (A - 1) * cosW + s), nb1 = -2 * A * ((A - 1) + (A + 1) * cosW);
            nb2 = A * ((A + 1) + (A - 1) * cosW - s);
            na0 = (A + 1) - (A - 1) * cosW + s, na1 = 2 * ((A - 1) - (A + 1) * cosW);
            na2 = (A + 1) - (A - 1) * cosW - s;
            break;
        }
        }

        b0 = static_cast<float>(nb0 / na0);
        b1 = static_cast<float>(nb1 / na0);
        b2 = static_cast<float>(nb2 / na0);
        a1 = static_cast<float>(na1 / na0);
        a2 = static_cast<float>(na2 / na0);
    }

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};

// Saturation with three characters. Amount 0 is a true bypass.
class Drive
{
public:
    void prepare(double sampleRate) { amount.reset(sampleRate, 0.05); }
    void reset() noexcept { amount.setCurrentAndTargetValue(amount.getTargetValue()); }

    void process(float* left, float* right, int num, choices::DriveType type, float target) noexcept
    {
        amount.setTargetValue(target);
        if (!amount.isSmoothing() && target < 0.001f)
            return;

        for (int i = 0; i < num; ++i)
        {
            const float a = amount.getNextValue();
            const float g = 1.0f + a * 15.0f;
            const float compensation = 1.0f / (0.6f + 0.4f * std::sqrt(g));
            const float wet = juce::jmin(1.0f, a * 4.0f);
            left[i] += (shape(left[i] * g, type) * compensation - left[i]) * wet;
            right[i] += (shape(right[i] * g, type) * compensation - right[i]) * wet;
        }
    }

private:
    static float shape(float x, choices::DriveType type) noexcept
    {
        switch (type)
        {
        case choices::DriveType::tube:
            return std::tanh(x + 0.2f) - std::tanh(0.2f); // asymmetric: even harmonics
        case choices::DriveType::tape:
            return x / (1.0f + std::abs(x));
        case choices::DriveType::fold:
            return std::sin(juce::jlimit(-6.0f, 6.0f, x) * 1.2f);
        }
        return x;
    }

    juce::SmoothedValue<float> amount;
};

// "Mobile": makes the bass audible on phones and laptops by adding harmonics of
// the low end in the 250-700 Hz band, where small speakers can still play.
class Mobile
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        lowPass.setLowPass(sampleRate, 160.0f, 0.707f);
        bandPass.setBandPass(sampleRate, 450.0f, 0.8f);
        amount.reset(sampleRate, 0.05);
        reset();
    }

    void reset() noexcept
    {
        lowPass.reset();
        bandPass.reset();
    }

    void process(float* left, float* right, int num, float target) noexcept
    {
        amount.setTargetValue(target);
        if (!amount.isSmoothing() && target < 0.001f)
            return;

        for (int i = 0; i < num; ++i)
        {
            const float lows = lowPass.process(0.5f * (left[i] + right[i]));
            const float harmonics = bandPass.process(std::tanh(lows * 6.0f)) * amount.getNextValue() * 1.5f;
            left[i] += harmonics;
            right[i] += harmonics;
        }
    }

private:
    double sampleRate = 44100.0;
    Biquad lowPass, bandPass;
    juce::SmoothedValue<float> amount;
};

// Tempo-synced stereo delay with a darkened, thinned feedback path.
class StereoDelay
{
public:
    void prepare(double newSampleRate, double maxSeconds)
    {
        sampleRate = newSampleRate;
        const auto length = static_cast<size_t>(maxSeconds * sampleRate) + 4;
        bufferLeft.assign(length, 0.0f);
        bufferRight.assign(length, 0.0f);
        timeSmoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.08 * sampleRate)));
        dampCoefficient =
            static_cast<float>(std::exp(-juce::MathConstants<double>::twoPi * 5000.0 / sampleRate));
        lowCutCoefficient =
            static_cast<float>(std::exp(-juce::MathConstants<double>::twoPi * 120.0 / sampleRate));
        reset();
    }

    void reset() noexcept
    {
        std::fill(bufferLeft.begin(), bufferLeft.end(), 0.0f);
        std::fill(bufferRight.begin(), bufferRight.end(), 0.0f);
        writeIndex = 0;
        dampLeft = dampRight = lowLeft = lowRight = 0.0f;
        delaySamples = -1.0f;
    }

    void process(float* left, float* right, int num, double delaySeconds, float feedback, float mix) noexcept
    {
        const auto length = static_cast<int>(bufferLeft.size());
        const float target =
            juce::jlimit(1.0f, static_cast<float>(length - 2), static_cast<float>(delaySeconds * sampleRate));
        if (delaySamples < 0.0f)
            delaySamples = target;
        if (mix < 0.0005f && feedback < 0.0005f)
            return;

        for (int i = 0; i < num; ++i)
        {
            delaySamples += (target - delaySamples) * timeSmoothing;
            float readPosition = static_cast<float>(writeIndex) - delaySamples;
            if (readPosition < 0.0f)
                readPosition += static_cast<float>(length);
            const int index0 = static_cast<int>(readPosition);
            const int index1 = (index0 + 1) % length;
            const float fraction = readPosition - static_cast<float>(index0);

            const float wetLeft = bufferLeft[static_cast<size_t>(index0)] * (1.0f - fraction) +
                                  bufferLeft[static_cast<size_t>(index1)] * fraction;
            const float wetRight = bufferRight[static_cast<size_t>(index0)] * (1.0f - fraction) +
                                   bufferRight[static_cast<size_t>(index1)] * fraction;

            bufferLeft[static_cast<size_t>(writeIndex)] =
                left[i] + shapeFeedback(wetLeft, dampLeft, lowLeft) * feedback;
            bufferRight[static_cast<size_t>(writeIndex)] =
                right[i] + shapeFeedback(wetRight, dampRight, lowRight) * feedback;
            writeIndex = (writeIndex + 1) % length;

            left[i] = left[i] * (1.0f - 0.5f * mix) + wetLeft * mix;
            right[i] = right[i] * (1.0f - 0.5f * mix) + wetRight * mix;
        }
    }

private:
    float shapeFeedback(float x, float& damp, float& low) const noexcept
    {
        damp = x + (damp - x) * dampCoefficient; // gentle low-pass
        low = damp + (low - damp) * lowCutCoefficient;
        return damp - low; // minus the lows: repeats stay clear of the bass
    }

    double sampleRate = 44100.0;
    std::vector<float> bufferLeft, bufferRight;
    int writeIndex = 0;
    float delaySamples = -1.0f;
    float timeSmoothing = 0.001f;
    float dampCoefficient = 0.5f, lowCutCoefficient = 0.99f;
    float dampLeft = 0.0f, dampRight = 0.0f, lowLeft = 0.0f, lowRight = 0.0f;
};

// Reverb send: pre-delay into a stereo reverb, blended back in.
class ReverbSend
{
public:
    void prepare(double newSampleRate, int maxBlock)
    {
        sampleRate = newSampleRate;
        reverb.setSampleRate(sampleRate);
        preDelayLeft.assign(static_cast<size_t>(0.25 * sampleRate) + 2, 0.0f);
        preDelayRight.assign(preDelayLeft.size(), 0.0f);
        wetLeft.assign(static_cast<size_t>(maxBlock), 0.0f);
        wetRight.assign(static_cast<size_t>(maxBlock), 0.0f);
        reset();
    }

    void reset() noexcept
    {
        reverb.reset();
        std::fill(preDelayLeft.begin(), preDelayLeft.end(), 0.0f);
        std::fill(preDelayRight.begin(), preDelayRight.end(), 0.0f);
        writeIndex = 0;
    }

    // num must not exceed the maxBlock given to prepare().
    void process(float* left, float* right, int num, float size, float damping, float preDelayMs,
                 float mix) noexcept
    {
        if (mix < 0.0005f)
            return;

        juce::Reverb::Parameters parameters;
        parameters.roomSize = 0.05f + size * 0.9f;
        parameters.damping = damping;
        parameters.wetLevel = 1.0f;
        parameters.dryLevel = 0.0f;
        parameters.width = 1.0f;
        reverb.setParameters(parameters);

        const auto length = static_cast<int>(preDelayLeft.size());
        const int delay = juce::jlimit(0, length - 1, static_cast<int>(preDelayMs * 0.001f * sampleRate));
        for (int i = 0; i < num; ++i)
        {
            int readIndex = writeIndex - delay;
            if (readIndex < 0)
                readIndex += length;
            wetLeft[static_cast<size_t>(i)] = preDelayLeft[static_cast<size_t>(readIndex)];
            wetRight[static_cast<size_t>(i)] = preDelayRight[static_cast<size_t>(readIndex)];
            preDelayLeft[static_cast<size_t>(writeIndex)] = left[i];
            preDelayRight[static_cast<size_t>(writeIndex)] = right[i];
            writeIndex = (writeIndex + 1) % length;
        }

        reverb.processStereo(wetLeft.data(), wetRight.data(), num);

        for (int i = 0; i < num; ++i)
        {
            left[i] = left[i] * (1.0f - 0.35f * mix) + wetLeft[static_cast<size_t>(i)] * mix;
            right[i] = right[i] * (1.0f - 0.35f * mix) + wetRight[static_cast<size_t>(i)] * mix;
        }
    }

private:
    double sampleRate = 44100.0;
    juce::Reverb reverb;
    std::vector<float> preDelayLeft, preDelayRight, wetLeft, wetRight;
    int writeIndex = 0;
};

// Three-band EQ: low shelf 120 Hz, bell 1 kHz, high shelf 6 kHz.
class Equaliser
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        lastLow = lastMid = lastHigh = 1000.0f; // force a redesign
        reset();
    }

    void reset() noexcept
    {
        for (auto* band : {&lowLeft, &lowRight, &midLeft, &midRight, &highLeft, &highRight})
            band->reset();
    }

    void process(float* left, float* right, int num, float lowDb, float midDb, float highDb) noexcept
    {
        if (std::abs(lowDb) < 0.05f && std::abs(midDb) < 0.05f && std::abs(highDb) < 0.05f)
            return;

        if (changed(lowDb, lastLow) || changed(midDb, lastMid) || changed(highDb, lastHigh))
        {
            lowLeft.setLowShelf(sampleRate, 120.0f, lowDb);
            lowRight.setLowShelf(sampleRate, 120.0f, lowDb);
            midLeft.setPeak(sampleRate, 1000.0f, 0.7f, midDb);
            midRight.setPeak(sampleRate, 1000.0f, 0.7f, midDb);
            highLeft.setHighShelf(sampleRate, 6000.0f, highDb);
            highRight.setHighShelf(sampleRate, 6000.0f, highDb);
            lastLow = lowDb;
            lastMid = midDb;
            lastHigh = highDb;
        }

        for (int i = 0; i < num; ++i)
        {
            left[i] = highLeft.process(midLeft.process(lowLeft.process(left[i])));
            right[i] = highRight.process(midRight.process(lowRight.process(right[i])));
        }
    }

private:
    static bool changed(float a, float b) noexcept { return std::abs(a - b) > 1.0e-4f; }

    double sampleRate = 44100.0;
    Biquad lowLeft, lowRight, midLeft, midRight, highLeft, highRight;
    float lastLow = 0.0f, lastMid = 0.0f, lastHigh = 0.0f;
};

} // namespace elementary::dsp
