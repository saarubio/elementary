#pragma once

#include "dsp/Effects.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>
#include <vector>

// v1.5 (Pad): the units of the divine-pad recipe (design doc, "v1.5 Pad: the divine-pad recipe").
// Each runs once on the mix, after the voices, so a chord of eight notes costs no more than one.
// Each is a true bypass when off (Low cut 0 Hz, Vowel Mix 0, Chorus mode Chorus). Allocation-free
// after prepare().

namespace elementary::dsp
{

// A real high-pass (12 dB/oct, Butterworth) so the pad stays out of the kick and the bass.
class LowCutFilter
{
public:
    void prepare(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        lastHz = -1.0f;
        reset();
    }
    void reset() noexcept
    {
        left.reset();
        right.reset();
    }

    void process(float* l, float* r, int num, float hz) noexcept
    {
        if (hz < 1.0f)
        {
            if (lastHz >= 1.0f)
                reset();
            lastHz = hz;
            return;
        }
        if (std::abs(hz - lastHz) > 0.25f)
        {
            left.setHighPass(sampleRate, hz, 0.70710678f);
            right.setHighPass(sampleRate, hz, 0.70710678f);
            lastHz = hz;
        }
        for (int i = 0; i < num; ++i)
        {
            l[i] = left.process(l[i]);
            r[i] = right.process(r[i]);
        }
    }

private:
    double sampleRate = 44100.0;
    float lastHz = -1.0f;
    Biquad left, right;
};

// The string-machine ensemble (Solina style): three modulated delay lines on the same signal, each
// moved by a slow and a fast LFO a third of a cycle apart from the others, so the pitch wobbles
// average out into a thick, still shimmer instead of a seasick chorus. Rate sets the slow LFO,
// Depth both; Mix is an equal-power dry/wet blend (100% = all ensemble, as on the machines).
class Ensemble
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        buffer.assign(static_cast<size_t>(std::ceil(0.040 * sampleRate)) + 4, 0.0f);
        mixSlew = static_cast<float>(1.0 / (0.01 * sampleRate));
        tone.setCutoff(9000.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writeIndex = 0;
        slowPhase = fastPhase = 0.0;
        tone.reset();
        lastMix = 0.0f;
    }

    void prime(float mix) noexcept { lastMix = mix; }

    void process(float* l, float* r, int num, float rateHz, float depth, float mix) noexcept
    {
        if (mix < 0.0005f && lastMix < 0.0005f)
        {
            lastMix = 0.0f;
            // Keep the line filled, so turning the mix up never starts from silence.
            for (int i = 0; i < num; ++i)
                write(0.5f * (l[i] + r[i]));
            return;
        }
        const double slowStep =
            juce::MathConstants<double>::twoPi * juce::jlimit(0.05f, 5.0f, rateHz) / sampleRate;
        const double fastStep = juce::MathConstants<double>::twoPi * 6.3 / sampleRate;
        const auto ms = static_cast<float>(0.001 * sampleRate);
        const float d = juce::jlimit(0.0f, 1.0f, depth);
        const float centre = 11.0f * ms;
        // rc.2 (Saar: Width sounded dirty): measured, the rc.1 depths swung the pitch about 16 cents
        // each way. Now at most about 6 cents (slow) and 4 cents (fast): lush, not seasick.
        const float slowDepth = (0.3f + 1.5f * d) * ms;
        const float fastDepth = (0.02f + 0.08f * d) * ms;
        constexpr float third = juce::MathConstants<float>::twoPi / 3.0f;

        for (int i = 0; i < num; ++i)
        {
            write(0.5f * (l[i] + r[i]));
            slowPhase += slowStep;
            fastPhase += fastStep;
            if (slowPhase > juce::MathConstants<double>::twoPi)
                slowPhase -= juce::MathConstants<double>::twoPi;
            if (fastPhase > juce::MathConstants<double>::twoPi)
                fastPhase -= juce::MathConstants<double>::twoPi;
            const auto slow = static_cast<float>(slowPhase);
            const auto fast = static_cast<float>(fastPhase);
            std::array<float, 3> tap{};
            for (size_t k = 0; k < 3; ++k)
            {
                const float offset = third * static_cast<float>(k);
                tap[k] =
                    read(centre + slowDepth * std::sin(slow + offset) + fastDepth * std::sin(fast + offset));
            }
            // Two of the three lines on each side, the middle one shared: wide, and still whole in mono.
            const float wetLeft = 0.5f * (tap[0] + tap[1]);
            const float wetRight = 0.5f * (tap[1] + tap[2]);
            // v1.6: Mix moves at a fixed rate (10 ms end to end), whatever the host's block size.
            lastMix += juce::jlimit(-mixSlew, mixSlew, mix - lastMix);
            const float angle = lastMix * juce::MathConstants<float>::halfPi;
            const float dry = std::cos(angle), wet = std::sin(angle);
            l[i] = l[i] * dry + tone.processLeft(wetLeft) * wet;
            r[i] = r[i] * dry + tone.processRight(wetRight) * wet;
        }
    }

private:
    // The bucket-brigade lines lose a little top (one-pole, per side).
    struct Tone
    {
        float a = 1.0f, yl = 0.0f, yr = 0.0f;
        void setCutoff(double hz, double rate) noexcept
        {
            a = static_cast<float>(1.0 - std::exp(-juce::MathConstants<double>::twoPi * hz / rate));
        }
        float processLeft(float x) noexcept { return yl += a * (x - yl); }
        float processRight(float x) noexcept { return yr += a * (x - yr); }
        void reset() noexcept { yl = yr = 0.0f; }
    };

