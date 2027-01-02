#pragma once

#include "core/FactorModel.h"
#include "dsp/Distortion.h"
#include "dsp/Effects.h"
#include "dsp/EngineSettings.h"
#include "dsp/Envelope.h"
#include "dsp/Groove.h"
#include "dsp/Lfo.h"
#include "dsp/PadEffects.h"
#include "dsp/Space.h"
#include "dsp/VoiceManager.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <vector>

namespace elementary::dsp
{

// The whole sound engine. Works in chunks of up to chunkSize samples so it is
// independent of the host's block size, and allocates nothing after prepare().
class Engine
{
public:
    static constexpr int chunkSize = 256;
    // v1.6: the song grid's cell for knob routes, Evolve and the Pad's sweep: 32 samples (0.7 ms at
    // 48 kHz). At 256 a fast LFO on a level stepped audibly (a zipper measured at -69 dB).
    static constexpr int cellSize = 32;

    void prepare(double sampleRate);
    void reset() noexcept;

    // Renders into buffer (mono or stereo), consuming the MIDI in it.
    // v1.7: kicks start where the pattern put them; kickOutput (output 2, when the host has it
    // on) takes them, else they play on the main output with the rest.
    void process(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                 const EngineSettings& settings, const Transport& transport, const KickTriggers& kicks = {},
                 juce::AudioBuffer<float>* kickOutput = nullptr) noexcept;

    // How long the sound can keep ringing after the last note (for the host).
    double tailSeconds(const EngineSettings& settings) const noexcept;

    // The trance gate step playing now (0..31), or -1 when the gate is off. For the UI.
    int gateStep() const noexcept { return gate.step(); }

    // The wheels as the engine last heard them (from the UI or a controller). For the UI.
    float modWheel() const noexcept { return voices.modWheelValue(); }

    // Where the modulators have the sound at the end of the last block (v0.13, for the UI):
    // the newest note's filter envelope (-1 = nothing sounds) and each modulator's value before
    // depth (an LFO -1..1, or 0..1 when unipolar; an envelope 0..1).
    float filterEnvelopeNow() const noexcept { return voices.newestFilterEnvelope(); }
    float modulatorNow(int slot) const noexcept { return modulatorValue[static_cast<size_t>(slot)]; }
    // An LFO's place in its cycle (0..1) at the end of the last block (v1.1.1, the scope).
    float modulatorPhaseNow(int slot) const noexcept { return lfos[static_cast<size_t>(slot)].position(); }

    // The EngineSettings field a knob route moves (nullptr for the five per-sample targets).
    static float* fieldFor(EngineSettings& settings, int destination) noexcept;

    // v1.1: the travel of each knob a route can move (the plugin copies the parameter ranges in
    // once, before playing). A route's depth is a share of this travel.
    void setDestinationRange(int destination, juce::NormalisableRange<float> range) noexcept
    {
        if (destination > 0 && destination < modulation::numDestinations)
            destinationRanges[static_cast<size_t>(destination)] = range;
    }
    float pitchBend() const noexcept { return voices.pitchBendNormalised(); }
    const KickScope& kickScope() const noexcept { return scope; } // rc.2, for the UI

private:
    void computeModulation(int length, double ppqAtChunk, double ppqPerSample, const EngineSettings& settings,
                           const juce::MidiBuffer& midi, int chunkStart) noexcept;
    // Moves the knobs the routes reach every chunk; false when no route does (nothing copied).
    bool applyChunkModulation(int length, double ppqAtChunk, const EngineSettings& settings) noexcept;
    void applySpaceBlend(int length, double delaySeconds, const EngineSettings& settings) noexcept;
    void applyEffects(int length, double bpm, const EngineSettings& settings) noexcept;

