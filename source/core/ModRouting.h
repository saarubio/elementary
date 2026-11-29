#pragma once

#include "core/ParameterIds.h"

#include <array>
#include <cstddef>

// Modulation everywhere (v1.1). Up to four modulators, each an LFO or an envelope (or off),
// and eight routes, each connecting one modulator to one destination with its own depth.
//
// DAW contract: both lists below are append-only. A route stores the destination's index
// and the source's number as plain integers (parameters with room to grow), so appending
// never changes what an existing project plays or how its automation reads.

namespace elementary::modulation
{

inline constexpr int numModulators = 4;
inline constexpr int numRoutes = 8;

enum class Type
{
    off,
    lfo,
    envelope
};
inline constexpr int maxType = 15; // parameter range; room for more modulator types

// Route sources: 0 = none, 1..numModulators = modulator 1..4. Room for more.
inline constexpr int maxSource = 31;

enum class Speed
{
    perSample, // applied inside the voices, every sample (the five original LFO targets)
    perChunk   // applied to the knob's value every 256 samples (5 ms at 48 kHz)
};

enum class Group
{
    none,
    filter,
    amp,
    oscillators,
    modulation,
    effects,
    play
};

struct Destination
{
    const char* name;        // in menus and on tags
    const char* parameterId; // the knob it moves (nullptr for Pitch, Osc mix, Volume)
    Speed speed;
    Group group;
};

// Indices are stored in projects: never reorder, never remove, only append.
inline constexpr std::array<Destination, 51> destinations{{
    {"None", nullptr, Speed::perSample, Group::none},
    // 1-5: the targets each LFO had until v1.0, applied exactly as they were.
    {"Cutoff", ids::shapeCutoff, Speed::perSample, Group::filter},
    {"Pitch", nullptr, Speed::perSample, Group::oscillators},
    {"Osc mix", nullptr, Speed::perSample, Group::oscillators},
    {"Width", nullptr, Speed::perSample, Group::oscillators}, // both oscillators' width
    {"Volume", nullptr, Speed::perSample, Group::amp},
    // 6 on: any knob, moved along its own travel.
    {"Resonance", ids::shapeResonance, Speed::perChunk, Group::filter},
    {"Env amount", ids::shapeEnvAmount, Speed::perChunk, Group::filter},
    {"Filter drive", ids::filterDrive, Speed::perChunk, Group::filter},
    {"Key track", ids::filterKeyTrack, Speed::perChunk, Group::filter},
    {"Accent", ids::filterAccent, Speed::perChunk, Group::filter},
    {"F.env attack", ids::filterEnvAttack, Speed::perChunk, Group::filter},
    {"F.env decay", ids::filterEnvDecay, Speed::perChunk, Group::filter},
    {"F.env sustain", ids::filterEnvSustain, Speed::perChunk, Group::filter},
    {"F.env release", ids::filterEnvRelease, Speed::perChunk, Group::filter},
    {"Filter curve", ids::filterEnvCurve, Speed::perChunk, Group::filter},
    {"Amp attack", ids::shapeAttack, Speed::perChunk, Group::amp},
    {"Amp decay", ids::shapeDecay, Speed::perChunk, Group::amp},
    {"Amp sustain", ids::shapeSustain, Speed::perChunk, Group::amp},
    {"Amp release", ids::shapeRelease, Speed::perChunk, Group::amp},
    {"Osc 1 level", ids::osc1Level, Speed::perChunk, Group::oscillators},
    {"Osc 1 fine", ids::osc1Fine, Speed::perChunk, Group::oscillators},
    {"Osc 1 detune", ids::osc1Detune, Speed::perChunk, Group::oscillators},
    {"Osc 1 width", ids::osc1Width, Speed::perChunk, Group::oscillators},
    {"Osc 2 level", ids::osc2Level, Speed::perChunk, Group::oscillators},
    {"Osc 2 fine", ids::osc2Fine, Speed::perChunk, Group::oscillators},
    {"Osc 2 detune", ids::osc2Detune, Speed::perChunk, Group::oscillators},
    {"Osc 2 width", ids::osc2Width, Speed::perChunk, Group::oscillators},
    {"Sub level", ids::subLevel, Speed::perChunk, Group::oscillators},
    {"Noise level", ids::noiseLevel, Speed::perChunk, Group::oscillators},
    {"Noise hi-pass", ids::noiseHighPass, Speed::perChunk, Group::oscillators},
    {"Mod env amount", ids::modEnvAmount, Speed::perChunk, Group::modulation},
    {"Glide", ids::voiceGlide, Speed::perChunk, Group::modulation},
    {"Drive", ids::driveAmount, Speed::perChunk, Group::effects},
    {"Chorus rate", ids::chorusRate, Speed::perChunk, Group::effects},
    {"Chorus depth", ids::chorusDepth, Speed::perChunk, Group::effects},
    {"Chorus mix", ids::chorusMix, Speed::perChunk, Group::effects},
    {"Delay feedback", ids::delayFeedback, Speed::perChunk, Group::effects},
    {"Delay mix", ids::delayMix, Speed::perChunk, Group::effects},
    {"Reverb size", ids::reverbSize, Speed::perChunk, Group::effects},
    {"Reverb damping", ids::reverbDamping, Speed::perChunk, Group::effects},
    {"Reverb mix", ids::reverbMix, Speed::perChunk, Group::effects},
    {"EQ low", ids::eqLow, Speed::perChunk, Group::effects},
    {"EQ mid", ids::eqMid, Speed::perChunk, Group::effects},
    {"EQ high", ids::eqHigh, Speed::perChunk, Group::effects},
    {"Mobile", ids::mobileAmount, Speed::perChunk, Group::effects},
    {"Duck", ids::duckAmount, Speed::perChunk, Group::play},
    {"Gate depth", ids::gateDepth, Speed::perChunk, Group::play},
    {"Gate mix", ids::gateMix, Speed::perChunk, Group::play},
    {"Osc 1 phase rnd", ids::osc1PhaseRandom, Speed::perChunk, Group::oscillators},
    {"Osc 2 phase rnd", ids::osc2PhaseRandom, Speed::perChunk, Group::oscillators},
}};
inline constexpr int numDestinations = static_cast<int>(destinations.size());
inline constexpr int maxDestination = 255; // parameter range; room to append

namespace destination
{
inline constexpr int none = 0, cutoff = 1, pitch = 2, oscMix = 3, width = 4, volume = 5;
}

inline const Destination& destinationAt(int index) noexcept
{
    return destinations[static_cast<std::size_t>(index >= 0 && index < numDestinations ? index : 0)];
}

} // namespace elementary::modulation
