#pragma once

#include "ui/Controls.h"
#include "ui/EnvelopeEditor.h"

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
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    void applyPreset(int preset);
    int stepAt(juce::Point<int> position) const;
    void layoutSliders();
    int matchingPreset() const;
    juce::Rectangle<int> stepBounds(int step) const;

    std::array<juce::RangedAudioParameter*, 64> stepParameters{};
    std::array<juce::RangedAudioParameter*, 64> tieParameters{}; // v1.5.0-rc.2
    juce::RangedAudioParameter& modeParameter;
    std::array<juce::TextButton, 2> modeChoice; // ADSR, Classic
    juce::RangedAudioParameter& stepsParameter;
    juce::TextButton onButton{"ON"};
    juce::AudioProcessorValueTreeState::ButtonAttachment onAttachment;
    std::array<juce::TextButton, 5> presets;
    std::array<juce::TextButton, 3> stepChoice;
    std::unique_ptr<Menu> rate;
    std::vector<std::unique_ptr<LabelledSlider>> sliders; // Classic
    // v1.5.1, ADSR mode, drawn like the Synth page's envelopes: the draggable graph with its
    // knobs under it, then Swing and Mix.
    std::unique_ptr<EnvelopeEditor> envelope;
    std::vector<std::unique_ptr<Knob>> adsrKnobs;
    juce::Rectangle<int> sliderArea, adsrArea;

    std::array<std::uint8_t, 64> levels{};
    int stepCount = 16;
    int playing = -1;
    bool on = false;
    bool adsr = false;
    std::uint64_t ties = 0;
    int dragStart = -1;
    bool dragged = false;
    juce::Rectangle<int> stepArea, rateLabel, stepsLabel, modeLabel;
};

} // namespace elementary::ui
