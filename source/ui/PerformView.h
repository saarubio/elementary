#pragma once

#include "ui/Controls.h"

#include <array>
#include <memory>
#include <vector>

namespace elementary::ui
{

// One Factor: a tall fader on its coloured card.
class FactorFader final : public juce::Component
{
public:
    FactorFader(juce::AudioProcessorValueTreeState& parameters, int index);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    int index;
    juce::Slider fader{juce::Slider::LinearVertical, juce::Slider::NoTextBox};
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    juce::String name, caption, footer, valueText;
};

// The filter's frequency response and the amp envelope, drawn from the live settings.
class ShapeGraphs final : public juce::Component
{
public:
    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;

private:
    void paintFilter(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintEnvelope(juce::Graphics& g, juce::Rectangle<int> area) const;

    choices::FilterType filterType = choices::FilterType::ladder24;
    float cutoffHz = 1000.0f, resonance = 0.0f;
    float attackMs = 1.0f, decayMs = 200.0f, sustain = 0.5f, releaseMs = 100.0f;
};

// Bassline view: Factors, graphs, the Shape strip and the way into the full synth.
class PerformView final : public juce::Component
{
public:
    explicit PerformView(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    std::function<void()> onOpenSynth;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    std::vector<std::unique_ptr<FactorFader>> faders;
    ShapeGraphs graphs;
    std::vector<std::unique_ptr<Knob>> shapeKnobs;
    juce::TextButton reattachAll{"Reattach all"};
    juce::Rectangle<int> factorArea, graphArea, shapeArea, advancedArea;
};

} // namespace elementary::ui
