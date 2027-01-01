#pragma once

#include <juce_core/juce_core.h>

#include <cmath>

namespace elementary::dsp
{

// Analog-style ADSR with exponential segments: snappy plucks, natural tails.
// Each stage reaches its target exactly at the time shown on its knob: the
// exponential aims past the target by a fixed share of the distance it travels,
// so a decay to 20% and a decay to 90% both take the time shown (v0.8 fix; the
// Lab's self-test measured 188 ms for a 200 ms decay before).
// Attack can be 0: the peak on the very first sample, the click of a hard bass.
// Retriggering starts from the current level, so restarts never click.
class Envelope
{
public:
    void setSampleRate(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        sustainSlew = 1.0 - std::exp(-1.0 / (0.002 * sampleRate));
    }

    // curve (v0.11) bends decay and release: 0 = exponential (snappy, analog), 1 = nearly
    // straight, so the fall is heard for the whole time shown. Either way the stage still
    // arrives at its target at the time on its knob.
    void setParameters(float attackMs, float decayMs, float sustainLevel, float releaseMs,
                       float curve = 0.0f) noexcept
    {
        sustain = juce::jlimit(0.0f, 1.0f, sustainLevel);
        fallRatio = fallRatioFor(curve);
        attackCoefficient = coefficientFor(attackMs, attackTargetRatio);
        decayCoefficient = coefficientFor(decayMs, fallRatio);
        releaseCoefficient = coefficientFor(releaseMs, fallRatio);
        updateBases();
    }

    static float fallRatioFor(float curve) noexcept
    {
        return exponentialFallRatio * std::pow(300.0f, juce::jlimit(0.0f, 1.0f, curve));
    }

    void noteOn() noexcept
    {
        // Aim past the peak by a share of the distance from where we are now.
        attackAim = 1.0f + attackTargetRatio * (1.0f - level);
        stage = level >= 1.0f - 1.0e-4f ? Stage::decay : Stage::attack;
        updateBases();
    }

    void noteOff() noexcept
    {
        if (stage == Stage::idle)
            return;
        releaseAim = -fallRatio * level;
        stage = Stage::release;
        updateBases();
    }
    void reset() noexcept
    {
        stage = Stage::idle;
        level = 0.0f;
    }

    bool isActive() const noexcept { return stage != Stage::idle; }
    float current() const noexcept { return static_cast<float>(level); }

    float next() noexcept
    {
        switch (stage)
        {
        case Stage::idle:
            break;
        case Stage::attack:
            level = attackBase + level * attackCoefficient;
            if (level >= 1.0 - 1.0e-12)
            {
                level = 1.0f;
                stage = Stage::decay;
            }
            break;
        case Stage::decay:
            if (sustain > level)
            {
                // An automated Sustain can jump above the decaying envelope.
                // In that case glide up from the current level.
                stage = Stage::sustain;
                break;
            }
            level = decayBase + level * decayCoefficient;
            if (level <= sustain + 1.0e-12)
            {
                level = sustain;
                stage = Stage::sustain;
            }
            break;
        case Stage::sustain:
            level += sustainSlew * (sustain - level);
            if (std::abs(sustain - level) < 1.0e-8)
                level = sustain;
            break;
        case Stage::release:
            level = releaseBase + level * releaseCoefficient;
            if (level <= 0.0f)
            {
                level = 0.0f;
                stage = Stage::idle;
            }
            break;
        }
        return static_cast<float>(level);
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

    // Per-sample coefficient so the curve covers its distance in timeMs. targetRatio is how
    // far past the target it aims, as a share of the distance: larger = straighter.
    double coefficientFor(float timeMs, double targetRatio) const noexcept
    {
        const double samples = juce::jmax(1.0, static_cast<double>(timeMs) * 0.001 * sampleRate);
        return std::exp(-std::log((1.0 + targetRatio) / targetRatio) / samples);
    }

    void updateBases() noexcept
    {
        attackBase = attackAim * (1.0f - attackCoefficient);
        decayBase = (sustain - fallRatio * (1.0f - sustain)) * (1.0f - decayCoefficient);
        releaseBase = releaseAim * (1.0f - releaseCoefficient);
    }

    static constexpr double attackTargetRatio = 0.3;
    // 0.03: about 3.5 time constants per stage, so the audible fall fills the stated time
    // (0.0001, used before v0.6, finished 90% of a decay in a quarter of the time shown).
    static constexpr float exponentialFallRatio = 0.03f;
    double fallRatio = exponentialFallRatio;

    double sampleRate = 44100.0;
    Stage stage = Stage::idle;
    // At 192 kHz a ten-second decay can advance by less than one float
    // ULP near Sustain. Keep the integrator and its coefficients in double.
    double level = 0.0, sustainSlew = 0.01;
    double sustain = 1.0f;
    double attackCoefficient = 0.0f, attackBase = 0.0f;
    double decayCoefficient = 0.0f, decayBase = 0.0f;
    double releaseCoefficient = 0.0f, releaseBase = 0.0f;
    double attackAim = 1.0f + attackTargetRatio, releaseAim = 0.0f;
};

} // namespace elementary::dsp
