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
class SeqEditor final : public juce::Component
{
public:
    SeqEditor(juce::AudioProcessorValueTreeState& parameters, patterns::PatternBank& bank);

    std::function<void()> onEdited; // after every change, on the message thread
    std::function<void()> onClose;

    void open(int slot);
    void refresh(const Frame& frame);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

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

    juce::RangedAudioParameter& pattern;
    patterns::PatternBank& bank;
    std::array<juce::TextButton, 3> slotButtons;
    juce::TextButton resetButton{"RESET"}, closeButton{"CLOSE"};

    int slot = 0;
    int genre = 0;
    int element = 0; // v1.2: each element keeps its own patterns
    int playStep = -1;
    bool painting = false;      // a drag that draws notes
    bool paintingRests = false; // the first click made a rest: the drag erases
    juce::Rectangle<int> header, grid, labels, accentLane, slideLane, numbers;
};

} // namespace elementary::ui
