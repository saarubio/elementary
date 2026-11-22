#pragma once

#include "ui/Controls.h"

#include <array>
#include <memory>

namespace elementary::ui
{

// The play strip under both views, in three bays: SEQ A / B / C with an LCD
// preview of the pattern; ARP A / B / C with Latch; note Length, Swing and Duck.
// SEQ and ARP share one Pattern parameter, so only one runs; pressing the lit
// switch again turns the pattern off.
class PlayStrip final : public juce::Component
{
public:
    explicit PlayStrip(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

    static constexpr int preferredHeight = 78;

private:
    void paintSwitches(juce::Graphics& g, juce::Rectangle<int> area, int firstPattern) const;
    void paintPreview(juce::Graphics& g, juce::Rectangle<int> area) const;

    juce::RangedAudioParameter& pattern;
    juce::TextButton latch{"LATCH"};
    juce::AudioProcessorValueTreeState::ButtonAttachment latchAttachment;
    std::array<std::unique_ptr<LabelledSlider>, 3> sliders;

    choices::PlayPattern current = choices::PlayPattern::off;
    choices::Element element = choices::Element::bassline;
    choices::Genre genre = choices::Genre::goa;
    int playStep = -1;
    juce::Rectangle<int> seqSwitches, arpSwitches, previewArea, descriptionArea, seqBay, arpBay, grooveBay;
};

} // namespace elementary::ui
