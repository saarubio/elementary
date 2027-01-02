#pragma once

#include "dsp/Engine.h"
#include "dsp/PatternPlayer.h"
#if ELEMENTARY_IS_DEV
#include "lab/LabTap.h"
#endif
#include "plugin/JamStore.h"
#include "plugin/ParameterSnapshot.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <bitset>

namespace elementary
{

class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override = default;

    // Audio
    void prepareToPlay(double sampleRate, int maximumBlockSize) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;

    // Host information
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // Programs: Elementary has no host programs; state lives in getStateInformation.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    // State: saved inside the Cubase project
    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Editor
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    static inline const juce::Identifier parametersType{"Parameters"}; // the saved tree's type
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }
    double getCurrentBpm() const noexcept { return currentBpm.load(); }
    bool isTempoFromHost() const noexcept { return tempoFromHost.load(); }
    int getPlayedRoot() const noexcept { return playedRoot.load(); }                 // rc.4, -1 before any
    int getPlayStep() const noexcept { return playStep.load(); }                     // -1 when idle
    int getGateStep() const noexcept { return gateStep.load(); }                     // -1 when off
    float getFilterEnvelopeNow() const noexcept { return filterEnvelopeNow.load(); } // -1: nothing sounds
    double getCurrentPpq() const noexcept { return currentPpq.load(); }
    float getModulatorNow(int slot) const noexcept { return modulatorNow[static_cast<size_t>(slot)].load(); }
    float getModulatorPhaseNow(int slot) const noexcept
    {
        return modulatorPhaseNow[static_cast<size_t>(slot)].load();
    }

    // rc.9: while the pattern editor listens, the keys you play (MIDI or on screen) write steps
    // instead of playing: their note-ons are taken out of the stream and handed to the UI here.
    void setSeqListening(bool listen) noexcept { seqListening.store(listen); }
    int popSeqKey() noexcept // the next key played, -1 when none (message thread only)
    {
        int note = -1;
        seqKeys.read(1).forEach([&](int index) { note = seqKeyNotes[static_cast<size_t>(index)]; });
        return note;
    }

    // The on-screen wheels. Pitch -1..1 (springs back), mod 0..1. Sent to the engine as MIDI.
    void setScreenPitchWheel(float value) noexcept { screenPitch.store(value); }
    void setScreenModWheel(float value) noexcept { screenMod.store(value); }
    float getPitchWheel() const noexcept { return pitchWheelShown.load(); }
    float getModWheel() const noexcept { return modWheelShown.load(); }
    const dsp::KickScope& getKickScope() const noexcept // v1.7.0-rc.2; rc.3: in Jam, the front's
    {
        const auto* scope = shownScope.load();
        return scope != nullptr ? *scope : engine.kickScope();
    }
    double getRunningSampleRate() const noexcept { return sampleRate; }

    // SEQ patterns as this project plays them (v0.12). The UI edits steps in the bank, then
    // calls patternsEdited() on the message thread to save them with the project.
    patterns::PatternBank& getPatternBank() noexcept { return patternBank; }
    void patternsEdited();
    void releaseLatch() noexcept { patternPlayer.requestLatchRelease(); } // standalone space bar
    // rc.11: PLAY / STOP.
    void stopPattern() noexcept { patternPlayer.requestStop(); }
    void playPattern() noexcept { patternPlayer.requestPlay(); }
    bool isPatternRunning() const noexcept { return patternRunning.load(); }

    // v1.8.0-rc.2, Jam (Saar): with Cubase stopped (or in the standalone app), the elements ticked
    // for Jam play along with the one in front, each its own kept sound, from the same keys and the
    // same clock, each at its own octave, through a mixer. With Cubase playing, only the element
    // in front plays: each track records its own. Message thread.
    static constexpr int numElements = 5;
    void setJamSound(int element, const juce::ValueTree& sound); // its kept tree
    void setJamOn(int element, bool on) noexcept { jamOn[static_cast<size_t>(element)].store(on); }
    void setJamGainDb(int element, float db) noexcept { jamGainDb[static_cast<size_t>(element)].store(db); }
    void setElementOctave(int element, int octave) noexcept
    {
        elementOctave[static_cast<size_t>(element)].store(octave);
    }
    bool isJamming() const noexcept { return jamming.load(); } // Jam is on and playing now
    // rc.3 (Saar, simpler): JAM is a mode. On (Cubase stopped): every ticked element has its own
    // player and engine, latched; the tabs only choose what you see and what the keys play.
    void setJamMode(bool on) noexcept { jamMode.store(on); }
    bool isJamMode() const noexcept { return jamMode.load(); }
    void setJamFront(int element) noexcept { jamFront.store(element); }
    bool isJamOn(int element) const noexcept { return jamOn[static_cast<size_t>(element)].load(); }
    // rc.15: the keys each element plays from, to keep with a saved jam, and back.
    juce::String jamKeys(int element) const { return jam[static_cast<size_t>(element)]->player.heldKeys(); }
    bool isJamPlaying() const // an element in the jam plays, or will when it is ticked
    {
        return isJamMode() &&
               std::any_of(jam.begin(), jam.end(), [](const auto& slot) { return slot->player.holdsKeys(); });
    }
    void setJamKeys(int element, const juce::String& keys)
    {
        jam[static_cast<size_t>(element)]->player.requestKeys(keys);
    }
    bool isHostPlaying() const noexcept { return hostIsPlaying.load(); }
    // The jam's ticks, levels and octaves, kept with the project as "ui.jam.<what>.<element>"
    // properties (never inside an element's preset), into the audio thread.
    void loadJamState();
