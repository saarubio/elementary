#pragma once

#include "dsp/EngineSettings.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace elementary
{

// Looks every parameter up once, then copies their current values into
// EngineSettings on each audio block (lock-free atomic reads only).
class ParameterSnapshot
{
public:
    explicit ParameterSnapshot(juce::AudioProcessorValueTreeState& parameters);

    void read(dsp::EngineSettings& settings) const noexcept;

private:
    using Value = const std::atomic<float>*;

    struct OscillatorValues
    {
        Value wave, octave, semi, fine, level;
    };
    struct LfoValues
    {
        Value shape, rate, depth, target;
    };

    Value gain;
    Value cutoff, resonance, envAmount, attack, decay, sustain, release;
    OscillatorValues osc1, osc2;
    Value unison, detune, width;
    Value subWave, subOctave, subLevel, noiseType, noiseLevel, noiseHighPass;
    Value filterType, filterDrive, keyTrack, accent, filterAttack, filterDecay, filterSustain, filterRelease;
    Value modAttack, modDecay, modAmount, modTarget;
    Value voiceMode, glide, polyphony, bendRange;
    std::array<LfoValues, 3> lfos;
    Value driveType, driveAmount, chorusRate, chorusDepth, chorusMix, delayTime, delayFeedback, delayMix;
    Value reverbSize, reverbDamping, reverbPreDelay, reverbMix, eqLow, eqMid, eqHigh, mobile;
};

} // namespace elementary
