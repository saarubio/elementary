#pragma once

#include "core/PatternBank.h"
#include "core/Patterns.h"
#include "dsp/EngineSettings.h"
#include "dsp/Groove.h"
#include "dsp/Lfo.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace elementary::dsp
{

// Turns the notes you hold into the selected SEQ or ARP pattern.
//
// - Locked to the host's 16th-note grid while Cubase plays; when it is stopped the
//   pattern starts on the first key you press and runs on our own clock.
// - Hold a key to play, release to stop. Latch keeps the notes after release; the
//   next key pressed after letting go of everything starts a new chord. Stopping the
//   host's transport ends a latched pattern (v0.12): Cubase's space bar stops it too.
// - SEQ steps come from the PatternBank (your edits, v0.12) when one is given.
// - Sample-accurate and allocation-free: out must have been given capacity in prepare.
// - With the pattern Off every message passes straight through.
class PatternPlayer
{
public:
    void prepare(double newSampleRate) noexcept;
    void reset() noexcept;

    void process(const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples,
                 const Transport& transport, const EngineSettings& settings) noexcept;

    // The project's SEQ patterns (edited or factory). Without one the factory ones play.
    void setBank(const patterns::PatternBank* newBank) noexcept { bank = newBank; }
    // v1.7: where this block's kicks start (every 4th step while a pattern plays).
    const KickTriggers& kickTriggers() const noexcept { return kicks; }

    // Any thread: ends a latched pattern at the next block (the standalone app's space bar).
    void requestLatchRelease() noexcept { latchReleaseRequested.store(true); }
    // rc.11, PLAY / STOP (Saar: "a play after a stop continues what was played before in the same
    // element"): Stop ends the pattern and every key it plays from; Play starts it again from the
    // keys it last played from, for the element on now (each element remembers its own).
    void requestStop() noexcept { stopRequested.store(true); }
    void requestPlay() noexcept { playRequested.store(true); }
    bool isRunning() const noexcept { return running; }
    // rc.15, Jam (Saar: save the last state too): the keys a latched pattern plays from, as text
    // ("45:100 52:96"), for a saved jam; and back, kept as Latch keeps them. Empty: nothing plays.
    // Message thread. An unticked element takes its keys when it is ticked.
    juce::String heldKeys() const;
    void requestKeys(const juce::String& keys);
    bool holdsKeys() const noexcept { return (hasKeysWaiting() ? numWanted : numShown).load() > 0; }
    bool hasKeysWaiting() const noexcept { return keysRequested.load(std::memory_order_acquire); }
    // v1.8.0-rc.4, Jam: on the shared clock's grid even with the host stopped (as with Cubase
    // playing), so an element started late joins where the loop is.
    void setGridLocked(bool locked) noexcept { gridLocked = locked; }

    // The pattern step that last played (0..15), or -1 when idle. For the UI.
    int currentStep() const noexcept { return running ? lastPlayedStep : -1; }
    // rc.4: the root note the pattern last played from (the held key), -1 before any; the Kick's
    // KEY button tunes the kick to it.
    int playedRoot() const noexcept { return lastRoot; }

private:
    struct Held
    {
        int note = 0;
        int velocity = 100;
        std::uint32_t order = 0;
        bool physical = false; // key down now (otherwise kept by Latch)
    };

    struct Sounding
    {
        int note = -1;
        double offBeats = 0.0;
    };

    // Everything for one block, so helpers do not need long argument lists.
    struct Block
    {
        juce::MidiBuffer* out = nullptr;
        const EngineSettings* settings = nullptr;
        double ppqStart = 0.0;
        double ppqPerSample = 0.0;
        bool hostPlaying = false;
        int position = 0; // samples already handled
        int lastSample = 0;
    };

    void advanceTo(Block& block, int endSample) noexcept;
    void triggerStep(Block& block, std::int64_t index, int sample) noexcept;
    bool joinHeldStep(Block& block, std::int64_t index, int sample) noexcept;               // rc.15
    static double lengthAt(const EngineSettings& s, double beats, float velocity) noexcept; // v1.6
    void triggerChord(Block& block, std::int64_t index, int sample, const patterns::SeqStep& step,
                      int velocity, int unit, int length) noexcept;
    void startSounding(Block& block, int note, int velocity, int sample, double offBeats) noexcept;
    void followChord(Block& block, int sample) noexcept;
    void handleNoteOn(Block& block, int note, int velocity, int sample) noexcept;
    void handleNoteOff(Block& block, int note, int sample) noexcept;
    void start(Block& block, int sample) noexcept;
    void stop(Block& block, int sample) noexcept;
    void releaseAll(Block& block, int sample) noexcept;
    void noteOff(Block& block, int note, int sample) noexcept;
    int collectTones(int* tones, int* played, bool impliedChord) const noexcept;
    int rootNote(int& velocity) const noexcept;
    StepGrid grid(const EngineSettings& settings) const noexcept { return {0.25, settings.play.swing}; }
    // rc.8: the player counts 32nds (lastStep is a 32nd): a 16th's second half starts halfway
    // through it, as the 16ths' swing puts them. A 16-step pattern plays on the even 32nds.
    static double fineStart(const StepGrid& g, std::int64_t fine) noexcept
    {
        const auto i = StepGrid::floorDiv(fine, 2);
        const double from = g.startOf(i);
        return fine - 2 * i == 1 ? from + 0.5 * (g.startOf(i + 1) - from) : from;
    }
    static std::int64_t fineIndexAt(const StepGrid& g, double beats) noexcept
    {
        const auto i = g.indexAt(beats);
        const double middle = g.startOf(i) + 0.5 * (g.startOf(i + 1) - g.startOf(i));
        return 2 * i + (beats >= middle ? 1 : 0);
    }
    double beatsAt(const Block& block, int sample) const noexcept
    {
        return block.ppqStart + sample * block.ppqPerSample;
    }

    KickTriggers kicks;
    static constexpr int maxHeld = 16;
    static constexpr int maxSounding = 16; // v1.5: a Pad chord plays every held note at once

    double sampleRate = 44100.0;
    std::array<Held, maxHeld> held{};
    int numHeld = 0;
    std::array<Sounding, maxSounding> sounding{};
    std::array<bool, 128> directNotes{}; // notes passed through while the pattern was off

    bool running = false;
    bool gridLocked = false;
    bool joining = false; // rc.15: just started (or jumped): a note the pattern holds now is joined
    // Keys across threads, each packed as note | velocity << 8.
    std::array<std::atomic<int>, maxHeld> shownKeys{}, wantedKeys{};
    std::atomic<int> numShown{0}, numWanted{0};
    std::atomic<bool> keysRequested{false};
    double anchor = 0.0; // grid origin in beats: 0 with the host, the first key when free-running
    std::int64_t lastStep = -1;
    int lastPlayedStep = -1;
    int lastRoot = -1;
    int arpCounter = 0;
    std::uint32_t pressCounter = 0;
    double tieEnd = -1.0; // v1.5, Pad: where the tied chord sounding now ends (beats), -1 = none
    int tieSemitones = 0, tieVelocity = 100;

    bool hasHistory = false;
    double expectedPpq = 0.0;
    bool wasHostPlaying = false;
    choices::PlayPattern lastPattern = choices::PlayPattern::off;
    bool lastLatch = false;
    const patterns::PatternBank* bank = nullptr;
    std::atomic<bool> latchReleaseRequested{false};
    std::atomic<bool> stopRequested{false}, playRequested{false};
    struct Remembered
    {
        std::array<Held, maxHeld> keys{};
        int count = 0;
    };
    std::array<Remembered, 4> remembered{}; // per element: the keys the pattern last played from
};

} // namespace elementary::dsp
