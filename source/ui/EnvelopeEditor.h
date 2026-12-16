#pragma once

#include "ui/Controls.h"

#include <array>

namespace elementary::ui
{

// An ADSR graph you can drag (v0.11), on an LCD: the corner at the top sets the attack, the
// corner where the fall levels off sets decay (left/right) and sustain (up/down), the end
// sets the release. The curve is the one the engine plays, including the filter envelope's
// Curve. Each stage's width follows its knob's travel, so a drag feels like the knob.
// Dragging a value the Factors drive takes it over, in one gesture, as a knob does.
class EnvelopeEditor final : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct Ids
    {
        const char* attack;
        const char* decay;
        const char* sustain;
        const char* release;
        const char* curve = nullptr; // decay and release curve, when the envelope has one
    };

    EnvelopeEditor(juce::AudioProcessorValueTreeState& parameters, const Ids& ids, juce::Colour accent);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

private:
    enum Handle
    {
        none = -1,
        attackHandle,
        decayHandle,
        releaseHandle
    };

    struct Geometry
    {
        juce::Rectangle<float> screen;
        float stageWidth = 0.0f, holdWidth = 0.0f;
        float xAttack = 0.0f, xDecay = 0.0f, xHoldEnd = 0.0f, xRelease = 0.0f;
        float yTop = 0.0f, yBottom = 0.0f, ySustain = 0.0f;
    };

    Geometry geometry() const;
    std::array<juce::Point<float>, 3> handles(const Geometry& geo) const;
    Handle handleAt(juce::Point<float> position) const;

    ParameterBinding attack, decay, sustain, release;
    std::unique_ptr<ParameterBinding> curve;
    juce::Colour accent;
    const Frame* lastFrame = nullptr;
    // Shown positions, 0..1 along each knob's travel (sustain: its level).
    float attackPosition = 0.0f, decayPosition = 0.0f, sustainLevel = 0.0f, releasePosition = 0.0f;
    float curveAmount = 0.0f;
    Handle hovered = none, dragging = none;
    juce::Point<float> lastDrag;
};

} // namespace elementary::ui
