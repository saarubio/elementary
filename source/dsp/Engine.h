#pragma once

#include "dsp/Effects.h"
#include "dsp/EngineSettings.h"
#include "dsp/Groove.h"
#include "dsp/Lfo.h"
#include "dsp/Space.h"
#include "dsp/VoiceManager.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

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

    void prepare(double sampleRate);
    void reset() noexcept;

    // Renders into buffer (mono or stereo), consuming the MIDI in it.
    void process(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                 const EngineSettings& settings, const Transport& transport) noexcept;

    // How long the sound can keep ringing after the last note (for the host).
    double tailSeconds(const EngineSettings& settings) const noexcept;

    // The trance gate step playing now (0..31), or -1 when the gate is off. For the UI.
    int gateStep() const noexcept { return gate.step(); }

    // The wheels as the engine last heard them (from the UI or a controller). For the UI.
    float modWheel() const noexcept { return voices.modWheelValue(); }

    // Where the modulators have the sound at the end of the last block (v0.13, for the UI):
    // the newest note's filter envelope (-1 = nothing sounds) and each LFO's swing (-1..1,
    // 0..1 when unipolar), before depth.
    float filterEnvelopeNow() const noexcept { return voices.newestFilterEnvelope(); }
    float lfoSwingNow(int index) const noexcept { return lfoSwing[static_cast<size_t>(index)]; }
    float pitchBend() const noexcept { return voices.pitchBendNormalised(); }

private:
    void computeModulation(int length, double ppqAtChunk, double ppqPerSample, const EngineSettings& settings,
                           const juce::MidiBuffer& midi, int chunkStart) noexcept;
    void applyEffects(int length, double bpm, const EngineSettings& settings) noexcept;

    double sampleRate = 44100.0;
    VoiceManager voices;
    std::array<Lfo, 3> lfos;
    double noteStartPpq = 0.0; // where the latest note started, for retriggered LFOs
    std::array<float, 3> lfoSwing{};
    TranceGate gate;
    Duck duck;

    Drive drive;
    Mobile mobile;
    juce::dsp::Chorus<float> chorus;
    EchoDelay delay;
    PlateReverb reverb;
    SpaceDucker ducker;
    Equaliser equaliser;
    LowMono lowMono;
    juce::SmoothedValue<float> masterGain;

    std::vector<float> left, right, dryLeft, dryRight;
    std::vector<float> modCutoff, modPitch, modOscMix, modWidth, modVolume;
};

} // namespace elementary::dsp
