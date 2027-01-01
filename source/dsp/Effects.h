#pragma once

#include "core/Choices.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <vector>

// All effects process stereo float arrays in place and never allocate after prepare().

namespace elementary::dsp
{

// A slow power follower for the auto levels (v1.2.0-rc.4) that starts right away: after silence
// it jumps to the new sound instead of creeping up over seconds (a fade-in on every play).
inline float followPower(float state, float power, float coefficient) noexcept
{
    return power + coefficient * (state - power);
}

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
    void setHighPass(double sampleRate, float hz, float q) noexcept
    {
        design(sampleRate, hz, q, 0.0f, Kind::highPass);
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
        highPass,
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
        case Kind::highPass:
            nb0 = (1 + cosW) / 2, nb1 = -(1 + cosW), nb2 = (1 + cosW) / 2;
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
    void prepare(double sampleRate)
    {
        amount.reset(sampleRate, 0.05);
        boost.reset(sampleRate, 0.05);
        // Boost's tone: a high-pass before the clipping keeps the lows from mushing (the mid
        // hump of a Tube Screamer), a low-pass after it takes off the fizz.
        preCoefficient =
            static_cast<float>(std::exp(-2.0 * juce::MathConstants<double>::pi * 500.0 / sampleRate));
        postCoefficient =
            static_cast<float>(std::exp(-2.0 * juce::MathConstants<double>::pi * 6500.0 / sampleRate));
        followCoefficient = static_cast<float>(std::exp(-1.0 / (0.6 * sampleRate)));
    }
    void reset() noexcept
    {
        amount.setCurrentAndTargetValue(amount.getTargetValue());
        boost.setCurrentAndTargetValue(boost.getTargetValue());
        pre = {};
        post = {};
        inputPower = outputPower = 0.0f;
    }

    void prime(float driveAmount, float driveBoost) noexcept
    {
        amount.setCurrentAndTargetValue(driveAmount);
        boost.setCurrentAndTargetValue(driveBoost);
    }

    // autoLevel (v1.2.0-rc.3, Acid): the drive works on the line at a fixed reference level,
    // whatever its own level, and gives it back as loud as it came in (a little louder with
    // Amount). So the knobs set how distorted it is, not how loud: Acid V's "Auto".
    void process(float* left, float* right, int num, choices::DriveType type, float target,
                 float boostTarget = 0.0f, bool autoLevel = false) noexcept
    {
        amount.setTargetValue(target);
        boost.setTargetValue(boostTarget);
        if (autoLevel)
        {
            processLevelled(left, right, num, type);
            return;
        }
        if (boost.isSmoothing() || boostTarget > 0.001f)
        {
            processBoosted(left, right, num, type);
            return;
        }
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
    // v1.2: Boost adds up to +24 dB before the shaper, with the lows held back (they pass around
    // the clipping, so the bottom stays round while the mids scream) and the fizz rolled off.
    void processBoosted(float* left, float* right, int num, choices::DriveType type) noexcept
    {
        float* channels[] = {left, right};
        for (int i = 0; i < num; ++i)
        {
            const float a = amount.getNextValue();
            const float b = boost.getNextValue();
            const float g = (1.0f + a * 15.0f) * (1.0f + b * 15.0f);
            // The shaper caps the level, so a hot boost needs make-up gain to stay as loud.
            const float compensation = (1.0f + 1.1f * b) / (0.6f + 0.4f * std::sqrt(g));
            const float wet = juce::jmin(1.0f, juce::jmax(a, b) * 4.0f);
            for (size_t c = 0; c < 2; ++c)
            {
                float& x = channels[c][i];
                // Split: lows below about 500 Hz, the rest above.
                pre[c] = x + preCoefficient * (pre[c] - x);
                const float low = pre[c];
                const float high = x - low;
                const float driven = shape((high + low * (1.0f - 0.8f * b)) * g, type) * compensation;
                post[c] = driven + postCoefficient * (post[c] - driven);
                const float shaped = post[c] + low * 0.8f * b * compensation * 2.0f;
                x += (shaped - x) * wet;
            }
        }
    }

    void processLevelled(float* left, float* right, int num, choices::DriveType type) noexcept
    {
        constexpr float reference = 0.25f; // -12 dBFS rms into the shaper
        constexpr float floor = 1.0e-7f;   // about -70 dBFS: silence keeps unity gain
        float* channels[] = {left, right};
        for (int i = 0; i < num; ++i)
        {
            const float a = amount.getNextValue();
            const float b = boost.getNextValue();
            const float in = 0.5f * (left[i] * left[i] + right[i] * right[i]);
            inputPower = followPower(inputPower, in, followCoefficient);
            const float normalise = juce::jlimit(0.25f, 64.0f, reference / std::sqrt(inputPower + floor));
            const float g = (1.0f + a * 15.0f) * (1.0f + b * 15.0f);
            const float wet = juce::jmin(1.0f, juce::jmax(a, b) * 4.0f);
            std::array<float, 2> shaped{};
            for (size_t c = 0; c < 2; ++c)
            {
                const float x = channels[c][i] * normalise;
                pre[c] = x + preCoefficient * (pre[c] - x);
                const float low = pre[c];
                const float high = x - low;
                const float driven = shape((high + low * (1.0f - 0.8f * b)) * g, type);
                post[c] = driven + postCoefficient * (post[c] - driven);
                const float wetSignal = post[c] + low * 0.8f * b * 0.5f;
                shaped[c] = x + (wetSignal - x) * wet;
            }
            // Both powers are measured at the level the sound came in at (the shaped sound brought back
            // down by the same factor), so a change of level on the way in never makes the gain
            // swell (rc.4: rc.3 faded in over about two bars after play) and dynamics never bias it.
            const float out =
                0.5f * (shaped[0] * shaped[0] + shaped[1] * shaped[1]) / (normalise * normalise);
            outputPower = followPower(outputPower, out, followCoefficient);
            const float makeUp = (1.0f + 0.15f * juce::jmax(a, b)) *
                                 std::sqrt((inputPower + floor) / (outputPower + floor)) / normalise;
            left[i] = shaped[0] * makeUp;
            right[i] = shaped[1] * makeUp;
        }
    }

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

    juce::SmoothedValue<float> amount, boost;
    float preCoefficient = 0.0f, postCoefficient = 0.0f, followCoefficient = 0.0f;
    float inputPower = 0.0f, outputPower = 0.0f;
    std::array<float, 2> pre{}, post{};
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

    void prime(float target) noexcept { amount.setCurrentAndTargetValue(target); }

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

// Three-band EQ: low shelf 120 Hz, bell 1 kHz, high shelf 6 kHz.
// Low mono (v0.9): the side signal is high-passed (24 dB/oct Linkwitz-Riley), so
// everything below the frequency is mono. Keeps the sub solid on club systems and
// stops wide unison from cancelling in the low end.
class LowMono
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        lastHz = -1.0f;
        reset();
    }

    void reset() noexcept
    {
        first.reset();
        second.reset();
    }

    void process(float* left, float* right, int num, float hz) noexcept
    {
        if (hz < 1.0f)
        {
            if (lastHz >= 1.0f)
                reset();
            lastHz = hz;
            return;
        }
        if (std::abs(hz - lastHz) > 0.5f)
        {
            first.setHighPass(sampleRate, hz, 0.70710678f);
            second.setHighPass(sampleRate, hz, 0.70710678f);
            lastHz = hz;
        }
        for (int i = 0; i < num; ++i)
        {
            const float mid = 0.5f * (left[i] + right[i]);
            const float side = second.process(first.process(0.5f * (left[i] - right[i])));
            left[i] = mid + side;
            right[i] = mid - side;
        }
    }

private:
    double sampleRate = 44100.0;
    float lastHz = -1.0f;
    Biquad first, second;
};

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

// The DJ-style EQ (v1.2.0-rc.3, Saar: all three down should leave nothing). Linkwitz-Riley
// crossovers at 250 Hz and 2.5 kHz split the sound into three bands that add back to the whole
// (flat, only the phase turns), so every frequency belongs to exactly one band. A band's knob
// boosts up to +12 dB; down, it follows the dB to about -6 and then fades out to silence at -12.
class Isolator
{
public:
    void prepare(double sampleRate)
    {
        constexpr float butterworth = 0.70710678f;
        for (auto& channel : channels)
        {
            for (auto& f : channel.lowSplit)
                f.setLowPass(sampleRate, lowHz, butterworth);
            for (auto& f : channel.restSplit)
                f.setHighPass(sampleRate, lowHz, butterworth);
            for (auto& f : channel.midSplit)
                f.setLowPass(sampleRate, highHz, butterworth);
            for (auto& f : channel.highSplit)
                f.setHighPass(sampleRate, highHz, butterworth);
            for (auto& f : channel.lowAllPassLow)
                f.setLowPass(sampleRate, highHz, butterworth);
            for (auto& f : channel.lowAllPassHigh)
                f.setHighPass(sampleRate, highHz, butterworth);
        }
        for (auto& g : gains)
            g.reset(sampleRate, 0.03);
        reset();
    }

