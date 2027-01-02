#pragma once

// Every automatable parameter's ID lives here and nowhere else.
//
// Cubase stores these strings in projects and automation lanes. Until v2.0 they may change freely
// (Saar, 2026-12-14: no effort for backward compatibility at this stage); from v2.0 the DAW
// contract applies: never rename or remove an ID, never change a range or a menu's order, only
// append. See docs/DAW_COMPATIBILITY.md.

namespace elementary::ids
{

// Version hints passed to juce::ParameterID: the release a parameter first shipped in.
inline constexpr int introducedIn_0_1 = 1;
inline constexpr int introducedIn_0_2 = 2;
inline constexpr int introducedIn_0_3 = 3;
inline constexpr int introducedIn_0_4 = 4;
inline constexpr int introducedIn_0_6 = 6;
inline constexpr int introducedIn_0_7 = 7;
inline constexpr int introducedIn_0_9 = 9;
inline constexpr int introducedIn_0_10 = 10;
inline constexpr int introducedIn_0_11 = 11;
inline constexpr int introducedIn_1_1 = 101;
inline constexpr int introducedIn_1_2 = 102;
inline constexpr int introducedIn_1_3 = 103;
inline constexpr int introducedIn_1_3_2 = 104; // hints only need to rise
inline constexpr int introducedIn_1_4 = 105;
inline constexpr int introducedIn_1_4_1 = 106;
inline constexpr int introducedIn_1_5 = 107;
inline constexpr int introducedIn_1_6 = 108;
inline constexpr int introducedIn_1_7 = 109;
inline constexpr int introducedIn_1_9 = 110;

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
inline constexpr const char* osc1Detune = "osc1.detune";
inline constexpr const char* osc1Width = "osc1.width";

// Oscillator 2
inline constexpr const char* osc2Wave = "osc2.wave";
inline constexpr const char* osc2Octave = "osc2.octave";
inline constexpr const char* osc2Semi = "osc2.semi";
inline constexpr const char* osc2Fine = "osc2.fine";
inline constexpr const char* osc2Level = "osc2.level";
inline constexpr const char* osc2Detune = "osc2.detune"; // v0.3
inline constexpr const char* osc2Width = "osc2.width";   // v0.3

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
inline constexpr const char* factor[numFactors] = {"factor.1", "factor.2", "factor.3", "factor.4",
                                                   "factor.5"};

// Link switches (v0.3): one per Factor-driven parameter, "<parameter id>.linked".
// On = the Factors drive that parameter and its own value is ignored; off = manual.
// The list and its order live in core/FactorModel.h.

// Play strip (v0.4): one pattern menu covers SEQ and ARP, so only one can run.
inline constexpr const char* playPattern = "play.pattern";
inline constexpr const char* playLatch = "play.latch";
inline constexpr const char* playLength = "play.length";
inline constexpr const char* playSwing = "play.swing";
inline constexpr const char* duckAmount = "duck.amount";
inline constexpr const char* internalTempo = "global.tempo"; // used only when the host gives no tempo

// Trance gate (v0.4)
inline constexpr const char* gateOn = "gate.on";
inline constexpr const char* gateSteps = "gate.steps";
inline constexpr const char* gateRate = "gate.rate";
inline constexpr const char* gateDepth = "gate.depth";
inline constexpr const char* gateSwing = "gate.swing";
inline constexpr const char* gateMix = "gate.mix";
inline constexpr int numGateSteps = 64;
inline constexpr const char* gateStep[numGateSteps] = {
    "gate.step.1",  "gate.step.2",  "gate.step.3",  "gate.step.4",  "gate.step.5",  "gate.step.6",
    "gate.step.7",  "gate.step.8",  "gate.step.9",  "gate.step.10", "gate.step.11", "gate.step.12",
    "gate.step.13", "gate.step.14", "gate.step.15", "gate.step.16", "gate.step.17", "gate.step.18",
    "gate.step.19", "gate.step.20", "gate.step.21", "gate.step.22", "gate.step.23", "gate.step.24",
    "gate.step.25", "gate.step.26", "gate.step.27", "gate.step.28", "gate.step.29", "gate.step.30",
    "gate.step.31", "gate.step.32", "gate.step.33", "gate.step.34", "gate.step.35", "gate.step.36",
    "gate.step.37", "gate.step.38", "gate.step.39", "gate.step.40", "gate.step.41", "gate.step.42",
    "gate.step.43", "gate.step.44", "gate.step.45", "gate.step.46", "gate.step.47", "gate.step.48",
    "gate.step.49", "gate.step.50", "gate.step.51", "gate.step.52", "gate.step.53", "gate.step.54",
    "gate.step.55", "gate.step.56", "gate.step.57", "gate.step.58", "gate.step.59", "gate.step.60",
    "gate.step.61", "gate.step.62", "gate.step.63", "gate.step.64"};

// v0.6: delay and reverb rebuilt
inline constexpr const char* delayPingPong = "fx.delay.pingPong";
inline constexpr const char* spaceDuck = "fx.space.duck"; // delay and reverb dip while the dry signal plays

// v0.7: the ARP octave range
inline constexpr const char* arpOctaves = "play.arpOctaves";

// v0.9: phase
inline constexpr const char* osc1PhaseReset = "osc1.phaseReset"; // on: every note starts at osc1.phase
inline constexpr const char* osc1Phase = "osc1.phase";           // degrees
inline constexpr const char* osc2PhaseReset = "osc2.phaseReset";
inline constexpr const char* osc2Phase = "osc2.phase";
inline constexpr const char* lfoRetrigger[numLfos] = {"lfo1.retrigger", "lfo2.retrigger", "lfo3.retrigger"};
inline constexpr const char* lfoPhase[numLfos] = {"lfo1.phase", "lfo2.phase", "lfo3.phase"};
inline constexpr const char* lowMono = "fx.lowMono";     // Hz, 0 = off
inline constexpr const char* duckOffset = "duck.offset"; // ms

// v0.10: random start phase, spread around osc.phase (0..1 = up to half a cycle either way)
inline constexpr const char* osc1PhaseRandom = "osc1.phaseRandom";
inline constexpr const char* osc2PhaseRandom = "osc2.phaseRandom";

// v0.11: filter envelope curve, LFO polarity
inline constexpr const char* filterEnvCurve = "filterEnv.curve";
inline constexpr const char* lfoUnipolar[numLfos] = {"lfo1.unipolar", "lfo2.unipolar", "lfo3.unipolar"};

// v1.1: modulation everywhere (core/ModRouting.h). Four modulator slots, each off, an LFO or
// an envelope. Slots 1-3 use the LFO parameters above; slot 4 has its own. Eight routes.
inline constexpr int numModSlots = 4;
inline constexpr const char* modType[numModSlots] = {"mod1.type", "mod2.type", "mod3.type", "mod4.type"};
inline constexpr const char* lfo4Shape = "lfo4.shape";
inline constexpr const char* lfo4Rate = "lfo4.rate";
inline constexpr const char* lfo4Retrigger = "lfo4.retrigger";
inline constexpr const char* lfo4Phase = "lfo4.phase";
inline constexpr const char* lfo4Unipolar = "lfo4.unipolar";
inline constexpr const char* modEnvelopeAttack[numModSlots] = {"mod1.attack", "mod2.attack", "mod3.attack",
                                                               "mod4.attack"};
inline constexpr const char* modEnvelopeDecay[numModSlots] = {"mod1.decay", "mod2.decay", "mod3.decay",
                                                              "mod4.decay"};
inline constexpr const char* modEnvelopeSustain[numModSlots] = {"mod1.sustain", "mod2.sustain",
                                                                "mod3.sustain", "mod4.sustain"};
inline constexpr const char* modEnvelopeRelease[numModSlots] = {"mod1.release", "mod2.release",
                                                                "mod3.release", "mod4.release"};
inline constexpr int numRoutes = 8;
inline constexpr const char* routeSource[numRoutes] = {"route1.source", "route2.source", "route3.source",
                                                       "route4.source", "route5.source", "route6.source",
                                                       "route7.source", "route8.source"};
inline constexpr const char* routeTarget[numRoutes] = {"route1.target", "route2.target", "route3.target",
                                                       "route4.target", "route5.target", "route6.target",
                                                       "route7.target", "route8.target"};
inline constexpr const char* routeDepth[numRoutes] = {"route1.depth", "route2.depth", "route3.depth",
                                                      "route4.depth", "route5.depth", "route6.depth",
                                                      "route7.depth", "route8.depth"};

// v1.1 (rc.2): how slowly each route follows its modulator, ms (0 = at once).
inline constexpr const char* routeSmooth[numRoutes] = {"route1.smooth", "route2.smooth", "route3.smooth",
                                                       "route4.smooth", "route5.smooth", "route6.smooth",
                                                       "route7.smooth", "route8.smooth"};

// v1.2: the drive's Boost: extra pre-gain with a mid focus, the Tube Screamer move (0 = off)
inline constexpr const char* driveBoost = "fx.drive.boost";
// v1.2.0-rc.3: Tone or Isolator (choices::EqMode).
inline constexpr const char* eqMode = "fx.eq.mode";
// v1.2.0-rc.4: the Distortion unit, after the Drive. Mix 0 (the default) is a true bypass.
inline constexpr const char* distType = "fx.dist.type";
inline constexpr const char* distDrive = "fx.dist.drive";
inline constexpr const char* distTone = "fx.dist.tone";
inline constexpr const char* distMix = "fx.dist.mix";

// v1.3: the unison, 1 to 10 voices (Supersaw: always seven). The Unison knob on the Synth page.
inline constexpr const char* osc1Voices = "osc1.voices";
inline constexpr const char* osc2Voices = "osc2.voices";

// v1.4 (Lead): delayed vibrato, per voice. It starts Delay ms into each note and fades in over
// about half as long again, the way a singer or a lead player holds a note. Depth 0 = off.
inline constexpr const char* vibratoDepth = "voice.vibrato.depth";
inline constexpr const char* vibratoRate = "voice.vibrato.rate";
inline constexpr const char* vibratoDelay = "voice.vibrato.delay";

// v1.4.1: each modulator's bypass (on = its targets go back to where their knobs stand, the
// modulator and its connections stay set up). Off by default.
inline constexpr const char* modBypass[numModSlots] = {"mod1.bypass", "mod2.bypass", "mod3.bypass",
                                                       "mod4.bypass"};

// v1.5 (Pad): the divine-pad units. Each default is a true bypass.
inline constexpr const char* chorusMode = "fx.chorus.mode";       // Chorus (default) or Ensemble
inline constexpr const char* vowelPosition = "fx.vowel.position"; // oo, oh, ah, eh, ee (0..1)
inline constexpr const char* vowelMix = "fx.vowel.mix";           // 0 = off
inline constexpr const char* reverbShimmer = "fx.reverb.shimmer"; // 0 = off
inline constexpr const char* lowCut = "fx.lowCut";                // Hz, 0 = off
// v1.5.0-rc.2: Pad's Movement is a looping sweep; this is its cycle (1, 2, 4 or 8 bars).
inline constexpr const char* padSweepLength = "pad.sweep.length";
// v1.5.0-rc.2: the trance gate is an envelope (Kilohearts style): each step that plays (or a run
// of tied steps) is an ADSR in milliseconds.
inline constexpr const char* gateEnvAttack = "gate.env.attack";
inline constexpr const char* gateEnvDecay = "gate.env.decay";
inline constexpr const char* gateEnvSustain = "gate.env.sustain";
inline constexpr const char* gateEnvRelease = "gate.env.release";
// On: this step continues the one before it (no new attack).
inline constexpr const char* gateTie[numGateSteps] = {
    "gate.tie.1",  "gate.tie.2",  "gate.tie.3",  "gate.tie.4",  "gate.tie.5",  "gate.tie.6",  "gate.tie.7",
    "gate.tie.8",  "gate.tie.9",  "gate.tie.10", "gate.tie.11", "gate.tie.12", "gate.tie.13", "gate.tie.14",
    "gate.tie.15", "gate.tie.16", "gate.tie.17", "gate.tie.18", "gate.tie.19", "gate.tie.20", "gate.tie.21",
    "gate.tie.22", "gate.tie.23", "gate.tie.24", "gate.tie.25", "gate.tie.26", "gate.tie.27", "gate.tie.28",
    "gate.tie.29", "gate.tie.30", "gate.tie.31", "gate.tie.32", "gate.tie.33", "gate.tie.34", "gate.tie.35",
    "gate.tie.36", "gate.tie.37", "gate.tie.38", "gate.tie.39", "gate.tie.40", "gate.tie.41", "gate.tie.42",
    "gate.tie.43", "gate.tie.44", "gate.tie.45", "gate.tie.46", "gate.tie.47", "gate.tie.48", "gate.tie.49",
    "gate.tie.50", "gate.tie.51", "gate.tie.52", "gate.tie.53", "gate.tie.54", "gate.tie.55", "gate.tie.56",
    "gate.tie.57", "gate.tie.58", "gate.tie.59", "gate.tie.60", "gate.tie.61", "gate.tie.62", "gate.tie.63",
    "gate.tie.64"};

// Every LFO setting by slot (slot 4 has its own IDs).
inline const char* slotLfoShape(int slot)
{
    return slot < numLfos ? lfoShape[slot] : lfo4Shape;
}
inline const char* slotLfoRate(int slot)
{
    return slot < numLfos ? lfoRate[slot] : lfo4Rate;
}
inline const char* slotLfoRetrigger(int slot)
{
    return slot < numLfos ? lfoRetrigger[slot] : lfo4Retrigger;
}
inline const char* slotLfoPhase(int slot)
{
    return slot < numLfos ? lfoPhase[slot] : lfo4Phase;
}
inline const char* slotLfoUnipolar(int slot)
{
    return slot < numLfos ? lfoUnipolar[slot] : lfo4Unipolar;
}

// v1.6: an envelope's NOTE switch (on: each note has its own envelope on the per-sample
// targets), and whether the sub goes through the filter (off: it joins after it, solid lows
// while the filter sweeps the oscillators).
inline constexpr const char* modPerNote[numModSlots] = {"mod1.perNote", "mod2.perNote", "mod3.perNote",
                                                        "mod4.perNote"};
inline constexpr const char* subFilter = "sub.filter";

// Keep the Shape choice count stable for normalized host automation.
inline constexpr const char* lfoFlow[numModSlots] = {"mod1.flow", "mod2.flow", "mod3.flow", "mod4.flow"};

// v1.7: the Kick (Bassline and Acid). It plays on every beat while a pattern plays, on output 2
// when that output is on in the host, else mixed into output 1.
// v1.8: kick.on is gone (an instance on the Kick element always plays its kick).
inline constexpr const char* kickSource = "kick.source"; // Beat (every beat) or MIDI (one per note)
inline constexpr const char* kickTune = "kick.tune";     // E1..E2: the note its tail lands on
inline constexpr const char* kickLevel = "kick.level";   // dB
// rc.3 (rebuilt from Saar's kicks): the pitch (snap and sweep), the amp (hold and fade), the
// click and the tone.
inline constexpr const char* kickSnap = "kick.snap";               // semitones above the sweep
inline constexpr const char* kickSnapTime = "kick.snapTime";       // ms
inline constexpr const char* kickSweep = "kick.sweep";             // semitones above the note
inline constexpr const char* kickSweepTime = "kick.sweepTime";     // ms
inline constexpr const char* kickCurve = "kick.curve";             // % (0 bends early, 100 a straight line)
inline constexpr const char* kickHold = "kick.hold";               // ms
inline constexpr const char* kickFade = "kick.fade";               // ms
inline constexpr const char* kickFadeShape = "kick.fadeShape";     // 0.3..6
inline constexpr const char* kickClick = "kick.click";             // dB, -60 = off
inline constexpr const char* kickClickTone = "kick.clickTone";     // Hz
inline constexpr const char* kickClickLength = "kick.clickLength"; // ms
inline constexpr const char* kickSub = "kick.sub";                 // dB
inline constexpr const char* kickWarmth = "kick.warmth";           // %
inline constexpr const char* kickDrive = "kick.drive";             // %
// v1.8, Bassline and Acid: the bass's lows dip on every beat, shaped like a kick of Length ms
// (rc.4's duck, now without a kick in the same instance).
inline constexpr const char* kickDuck = "duck.depth";    // %
inline constexpr const char* kickSplit = "duck.split";   // Hz: below it the bass dips
inline constexpr const char* kickGap = "duck.gap";       // ms: the lows back this long after the dip
inline constexpr const char* duckLength = "duck.length"; // ms: the kick the dip makes room for
// rc.7, the tighter bass.
inline constexpr const char* fxSplit = "fx.split";   // Hz, 0 = off: below it no effects
inline constexpr const char* playRoll = "play.roll"; // the three 16ths after each beat rise
inline constexpr const char* envSync = "env.sync";   // decays scale with the tempo (145 BPM = as set)     //
                                                     // ms: the bass's lows back this long after the kick

} // namespace elementary::ids
