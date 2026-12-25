#pragma once

#include "ui/Controls.h"

#include <array>
#include <memory>
#include <vector>

namespace elementary::ui
{

// v1.7: the Kick (Bassline and Acid). Its title is its on/off, as the trance gate's; its key; the
// four Kick Factors and its level; and one beat drawn: the hit's waveform, its pitch falling onto
// the key, and the 16ths the bass plays in.
class KickPanel final : public juce::Component
{
public:
    explicit KickPanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int preferredHeight = 176;

private:
    void renderPicture();
    void paintScope(juce::Graphics& g, juce::Rectangle<float> area) const;

    juce::TextButton onButton{"KICK"};
    juce::AudioProcessorValueTreeState::ButtonAttachment onAttachment;
    std::unique_ptr<Menu> tune;
    std::vector<std::unique_ptr<Knob>> knobs;

    dsp::KickSettings shownSettings;
    double shownBpm = 0.0;
    bool on = false;
    std::vector<float> wave, pitch;
    juce::Rectangle<int> scopeArea;
};

} // namespace elementary::ui
