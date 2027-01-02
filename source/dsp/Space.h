#pragma once

#include "core/Choices.h"
#include "dsp/PadEffects.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>
#include <vector>

// Delay and reverb, built for bass and leads in dense dance mixes:
//  - the lows are cut going in, so echoes and tails never muddy the sub
//  - each adds its effect to out; the engine blends dry and wet (Engine::applySpaceBlend)
//  - both can duck: they dip while the dry signal plays and bloom in the gaps
// Everything is allocation-free after prepare().

namespace elementary::dsp
{

namespace space
{

// One-pole filters, the building blocks here.
struct OnePoleLowPass
{
    float a = 1.0f, y = 0.0f;
    void setCutoff(double hz, double sampleRate) noexcept
    {
        a = static_cast<float>(1.0 - std::exp(-juce::MathConstants<double>::twoPi * hz / sampleRate));
    }
    float process(float x) noexcept { return y += a * (x - y); }
    void reset() noexcept { y = 0.0f; }
};

// 12 dB/oct low cut from two one-poles.
struct LowCut
{
    OnePoleLowPass first, second;
    void setCutoff(double hz, double sampleRate) noexcept
    {
        first.setCutoff(hz, sampleRate);
        second.setCutoff(hz, sampleRate);
    }
    float process(float x) noexcept
    {
        const float once = x - first.process(x);
        return once - second.process(once);
    }
    void reset() noexcept
    {
        first.reset();
        second.reset();
    }
};

// A delay line read at a fractional position (linear interpolation).
class DelayLine
{
public:
    void allocate(int maxSamples)
    {
        buffer.assign(static_cast<size_t>(juce::jmax(4, maxSamples + 2)), 0.0f);
        reset();
    }
    void reset() noexcept
    {
        // A bypass may reset a six-second line on the audio thread. Invalidate it in O(1).
        writeIndex = validSamples = 0;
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
        if (whole > validSamples)
            return 0.0f;
        int newer = writeIndex - whole; // the sample whole samples back
        if (newer < 0)
            newer += length;
        const int older = newer == 0 ? length - 1 : newer - 1; // one further back
        const float a = buffer[static_cast<size_t>(newer)];
        const float b = whole < validSamples ? buffer[static_cast<size_t>(older)] : 0.0f;
        return a + fraction * (b - a);
    }
    void write(float x) noexcept
    {
        validSamples = juce::jmin(validSamples + 1, static_cast<int>(buffer.size()));
        buffer[static_cast<size_t>(writeIndex)] = x;
        writeIndex = writeIndex + 1 == static_cast<int>(buffer.size()) ? 0 : writeIndex + 1;
    }

private:
    std::vector<float> buffer;
    int writeIndex = 0, validSamples = 0;
};

// Move between two stationary read heads. A changing tempo or room size never
// drags a head through the recording. During a fade the newest request waits
// for the next pair, so automation cannot restart a fade at every block.
struct TapChange
{
    void prepare(double rate) noexcept
    {
        duration = juce::jmax(1, juce::roundToInt(0.030 * rate));
        reset();
    }

    void reset() noexcept
    {
        from = to = -1.0f;
        remaining = 0;
    }

    void advance(float target) noexcept
    {
        if (remaining == 0)
        {
            if (to < 0.0f)
                from = to = target;
            else if (std::abs(target - to) > 0.000001f)
            {
                from = to;
                to = target;
                remaining = duration;
            }
        }
        if (remaining > 0)
        {
            --remaining;
            fade = static_cast<float>(remaining) / static_cast<float>(duration);
        }
    }

    float read(const DelayLine& line, float scale = 1.0f, float offset = 0.0f) const noexcept
    {
        const float current = line.read(to * scale + offset);
        if (remaining == 0)
            return current;
        return current + fade * (line.read(from * scale + offset) - current);
    }

    float from = -1.0f, to = -1.0f, fade = 0.0f;
    int duration = 1, remaining = 0;
};

} // namespace space

// Follows the dry signal and turns it into a gain for the effects (1 = no ducking).
class SpaceDucker
{
public:
    void prepare(double sampleRate, int maxBlock)
    {
        attack = static_cast<float>(1.0 - std::exp(-1.0 / (0.004 * sampleRate)));
        release = static_cast<float>(1.0 - std::exp(-1.0 / (0.18 * sampleRate)));
        gains.assign(static_cast<size_t>(maxBlock), 1.0f);
        envelope = 0.0f;
    }
    void reset() noexcept { envelope = 0.0f; }