    void write(float x) noexcept
    {
        buffer[static_cast<size_t>(writeIndex)] = x;
        writeIndex = writeIndex + 1 == static_cast<int>(buffer.size()) ? 0 : writeIndex + 1;
    }

    float read(float delaySamples) const noexcept
    {
        // v1.6 (Saar's loud white noise): the read position was worked out in float. Just behind
        // the write point, writeIndex - delay + length rounded up to exactly length, and the read
        // went one sample past the end of the buffer: whatever memory lay there (sometimes huge,
        // sometimes not a number) went into the echo or the reverb and rang until it died away.
        // Now the whole samples are counted in integers, and a delay that is not a number reads 1.
        const auto length = static_cast<int>(buffer.size());
        const float delay =
            delaySamples >= 1.0f ? juce::jmin(delaySamples, static_cast<float>(length - 2)) : 1.0f;
        const int whole = static_cast<int>(delay);
        const float fraction = delay - static_cast<float>(whole);
        int newer = writeIndex - whole; // the sample whole samples back
        if (newer < 0)
            newer += length;
        const int older = newer == 0 ? length - 1 : newer - 1; // one further back
        return buffer[static_cast<size_t>(newer)] +
               fraction * (buffer[static_cast<size_t>(older)] - buffer[static_cast<size_t>(newer)]);
    }

    double sampleRate = 44100.0;
    std::vector<float> buffer;
    int writeIndex = 0;
    double slowPhase = 0.0, fastPhase = 0.0;
    Tone tone;
    float lastMix = 0.0f, mixSlew = 0.002f;
};

// The choir: a formant (vowel) filter. Three band-passes per side at a sung vowel's formants,
// morphing oo - oh - ah - eh - ee along Vowel. The formants are a soprano's (Csound's formant
// table) with the bands widened a little so a saw stack sings rather than whistles. An auto level
// keeps the loudness the same on every vowel; Mix blends it with the sound going in.
class VowelFilter
{
public:
    void prepare(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        levelCoefficient = static_cast<float>(std::exp(-1.0 / (0.25 * sampleRate)));
        mixSlew = static_cast<float>(1.0 / (0.01 * sampleRate));
        lowLeftSplit.setLowPass(sampleRate, 220.0f, 0.70710678f);
        lowRightSplit.setLowPass(sampleRate, 220.0f, 0.70710678f);
        reset();
    }

    void reset() noexcept
    {
        for (auto& band : bands)
            band.reset();
        lowLeftSplit.reset();
        lowRightSplit.reset();
        powerIn = powerOut = powerFull = powerSung = 0.0f;
        lastMix = 0.0f;
        position = -1.0f;
        sinceUpdate = 0;
    }

    void prime(float mix) noexcept { lastMix = mix; }

