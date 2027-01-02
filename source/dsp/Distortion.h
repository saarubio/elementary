#pragma once

#include "core/Choices.h"
#include "dsp/Effects.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace elementary::dsp
{

// The Distortion unit (v1.2.0-rc.4, Saar: "we really need a more robust distortion"). Six
// classic styles, run at eight times the sample rate so heavy settings stay free of the metallic
// fold-back of aliasing. It works on the sound at a fixed level whatever its own (so Drive sets
// how distorted, not how loud) and gives it back as loud as it came in (auto level). Mix blends
// the clean sound back; the clean path goes through the same oversampling so the blend never
// thins out. Mix 0 is a true bypass, so every project saved before it plays as it did.
class Distortion
{
public:
    void prepare(double newSampleRate, int maxBlock)
    {
        sampleRate = newSampleRate;
        // Four channels: the two to distort and a clean copy, so both get the same phase.
        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            4, static_cast<size_t>(factorOrder), juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true, false);
        oversampler->initProcessing(static_cast<size_t>(maxBlock));
        work.setSize(4, maxBlock);
        gains.assign(static_cast<size_t>(maxBlock), 1.0f);
        drives.assign(static_cast<size_t>(maxBlock), 0.0f);
        fastRate = sampleRate * factor;
        for (size_t i = 0; i < corners.size(); ++i)
            fixed[i] = coefficient(corners[i]);
        follow = static_cast<float>(std::exp(-1.0 / (0.6 * sampleRate)));
        drive.reset(sampleRate, 0.05);
        tone.reset(sampleRate, 0.05);
        mix.reset(sampleRate, 0.05);
        alignment.reset(sampleRate, 0.005);
        styleFade.reset(sampleRate, 0.015);
        reset();
    }

    void reset() noexcept
    {
        clearSignal();
        prime(drive.getTargetValue(), tone.getTargetValue(), mix.getTargetValue());
    }

    void prime(float driveTarget, float toneTarget, float mixTarget) noexcept
    {
        drive.setCurrentAndTargetValue(driveTarget);
        tone.setCurrentAndTargetValue(toneTarget);
        mix.setCurrentAndTargetValue(mixTarget >= bypassThreshold ? mixTarget : 0.0f);
        alignment.setCurrentAndTargetValue(mixTarget >= bypassThreshold ? 1.0f : 0.0f);
    }

    void process(float* left, float* right, int num, choices::DistType type, float driveTarget,
                 float toneTarget, float mixTarget) noexcept
    {
        drive.setTargetValue(driveTarget);
        tone.setTargetValue(toneTarget);
        const bool enabled = mixTarget >= bypassThreshold;
        mix.setTargetValue(enabled ? mixTarget : 0.0f);
        if (enabled)
            alignment.setTargetValue(1.0f);
        else if (!alignment.isSmoothing() && alignment.getCurrentValue() <= 0.0f)
        {
            drive.skip(num);
            tone.skip(num);
            return;
        }

        // In: the sound at a fixed level for the shaper, and as it is for the clean path.
        constexpr float reference = 0.25f; // -12 dBFS rms
        constexpr float floor = 1.0e-7f;
        for (int i = 0; i < num; ++i)
        {
            const float power = 0.5f * (left[i] * left[i] + right[i] * right[i]);
            inputPower = followPower(inputPower, power, follow);
            const float normalise = juce::jlimit(0.25f, 64.0f, reference / std::sqrt(inputPower + floor));
            gains[static_cast<size_t>(i)] = normalise;
            work.setSample(0, i, left[i] * normalise);
            work.setSample(1, i, right[i] * normalise);
            work.setSample(2, i, left[i]);
            work.setSample(3, i, right[i]);
        }

        juce::dsp::AudioBlock<float> block(work.getArrayOfWritePointers(), 4, static_cast<size_t>(num));
        auto fast = oversampler->processSamplesUp(block);
        float* wetLeft = fast.getChannelPointer(0);
        float* wetRight = fast.getChannelPointer(1);
        for (int i = 0; i < num; ++i)
        {
            const float d = drive.getNextValue();
            drives[static_cast<size_t>(i)] = d; // v1.6: the make-up below uses each sample's own
            const float t = tone.getNextValue();
            // Different circuits use the same poles for different jobs. Keep the
            // outgoing circuit alive for 15 ms, then take the latest request. Only
            // a transition pays for two shapers. Both share the 8x phase response.
            if (first)
            {
                currentType = type;
                first = false;
            }
            if (currentType != type && !styleFade.isSmoothing())
            {
                outgoingType = currentType;
                outgoing = channels;
                channels = {};
                currentType = type;
                styleFade.setCurrentAndTargetValue(0.0f);
                styleFade.setTargetValue(1.0f);
            }
            const Settings settings = settingsFor(currentType, d, t);
            const float fade = styleFade.getNextValue();
            const Settings previous = fade < 1.0f ? settingsFor(outgoingType, d, t) : Settings{};
            for (int k = i * factor; k < i * factor + factor; ++k)
            {
                const float l = wetLeft[k], r = wetRight[k];
                wetLeft[k] = shape(channels[0], l, currentType, settings);
                wetRight[k] = shape(channels[1], r, currentType, settings);
                if (fade < 1.0f)
                {
                    const float oldLeft = shape(outgoing[0], l, outgoingType, previous);
                    const float oldRight = shape(outgoing[1], r, outgoingType, previous);
                    wetLeft[k] = oldLeft + fade * (wetLeft[k] - oldLeft);
                    wetRight[k] = oldRight + fade * (wetRight[k] - oldRight);
                }
            }
        }
        oversampler->processSamplesDown(block);

        // Out: the distorted sound as loud as the clean one (a touch louder with Drive), blended.
        // Both powers are compared at the level the sound came in at (the distorted sound brought
        // back down by the factor that raised it), so nothing swells while the input settles and
        // the sound's own dynamics never bias the level.
        for (int i = 0; i < num; ++i)
        {
            const float wl = work.getSample(0, i), wr = work.getSample(1, i);
            const float cl = work.getSample(2, i), cr = work.getSample(3, i);
            const float normalise = gains[static_cast<size_t>(i)];
            const float wet = 0.5f * (wl * wl + wr * wr) / (normalise * normalise);
            const float dry = 0.5f * (cl * cl + cr * cr);
            wetPower = followPower(wetPower, wet, follow);
            dryPower = followPower(dryPower, dry, follow);
            const float m = mix.getNextValue();
            const float makeUp = (1.0f + 0.15f * drives[static_cast<size_t>(i)]) *
                                 std::sqrt((dryPower + floor) / (wetPower + floor)) / normalise;
            // Mix glides between two phase-matched signals. True bypass has no IIR delay,
            // so fade that path separately, starting the return on the exact last Mix sample.
            if (!enabled && !mix.isSmoothing())
                alignment.setTargetValue(0.0f);
            const float aligned = alignment.getNextValue();
            const float processedLeft = cl + (wl * makeUp - cl) * m;
            const float processedRight = cr + (wr * makeUp - cr) * m;
            if (aligned >= 1.0f)
            {
                left[i] = processedLeft;
                right[i] = processedRight;
            }
            else if (aligned > 0.0f)
            {
                left[i] += (processedLeft - left[i]) * aligned;
                right[i] += (processedRight - right[i]) * aligned;
            }
        }
        if (!enabled && !alignment.isSmoothing() && alignment.getCurrentValue() <= 0.0f)
            clearSignal();
    }

    // Drive's gain in dB: 0 to +40.
    static float driveDb(float driveAmount) noexcept { return 40.0f * driveAmount; }

private:
    static constexpr float bypassThreshold = 0.0005f;

    void clearSignal() noexcept
    {
        if (oversampler != nullptr)
            oversampler->reset();
        channels = {};
        styleFade.setCurrentAndTargetValue(1.0f);
        first = true;
        inputPower = wetPower = dryPower = 0.0f;
    }

    struct OnePole
    {
        float state = 0.0f;
        float lowPass(float x, float coefficient) noexcept
        {
            state += coefficient * (x - state);
            return state;
        }
        float highPass(float x, float coefficient) noexcept { return x - lowPass(x, coefficient); }
    };
    struct Channel
    {
        std::array<OnePole, 7> filters{};
        float held = 0.0f;
        juce::uint32 counter = 0;
    };
    struct Settings
    {
        float gain = 1.0f;
        float toneCoefficient = 1.0f;
        float opAmpCoefficient = 1.0f;
        float bits = 16.0f;
        int hold = 1;
    };
    // The fixed corners the styles use, their coefficients worked out once in prepare().
    enum Corner
    {
        hz15,
        hz20,
        hz60,
        hz80,
        hz90,
        hz100,
        hz400,
        hz720,
        hz2000,
        hz4500,
        numCorners
    };
    static constexpr std::array<double, numCorners> corners{15.0,  20.0,  60.0,  80.0,   90.0,
                                                            100.0, 400.0, 720.0, 2000.0, 4500.0};
    std::array<float, numCorners> fixed{};

    float coefficient(double hz) const noexcept
    {
        return static_cast<float>(1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * hz / fastRate));
    }

    Settings settingsFor(choices::DistType type, float d, float t) const noexcept
    {
        Settings s;
        s.gain = juce::Decibels::decibelsToGain(driveDb(d));
        // Tone: a low-pass after the shaper, 600 Hz (dark) to 18 kHz (open).
        s.toneCoefficient = coefficient(600.0 * std::pow(30.0, static_cast<double>(t)));
        s.opAmpCoefficient = coefficient(juce::jlimit(1500.0, 20000.0, 20000.0 / (1.0 + s.gain / 40.0)));
        if (type == choices::DistType::bitcrush)
        {
            s.bits = 16.0f - 12.0f * d;                         // down to 4 bits
            s.hold = factor * (1 + juce::roundToInt(d * 7.0f)); // the rate down to an eighth
        }
        return s;
    }

    static float hardClip(float v) noexcept
    {
        // Straight up to 0.8, then a short knee into a wall: an op-amp into silicon diodes.
        const float a = std::abs(v);
        if (a < 0.8f)
            return v;
        return std::copysign(0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f), v);
    }
    static float tube(float v) noexcept
    {
        constexpr float bias = 0.35f; // asymmetric: even harmonics, like a triode
        return std::tanh(v + bias) - std::tanh(bias);
    }

    float shape(Channel& c, float x, choices::DistType type, const Settings& s) noexcept
    {
        auto& f = c.filters;
        float y = x;
        switch (type)
        {
        case choices::DistType::overdrive:
        {
            // Tube Screamer: the lows pass clean, the mids above about 720 Hz are clipped soft.
            const float low = f[0].lowPass(x, fixed[hz720]);
            const float mid = x - low;
            y = low * 0.6f + (std::tanh(mid * s.gain * 0.8f + 0.1f) - std::tanh(0.1f));
            break;
        }
        case choices::DistType::hardClip:
        {
            // RAT: a big op-amp gain whose top end closes as the gain rises, into hard diodes.
            const float v = f[0].highPass(x, fixed[hz60]) * s.gain * 1.5f;
            y = hardClip(f[1].lowPass(v, s.opAmpCoefficient));
            break;
        }
        case choices::DistType::fuzz:
        {
            // Big Muff: two clipping stages, then the scooped mids.
            const float stage = std::sqrt(s.gain);
            const float one = std::tanh(f[0].highPass(x, fixed[hz100]) * stage * 4.0f);
            const float two = std::tanh(f[1].highPass(one, fixed[hz80]) * stage * 3.0f);
            y = 0.8f * f[2].lowPass(two, fixed[hz400]) + f[3].highPass(two, fixed[hz2000]);
            break;
        }
        case choices::DistType::tubeAmp:
        {
            // Two triode stages with coupling caps, then a speaker's roll-off.
            const float one = f[0].highPass(tube(x * s.gain * 0.6f), fixed[hz20]);
            const float two = tube(one * 2.5f * std::pow(s.gain, 0.3f));
            const float cab = f[2].lowPass(f[1].lowPass(two, fixed[hz4500]), fixed[hz4500]);
            y = f[3].highPass(cab, fixed[hz90]) * 1.4f;
            break;
        }
        case choices::DistType::rectifier:
        {
            // Clipped, then partly folded to its absolute value: an octave up, gnarly and buzzy.
            const float clipped = std::tanh(x * s.gain);
            const float folded = std::abs(clipped);
            y = f[0].highPass(0.55f * clipped + 0.9f * folded, fixed[hz20]);
            break;
        }
        case choices::DistType::bitcrush:
        {
            // Fewer bits and a lower rate (sample and hold): the lo-fi sampler grit.
            if (c.counter++ % static_cast<juce::uint32>(s.hold) == 0)
            {
                const float steps = std::exp2(s.bits - 1.0f);
                c.held = std::round(juce::jlimit(-1.0f, 1.0f, x) * steps) / steps;
            }
            y = c.held;
            break;
        }
        }
        y = f[4].lowPass(y, s.toneCoefficient);
        y = f[5].lowPass(y, s.toneCoefficient);
        return f[6].highPass(y, fixed[hz15]); // no DC from the asymmetric styles
    }

    // 8x: measured on a 3.3 kHz tone at full drive, the aliasing sits 34 to 49 dB under the
    // sound (4x: 22 to 30 dB; none: 13 to 17 dB).
    static constexpr int factorOrder = 3;
    static constexpr int factor = 1 << factorOrder;
    double sampleRate = 44100.0, fastRate = 352800.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> work;
    std::vector<float> gains, drives; // per sample: the input gain, and Drive (v1.6)
    std::array<Channel, 2> channels{}, outgoing{};
    choices::DistType currentType{}, outgoingType{};
    juce::SmoothedValue<float> styleFade;
    bool first = true;
    float follow = 0.0f, inputPower = 0.0f, wetPower = 0.0f, dryPower = 0.0f;
    juce::SmoothedValue<float> drive, tone, mix, alignment;
};

} // namespace elementary::dsp
