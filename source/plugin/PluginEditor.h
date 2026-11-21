#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/DevPanel.h"
#include "ui/PianoKeyboard.h"
#include "ui/Theme.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace elementary
{

// v0.2 engine build: header, the full synth as colour-coded rows, keyboard.
// The Factors, Shape strip and play strip arrive from v0.3.
class PluginEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    PluginProcessor& processor;
    ui::Theme theme;
    ui::DevPanel panel;
    juce::Viewport viewport;
    ui::PianoKeyboard keyboard;
    juce::String bpmText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};

} // namespace elementary