    // Vowel 0..1 (oo, oh, ah, eh, ee), mix 0..1. Mix 0 is a true bypass.
    void process(float* l, float* r, int num, float vowel, float mix) noexcept
    {
        if (mix < 0.0005f && lastMix < 0.0005f)
        {
            lastMix = 0.0f;
            powerIn = powerOut = powerFull = powerSung = 0.0f;
            return;
        }
        const float target = juce::jlimit(0.0f, 1.0f, vowel);
        if (position < 0.0f)
        {
            position = target;
            setVowel(position);
        }
        constexpr int step = 16; // the formants glide, recalculated every 16 samples
        for (int i = 0; i < num; ++i)
        {
            // v1.6: counted across calls, so the glide never depends on the host's block size.
            if (++sinceUpdate >= step)
            {
                sinceUpdate = 0;
                position += (target - position) * 0.12f;
                setVowel(position);
            }
            // rc.2 (Saar: hardly any bass): the lows pass by untouched; only the sound above
            // about 220 Hz is sung, so the choir keeps the body of the chord under it.
            const float lowLeft = lowLeftSplit.process(l[i]);
            const float lowRight = lowRightSplit.process(r[i]);
            const float highLeft = l[i] - lowLeft, highRight = r[i] - lowRight;
            float outLeft = 0.0f, outRight = 0.0f;
            for (size_t k = 0; k < bands.size(); ++k)
            {
                outLeft += gains[k] * bands[k].processLeft(highLeft);
                outRight += gains[k] * bands[k].processRight(highRight);
            }
            powerIn =
                followPower(powerIn, 0.5f * (highLeft * highLeft + highRight * highRight), levelCoefficient);
            powerOut =
                followPower(powerOut, 0.5f * (outLeft * outLeft + outRight * outRight), levelCoefficient);
            const float makeUp =
                powerOut > 1.0e-12f ? juce::jlimit(0.25f, 12.0f, std::sqrt(powerIn / powerOut)) : 1.0f;
            // The sung sound with the lows under it, levelled once more as a whole (the two
            // add differently on each vowel: measured up to 4 dB apart without this).
            const float sungLeft = lowLeft + outLeft * makeUp, sungRight = lowRight + outRight * makeUp;
            powerFull = followPower(powerFull, 0.5f * (l[i] * l[i] + r[i] * r[i]), levelCoefficient);
            powerSung = followPower(powerSung, 0.5f * (sungLeft * sungLeft + sungRight * sungRight),
                                    levelCoefficient);
            const float whole =
                powerSung > 1.0e-12f ? juce::jlimit(0.25f, 4.0f, std::sqrt(powerFull / powerSung)) : 1.0f;
            lastMix += juce::jlimit(-mixSlew, mixSlew, mix - lastMix); // v1.6: a fixed rate
            l[i] += lastMix * (sungLeft * whole - l[i]);
            r[i] += lastMix * (sungRight * whole - r[i]);
        }
    }

private:
    // A TPT state-variable band-pass with a peak of 1, safe to retune while it runs.
    struct Band
    {
        float g = 0.1f, k = 0.2f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
        std::array<float, 2> s1{}, s2{};
        void set(double sampleRate, float hz, float q) noexcept
        {
            g = static_cast<float>(std::tan(juce::MathConstants<double>::pi *
                                            juce::jlimit(20.0, sampleRate * 0.45, static_cast<double>(hz)) /
                                            sampleRate));
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        float run(float x, size_t c) noexcept
        {
            const float v3 = x - s2[c];
            const float v1 = a1 * s1[c] + a2 * v3;
            const float v2 = s2[c] + a2 * s1[c] + a3 * v3;
            s1[c] = 2.0f * v1 - s1[c];
            s2[c] = 2.0f * v2 - s2[c];
            return k * v1;
        }
        float processLeft(float x) noexcept { return run(x, 0); }
        float processRight(float x) noexcept { return run(x, 1); }
        void reset() noexcept
        {
            s1.fill(0.0f);
            s2.fill(0.0f);
        }
    };

    struct Vowel
    {
        std::array<float, 3> hz, db, bandwidth;
    };

