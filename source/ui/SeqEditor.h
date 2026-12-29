#pragma once

#include "core/PatternBank.h"
#include "ui/Controls.h"

#include <functional>

namespace elementary::ui
{

// The SEQ pattern editor (v0.12): a panel over the middle of the window, opened from the
// play strip's SEQ display. Sixteen steps on a semitone grid (-12 to +12 from the key you
// hold): click a cell to put the step's note there, click the lit cell again for a rest,
// drag across to draw. ACC and SLIDE under each step. Each genre keeps its own A, B and C;
// RESET brings back the factory pattern. Choosing A, B or C here also plays that pattern.
// rc.8: 1/16 or 1/32 in the header (16 or 32 steps). rc.9 (Saar: "control the length of the note
// by resizing"): drag a note's right edge to make it longer or shorter, a step at a time (the
// grid's 16ths or 32nds); it is stored as ties, and a note it is pulled over is replaced.
// rc.9, KEYS (Saar: listen to the MIDI keys; set the step you are on, and continue): while it is
// on, a key you play writes its note on the step under the mouse (or the one you clicked), and the
// next key goes on the next step. The keys do not play the synth meanwhile.
class SeqEditor final : public juce::Component
{
public:
    SeqEditor(juce::AudioProcessorValueTreeState& parameters, patterns::PatternBank& bank);

    std::function<void()> onEdited; // after every change, on the message thread
    std::function<void()> onClose;

    void open(int slot);
    void refresh(const Frame& frame);
    bool isListening() const { return keysButton.getToggleState(); }
    // A key played while listening: its note, against the root the pattern plays from (-1: none
    // yet; then the first key is the root).
    void keyPlayed(int note, int playedRoot);
    // rc.10 (Saar): the arrows move the step the next key writes; Backspace deletes the note before
    // it (and steps back, as in text), Delete the note on it.
    void moveCursor(int by);
    void eraseBeforeCursor();
    void eraseAtCursor();
    void takeKeys();                                     // rc.10: while open, the editor has the keys
    bool keyPressed(const juce::KeyPress& key) override; // anything else goes on (to Cubase)

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;

    static constexpr int lowest = -12, highest = 12;

private:
    enum class Lane
    {
        none,
        notes,
        accent,
        slide
    };

    struct Hit
    {
        Lane lane = Lane::none;
        int step = -1, semitones = 0;
    };

    Hit hitAt(juce::Point<int> position) const;
    juce::Rectangle<float> cell(int step, int semitones) const;
    juce::Rectangle<float> toggle(Lane lane, int step) const;
    void selectSlot(int newSlot);
    void changed();
    int steps() const { return bank.length(element, genre, slot); }
    bool sounding(int step) const;               // a note plays or is held by a tie on this step
    int noteStart(int step) const;               // the step a sounding step's note starts on
    int noteEnd(int start) const;                // the last step the note starting there holds
    int edgeAt(juce::Point<int> position) const; // the note whose right edge is here, or -1
    void setNoteEnd(int start, int end);

    juce::RangedAudioParameter& pattern;
    patterns::PatternBank& bank;
    std::array<juce::TextButton, 3> slotButtons;
    juce::TextButton resetButton{"RESET"}, closeButton{"CLOSE"};
    std::array<juce::TextButton, 2> resolutionButtons; // rc.8: 1/16, 1/32
    std::array<juce::TextButton, 2> barButtons;        // v1.8.0-rc.2: 1 bar, 2 bars
    juce::TextButton keysButton{"KEYS"};               // rc.9
    int cursor = 0;                                    // rc.9: the step the next key writes
    int keysRoot = -1;                                 // rc.9: the root when no pattern has played

    int slot = 0;
    int genre = 0;
    int element = 0; // v1.2: each element keeps its own patterns
    int playStep = -1;
    bool painting = false;      // a drag that draws notes
    bool paintingRests = false; // the first click made a rest: the drag erases
    int resizing = -1;          // rc.9: the note whose length a drag sets, -1 = none
    juce::Rectangle<int> header, grid, labels, accentLane, slideLane, numbers;
};

} // namespace elementary::ui
