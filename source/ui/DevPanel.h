#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace elementary::ui
{

// The full synth as colour-coded rows (oscillators, filter, envelopes, LFOs,
// effects), built from one table in DevPanel.cpp. Menus become combo boxes,
// everything else a knob; every control is attached to its host parameter.
class DevPanel final : public juce::Component
{
public:
    explicit DevPanel(juce::AudioProcessorValueTreeState& parameters);
    ~DevPanel() override;

    // Lays the rows out for the given width and returns the height they need.
    int layoutForWidth(int width);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class Control;
    class Group;
    struct Row;

    std::vector<std::unique_ptr<Row>> rows;
};

} // namespace elementary::ui
