#pragma once

#include "ui/Controls.h"

namespace elementary::ui
{

// A short vertical level fader on an LCD (v0.11), beside an oscillator's wave display:
// the fill is the level, drag up or down to change it, double-click for the default.
class LevelBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LevelBar(juce::AudioProcessorValueTreeState& parameters, const char* parameterId,
             const juce::String& name);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<float> track() const;

    ParameterBinding binding;
    juce::String name;
    const Frame* lastFrame = nullptr;
    float shown = 0.0f, dragStart = 0.0f;
    bool dragging = false;
};

} // namespace elementary::ui
