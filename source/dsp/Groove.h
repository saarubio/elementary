#pragma once

#include "dsp/EngineSettings.h"
#include "dsp/Envelope.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <cstdint>
#include <limits>

namespace elementary::dsp
{

// A grid of equal steps in beats (quarter notes), with swing: every second step
// starts late. Swing 0 = straight, 1 = 75% (the long-short of a heavy shuffle).
// Step 0 starts at beat 0, so the grid always lines up with the host's bars.
struct StepGrid
{
    double stepBeats = 0.25;
    double swing = 0.0;

    // Where the second step of each pair starts, in steps from the pair's start.
    double split() const noexcept { return 1.0 + 0.5 * juce::jlimit(0.0, 1.0, swing); }

    double startOf(std::int64_t index) const noexcept
    {
        const auto pair = static_cast<double>(floorDiv(index, 2));
        const bool second = index - floorDiv(index, 2) * 2 == 1;
        return (pair * 2.0 + (second ? split() : 0.0)) * stepBeats;
    }

    std::int64_t indexAt(double beats) const noexcept
    {
        const double steps = beats / stepBeats;
        const double pair = std::floor(steps / 2.0);
        const double inPair = steps - pair * 2.0;
        return static_cast<std::int64_t>(pair) * 2 + (inPair < split() ? 0 : 1);
    }

    // 0..1 position inside the step that contains beats.
    double phaseAt(double beats, std::int64_t index) const noexcept
    {
        const double start = startOf(index);
        return juce::jlimit(0.0, 1.0, (beats - start) / (startOf(index + 1) - start));
    }

    static std::int64_t floorDiv(std::int64_t a, std::int64_t b) noexcept
    {
        return a >= 0 ? a / b : -((-a + b - 1) / b);
    }
};

// Step-by-step volume gating, locked to the beat. Each step is off, half or full;
// attack and release shape every step so it chops cleanly without clicks.
class TranceGate
{
public:
    void prepare(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.0002 * sampleRate))); // de-click only
        envelope.setSampleRate(sampleRate);
        headCoefficient = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sampleRate)));
        reset();
    }

    void reset() noexcept
    {
        gain = 1.0f;
        currentStep = -1;
        lastIndex = std::numeric_limits<std::int64_t>::min();
        envelope.reset();
        headLevel = headSmoothed = 0.0f;
    }

    void process(float* left, float* right, int length, double ppqStart, double ppqPerSample,
                 const GateSettings& s) noexcept
    {
        if (s.on && s.mode == choices::GateMode::adsr)
        {
            processEnvelope(left, right, length, ppqStart, ppqPerSample, s);
            return;
        }
        lastIndex = std::numeric_limits<std::int64_t>::min();
        const StepGrid grid{s.rateBeats, s.swing};
        const int steps = juce::jlimit(1, static_cast<int>(s.levels.size()), s.steps);
        const double beatsPerSecond = juce::jmax(1.0e-6, ppqPerSample * sampleRate);
        const double stepSeconds = s.rateBeats / beatsPerSecond;
        const auto minEdge =
            static_cast<float>(juce::jlimit(0.0003, 0.5, 0.0003 / stepSeconds)); // at least 0.3 ms
        const float attack = juce::jmax(minEdge, s.attack * 0.5f);
        const float release = juce::jmax(minEdge, s.release * 0.5f);

        for (int i = 0; i < length; ++i)
        {
            float target = 1.0f;
            if (s.on)
            {
                const double beats = ppqStart + i * ppqPerSample;
                const auto index = grid.indexAt(beats);
                const auto step = static_cast<int>(index - StepGrid::floorDiv(index, steps) * steps);
                currentStep = step;
                const auto levelIndex = s.levels[static_cast<size_t>(step)];
                const float level = levelIndex == 2 ? 1.0f : (levelIndex == 1 ? halfLevel : 0.0f);
                const auto phase = static_cast<float>(grid.phaseAt(beats, index));
                // Curved edges: the attack bows up, the release falls fast and tails off,
                // like a VCA: the step hits hard and the gap is really silent.
                const float rise = juce::jmin(1.0f, phase / attack);
                const float fall = juce::jmin(1.0f, (1.0f - phase) / release);
                const float shape = std::sqrt(rise) * fall * fall;
                const float gated = 1.0f - s.depth * (1.0f - level * shape);
                target = 1.0f - s.mix * (1.0f - gated);
            }
            else
            {
                currentStep = -1;
            }
            gain += (target - gain) * smoothing;
            left[i] *= gain;
            right[i] *= gain;
        }
    }

    int step() const noexcept { return currentStep; }

    static constexpr float halfLevel = 0.4f; // a half step: about -8 dB

