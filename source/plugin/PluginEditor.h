#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace elementary
{

// v0.1 foundation editor: version, build flavour and the parameters that exist so far.
// The real interface (Factors, Shape strip, Advanced) arrives from v0.3.
class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob(const char* parameterId, const juce::String& labelText);

    PluginProcessor& processor;
    juce::LookAndFeel_V4 lookAndFeel;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};

} // namespace elementary
