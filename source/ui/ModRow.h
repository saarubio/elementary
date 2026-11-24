#pragma once

#include "ui/Controls.h"

#include <array>
#include <memory>
#include <vector>

namespace elementary::ui
{

// Trance gate: on/off, presets, the clickable steps (full -> half -> off) and its controls.
class TranceGatePanel final : public juce::Component
{
public:
    explicit TranceGatePanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    void applyPreset(int preset);
    int matchingPreset() const;
    juce::Rectangle<int> stepBounds(int step) const;

    std::array<juce::RangedAudioParameter*, 64> stepParameters{};
    juce::RangedAudioParameter& stepsParameter;
    juce::TextButton onButton{"ON"};
    juce::AudioProcessorValueTreeState::ButtonAttachment onAttachment;
    std::array<juce::TextButton, 5> presets;
    std::array<juce::TextButton, 3> stepChoice;
    std::unique_ptr<Menu> rate;
    std::vector<std::unique_ptr<LabelledSlider>> sliders;

    std::array<std::uint8_t, 64> levels{};
    int stepCount = 16;
    int playing = -1;
    bool on = false;
    juce::Rectangle<int> stepArea, rateLabel, stepsLabel;
};

// The three LFOs as one-line rows: shape, rate, depth, polarity, retrigger and phase -> target.
class LfoPanel final : public juce::Component
{
public:
    explicit LfoPanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct Row
    {
        std::unique_ptr<Menu> shape, rate, target;
        std::unique_ptr<Knob> depth, phase;
        std::unique_ptr<juce::TextButton> retrigger, unipolar;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> retriggerAttachment,
            unipolarAttachment;
        juce::Rectangle<int> bounds;
    };
    std::array<Row, 3> rows;
};

} // namespace elementary::ui
