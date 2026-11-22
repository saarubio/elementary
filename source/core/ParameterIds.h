#pragma once

// Every automatable parameter's ID lives here and nowhere else.
//
// DAW CONTRACT: Cubase stores these strings in projects and automation lanes.
// Once a version has been used in a real track (from v1.0 on):
//   - never rename or remove an ID,
//   - never change its range, skew, default or (for menus) the order of its items,
//   - only append new IDs, and new menu items at the end of a list.
// See docs/DAW_COMPATIBILITY.md.

namespace elementary::ids
{

// Version hints passed to juce::ParameterID: the release a parameter first shipped in.
inline constexpr int introducedIn_0_1 = 1;
inline constexpr int introducedIn_0_2 = 2;
inline constexpr int introducedIn_0_3 = 3;

// Master (v0.1)
inline constexpr const char* masterGain = "master.gain";

// Shape strip (v0.1, except envAmount)
inline constexpr const char* shapeCutoff = "shape.cutoff";
inline constexpr const char* shapeResonance = "shape.resonance";
inline constexpr const char* shapeAttack = "shape.attack";
inline constexpr const char* shapeDecay = "shape.decay";
inline constexpr const char* shapeSustain = "shape.sustain";
inline constexpr const char* shapeRelease = "shape.release";
inline constexpr const char* shapeEnvAmount = "shape.envAmount";

// Oscillator 1
inline constexpr const char* osc1Wave = "osc1.wave";
inline constexpr const char* osc1Octave = "osc1.octave";
inline constexpr const char* osc1Semi = "osc1.semi";
inline constexpr const char* osc1Fine = "osc1.fine";
inline constexpr const char* osc1Level = "osc1.level";
inline constexpr const char* osc1Unison = "osc1.unison";
inline constexpr const char* osc1Detune = "osc1.detune";
inline constexpr const char* osc1Width = "osc1.width";

// Oscillator 2
inline constexpr const char* osc2Wave = "osc2.wave";
inline constexpr const char* osc2Octave = "osc2.octave";
inline constexpr const char* osc2Semi = "osc2.semi";
inline constexpr const char* osc2Fine = "osc2.fine";
inline constexpr const char* osc2Level = "osc2.level";
inline constexpr const char* osc2Unison = "osc2.unison";   // v0.3
inline constexpr const char* osc2Detune = "osc2.detune";   // v0.3
inline constexpr const char* osc2Width = "osc2.width";     // v0.3

// Sub and noise
inline constexpr const char* subWave = "sub.wave";
inline constexpr const char* subOctave = "sub.octave";
inline constexpr const char* subLevel = "sub.level";
inline constexpr const char* noiseType = "noise.type";
inline constexpr const char* noiseLevel = "noise.level";
inline constexpr const char* noiseHighPass = "noise.highPass";

// Filter (cutoff, resonance and env amount live in the Shape strip)
inline constexpr const char* filterType = "filter.type";
inline constexpr const char* filterDrive = "filter.drive";
inline constexpr const char* filterKeyTrack = "filter.keyTrack";
inline constexpr const char* filterAccent = "filter.accent";
inline constexpr const char* filterEnvAttack = "filterEnv.attack";
inline constexpr const char* filterEnvDecay = "filterEnv.decay";
inline constexpr const char* filterEnvSustain = "filterEnv.sustain";
inline constexpr const char* filterEnvRelease = "filterEnv.release";

// Mod envelope
inline constexpr const char* modEnvAttack = "modEnv.attack";
inline constexpr const char* modEnvDecay = "modEnv.decay";
inline constexpr const char* modEnvAmount = "modEnv.amount";
inline constexpr const char* modEnvTarget = "modEnv.target";

// Voice
inline constexpr const char* voiceMode = "voice.mode";
inline constexpr const char* voiceGlide = "voice.glide";
inline constexpr const char* voicePolyphony = "voice.polyphony";
inline constexpr const char* voiceBendRange = "voice.bendRange";

// LFOs: lfo1.*, lfo2.*, lfo3.*
inline constexpr int numLfos = 3;
inline constexpr const char* lfoShape[numLfos] = {"lfo1.shape", "lfo2.shape", "lfo3.shape"};
inline constexpr const char* lfoRate[numLfos] = {"lfo1.rate", "lfo2.rate", "lfo3.rate"};
inline constexpr const char* lfoDepth[numLfos] = {"lfo1.depth", "lfo2.depth", "lfo3.depth"};
inline constexpr const char* lfoTarget[numLfos] = {"lfo1.target", "lfo2.target", "lfo3.target"};

// Effects
inline constexpr const char* driveType = "fx.drive.type";
inline constexpr const char* driveAmount = "fx.drive.amount";
inline constexpr const char* chorusRate = "fx.chorus.rate";
inline constexpr const char* chorusDepth = "fx.chorus.depth";
inline constexpr const char* chorusMix = "fx.chorus.mix";
inline constexpr const char* delayTime = "fx.delay.time";
inline constexpr const char* delayFeedback = "fx.delay.feedback";
inline constexpr const char* delayMix = "fx.delay.mix";
inline constexpr const char* reverbSize = "fx.reverb.size";
inline constexpr const char* reverbDamping = "fx.reverb.damping";
inline constexpr const char* reverbPreDelay = "fx.reverb.preDelay";
inline constexpr const char* reverbMix = "fx.reverb.mix";
inline constexpr const char* eqLow = "fx.eq.low";
inline constexpr const char* eqMid = "fx.eq.mid";
inline constexpr const char* eqHigh = "fx.eq.high";
inline constexpr const char* mobileAmount = "fx.mobile.amount";

// Element, genre and the five Factors (v0.3). Factor slots are generic: their
// musical meaning depends on the element (slot 1 is Punch on Bassline).
inline constexpr const char* element = "global.element";
inline constexpr const char* genre = "global.genre";
inline constexpr int numFactors = 5;
inline constexpr const char* factor[numFactors] = {"factor.1", "factor.2", "factor.3", "factor.4", "factor.5"};

// Link switches (v0.3): one per Factor-driven parameter, "<parameter id>.linked".
// On = the Factors drive that parameter and its own value is ignored; off = manual.
// The list and its order live in core/FactorModel.h.

} // namespace elementary::ids