private:
    // ADSR mode (v1.5.0-rc.2, Saar: the gate's cutting was dirty and its controls did not help;
    // Kilohearts' Trance Gate as the model). Each step that plays starts an amp ADSR set in
    // milliseconds, from wherever the gain is (never a jump); a tied step carries the one before
    // on (no new attack); a step that is off releases. Attack and release are at least 1 ms and a
    // 0.2 ms smoother follows, so no edge clicks. Half steps peak at the half level.
    void processEnvelope(float* left, float* right, int length, double ppqStart, double ppqPerSample,
                         const GateSettings& s) noexcept
    {
        const StepGrid grid{s.rateBeats, s.swing};
        const int steps = juce::jlimit(1, static_cast<int>(s.levels.size()), s.steps);
        envelope.setParameters(juce::jmax(1.0f, s.envAttackMs), juce::jmax(1.0f, s.envDecayMs), s.envSustain,
                               juce::jmax(1.0f, s.envReleaseMs));
        for (int i = 0; i < length; ++i)
        {
            const double beats = ppqStart + i * ppqPerSample;
            const auto index = grid.indexAt(beats);
            const auto step = static_cast<int>(index - StepGrid::floorDiv(index, steps) * steps);
            currentStep = step;
            if (index != lastIndex)
            {
                const auto levelIndex = s.levels[static_cast<size_t>(step)];
                const bool tied = ((s.ties >> step) & 1u) != 0;
                const bool continues =
                    tied && index == lastIndex + 1 && envelope.isActive() && headLevel > 0.0f;
                if (levelIndex == 0)
                    envelope.noteOff();
                else if (!continues)
                {
                    headLevel = levelIndex == 2 ? 1.0f : halfLevel;
                    envelope.noteOn();
                }
                lastIndex = index;
            }
            headSmoothed += (headLevel - headSmoothed) * headCoefficient; // full to half never jumps
            const float shaped = envelope.next() * headSmoothed;
            const float gated = 1.0f - s.depth * (1.0f - shaped);
            const float target = 1.0f - s.mix * (1.0f - gated);
            gain += (target - gain) * smoothing;
            left[i] *= gain;
            right[i] *= gain;
        }
    }

    double sampleRate = 44100.0;
    float smoothing = 0.03f;
    float gain = 1.0f;
    int currentStep = -1;
    Envelope envelope;                                                 // rc.2: ADSR mode
    std::int64_t lastIndex = std::numeric_limits<std::int64_t>::min(); // the step last started
    float headLevel = 0.0f;                                            // its peak (full or half)
    float headSmoothed = 0.0f, headCoefficient = 0.01f;
};

// A tempo-synced dip on every beat, like sidechaining to the kick.
class Duck
{
public:
    void prepare(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.0005 * newSampleRate)));
        gain = 1.0f;
    }

    void reset() noexcept { gain = 1.0f; }

    // offsetMs (v0.9) moves the dip after (+) or before (-) the beat, to sit with a kick
    // that is not exactly on the grid.
    void process(float* left, float* right, int length, double ppqStart, double ppqPerSample, float amount,
                 float offsetMs) noexcept
    {
        if (amount < 0.0005f && std::abs(gain - 1.0f) < 1.0e-5f)
            return;
        const double offsetBeats = offsetMs * 0.001 * sampleRate * ppqPerSample;
        for (int i = 0; i < length; ++i)
        {
            const double beats = ppqStart + i * ppqPerSample - offsetBeats;
            const auto phase = static_cast<float>(beats - std::floor(beats));
            // Down within a few ms of the beat, then back up over about a third of it.
            const float dip = phase < 0.01f ? phase / 0.01f : std::exp(-(phase - 0.01f) / 0.13f);
            const float target = 1.0f - 0.95f * amount * dip;
            gain += (target - gain) * smoothing;
            left[i] *= gain;
            right[i] *= gain;
        }
    }

private:
    double sampleRate = 44100.0;
    float smoothing = 0.05f;
    float gain = 1.0f;
};

} // namespace elementary::dsp
