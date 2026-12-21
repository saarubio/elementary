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
    envelope,
    velocity // v1.6: each note's velocity, 0 (soft) to 1 (hard)
};
inline constexpr int maxType = 15; // parameter range; room for more modulator types

// v1.6: per-note sources. On the five per-sample targets (Cutoff, Pitch, Osc mix, Width, Volume)
// a velocity, or an envelope with NOTE on, moves each voice by its own note; on a knob it follows
// the newest note (a knob is shared by all the notes).
inline const char* typeBadge(Type type) noexcept
{
    return type == Type::envelope ? "ENV" : type == Type::velocity ? "VEL" : "LFO";
}

// Route sources: 0 = none, 1..numModulators = modulator 1..4. Room for more.
inline constexpr int maxSource = 31;

enum class Speed
{
    perSample, // applied inside the voices, every sample (the five original LFO targets)
    perChunk,  // applied to the knob's value every 32 samples (0.7 ms at 48 kHz; v1.6, was 256)
    perStep    // v1.6: read by the SEQ/ARP at each step it plays (Length)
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
    const char* name;        // in menus, tooltips and the depth callout
    const char* parameterId; // the knob it moves (nullptr for Pitch, Osc mix, Volume)
    Speed speed;
    Group group;
    const char* shortName; // on tags (up to 8 letters)
};

