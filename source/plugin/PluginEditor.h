#pragma once

#include "plugin/FrontPanel.h"
#include "plugin/PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace elementary
{

// The plugin window (v1.0): resizable, keeping the front panel's proportions. The panel is
// always laid out at its design size (1260 x 900) and scaled as a whole, so nothing reflows
// and every view looks the same at 75% or 150%. The size is saved with the project.
class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor(PluginProcessor& processor);

    void resized() override;

    static constexpr double minScale = 0.7, maxScale = 1.6;

private:
    void fitPanel(double scale);
    PluginProcessor& processor;
    FrontPanel panel;
    bool constructed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};

} // namespace elementary
