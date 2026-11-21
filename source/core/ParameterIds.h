#pragma once

// Every automatable parameter's ID lives here and nowhere else.
//
// DAW CONTRACT: Cubase stores these strings in projects and automation lanes.
// Once a version has been used in a real track (from v1.0 on):
//   - never rename or remove an ID,
//   - never change its range, skew or default,
//   - only append new IDs, each with the version it was introduced in.
// See docs/DAW_COMPATIBILITY.md.

namespace elementary::ids
{

// Version hint passed to juce::ParameterID. Bump it only for parameters
// introduced in a later release; existing parameters keep the hint they shipped with.
inline constexpr int introducedIn_0_1 = 1;

// Master
inline constexpr const char* masterGain = "master.gain";

// Shape strip: filter
inline constexpr const char* shapeCutoff = "shape.cutoff";
inline constexpr const char* shapeResonance = "shape.resonance";

// Shape strip: amp envelope
inline constexpr const char* shapeAttack = "shape.attack";
inline constexpr const char* shapeDecay = "shape.decay";
inline constexpr const char* shapeSustain = "shape.sustain";
inline constexpr const char* shapeRelease = "shape.release";

} // namespace elementary::ids