    double sampleRate = 44100.0;
    VoiceManager voices;
    std::array<Lfo, modulation::numModulators> lfos;
    std::array<Envelope, modulation::numModulators> envelopes; // one per slot, for the newest note
    int heldNotes = 0;                                         // for the envelopes' release
    double noteStartPpq = 0.0; // where the latest note started, for retriggered LFOs
    float lastVelocity = 0.8f; // v1.6: the newest note's, for a Velocity modulator on a knob
    std::array<float, modulation::numModulators> modulatorValue{};
    std::array<std::vector<float>, modulation::numModulators> modSwing, modRaw; // per sample
    std::array<juce::NormalisableRange<float>, modulation::numDestinations> destinationRanges{};
    EngineSettings chunkSettings;                           // the block's settings with the routes applied
    juce::int64 songSample = 0, expectedSongSample = -1000; // the knob-route grid (v1.1)
    bool newCell = true;
    std::array<float, 2> evolveCell{}; // Acid's Evolve held for the grid cell (octaves)
    float vowelCell = 0.0f;
    float sweepCell = 0.0f; // v1.5.0-rc.2: Pad's Movement sweep, 0..1, held for the cell
    // rc.2 smoothing: where each route has got to, and what it was connected to (a new
    // connection starts where its modulator is, not from an old route's value).
    std::array<float, modulation::numRoutes> routeState{};
    std::array<int, modulation::numRoutes> routeKey{};
    float smoothingCoefficient(float ms, int samples) const noexcept
    {
        if (ms < 0.5f)
            return 1.0f;
        return 1.0f - std::exp(-static_cast<float>(samples) / (ms * 0.001f * static_cast<float>(sampleRate)));
    }
    TranceGate gate;
    Duck duck;
    Roll roll;         // v1.7.0-rc.7
    BandSplit fxSplit; // v1.7.0-rc.7
    std::vector<float> fxLowLeft, fxLowRight, fxTopLeft, fxTopRight;
    KickVoice kick;        // v1.7
    KickDucker kickDucker; // rc.4
    std::vector<float> kickBuffer;
    // rc.2: the beat since the last kick, for the panel.
    KickScope scope;
    juce::int64 sinceKick = -1; // samples since the last kick, -1 = none yet
    int scopeColumn = -1;
    float columnKickLow = 0.0f, columnKickHigh = 0.0f, columnBassLow = 0.0f, columnBassHigh = 0.0f;
    // How kick and bass line up, over about one cycle of the kick's tail, on the bass's lows (only
    // they can cancel the kick): a 2-pole low-pass at 150 Hz, then running averages.
    float bassLows1 = 0.0f, bassLows2 = 0.0f, lowsCoefficient = 0.02f, averageCoefficient = 0.002f;
    double averageProduct = 0.0, averageKick = 0.0, averageBass = 0.0;
    void captureScope(float kickSample, float bassSample, double beatSamples) noexcept;

    Drive drive;
    Mobile mobile;
    StereoChorus chorus;
    space::OnePoleLowPass biasLeft, biasRight;
    EchoDelay delay;
    PlateReverb reverb;
    SpaceDucker ducker;
    Equaliser equaliser;
    Isolator isolator;     // v1.2.0-rc.3
    Distortion distortion; // v1.2.0-rc.4
    LowMono lowMono;
    LowCutFilter lowCut; // v1.5 (Pad)
    VowelFilter vowel;
    // Like the Kick's safety: untouched up to 3 dB under the ceiling, then a soft knee that never
    // passes it. Only Acid's extreme settings get there (up to 6 dB over, measured).
    static float acidPeak(float x, float ceiling) noexcept
    {
        const float knee = 0.7f * ceiling, magnitude = std::abs(x);
        if (magnitude <= knee)
            return x;
        const float room = juce::jmax(1.0e-6f, ceiling - knee);
        return std::copysign(knee + room * std::tanh((magnitude - knee) / room), x);
    }

    juce::SmoothedValue<float> masterGain, acidCeiling;
    bool firstChunk = true;

    std::vector<float> left, right, dryLeft, dryRight, wetLeft, wetRight, accentGain, accentWeight;
    float lastDelayMix = 0.0f, lastReverbMix = 0.0f;       // v1.3.2: Blend glides between chunks
    float accentSmoothed = 1.0f, accentCoefficient = 1.0f; // v1.2.0-rc.3
    std::vector<float> modCutoff, modPitch, modOscMix, modWidth, modVolume;
};

} // namespace elementary::dsp
