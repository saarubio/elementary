#pragma once

#include "ui/Controls.h"

#include <array>

namespace elementary::ui
{

// The play strip under both views: SEQ A / B / C with a preview of the pattern,
// ARP A / B / C with Latch, and note Length, Swing and Duck.
// SEQ and ARP share one Pattern parameter, so only one runs; clicking the lit
// button again switches the pattern off.
class PlayStrip final : public juce::Component
{
public:
    explicit PlayStrip(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

    static constexpr int preferredHeight = 60;

private:
    struct Slider
    {
        juce::String name;
        juce::Slider slider{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> labelArea;
    };

    void paintButtons(juce::Graphics& g, juce::Rectangle<int> area, int firstPattern) const;
    void paintPreview(juce::Graphics& g, juce::Rectangle<int> area) const;

    juce::RangedAudioParameter& pattern;
    juce::TextButton latch{"LATCH"};
    juce::AudioProcessorValueTreeState::ButtonAttachment latchAttachment;
    std::array<Slider, 3> sliders;

    choices::PlayPattern current = choices::PlayPattern::off;
    choices::Element element = choices::Element::bassline;
    choices::Genre genre = choices::Genre::goa;
    int playStep = -1;
    juce::Rectangle<int> seqButtons, arpButtons, previewArea, descriptionArea;
};

} // namespace elementary::ui