    // Fills gains() from the dry signal. amount 0..1.
    void analyse(const float* left, const float* right, int num, float amount) noexcept
    {
        for (int i = 0; i < num; ++i)
        {
            const float level = juce::jmax(std::abs(left[i]), std::abs(right[i]));
            envelope += (level > envelope ? attack : release) * (level - envelope);
            const float loudness = juce::jlimit(0.0f, 1.0f, envelope / 0.12f);
            gains[static_cast<size_t>(i)] = 1.0f - 0.85f * amount * loudness;
        }
    }
    const float* data() const noexcept { return gains.data(); }

private:
    std::vector<float> gains;
    float envelope = 0.0f, attack = 0.1f, release = 0.01f;
};

// Tempo-synced echo. Ping-pong: the first repeat on the left, the next on the right, and so on.
// The repeats lose highs and saturate gently each time round, like tape.
class EchoDelay
{
public:
    void prepare(double newSampleRate, double maxSeconds)
    {
        sampleRate = newSampleRate;
        const int length = static_cast<int>(maxSeconds * sampleRate);
        left.allocate(length);
        right.allocate(length);
        time.prepare(sampleRate);
        stereoToPing.reset(sampleRate, 0.010);
        regeneration.reset(sampleRate, 0.010);
        lowLeft.setCutoff(220.0, sampleRate);
        lowRight.setCutoff(220.0, sampleRate);
        dampLeft.setCutoff(4500.0, sampleRate);
        dampRight.setCutoff(4500.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        left.reset();
        right.reset();
        lowLeft.reset();
        lowRight.reset();
        dampLeft.reset();
        dampRight.reset();
        time.reset();
        first = true;
    }

    // Reads the dry signal (inLeft/inRight) and adds the echoes to out.
    void process(const float* inLeft, const float* inRight, float* l, float* r, int num, double delaySeconds,
                 float feedback, float mix, bool pingPong, const float* duck) noexcept
    {
        const auto target = static_cast<float>(delaySeconds * sampleRate);
        if (mix < 0.0005f)
            return;
        const float mode = pingPong ? 1.0f : 0.0f;
        const float amount = juce::jlimit(0.0f, 0.95f, feedback);
        if (first)
        {
            stereoToPing.setCurrentAndTargetValue(mode);
            regeneration.setCurrentAndTargetValue(amount);
            first = false;
        }
        stereoToPing.setTargetValue(mode);
        regeneration.setTargetValue(amount);

        for (int i = 0; i < num; ++i)
        {
            time.advance(target);
            const float echoLeft = time.read(left);
            const float echoRight = time.read(right);
            const float inputL = lowLeft.process(inLeft[i]);
            const float inputR = lowRight.process(inRight[i]);
            const float gain = regeneration.getNextValue();
            const float backL = saturate(dampLeft.process(echoLeft)) * gain;
            const float backR = saturate(dampRight.process(echoRight)) * gain;

            // Straight repeats keep the entire stereo image. Ping-pong starts on
            // the left with the mid signal. Both feedback matrices have unity norm.
            const float ping = stereoToPing.getNextValue();
            const float straight = 1.0f - ping;
            left.write(straight * (inputL + backL) + ping * (0.5f * (inputL + inputR) + backR));
            right.write(straight * (inputR + backR) + ping * backL);

            const float wet = mix * duck[i];
            l[i] += echoLeft * wet;
            r[i] += echoRight * wet;
        }
    }

    static double tailSeconds(double delaySeconds, float feedback) noexcept
    {
        // Repeats until about -60 dB.
        const double repeats =
            feedback > 0.01f ? std::log(0.001) / std::log(static_cast<double>(feedback)) : 1.0;
        return delaySeconds * juce::jlimit(1.0, 60.0, repeats + 1.0);
    }

private:
    static float saturate(float x) noexcept { return std::tanh(1.2f * x) / 1.2f; }

    double sampleRate = 44100.0;
    space::DelayLine left, right;
    space::LowCut lowLeft, lowRight;
    space::OnePoleLowPass dampLeft, dampRight;
    space::TapChange time;
    juce::SmoothedValue<float> stereoToPing, regeneration;
    bool first = true;
};

// Plate-style reverb: diffusers into an 8-line feedback delay network. Two slowly
// moving lines keep the tail smooth instead of metallic; each line loses highs
// (Damping) and decays to -60 dB in the time the Size knob shows.
class PlateReverb
{
public:
    static constexpr int numLines = 8;

    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        const auto ms = [this](double milliseconds)
        { return static_cast<int>(milliseconds * 0.001 * sampleRate); };
        preDelay.allocate(ms(260.0));
        sideDelay.allocate(ms(260.0));
        initialTime.prepare(sampleRate);
        roomScale.prepare(sampleRate);
        shimmerSlew = static_cast<float>(1.0 - std::exp(-1.0 / (0.040 * sampleRate)));
        const float diffusion[] = {0.7f, 0.7f, 0.6f, 0.6f};
        for (size_t i = 0; i < diffusers.size(); ++i)
        {
            diffusers[i].line.allocate(ms(diffuserMs[i]) + 4);
            diffusers[i].length = static_cast<float>(diffuserMs[i] * 0.001 * sampleRate);
            diffusers[i].coefficient = diffusion[i];
            sideDiffusers[i] = diffusers[i];
        }
        for (auto& line : lines)
            line.allocate(ms(maxLineMs * maxScale) + ms(2.0));
        lowCut.setCutoff(180.0, sampleRate);
        inputHighCut.setCutoff(9000.0, sampleRate);
        sideLowCut.setCutoff(180.0, sampleRate);
        sideHighCut.setCutoff(9000.0, sampleRate);
        for (auto& gain : gains)
            gain.reset(sampleRate, 0.030);
        shifter.prepare(sampleRate);
        shimmerTone.setCutoff(300.0, sampleRate);
        reset();
    }

