#pragma once

#include <juce_core/juce_core.h>

#include <array>

// Menu parameters: the enum order IS the saved value, so items are only ever
// appended at the end (see docs/DAW_COMPATIBILITY.md).

namespace elementary::choices
{

enum class OscWave
{
    saw,
    square,
    triangle,
    sine,
    supersaw
};
inline const juce::StringArray oscWaveNames{"Saw", "Square", "Triangle", "Sine", "Supersaw"};

enum class SubWave
{
    sine,
    square,
    triangle
};
inline const juce::StringArray subWaveNames{"Sine", "Square", "Triangle"};
inline const juce::StringArray subOctaveNames{"-1 oct", "-2 oct"};

enum class NoiseType
{
    white,
    pink
};
inline const juce::StringArray noiseTypeNames{"White", "Pink"};

enum class FilterType
{
    ladder24,
    diode18,
    svfLowPass,
    svfBandPass,
    svfHighPass
};
inline const juce::StringArray filterTypeNames{"Ladder 24", "Diode 18", "SVF LP", "SVF BP", "SVF HP"};

enum class ModEnvTarget
{
    pitch,
    cutoff,
    oscMix,
    noise
};
inline const juce::StringArray modEnvTargetNames{"Pitch", "Cutoff", "Osc mix", "Noise"};

enum class VoiceMode
{
    poly,
    mono,
    legato
};
inline const juce::StringArray voiceModeNames{"Poly", "Mono", "Legato"};

enum class LfoShape
{
    sine,
    triangle,
    sawUp,
    sawDown,
    square,
    sampleAndHold
};
inline const juce::StringArray lfoShapeNames{"Sine", "Triangle", "Saw up", "Saw down", "Square", "S&H"};

enum class LfoTarget
{
    cutoff,
    pitch,
    oscMix,
    width,
    volume
};
inline const juce::StringArray lfoTargetNames{"Cutoff", "Pitch", "Osc mix", "Width", "Volume"};

struct TempoDivision
{
    const char* name;
    double beats; // length in quarter notes
};

inline constexpr std::array<TempoDivision, 13> lfoRates{{{"4 bars", 16.0},
                                                         {"2 bars", 8.0},
                                                         {"1 bar", 4.0},
                                                         {"1/2", 2.0},
                                                         {"1/4.", 1.5},
                                                         {"1/4", 1.0},
                                                         {"1/4T", 2.0 / 3.0},
                                                         {"1/8.", 0.75},
                                                         {"1/8", 0.5},
                                                         {"1/8T", 1.0 / 3.0},
                                                         {"1/16", 0.25},
                                                         {"1/16T", 1.0 / 6.0},
                                                         {"1/32", 0.125}}};

inline constexpr std::array<TempoDivision, 7> delayTimes{{{"1/16", 0.25},
                                                          {"1/8T", 1.0 / 3.0},
                                                          {"1/8", 0.5},
                                                          {"1/8.", 0.75},
                                                          {"1/4", 1.0},
                                                          {"1/4.", 1.5},
                                                          {"1/2", 2.0}}};

enum class DriveType
{
    tube,
    tape,
    fold
};
inline const juce::StringArray driveTypeNames{"Tube", "Tape", "Fold"};

enum class Element
{
    bassline,
    acid,
    lead,
    pad
};
inline const juce::StringArray elementNames{"Bassline", "Acid", "Lead", "Pad"};

enum class Genre
{
    goa,
    melodicTechno,
    trance
};
inline const juce::StringArray genreNames{"Goa / retro psy", "Melodic techno", "Trance"};

// Play strip: Off, three SEQ patterns, three ARP patterns (per element and genre).
enum class PlayPattern
{
    off,
    seqA,
    seqB,
    seqC,
    arpA,
    arpB,
    arpC
};
inline const juce::StringArray playPatternNames{"Off", "SEQ A", "SEQ B", "SEQ C", "ARP A", "ARP B", "ARP C"};

enum class GateLevel
{
    off,
    half,
    full
};
inline const juce::StringArray gateLevelNames{"Off", "Half", "Full"};
inline const juce::StringArray gateStepCountNames{"16", "32"};

inline constexpr std::array<TempoDivision, 3> gateRates{{{"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}}};

template <size_t N>
juce::StringArray namesOf(const std::array<TempoDivision, N>& divisions)
{
    juce::StringArray names;
    for (const auto& division : divisions)
        names.add(division.name);
    return names;
}

} // namespace elementary::choices