    void setVowel(float at) noexcept
    {
        // oo, oh, ah, eh, ee (soprano). The levels are a sung voice's, whose source falls about
        // 6 dB/oct faster than a saw's: the upper formants are lifted by that tilt (6 dB per octave
        // above the first), so "ee" keeps its bright 2 kHz formant on a saw stack (measured).
        static constexpr std::array<Vowel, 5> table{{
            {{350.0f, 600.0f, 2700.0f}, {0.0f, -20.0f, -35.0f}, {50.0f, 60.0f, 170.0f}},
            {{450.0f, 800.0f, 2830.0f}, {0.0f, -11.0f, -35.0f}, {70.0f, 80.0f, 100.0f}},
            {{800.0f, 1150.0f, 2900.0f}, {0.0f, -6.0f, -32.0f}, {80.0f, 90.0f, 120.0f}},
            {{350.0f, 2000.0f, 2800.0f}, {0.0f, -20.0f, -15.0f}, {60.0f, 100.0f, 120.0f}},
            {{270.0f, 2140.0f, 2950.0f}, {0.0f, -12.0f, -26.0f}, {60.0f, 90.0f, 100.0f}},
        }};
        const float x = juce::jlimit(0.0f, 1.0f, at) * 4.0f;
        const auto i0 = static_cast<size_t>(juce::jmin(3, static_cast<int>(x)));
        const float f = x - static_cast<float>(i0);
        const auto& a = table[i0];
        const auto& b = table[i0 + 1];
        for (size_t k = 0; k < 3; ++k)
        {
            const float hz = a.hz[k] * std::pow(b.hz[k] / a.hz[k], f);
            const float first = a.hz[0] * std::pow(b.hz[0] / a.hz[0], f);
            const float lift = 6.0f * std::log2(hz / first);
            const float db = a.db[k] + (b.db[k] - a.db[k]) * f + lift;
            const float bandwidth = 2.2f * (a.bandwidth[k] + (b.bandwidth[k] - a.bandwidth[k]) * f);
            bands[k].set(sampleRate, hz, juce::jlimit(0.7f, 12.0f, hz / bandwidth));
            gains[k] = juce::Decibels::decibelsToGain(db);
        }
    }

    double sampleRate = 44100.0;
    std::array<Band, 3> bands{};
    Biquad lowLeftSplit, lowRightSplit; // rc.2: the lows bypass the vowel
    std::array<float, 3> gains{1.0f, 0.1f, 0.03f};
    float powerIn = 0.0f, powerOut = 0.0f, levelCoefficient = 0.999f;
    float powerFull = 0.0f, powerSung = 0.0f; // rc.2: the whole, lows included
    float lastMix = 0.0f, position = -1.0f, mixSlew = 0.002f;
    int sinceUpdate = 0;
};

// The shimmer's pitch shifter: an octave up from two read heads sweeping a short delay twice as
// fast as it is written, each faded by a Hann window half a sweep apart, so the two always sum to
// one. Used inside the reverb's loop (PlateReverb), where each pass climbs another octave and the
// reverb's own high cut ends the climb.
class OctaveUp
{
public:
    void prepare(double sampleRate)
    {
        window = static_cast<float>(juce::jmax(256.0, std::round(0.045 * sampleRate)));
        buffer.assign(static_cast<size_t>(window) + 8, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        // Like the plate's delay lines, invalidate the samples without clearing the buffer.
        writeIndex = validSamples = 0;
        phase = 0.0f;
    }
    float process(float x) noexcept
    {
        buffer[static_cast<size_t>(writeIndex)] = x;
        writeIndex = writeIndex + 1 == static_cast<int>(buffer.size()) ? 0 : writeIndex + 1;
        validSamples = juce::jmin(validSamples + 1, static_cast<int>(buffer.size()));
        phase += 1.0f / window;
        if (phase >= 1.0f)
            phase -= 1.0f;
        const float second = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
        // The delay shrinks by one sample per sample: read at twice the speed, an octave up.
        const float a = read(1.0f + window * (1.0f - phase));
        const float b = read(1.0f + window * (1.0f - second));
        const float wa = std::sin(juce::MathConstants<float>::pi * phase);
        const float wb = std::sin(juce::MathConstants<float>::pi * second);
        return a * wa * wa + b * wb * wb;
    }

private:
    float read(float delay) const noexcept
    {
        const auto length = static_cast<int>(buffer.size());
        float position = static_cast<float>(writeIndex) - delay;
        while (position < 0.0f)
            position += static_cast<float>(length);
        const int i0 = static_cast<int>(position) % length;
        const int i1 = i0 + 1 == length ? 0 : i0 + 1;
        const float fraction = position - std::floor(position);
        // Before the first wrap only [0, validSamples) has been written since reset.
        const float a = i0 < validSamples ? buffer[static_cast<size_t>(i0)] : 0.0f;
        const float b = i1 < validSamples ? buffer[static_cast<size_t>(i1)] : 0.0f;
        return a + fraction * (b - a);
    }

    std::vector<float> buffer;
    int writeIndex = 0, validSamples = 0;
    float window = 2000.0f, phase = 0.0f;
};

} // namespace elementary::dsp
