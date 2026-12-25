#pragma once

#include "core/Choices.h"
#include "dsp/Oscillator.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace elementary::dsp
{

// v1.7: the Kick's settings, from its parameters and its Factors (Punch, Boom, Length, Drive) at
// the tempo now. Tune is the note the tail lands on; the sweep is in semitones above it, so the
// kick keeps its character in any key. (Research: docs, "Psytrance kick and bass design", 2026-12.)
struct KickSettings
{
    bool on = false;
    float fundamentalHz = 43.65f; // F1
    float levelGain = 1.0f;
    // Pitch: three exponential stages in semitones above the fundamental, added up; each time is
    // the stage's length (to 5% of its bend).
    float biteSemitones = 40.0f, biteMs = 3.0f;     // the attack's snap (a few ms, kHz)
    float punchSemitones = 20.0f, punchMs = 45.0f;  // the body's drop
    float settleSemitones = 4.0f, settleMs = 70.0f; // the last bend onto the key
    // Amplitude: a 0.2 ms ramp, a sag over 30 ms, then a fall to -40 dB at bodyMs and a fade
    // to exact zero at endMs (never past an 8th note).
    float sag = 0.2f;
    float bodyMs = 110.0f, endMs = 160.0f;
    // Click: high-passed noise, a few ms.
    float clickGain = 0.3f, clickMs = 5.0f;
    // Drive: into a tanh, level-matched.
    float driveGain = 1.6f;
};

// From the parameters to the sound. punch, boom, length, drive: the Kick Factors, 0..1. Times
// that must fit the groove follow the tempo: the body falls to -40 dB in 0.6 to 1.8 sixteenths
// and the kick always ends within an 8th note (research: no longer than an 8th; done by the
// first bass 16th for a tight roll).
inline KickSettings makeKick(bool on, int tuneIndex, float levelDb, float punch, float boom, float length,
                             float drive, double bpm) noexcept
{
    KickSettings s;
    s.on = on;
    s.fundamentalHz = choices::kickNoteHz(juce::jlimit(0, 12, tuneIndex));
    s.levelGain = juce::Decibels::decibelsToGain(levelDb);
    // Punch: the snap and the click.
    s.biteSemitones = 24.0f + 24.0f * punch;
    s.biteMs = 5.0f - 3.0f * punch;
    s.clickGain = juce::Decibels::decibelsToGain(-30.0f + 24.0f * punch);
    s.clickMs = 3.0f + 4.0f * punch;
    // Boom: the body's drop, longer and deeper, and less sag after the attack.
    s.punchSemitones = 12.0f + 16.0f * boom;
    s.punchMs = 25.0f + 60.0f * boom;
    s.settleSemitones = 2.0f + 4.0f * boom;
    s.settleMs = 40.0f + 60.0f * boom;
    s.sag = 0.35f - 0.25f * boom;
    // Length, in sixteenths at this tempo.
    const auto sixteenth = static_cast<float>(15000.0 / juce::jlimit(40.0, 300.0, bpm));
    s.bodyMs = sixteenth * (0.6f + 1.2f * length);
    s.endMs = juce::jmin(s.bodyMs * 1.35f, 2.0f * sixteenth);
    // Drive: 0 to 18 dB into the soft clip.
    s.driveGain = juce::Decibels::decibelsToGain(18.0f * drive);
    return s;
}

// Where the kicks start in a block (v1.7): the pattern player puts them on its beats.
struct KickTriggers
{
    std::array<int, 16> positions{};
    int count = 0;
    void add(int sample) noexcept
    {
        if (count < static_cast<int>(positions.size()))
            positions[static_cast<size_t>(count++)] = sample;
    }
};

// The kick: a sine whose pitch falls in three stages onto the tuned note, a noise click, a
// soft-clip drive. Rendered at twice the host rate and decimated (the snap reaches several kHz,
// the drive adds harmonics). Every hit is identical: the noise restarts from the same seed.
class KickVoice
{
public:
    void prepare(double sampleRate) noexcept
    {
        fastRate = 2.0 * sampleRate;
        reset();
    }

    void reset() noexcept
    {
        active = false;
        decimator.reset();
        samples = 0;
    }

    void trigger() noexcept
    {
        active = true;
        samples = 0;
        phase = 0.0;
        noiseState = 22222u;
        highPass = lastNoise = 0.0f;
    }

    bool isActive() const noexcept { return active; }

    // Adds the kick (mono) into out, at the host rate.
    void render(float* out, int num, const KickSettings& s) noexcept
    {
        if (!active)
            return;
        for (int i = 0; i < num; ++i)
        {
            const float a = next(s), b = next(s);
            out[i] += decimator.process(a, b);
        }
        // Done once the fade has ended and the decimator has let the last of it out.
        if (static_cast<double>(samples) / fastRate * 1000.0 > static_cast<double>(s.endMs) + 1.0)
            active = false;
    }

    // One hit, offline, for the panel's picture: the waveform and the pitch at the host rate.
    static void renderHit(const KickSettings& s, double sampleRate, float* wave, float* pitchHz,
                          int num) noexcept
    {
        KickVoice voice;
        voice.prepare(sampleRate);
        voice.trigger();
        for (int i = 0; i < num; ++i)
        {
            wave[i] = 0.0f;
            const float t = static_cast<float>(i / sampleRate * 1000.0);
            pitchHz[i] = pitchAt(s, t);
            if (voice.active)
            {
                const float a = voice.next(s), b = voice.next(s);
                wave[i] = voice.decimator.process(a, b);
            }
        }
    }

    static float pitchAt(const KickSettings& s, float ms) noexcept
    {
        // Each stage's time is how long it takes (three time constants: down to 5%).
        const float semitones = s.biteSemitones * std::exp(-3.0f * ms / juce::jmax(0.1f, s.biteMs)) +
                                s.punchSemitones * std::exp(-3.0f * ms / juce::jmax(0.1f, s.punchMs)) +
                                s.settleSemitones * std::exp(-3.0f * ms / juce::jmax(0.1f, s.settleMs));
        return juce::jmin(s.fundamentalHz * std::exp2(semitones / 12.0f), 12000.0f);
    }

    static float amplitudeAt(const KickSettings& s, float ms) noexcept
    {
        if (ms >= s.endMs)
            return 0.0f;
        const float attack = juce::jmin(1.0f, ms / 0.2f);
        const float sag = 1.0f - s.sag * (1.0f - std::exp(-ms / 30.0f));
        // -40 dB (x0.01) at bodyMs: exp(-ms / tau) with tau = bodyMs / ln(100).
        const float body = std::exp(-ms * 4.6051702f / juce::jmax(1.0f, s.bodyMs));
        // The last 25% before endMs fades to exact zero (a raised cosine), so nothing rings on.
        const float fadeStart = 0.75f * s.endMs;
        const float fade = ms <= fadeStart ? 1.0f
                                           : 0.5f + 0.5f * std::cos(juce::MathConstants<float>::pi *
                                                                    (ms - fadeStart) / (s.endMs - fadeStart));
        return attack * sag * body * fade;
    }

private:
    float next(const KickSettings& s) noexcept
    {
        const auto ms = static_cast<float>(static_cast<double>(samples) / fastRate * 1000.0);
        ++samples;
        if (ms >= s.endMs)
            return 0.0f;
        phase += static_cast<double>(pitchAt(s, ms)) / fastRate;
        phase -= std::floor(phase);
        const auto body = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * phase));

        // Click: white noise, high-passed (one pole at about 1.5 kHz), falling over clickMs.
        noiseState = noiseState * 1664525u + 1013904223u;
        const float noise = static_cast<float>(noiseState >> 8) / 8388608.0f - 1.0f;
        const auto hp = static_cast<float>(std::exp(-juce::MathConstants<double>::twoPi * 1500.0 / fastRate));
        highPass = hp * (highPass + noise - lastNoise);
        lastNoise = noise;
        const float click = s.clickGain * highPass * std::exp(-ms / juce::jmax(0.3f, s.clickMs * 0.35f));

        const float x = body * amplitudeAt(s, ms) + click * juce::jmin(1.0f, ms / 0.2f);
        // Drive: tanh, level-matched so Drive changes the colour, not (much) the level.
        const float driven = std::tanh(s.driveGain * x) / std::tanh(s.driveGain);
        return driven * s.levelGain;
    }

    double fastRate = 96000.0;
    bool active = false;
    juce::int64 samples = 0;
    double phase = 0.0;
    juce::uint32 noiseState = 22222u;
    float highPass = 0.0f, lastNoise = 0.0f;
    HalfBandDecimator decimator;
};

} // namespace elementary::dsp
