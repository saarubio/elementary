#pragma once

#include "ui/Controls.h"

#include <memory>
#include <vector>

namespace elementary::ui
{

// The full synth: an LFO row, then the signal flow in four numbered columns
// (1 Oscillators -> 2 Filter -> 3 Envelopes -> 4 Effects). Every parameter is here;
// coloured dots mark the ones a Factor drives (tap a dot to relink or take over).
class SynthView final : public juce::Component
{
public:
    explicit SynthView(juce::AudioProcessorValueTreeState& parameters);
    ~SynthView() override;

    void refresh(const Frame& frame, bool animate);

    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int preferredHeight = 590;

private:
    struct Cell;
    struct Group;
    struct Column;

    std::vector<std::unique_ptr<Column>> columns;
    std::unique_ptr<Column> modRow;
    Knob* osc1Unison = nullptr;
    Knob* osc2Unison = nullptr;
    juce::Rectangle<int> modArea;
};

} // namespace elementary::ui
