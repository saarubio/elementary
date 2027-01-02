#pragma once

#include "core/Choices.h"
#include "core/ModRouting.h"
#include "dsp/Kick.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace elementary::dsp
{

// A plain copy of every parameter, taken once per audio block. The audio code
// reads only this, never the host parameters directly.
struct OscillatorSettings
{
    choices::OscWave wave = choices::OscWave::saw;
    int octave = 0;
    int semitones = 0;
    float fineCents = 0.0f;
    float level = 0.0f;
    int voices = 1; // unison voices, 1..10 (Supersaw: always seven)
    float detuneCents = 15.0f;
    float width = 0.6f;
    bool resetPhase = true;   // v0.9: every note starts at `phase`; off = free-running, like analog
    float phase = 0.0f;       // start phase, 0..1 of a cycle
    float phaseRandom = 0.0f; // v0.10: each note starts up to this x half a cycle either side of `phase`
};

struct LfoSettings
{
    choices::LfoShape shape = choices::LfoShape::sine;
    double beats = 4.0;
    bool flow = false;      // interpolate the S&H steps
    bool retrigger = false; // v0.9: restart the cycle on every note instead of following the bar
    bool unipolar = false;  // v0.11: swing one way from the knob (up) instead of both ways
    float phase = 0.0f;     // 0..1 of a cycle
};

// v1.1: one modulator slot, an LFO or an envelope (core/ModRouting.h).
struct ModulatorSettings
{
    modulation::Type type = modulation::Type::off;
    bool bypass = false; // v1.4.1: its routes play nothing
    bool perNote = true; // v1.6, an envelope: each note its own on the per-sample targets
    LfoSettings lfo;
    float attackMs = 5.0f, decayMs = 300.0f, sustain = 0.0f, releaseMs = 200.0f; // envelope
};

// v1.1: one route, a modulator to a destination. depth -1..1 of the destination's travel.
struct RouteSettings
{
    int source = 0; // 0 none, 1..4 modulator slot
    int destination = 0;
    float depth = 0.0f;
    float smoothMs = 0.0f; // rc.2: how slowly the route follows its modulator

    bool isActive() const noexcept
    {
        return source >= 1 && source <= modulation::numModulators && destination > 0 &&
               destination < modulation::numDestinations && std::abs(depth) >= 0.0005f;
    }
};

struct GateSettings
{
    bool on = false;
    int steps = 16;
    double rateBeats = 0.25;
    float depth = 1.0f, swing = 0.0f, mix = 1.0f;
    std::array<std::uint8_t, 64> levels{}; // 0 off, 1 half, 2 full
    // An ADSR per step that plays. Bit k of ties set: step k continues step k-1.
    float envAttackMs = 3.0f, envDecayMs = 200.0f, envSustain = 1.0f, envReleaseMs = 40.0f;
    std::uint64_t ties = 0;
};

struct PlaySettings
{
    choices::PlayPattern pattern = choices::PlayPattern::off;
    bool latch = false;
    float length = 0.6f; // of a step
    float swing = 0.0f;
    int arpOctaves = 1;    // 1..3
    float slideUse = 1.0f; // v1.2: share of a SEQ pattern's slides that play (Acid's Slide)
};

struct EngineSettings
{
    float gainDb = -6.0f;

    // Shape strip
    float cutoffHz = 2000.0f;
    float resonance = 0.2f;
    float envAmount = 0.3f;
    float ampAttackMs = 2.0f, ampDecayMs = 300.0f, ampSustain = 0.7f, ampReleaseMs = 200.0f;

    // Oscillators
    OscillatorSettings osc1, osc2;
    choices::SubWave subWave = choices::SubWave::sine;
    int subOctaveIndex = 0; // 0 = -1 octave, 1 = -2 octaves
    float subLevel = 0.0f;
    bool subThroughFilter = true; // v1.6: off = the sub joins after the filter
    choices::NoiseType noiseType = choices::NoiseType::white;
    float noiseLevel = 0.0f;
    float noiseHighPassHz = 20.0f;

    // Filter
    choices::FilterType filterType = choices::FilterType::ladder24;
    float filterDrive = 0.0f, keyTrack = 0.5f, accent = 0.3f;
    float filterAttackMs = 1.0f, filterDecayMs = 300.0f, filterSustain = 0.3f, filterReleaseMs = 200.0f;
    float filterCurve = 0.0f; // v0.11: 0 = exponential decay and release, 1 = nearly straight

    // Mod envelope
    float modAttackMs = 1.0f, modDecayMs = 300.0f, modAmount = 0.0f;
    choices::ModEnvTarget modTarget = choices::ModEnvTarget::pitch;

    // Voice
    choices::VoiceMode voiceMode = choices::VoiceMode::poly;
    float glideMs = 0.0f;
    // v1.4: delayed vibrato per voice (depth 0 = off).
    float vibratoDepthCents = 0.0f, vibratoRateHz = 5.5f, vibratoDelayMs = 300.0f;
    int polyphony = 8;
    int bendRangeSemitones = 2;

    std::array<ModulatorSettings, modulation::numModulators> modulators{};
    std::array<RouteSettings, modulation::numRoutes> routes{};

    // Effects
    choices::DriveType driveType = choices::DriveType::tube;
    float driveAmount = 0.0f;
    float driveBoost = 0.0f; // v1.2: extra pre-gain with a mid focus (0 = off)
    choices::DistType distType = choices::DistType::hardClip; // v1.2.0-rc.4
    float distDrive = 0.4f, distTone = 0.5f, distMix = 0.0f;  // mix 0 = bypass
    float chorusRateHz = 0.6f, chorusDepth = 0.4f, chorusMix = 0.0f;
    choices::ChorusMode chorusMode = choices::ChorusMode::chorus; // v1.5
    float vowelPosition = 0.5f, vowelMix = 0.0f;                  // v1.5: mix 0 = off
    float reverbShimmer = 0.0f;                                   // v1.5: 0 = off
    float lowCutHz = 0.0f;                                        // v1.5: 0 = off
    double delayBeats = 0.75;
    float delayFeedback = 0.35f, delayMix = 0.0f;
    float reverbSize = 0.6f, reverbDamping = 0.4f, reverbPreDelayMs = 20.0f, reverbMix = 0.0f;
    float eqLowDb = 0.0f, eqMidDb = 0.0f, eqHighDb = 0.0f;
    choices::EqMode eqMode = choices::EqMode::isolator; // v1.2.0-rc.3
    bool delayPingPong = true;
    float spaceDuck = 0.3f;
    float mobileAmount = 0.0f;
    float lowMonoHz = 120.0f; // v0.9: everything below is mono; 0 = off
    float fxSplitHz = 0.0f;   // v1.7.0-rc.7: below it the effects are bypassed; 0 = off
    bool roll = false;        // v1.7.0-rc.7: the three 16ths after each beat rise (Bassline, Acid)

    // Play strip and trance gate
    choices::Element element = choices::Element::bassline;
    choices::Genre genre = choices::Genre::goa;
    PlaySettings play;
    float duckAmount = 0.0f;
    float duckOffsetMs = 0.0f; // v0.9: moves the dip later (+) or earlier (-) than the beat
    GateSettings gate;

    // Set by the Factors (always applied, not linkable)
    float factorTrimDb = 0.0f; // loudness compensation
    float driftCents = 0.0f;   // random pitch offset per note: classic production
    float accentSweep = 0.0f;  // v1.2: Acid's accent sweep, chained accents ramp up (0 = off)
    float evolveCutoff = 0.0f; // v1.2: Acid's Evolve on the cutoff and the filter decay (0 = off)
    float evolveDecay = 0.0f;
    KickSettings kick;          // v1.7; v1.8: the Kick element (kick.on), its duck fields unused
    KickSettings dip;           // v1.8, Bassline and Acid: the bass's lows dip on each beat (dip.on)
    bool kickFromMidi = false;  // v1.8, Kick: one kick per note, else one on every beat
    bool kickBeat = false;      // rc.3, Kick: Beat (stopped: the pattern player plays every beat)
    float padSweep = 0.0f;      // v1.5.0-rc.2: Pad's Movement, a looping sweep (0 = off)
    float padVowelSweep = 0.0f; // Movement with Vowel independently linked
    double padSweepBars = 4.0;  // its cycle
};

// v1.6: a route the voices play, each by its own note: a velocity, or an envelope with NOTE on,
// on one of the five per-sample targets. The engine leaves these to the voices.
inline bool playsPerNote(const EngineSettings& s, const RouteSettings& route) noexcept
{
    if (!route.isActive() || route.destination > modulation::destination::volume)
        return false;
    const auto& modulator = s.modulators[static_cast<size_t>(route.source - 1)];
    return modulator.type == modulation::Type::velocity ||
           (modulator.type == modulation::Type::envelope && modulator.perNote);
}

// Where we are in musical time at the start of a block.
struct Transport
{
    double bpm = 120.0;
    double ppqAtStart = 0.0; // position in quarter notes
    bool playing = false;    // host transport running (else our own free-running clock)
};

} // namespace elementary::dsp
