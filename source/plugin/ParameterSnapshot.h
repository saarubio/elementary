#pragma once

#include "core/FactorModel.h"
#include "dsp/EngineSettings.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace elementary
{

// Looks every parameter up once, then copies their current values into
// EngineSettings on each audio block (lock-free atomic reads only).
//
// read() applies the Factors: a Linked parameter takes its value from the Factor
// model, an unlinked one keeps the user's value. The same call serves the audio
// thread and the UI, so the knobs always show what is heard.
class ParameterSnapshot
{
public:
    explicit ParameterSnapshot(juce::AudioProcessorValueTreeState& parameters);
    // v1.8.0-rc.2, Jam: the values come from elsewhere (another element's kept sound).
    using Lookup = std::function<const std::atomic<float>*(const juce::String& id)>;
    explicit ParameterSnapshot(const Lookup& lookup);

    void read(dsp::EngineSettings& settings, double bpm, double ppq = 0.0) const noexcept;

    factors::Inputs factorInputs(double bpm, double ppq = 0.0) const noexcept;
    bool isLinked(factors::Linkable linkable) const noexcept; // the switch alone
    // Linked and driven by the current element's Factors (v1.2): only then do they set it.
    bool isFactorDriven(factors::Linkable linkable) const noexcept;

private:
    void applyFactors(dsp::EngineSettings& settings, double bpm, double ppq) const noexcept;

    using Value = const std::atomic<float>*;

    struct OscillatorValues
    {
        Value wave, octave, semi, fine, level, detune, width, phaseReset, phase, phaseRandom, voices;
    };
    struct ModulatorValues
    {
        Value type, shape, rate, retrigger, phase, unipolar, attack, decay, sustain, release, bypass, perNote,
            flow;
    };
    struct RouteValues
    {
        Value source, target, depth, smooth;
    };

    Value gain;
    Value cutoff, resonance, envAmount, attack, decay, sustain, release;
    OscillatorValues osc1, osc2;
    Value kickSource, duckLength, kickTune, kickLevel, kickSnap, kickSnapTime, kickSweep, kickSweepTime,
        kickCurve, kickHold, kickFade, kickFadeShape, kickClick, kickClickTone, kickClickLength, kickSub,
        kickWarmth, kickDrive, kickDuck, kickSplit, kickGap; // v1.7
    Value subWave, subOctave, subLevel, subFilter, noiseType, noiseLevel, noiseHighPass;
    Value filterType, filterDrive, keyTrack, accent, filterAttack, filterDecay, filterSustain, filterRelease;
    Value modAttack, modDecay, modAmount, modTarget;
    Value voiceMode, glide, polyphony, bendRange;
    Value vibratoDepth, vibratoRate, vibratoDelay; // v1.4
    std::array<ModulatorValues, modulation::numModulators> modulators;
    std::array<RouteValues, modulation::numRoutes> routes;
    Value driveBoost;
    Value distType, distDrive, distTone, distMix; // v1.2.0-rc.4
    Value driveType, driveAmount, chorusRate, chorusDepth, chorusMix, delayTime, delayFeedback, delayMix;
    Value reverbSize, reverbDamping, reverbPreDelay, reverbMix, eqLow, eqMid, eqHigh, eqMode, mobile;
    Value element, genre;
    std::array<Value, factors::numFactors> factorValues;
    std::array<Value, factors::numLinkables> linkValues;
    Value playPattern, playLatch, playLength, playSwing, duck;
    Value gateOn, gateSteps, gateRate, gateDepth, gateSwing, gateMix;
    std::array<Value, 64> gateLevels;
    Value delayPingPong, spaceDuck, arpOctaves, lowMono, duckOffset, filterCurve;
    Value fxSplit, playRoll, envSync;                                                  // v1.7.0-rc.7
    Value chorusMode, vowelPosition, vowelMix, reverbShimmer, lowCut;                  // v1.5
    Value padSweepLength, gateEnvAttack, gateEnvDecay, gateEnvSustain, gateEnvRelease; // rc.2
    std::array<Value, 64> gateTies;
};

} // namespace elementary
