#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

// Menu parameters: the enum order is the saved value. Until v2.0 lists may change freely (see
// docs/DAW_COMPATIBILITY.md); from v2.0 they only ever grow at the end.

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
    triangle,
    saw // v1.7.0-rc.13 (Saar)
};
inline const juce::StringArray subWaveNames{"Sine", "Square", "Triangle", "Saw"};
// Maps a sub-oscillator wave to the matching oscillator shape.
inline OscWave toOscWave(SubWave wave) noexcept
{
    switch (wave)
    {
    case SubWave::square:
        return OscWave::square;
    case SubWave::triangle:
        return OscWave::triangle;
    case SubWave::saw:
        return OscWave::saw;
    case SubWave::sine:
        break;
    }
    return OscWave::sine;
}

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

struct TempoDivision
{
    const char* name;
    double beats; // length in quarter notes
};

inline constexpr std::array<TempoDivision, 15> lfoRates{{{"16 bars", 64.0},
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

inline constexpr std::array<TempoDivision, 9> delayTimes{{{"1/32", 0.125},
                                                          {"1/16", 0.25},
                                                          {"1/8T", 1.0 / 3.0},
                                                          {"1/8", 0.5},
                                                          {"1/8.", 0.75},
                                                          {"1/4", 1.0},
                                                          {"1/4.", 1.5},
                                                          {"1/2", 2.0},
                                                          {"1/1", 4.0}}};

enum class DriveType
{
    tube,
    tape,
    fold
};
inline const juce::StringArray driveTypeNames{"Tube", "Tape", "Fold"};

// Tone: three overlapping bands (low shelf, bell, high shelf). Isolator: three bands that split the
// sound with no gaps; a band fully down is silent, DJ style.
enum class EqMode
{
    tone,
    isolator
};
inline const juce::StringArray eqModeNames{"Tone", "Isolator"};

// The chorus's character: Chorus (a classic two-voice chorus) or Ensemble (the string machine's
// three-line ensemble, dsp/PadEffects.h).
enum class ChorusMode
{
    chorus,
    ensemble
};
inline const juce::StringArray chorusModeNames{"Chorus", "Ensemble"};

// Pad's Movement cycle.
inline const juce::StringArray sweepLengthNames{"1 bar", "2 bars", "4 bars", "8 bars"};
inline constexpr std::array<double, 4> sweepLengthBars{1.0, 2.0, 4.0, 8.0};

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

// The Distortion unit's styles.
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
    pad,
    kick // v1.8 (Saar: the kick as an element of its own, one instrument per track)
};
inline const juce::StringArray elementNames{"Bassline", "Acid", "Lead", "Pad", "Kick"};
// v1.8: what plays the kick. rc.3: SEQ, its own pattern (started by a key, latched or held).
inline const juce::StringArray kickSourceNames{"Beat", "MIDI", "SEQ"};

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
                                                "ARP A", "ARP B", "ARP C", "ARP Plain"};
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
juce::StringArray namesOf(const std::array<TempoDivision, N>& divisions)
{
    juce::StringArray names;
    for (const auto& division : divisions)
        names.add(division.name);
    return names;
}

// v1.7: the Kick's key, the note its tail lands on (the usable psy range, E1 to E2).
inline const juce::StringArray kickNoteNames{"E1", "F1", "F#1", "G1", "G#1", "A1", "A#1",
                                             "B1", "C2", "C#2", "D2", "D#2", "E2"};
inline float kickNoteHz(int index) noexcept
{
    return 41.203445f * std::exp2(static_cast<float>(index) / 12.0f);
}

} // namespace elementary::choices
