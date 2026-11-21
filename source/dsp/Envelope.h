#pragma once

#include <juce_core/juce_core.h>

#include <cmath>

namespace elementary::dsp
{

// Analog-style ADSR with exponential segments: snappy plucks, natural tails.
// Attack curves upward to the peak, decay and release fall exponentially.
// Retriggering starts from the current level, so restarts never click.
class Envelope
{
public:
    void setSampleRate(double newSampleRate) noexcept { sampleRate = newSampleRate; }

    void setParameters(float attackMs, float decayMs, float sustainLevel, float releaseMs) noexcept
    {
        sustain = juce::jlimit(0.0f, 1.0f, sustainLevel);
        setSegment(attackMs, attackTargetRatio, attackCoefficient, attackBase, 1.0f + attackTargetRatio);
        setSegment(decayMs, decayTargetRatio, decayCoefficient, decayBase, sustain - decayTargetRatio);
        setSegment(releaseMs, decayTargetRatio, releaseCoefficient, releaseBase, -decayTargetRatio);
        decayBase = (sustain - decayTargetRatio) * (1.0f - decayCoefficient);
    }

    void noteOn() noexcept { stage = Stage::attack; }
    void noteOff() noexcept
    {
        if (stage != Stage::idle)
            stage = Stage::release;
    }
    void reset() noexcept
    {
        stage = Stage::idle;
        level = 0.0f;
    }

    bool isActive() const noexcept { return stage != Stage::idle; }
    float current() const noexcept { return level; }

    float next() noexcept
    {
        switch (stage)
        {
        case Stage::idle:
            break;
        case Stage::attack:
            level = attackBase + level * attackCoefficient;
            if (level >= 1.0f)
            {
                level = 1.0f;
                stage = Stage::decay;
            }
            break;
        case Stage::decay:
            level = decayBase + level * decayCoefficient;
            if (level <= sustain)
            {
                level = sustain;
                stage = Stage::sustain;
            }
            break;
        case Stage::sustain:
            level = sustain;
            break;
        case Stage::release:
            level = releaseBase + level * releaseCoefficient;
            if (level <= 1.0e-5f)
            {
                level = 0.0f;
                stage = Stage::idle;
            }
            break;
        }
        return level;
    }

private:
    enum class Stage
    {
        idle,
        attack,
        decay,
        sustain,
        release
    };

    void setSegment(float timeMs, float targetRatio, float& coefficient, float& base, float target) noexcept
    {
        const double samples = juce::jmax(1.0, static_cast<double>(timeMs) * 0.001 * sampleRate);
        coefficient = static_cast<float>(std::exp(-std::log((1.0 + targetRatio) / targetRatio) / samples));
        base = target * (1.0f - coefficient);
    }

    static constexpr float attackTargetRatio = 0.3f;
    static constexpr float decayTargetRatio = 0.0001f;

    double sampleRate = 44100.0;
    Stage stage = Stage::idle;
    float level = 0.0f;
    float sustain = 1.0f;
    float attackCoefficient = 0.0f, attackBase = 0.0f;
    float decayCoefficient = 0.0f, decayBase = 0.0f;
    float releaseCoefficient = 0.0f, releaseBase = 0.0f;
};

} // namespace elementary::dsp