    // v1.5 (Pad): Shimmer, an octave up inside the reverb's loop so the tail rises. 0 = off.
    void setShimmer(float amount) noexcept { shimmer = juce::jlimit(0.0f, 1.0f, amount); }

    void reset() noexcept
    {
        preDelay.reset();
        sideDelay.reset();
        initialTime.reset();
        roomScale.reset();
        sideLowCut.reset();
        sideHighCut.reset();
        first = true;
        for (auto& d : sideDiffusers)
            d.line.reset();
        lowCut.reset();
        inputHighCut.reset();
        for (auto& d : diffusers)
            d.line.reset();
        for (auto& line : lines)
            line.reset();
        for (auto& d : damping)
            d.reset();
        state.fill(0.0f);
        modulationPhase = 0.0;
        shifter.reset();
        shimmerTone.reset();
        shimmerLevel = 0.0f;
    }

    // Reads the dry signal (inLeft/inRight) and adds the reverb to out.
    void process(const float* inLeft, const float* inRight, float* l, float* r, int num, float size,
                 float dampingAmount, float preDelayMs, float mix, const float* duck) noexcept
    {
        if (mix < 0.0005f)
            return;

        // Calibrated so the measured decay (no damping) matches the seconds shown on the knob.
        const float shown = choices::reverbSeconds(size);
        const float seconds = shown * (1.0f + 0.04f * shown);
        const float scale = 0.7f + 0.6f * juce::jlimit(0.0f, 1.0f, size);
        std::array<float, numLines> lengths{};
        for (size_t k = 0; k < numLines; ++k)
        {
            lengths[k] = static_cast<float>(lineMs[k] * 0.001 * sampleRate);
            const float gain =
                std::pow(10.0f, -3.0f * lengths[k] * scale / (seconds * static_cast<float>(sampleRate)));
            if (first)
                gains[k].setCurrentAndTargetValue(gain);
            else
                gains[k].setTargetValue(gain);
        }
        first = false;
        const double cutoff =
            14000.0 * std::pow(0.12, static_cast<double>(juce::jlimit(0.0f, 1.0f, dampingAmount)));
        for (auto& d : damping)
            d.setCutoff(cutoff, sampleRate);
        const auto preDelaySamples =
            static_cast<float>(juce::jlimit(0.0f, 250.0f, preDelayMs) * 0.001f * sampleRate);
        const double modulationStep = juce::MathConstants<double>::twoPi * 0.31 / sampleRate;
        const auto modulationDepth = static_cast<float>(0.0004 * sampleRate);

        for (int i = 0; i < num; ++i)
        {
            initialTime.advance(juce::jmax(1.0f, preDelaySamples));
            roomScale.advance(scale);
            const float side = 0.5f * (inLeft[i] - inRight[i]);
            float input = 0.5f * (inLeft[i] + inRight[i]);
            float sparkle = 0.0f;
            if (shimmer > 0.0f || shimmerLevel > 1.0e-6f)
            {
                // The tail, an octave up, back into the input (lows off, gently limited): every
                // pass climbs again until the input's 9 kHz high cut and the damping end it.
                shimmerLevel += (shimmer - shimmerLevel) * shimmerSlew;
                const float shifted = shifter.process(0.5f * (state[0] + state[1]));
                sparkle = shifted - shimmerTone.process(shifted);
                input += std::tanh(0.55f * shimmerLevel * sparkle);
            }
            preDelay.write(inputHighCut.process(lowCut.process(input)));
            sideDelay.write(sideHighCut.process(sideLowCut.process(side)));
            float x = initialTime.read(preDelay);
            float y = initialTime.read(sideDelay);
            for (auto& d : diffusers)
                x = d.process(x);
            for (auto& d : sideDiffusers)
                y = d.process(y);

            // The network: read every line, mix through a Hadamard matrix, feed back.
            modulationPhase += modulationStep;
            if (modulationPhase > juce::MathConstants<double>::twoPi)
                modulationPhase -= juce::MathConstants<double>::twoPi;
            const auto wobble = static_cast<float>(std::sin(modulationPhase));
            std::array<float, numLines> out{};
            for (size_t k = 0; k < numLines; ++k)
            {
                const float shift = k == 0   ? modulationDepth * wobble
                                    : k == 5 ? -modulationDepth * wobble
                                             : 0.0f;
                out[k] =
                    damping[k].process(roomScale.read(lines[k], lengths[k], shift)) * gains[k].getNextValue();
            }
            state = out;
            hadamard(out);
            for (size_t k = 0; k < numLines; ++k)
            {
                // Orthogonal sign patterns preserve the mono injection and send
                // stereo differences into the room without raising loop gain.
                const float midIn = (k & 1u) == 0 ? x : -x;
                const float sideIn = (k & 2u) == 0 ? y : -y;
                lines[k].write(out[k] + 0.5f * (midIn + sideIn));
            }

            const float wetLeft = 0.35f * (state[0] + state[2] + state[4] + state[6]);
            const float wetRight = 0.35f * (state[1] + state[3] + state[5] + state[7]);
            const float wet = mix * duck[i];
            l[i] += (wetLeft + 0.25f * shimmerLevel * sparkle) * wet;
            r[i] += (wetRight + 0.25f * shimmerLevel * sparkle) * wet;
        }
    }

private:
    struct Allpass
    {
        space::DelayLine line;
        float length = 100.0f, coefficient = 0.6f;
        float process(float x) noexcept
        {
            const float delayed = line.read(length);
            const float v = x + coefficient * delayed;
            line.write(v);
            return delayed - coefficient * v;
        }
    };