    void reset() noexcept
    {
        for (auto& channel : channels)
            for (auto* bank : {&channel.lowSplit, &channel.restSplit, &channel.midSplit, &channel.highSplit,
                               &channel.lowAllPassLow, &channel.lowAllPassHigh})
                for (auto& f : *bank)
                    f.reset();
        for (auto& g : gains)
            g.setCurrentAndTargetValue(g.getTargetValue());
    }

    void prime(float lowDb, float midDb, float highDb) noexcept
    {
        gains[0].setCurrentAndTargetValue(bandGain(lowDb));
        gains[1].setCurrentAndTargetValue(bandGain(midDb));
        gains[2].setCurrentAndTargetValue(bandGain(highDb));
    }

    // The gain a band's knob gives: the dB itself above zero and down to about -6, then a fade to
    // nothing at the bottom of the travel.
    static float bandGain(float db) noexcept
    {
        const float gain = juce::Decibels::decibelsToGain(db, -100.0f);
        if (db >= 0.0f)
            return gain;
        const float depth = juce::jlimit(0.0f, 1.0f, -db / 12.0f);
        return gain * (1.0f - depth * depth * depth);
    }

    void process(float* left, float* right, int num, float lowDb, float midDb, float highDb) noexcept
    {
        gains[0].setTargetValue(bandGain(lowDb));
        gains[1].setTargetValue(bandGain(midDb));
        gains[2].setTargetValue(bandGain(highDb));
        float* data[] = {left, right};
        for (int i = 0; i < num; ++i)
        {
            const float low = gains[0].getNextValue();
            const float mid = gains[1].getNextValue();
            const float high = gains[2].getNextValue();
            for (size_t c = 0; c < 2; ++c)
            {
                auto& ch = channels[c];
                const float x = data[c][i];
                float lowBand = run(ch.lowSplit, x);
                const float rest = run(ch.restSplit, x);
                // The low band takes the same phase turn as the others get at 2.5 kHz.
                lowBand = run(ch.lowAllPassLow, lowBand) + run(ch.lowAllPassHigh, lowBand);
                const float midBand = run(ch.midSplit, rest);
                const float highBand = run(ch.highSplit, rest);
                data[c][i] = lowBand * low + midBand * mid + highBand * high;
            }
        }
    }

private:
    using Pair = std::array<Biquad, 2>; // two Butterworths in a row: a 24 dB/oct Linkwitz-Riley
    static float run(Pair& pair, float x) noexcept { return pair[1].process(pair[0].process(x)); }

    static constexpr float lowHz = 250.0f, highHz = 2500.0f;
    struct Channel
    {
        Pair lowSplit, restSplit, midSplit, highSplit, lowAllPassLow, lowAllPassHigh;
    };
    std::array<Channel, 2> channels;
    std::array<juce::SmoothedValue<float>, 3> gains;
};

} // namespace elementary::dsp