#if ELEMENTARY_IS_DEV
    lab::LabTap& getLabTap() noexcept { return labTap; }
#endif
    const ParameterSnapshot& getSnapshot() const noexcept { return snapshot; }

    static constexpr bool isDevBuild = ELEMENTARY_IS_DEV != 0;

private:
    static constexpr double fallbackBpm = 145.0; // shown until the first block

    juce::AudioProcessorValueTreeState parameters;
    ParameterSnapshot snapshot;
    juce::MidiKeyboardState keyboardState;
    dsp::Engine engine;
    dsp::EngineSettings settings;
    double sampleRate = 44100.0;
    // Our own clock while the host is stopped (v1.6): an origin plus a sample count, so the position
    // never depends on the host's block size (adding each block's length drifted by rounding).
    double freeOriginPpq = 0.0, freeBpm = 0.0;
    juce::int64 freeSamples = 0;
    std::atomic<double> currentBpm{fallbackBpm};
    std::atomic<bool> tempoFromHost{false};
    std::atomic<int> playStep{-1}, gateStep{-1}, playedRoot{-1};
    std::atomic<float> filterEnvelopeNow{-1.0f};
    std::array<std::atomic<float>, modulation::numModulators> modulatorNow{}, modulatorPhaseNow{};
    std::atomic<double> currentPpq{0.0};
    std::atomic<bool> seqListening{false};
    std::atomic<bool> patternRunning{false}; // rc.11
    dsp::KickClock kickClock;                // v1.8: the Kick element's beat or notes
    struct JamSlot
    {
        explicit JamSlot(juce::AudioProcessorValueTreeState& live)
            : store(live)
            , snapshot([this](const juce::String& id) { return store.lookup(id); })
        {
        }
        JamStore store;
        ParameterSnapshot snapshot;
        dsp::Engine engine;
        dsp::PatternPlayer player;
        dsp::KickClock clock;
        dsp::KickTriggers hits;
        dsp::EngineSettings settings;
        juce::AudioBuffer<float> buffer;
        juce::MidiBuffer in, out;
        std::atomic<bool> loaded{false};
        bool playing = false;
        void pause() noexcept // rc.4: silent, its player keeps its keys (only if it played)
        {
            if (!playing)
                return;
            engine.reset();
            playing = false;
        }
        void reset() noexcept // stops at once, and forgets its keys (Jam on or off)
        {
            engine.reset();
            player.reset();
            clock.reset();
            playing = false;
        }
    };
    std::array<std::unique_ptr<JamSlot>, numElements> jam;
    std::array<std::atomic<bool>, numElements> jamOn{};
    std::array<std::atomic<float>, numElements> jamGainDb{};
    std::array<std::atomic<int>, numElements> elementOctave{};
    std::atomic<bool> jamming{false}, hostIsPlaying{false};
    std::atomic<bool> jamMode{false}; // rc.3: JAM on
    bool wasJamMode = false;
    std::atomic<int> jamFront{0};
    double jamOrigin =
        0.0; // rc.4: the jam's bar 1 on our clock // rc.3: the element in front (-1 while a tab changes)
    std::atomic<const dsp::KickScope*> shownScope{nullptr};
    void renderJam(juce::AudioBuffer<float>& main, const juce::MidiBuffer& keys,
                   const dsp::Transport& transport);
    dsp::KickTriggers beatTriggers;
    juce::AbstractFifo seqKeys{64};
    std::array<int, 64> seqKeyNotes{};
    juce::MidiBuffer listenedMidi; // the block's MIDI without the keys the editor took
    juce::MidiBuffer auditionMidi; // rc.10: those keys, heard (straight to the engine)
    std::bitset<128> auditioning;  // rc.10: keys heard and still down
    std::atomic<float> screenPitch{0.0f}, screenMod{-1.0f}; // -1: the mod wheel was never touched
    std::atomic<float> pitchWheelShown{0.0f}, modWheelShown{0.0f};
    float sentPitch = 0.0f, sentMod = -1.0f;
    patterns::PatternBank patternBank;
    dsp::PatternPlayer patternPlayer;
    juce::MidiBuffer patternMidi;
    const std::atomic<float>* internalTempo = nullptr;
#if ELEMENTARY_IS_DEV
    lab::LabTap labTap; // the Lab's copy of the output (dev build only)
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};

} // namespace elementary