    // Fast 8-point Walsh-Hadamard transform, energy preserving.
    static void hadamard(std::array<float, numLines>& v) noexcept
    {
        for (size_t width = 1; width < numLines; width *= 2)
            for (size_t i = 0; i < numLines; i += 2 * width)
                for (size_t j = i; j < i + width; ++j)
                {
                    const float a = v[j];
                    const float b = v[j + width];
                    v[j] = a + b;
                    v[j + width] = a - b;
                }
        for (auto& x : v)
            x *= 0.35355339f; // 1 / sqrt(8)
    }

    static constexpr std::array<double, numLines> lineMs{31.71, 37.11, 41.13, 43.71,
                                                         53.03, 59.93, 67.73, 73.35};
    static constexpr double maxLineMs = 73.35;
    static constexpr double maxScale = 1.3;
    static constexpr std::array<double, 4> diffuserMs{4.71, 3.59, 12.73, 9.31};

    double sampleRate = 44100.0;
    space::DelayLine preDelay, sideDelay;
    space::TapChange initialTime, roomScale;
    space::LowCut lowCut, sideLowCut;
    space::OnePoleLowPass inputHighCut, sideHighCut;
    std::array<Allpass, 4> diffusers, sideDiffusers;
    std::array<juce::SmoothedValue<float>, numLines> gains;
    bool first = true;
    float shimmerSlew = 0.0f;
    std::array<space::DelayLine, numLines> lines;
    std::array<space::OnePoleLowPass, numLines> damping;
    std::array<float, numLines> state{};
    double modulationPhase = 0.0;
    OctaveUp shifter;                  // v1.5
    space::OnePoleLowPass shimmerTone; // keeps the climbing octaves out of the lows
    float shimmer = 0.0f, shimmerLevel = 0.0f;
};

} // namespace elementary::dsp
