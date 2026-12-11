#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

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

// v1.5.1: the full lists behind lfoN.syncRate and fx.delay.syncTime (item 0 of those menus is
// "Classic", then these). The old lists sit inside them: old item i is full item i + 2 (LFO), i + 1
// (delay).
inline constexpr std::array<TempoDivision, 15> lfoRatesFull{{{"16 bars", 64.0},
                                                             {"8 bars", 32.0},
                                                             {"4 bars", 16.0},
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
inline constexpr int lfoRatesFullOffset = 2;
inline constexpr std::array<TempoDivision, 9> delayTimesFull{{{"1/32", 0.125},
                                                              {"1/16", 0.25},
                                                              {"1/8T", 1.0 / 3.0},
                                                              {"1/8", 0.5},
                                                              {"1/8.", 0.75},
                                                              {"1/4", 1.0},
                                                              {"1/4.", 1.5},
                                                              {"1/2", 2.0},
                                                              {"1/1", 4.0}}};
inline constexpr int delayTimesFullOffset = 1;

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

enum class EqMode
{
    classic,
    isolator
};
inline const juce::StringArray eqModeNames{"Classic", "Isolator"}; // append only

// v1.3.2: how delay and reverb Mix work. Send (every older project): the dry stays at full level
// and Mix adds the effect. Blend: a dry/wet crossfade as in most synths, delay into reverb.
enum class SpaceMix
{
    send,
    blend
};
inline const juce::StringArray spaceMixNames{"Send", "Blend"}; // append only

// v1.5: the chorus's character. Classic (every older project): the chorus as before. Ensemble:
// the string machine's three-line ensemble (dsp/PadEffects.h).
enum class ChorusMode
{
    classic,
    ensemble
};
inline const juce::StringArray chorusModeNames{"Classic", "Ensemble"}; // append only

// v1.5.0-rc.2: Pad's Movement cycle, and the trance gate's mode.
inline const juce::StringArray sweepLengthNames{"1 bar", "2 bars", "4 bars", "8 bars"}; // append only
inline constexpr std::array<double, 4> sweepLengthBars{1.0, 2.0, 4.0, 8.0};
enum class GateMode
{
    classic,
    adsr
};
inline const juce::StringArray gateModeNames{"Classic", "ADSR"}; // append only

// v1.5: the Vowel knob's text: the nearest sung vowel, or the two it sits between.
inline juce::String vowelName(float position)
{
    static const char* names[] = {"oo", "oh", "ah", "eh", "ee"};
    const float x = juce::jlimit(0.0f, 1.0f, position) * 4.0f;
    const int nearest = juce::roundToInt(x);
    if (std::abs(x - static_cast<float>(nearest)) < 0.2f)
        return names[nearest];
    const int below = juce::jmin(3, static_cast<int>(x));
    return juce::String(names[below]) + "-" + names[below + 1];
}

// v1.2.0-rc.4: the Distortion unit's styles. The list is frozen once released: a choice that
// grows moves every saved automation point (hosts store it normalised).
enum class DistType
{
    overdrive,
    hardClip,
    fuzz,
    tubeAmp,
    rectifier,
    bitcrush
};
inline const juce::StringArray distTypeNames{"Overdrive", "Hard clip", "Fuzz",
                                             "Tube amp",  "Rectify",   "Bitcrush"};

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
    arpC,
    arpPlain // v0.7
};
inline const juce::StringArray playPatternNames{"Off",   "SEQ A", "SEQ B", "SEQ C",
                                                "ARP A", "ARP B", "ARP C", "ARP Plain"}; // append only
inline const juce::StringArray arpOctaveNames{"1 oct", "2 oct", "3 oct"};

enum class GateLevel
{
    off,
    half,
    full
};
inline const juce::StringArray gateLevelNames{"Off", "Half", "Full"};
inline const juce::StringArray gateStepCountNames{"16", "32", "64"}; // "64" appended in v0.6

inline constexpr std::array<TempoDivision, 3> gateRates{{{"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}}};

// The Cutoff knob's travel (v0.11): 20 Hz to 20 kHz with 1 kHz at the middle, as the
// parameter's skew draws it. The filter envelope and LFOs move the cutoff in this space,
// Serum-style, so 100% always reaches the end of the knob from wherever it stands.
namespace cutoffKnob
{
inline constexpr float minHz = 20.0f, maxHz = 20000.0f, centreHz = 1000.0f;

inline float skew() noexcept
{
    static const float value =
        static_cast<float>(std::log(0.5) / std::log((centreHz - minHz) / (maxHz - minHz)));
    return value;
}

inline float toNormal(float hz) noexcept
{
    return std::pow(juce::jlimit(0.0f, 1.0f, (hz - minHz) / (maxHz - minHz)), skew());
}

inline float fromNormal(float normal) noexcept
{
    return minHz + (maxHz - minHz) * std::pow(juce::jlimit(0.0f, 1.0f, normal), 1.0f / skew());
}

// How far a modulation of `amount` (-1..1) at `level` (0..1) moves the knob from `knob`:
// a share of the travel left above it (positive) or below it (negative).
inline float offset(float knob, float amount, float level, float ceiling = 1.0f) noexcept
{
    return level * amount * (amount >= 0.0f ? juce::jmax(0.0f, ceiling - knob) : knob);
}

// How far up sweeps may take the cutoff (v1.2). Bassline: the whole knob. Acid: about 6 kHz, the
// range where a 303 squelches (Acid V calls its version Cutoff Range); higher it only thins out.
inline float sweepCeiling(Element element) noexcept
{
    static const float acid = toNormal(6000.0f);
    return element == Element::acid ? acid : 1.0f;
}
} // namespace cutoffKnob

// Key tracking is measured from C2 (v0.11), the middle of a bassline: notes there hear
// exactly the cutoff shown, higher notes open up.
inline constexpr int keyTrackCentreNote = 36;

// Reverb Size 0..1 as a decay time (to -60 dB) in seconds: 0.4 s to 8 s.
inline float reverbSeconds(float size) noexcept
{
    return 0.4f * std::pow(20.0f, juce::jlimit(0.0f, 1.0f, size));
}

template <size_t N>
juce::StringArray namesOf(const std::array<TempoDivision, N>& divisions, const char* first = nullptr)
{
    juce::StringArray names;
    if (first != nullptr)
        names.add(first);
    for (const auto& division : divisions)
        names.add(division.name);
    return names;
}

} // namespace elementary::choices
