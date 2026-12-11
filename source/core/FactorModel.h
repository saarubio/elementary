#pragma once

#include "core/Choices.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>

// The Factors: five high-level controls that drive many synth parameters at once.
//
// evaluate() is a pure function: the audio thread uses it to make the sound and the
// UI uses it to draw the linked knobs, so what you see is always what you hear.
// Every Factor-driven ("linkable") parameter has a Link switch: on, the Factors set
// its value; off, the user's own value is used. Nothing here ever writes a parameter.

namespace elementary::factors
{

inline constexpr int numFactors = 5;

// The parameters the Factors can drive. The order is the order of the Link switches.
enum class Linkable
{
    cutoff,
    resonance,
    envAmount,
    attack,
    decay,
    sustain,
    release,
    filterEnvDecay,
    filterEnvSustain,
    filterDrive,
    subLevel,
    glide,
    voiceMode,
    mobile,
    // v1.2: knobs Acid's Factors drive (appended; Bassline's Factors leave them alone)
    accent,
    driveAmount,
    delayMix,
    driveBoost,
    distDrive, // v1.2.0-rc.4
    distMix,
    // v1.4: knobs Lead's Factors drive (Bassline's and Acid's leave them alone)
    osc1Voices,
    osc1Detune,
    osc1Width,
    osc2Level,
    delayFeedback,
    reverbMix,
    reverbSize,
    vibratoDepth,
    vibratoDelay,
    // v1.5: knobs Pad's Factors drive (the other elements' leave them alone)
    noiseLevel,
    chorusMix,
    vowelPosition,
    vowelMix,
    reverbShimmer,
    count
};
inline constexpr int numLinkables = static_cast<int>(Linkable::count);

// The host parameter each linkable overrides, and its Link switch ("<id>.linked").
const char* parameterIdFor(Linkable linkable) noexcept;
const juce::String& linkIdFor(Linkable linkable);
inline constexpr Linkable linkableAt(int index) noexcept
{
    return static_cast<Linkable>(index);
}

struct FactorInfo
{
    const char* name;
    const char* caption;
};

// Names and captions of the five Factors for an element.
const std::array<FactorInfo, numFactors>& infoFor(choices::Element element) noexcept;

// Which Factors drive a linkable, as a bit mask (bit 0 = Factor 1). 0 = none: the element's
// Factors leave that knob alone, so it keeps its own value whatever its Link switch says.
std::uint8_t driversOf(choices::Element element, Linkable linkable) noexcept;

struct Inputs
{
    choices::Element element = choices::Element::bassline;
    choices::Genre genre = choices::Genre::goa;
    std::array<float, numFactors> factors{0.65f, 0.55f, 0.30f, 0.35f, 0.40f}; // 0..1
    double bpm = 145.0;
    double ppq = 0.0; // song position in quarter notes (v1.2: Acid's Evolve drifts along it)
};

struct Derived
{
    std::array<float, numLinkables> values{}; // plain parameter units (Hz, ms, 0..1, menu index)
    float trimDb = 0.0f;                      // loudness compensation, always applied
    float driftCents = 0.0f;                  // analog pitch drift per note (classic production)
    float accentSweep = 0.0f;                 // v1.2: the 303 accent sweep, 0 = off (Bassline)
    float slideUse = 1.0f;                    // v1.2: share of a pattern's slides that play
    float evolve = 0.0f;                      // v1.2: Acid's Evolve (the engine applies it)
    float sweep = 0.0f;                       // v1.5.0-rc.2: Pad's Movement (the engine sweeps)

    float operator[](Linkable linkable) const noexcept { return values[static_cast<size_t>(linkable)]; }
};

Derived evaluate(const Inputs& inputs) noexcept;

// Acid's Evolve (v1.2): how many octaves cutoff (which 0) or filter decay (which 1) have drifted
// at this song position. The engine applies it on its song-position grid.
float evolveOctaves(double ppq, float evolve, int which) noexcept;

// Pad's Movement (v1.5.0-rc.2): where the looping sweep stands at this song position, 0..1. A
// raised cosine: at its floor on the first beat of each cycle, fully open half way through.
float sweepAt(double ppq, double bars) noexcept;

// One line describing the current sound, e.g. "Tight, clicky rolling Goa bass".
juce::String describe(const Inputs& inputs);

} // namespace elementary::factors
