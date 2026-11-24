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

    void read(dsp::EngineSettings& settings, double bpm) const noexcept;

    factors::Inputs factorInputs(double bpm) const noexcept;
    bool isLinked(factors::Linkable linkable) const noexcept;

private:
    void applyFactors(dsp::EngineSettings& settings, double bpm) const noexcept;

    using Value = const std::atomic<float>*;

    struct OscillatorValues
    {
        Value wave, octave, semi, fine, level, unison, detune, width, phaseReset, phase, phaseRandom;
    };
    struct LfoValues
    {
        Value shape, rate, depth, target, retrigger, phase, unipolar;
    };

    Value gain;
    Value cutoff, resonance, envAmount, attack, decay, sustain, release;
    OscillatorValues osc1, osc2;
    Value subWave, subOctave, subLevel, noiseType, noiseLevel, noiseHighPass;
    Value filterType, filterDrive, keyTrack, accent, filterAttack, filterDecay, filterSustain, filterRelease;
    Value modAttack, modDecay, modAmount, modTarget;
    Value voiceMode, glide, polyphony, bendRange;
    std::array<LfoValues, 3> lfos;
    Value driveType, driveAmount, chorusRate, chorusDepth, chorusMix, delayTime, delayFeedback, delayMix;
    Value reverbSize, reverbDamping, reverbPreDelay, reverbMix, eqLow, eqMid, eqHigh, mobile;
    Value element, genre;
    std::array<Value, factors::numFactors> factorValues;
    std::array<Value, factors::numLinkables> linkValues;
    Value playPattern, playLatch, playLength, playSwing, duck;
    Value gateOn, gateSteps, gateRate, gateDepth, gateAttack, gateRelease, gateSwing, gateMix;
    std::array<Value, 64> gateLevels;
    Value delayPingPong, spaceDuck, arpOctaves, lowMono, duckOffset, filterCurve;
};

} // namespace elementary