// Indices are stored in projects: never reorder, never remove, only append.
inline constexpr std::array<Destination, 52> destinations{{
    {"None", nullptr, Speed::perSample, Group::none, "None"},
    // 1-5: the targets each LFO had until v1.0, applied exactly as they were.
    {"Cutoff", ids::shapeCutoff, Speed::perSample, Group::filter, "Cutoff"},
    {"Pitch", nullptr, Speed::perSample, Group::oscillators, "Pitch"},
    {"Osc mix", nullptr, Speed::perSample, Group::oscillators, "Osc mix"},
    {"Width", nullptr, Speed::perSample, Group::oscillators, "Width"}, // both oscillators' width
    {"Volume", nullptr, Speed::perSample, Group::amp, "Volume"},
    // 6 on: any knob, moved along its own travel.
    {"Resonance", ids::shapeResonance, Speed::perChunk, Group::filter, "Reso"},
    {"Env amount", ids::shapeEnvAmount, Speed::perChunk, Group::filter, "Env amt"},
    {"Filter drive", ids::filterDrive, Speed::perChunk, Group::filter, "F.drive"},
    {"Key track", ids::filterKeyTrack, Speed::perChunk, Group::filter, "Keytrk"},
    {"Accent", ids::filterAccent, Speed::perChunk, Group::filter, "Accent"},
    {"F.env attack", ids::filterEnvAttack, Speed::perChunk, Group::filter, "F.att"},
    {"F.env decay", ids::filterEnvDecay, Speed::perChunk, Group::filter, "F.dec"},
    {"F.env sustain", ids::filterEnvSustain, Speed::perChunk, Group::filter, "F.sus"},
    {"F.env release", ids::filterEnvRelease, Speed::perChunk, Group::filter, "F.rel"},
    {"Filter curve", ids::filterEnvCurve, Speed::perChunk, Group::filter, "F.curve"},
    {"Amp attack", ids::shapeAttack, Speed::perChunk, Group::amp, "Attack"},
    {"Amp decay", ids::shapeDecay, Speed::perChunk, Group::amp, "Decay"},
    {"Amp sustain", ids::shapeSustain, Speed::perChunk, Group::amp, "Sustain"},
    {"Amp release", ids::shapeRelease, Speed::perChunk, Group::amp, "Release"},
    {"Osc 1 level", ids::osc1Level, Speed::perChunk, Group::oscillators, "O1 lvl"},
    {"Osc 1 fine", ids::osc1Fine, Speed::perChunk, Group::oscillators, "O1 fine"},
    {"Osc 1 detune", ids::osc1Detune, Speed::perChunk, Group::oscillators, "O1 det"},
    {"Osc 1 width", ids::osc1Width, Speed::perChunk, Group::oscillators, "O1 wid"},
    {"Osc 2 level", ids::osc2Level, Speed::perChunk, Group::oscillators, "O2 lvl"},
    {"Osc 2 fine", ids::osc2Fine, Speed::perChunk, Group::oscillators, "O2 fine"},
    {"Osc 2 detune", ids::osc2Detune, Speed::perChunk, Group::oscillators, "O2 det"},
    {"Osc 2 width", ids::osc2Width, Speed::perChunk, Group::oscillators, "O2 wid"},
    {"Sub level", ids::subLevel, Speed::perChunk, Group::oscillators, "Sub"},
    {"Noise level", ids::noiseLevel, Speed::perChunk, Group::oscillators, "Noise"},
    {"Noise hi-pass", ids::noiseHighPass, Speed::perChunk, Group::oscillators, "Noise HP"},
    {"Mod env amount", ids::modEnvAmount, Speed::perChunk, Group::modulation, "ModEnv"},
    {"Glide", ids::voiceGlide, Speed::perChunk, Group::modulation, "Glide"},
    {"Drive", ids::driveAmount, Speed::perChunk, Group::effects, "Drive"},
    {"Chorus rate", ids::chorusRate, Speed::perChunk, Group::effects, "Ch rate"},
    {"Chorus depth", ids::chorusDepth, Speed::perChunk, Group::effects, "Ch dep"},
    {"Chorus mix", ids::chorusMix, Speed::perChunk, Group::effects, "Ch mix"},
    {"Delay feedback", ids::delayFeedback, Speed::perChunk, Group::effects, "Dly fb"},
    {"Delay mix", ids::delayMix, Speed::perChunk, Group::effects, "Dly mix"},
    {"Reverb size", ids::reverbSize, Speed::perChunk, Group::effects, "Rv size"},
    {"Reverb damping", ids::reverbDamping, Speed::perChunk, Group::effects, "Rv damp"},
    {"Reverb mix", ids::reverbMix, Speed::perChunk, Group::effects, "Rv mix"},
    {"EQ low", ids::eqLow, Speed::perChunk, Group::effects, "EQ low"},
    {"EQ mid", ids::eqMid, Speed::perChunk, Group::effects, "EQ mid"},
    {"EQ high", ids::eqHigh, Speed::perChunk, Group::effects, "EQ high"},
    {"Mobile", ids::mobileAmount, Speed::perChunk, Group::effects, "Mobile"},
    {"Duck", ids::duckAmount, Speed::perChunk, Group::play, "Duck"},
    {"Gate depth", ids::gateDepth, Speed::perChunk, Group::play, "Gate dp"},
    {"Gate mix", ids::gateMix, Speed::perChunk, Group::play, "Gate mx"},
    {"Osc 1 phase rnd", ids::osc1PhaseRandom, Speed::perChunk, Group::oscillators, "O1 rnd"},
    {"Osc 2 phase rnd", ids::osc2PhaseRandom, Speed::perChunk, Group::oscillators, "O2 rnd"},
    // v1.6: the SEQ/ARP note length, read at each step (an LFO where the song is, or the step's
    // velocity). An envelope restarts with every step, so it is not offered.
    {"Length", ids::playLength, Speed::perStep, Group::play, "Length"},
}};
inline constexpr int numDestinations = static_cast<int>(destinations.size());
inline constexpr int maxDestination = 255; // parameter range; room to append

namespace destination
{
inline constexpr int none = 0, cutoff = 1, pitch = 2, oscMix = 3, width = 4, volume = 5;
inline constexpr int playLength = 51; // v1.6
} // namespace destination

inline const Destination& destinationAt(int index) noexcept
{
    return destinations[static_cast<std::size_t>(index >= 0 && index < numDestinations ? index : 0)];
}

} // namespace elementary::modulation
