#pragma once

#include "ui/Controls.h"
#include "ui/EnvelopeEditor.h"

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
    void mouseDown(const juce::MouseEvent& e) override;

private:
    int index;
    juce::Slider fader{juce::Slider::LinearVertical, juce::Slider::NoTextBox};
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    juce::String name, caption, footer, valueText;
    // v1.5.0-rc.2: Pad's Movement shows its cycle (1 to 8 bars) under the fader; click to choose.
    juce::RangedAudioParameter* cycleParameter = nullptr;
    bool showsCycle = false;
    juce::Rectangle<int> footerArea;
};

// The filter's frequency response and the amp envelope, drawn from the live settings, and
// both editable (v0.13): drag on the filter graph for cutoff (left/right) and resonance
// (up/down); drag the envelope's corners (the Synth view's ADSR graph). A drag on a value
// the Factors drive takes it over, in one gesture, like turning its knob.
class ShapeGraphs final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ShapeGraphs(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    void paintFilter(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintEnvelopeHeader(juce::Graphics& g, juce::Rectangle<int> area) const;
    juce::Rectangle<float> filterPlot() const;
    juce::Point<float> peakPoint() const;

    ParameterBinding cutoff, resonanceBinding;
    EnvelopeEditor envelope;
    const Frame* lastFrame = nullptr;
    juce::Rectangle<int> filterArea, envelopeArea;
    bool dragging = false, hovering = false;
    float dragStartResonance = 0.0f;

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
    static constexpr int advancedRowHeight = 42; // the row that opens the Synth section
    std::function<void()> onOpenSynth;           // v1.3.1: opens or closes the Synth section below
    void setAdvancedOpen(bool open);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    std::vector<std::unique_ptr<FactorFader>> faders;
    ShapeGraphs graphs;
    std::vector<std::unique_ptr<Knob>> shapeKnobs;
    juce::TextButton reattachAll{"Reattach all"};
    // v1.4.0-rc.2 (Saar): Poly or Mono right here. Mono is legato: SEQ slides connect like a 303.
    juce::TextButton polyButton{"POLY"}, monoButton{"MONO"};
    void setVoiceMode(choices::VoiceMode mode);
    juce::AudioProcessorValueTreeState& parameters;
    juce::Rectangle<int> factorArea, graphArea, shapeArea, advancedArea;
    bool advancedOpen = false;
};

} // namespace elementary::ui
