#pragma once

#include "core/ModRouting.h"
#include "ui/Controls.h"

namespace elementary::ui
{

// Every connection's own colour (v1.1.1, Saar: each tag different): its tag, its line on the
// scope and its dialog. Fixed by route number, so a connection keeps its colour. No violet:
// the MOD section is violet.
inline juce::Colour routeColour(int route)
{
    static const juce::Colour palette[] = {juce::Colour(0xfff39a4a), juce::Colour(0xff5aa9e6),
                                           juce::Colour(0xfff2d34f), juce::Colour(0xff72c66a),
                                           juce::Colour(0xfff07fa8), juce::Colour(0xff4fc9c0),
                                           juce::Colour(0xffe2574c), juce::Colour(0xffc8a06a)};
    return palette[static_cast<size_t>(juce::jlimit(0, 7, route))];
}

// Where a route puts its knob, in the knob's own units (v1.1.1). Shared by the scope and the
// tag dialog, computed with the engine's own rules: knobs move along their travel from where
// they stand (after the Factors); Cutoff by a share of the travel left (as since v0.11); Pitch,
// Osc mix and Width as offsets; Volume as a dip in dB.
class RouteUnits
{
public:
    explicit RouteUnits(juce::AudioProcessorValueTreeState& parametersToUse)
        : parameters(parametersToUse)
    {
    }

    struct Point
    {
        float y = 0.0f; // 0..1 on the destination's scale (its knob's travel)
        juce::String text;
    };

    // The knob where it stands, with no modulation.
    Point base(const Frame& frame, int destination) const;
    // With a modulator at swing (what depth scales) and raw (-1..1), at this depth.
    Point at(const Frame& frame, int destination, float depth, float swing, float raw) const;

private:
    juce::AudioProcessorValueTreeState& parameters;
};

// The scope under the MOD rows (v1.1.1): the focused modulator's shape, an LFO's waveform with
// its playhead or an envelope's four stages, and the focused tag's line in its colour, running
// where that knob really goes, labelled in real units. Other tags of the same modulator show as
// thin lines.
class ModScope final : public juce::Component
{
public:
    explicit ModScope(juce::AudioProcessorValueTreeState& parameters);

    // slot -1 = nothing to show; route -1 = the modulator alone.
    void show(const Frame& frame, int slot, int route);
    void paint(juce::Graphics& g) override;
    // An envelope's stages are dragged right on the scope (v1.1.1), like the Amp graph.
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    const RouteUnits& units() const noexcept { return routeUnits; }

private:
    float routeValue(const char* const* ids, int route) const;
    // The modulator's swing and raw value at x (0..1 across the plot).
    void sampleAt(float x, float& swing, float& raw) const;
    void paintEnvelopeStages(juce::Graphics& g, juce::Rectangle<float> plot) const;
    enum class Handle
    {
        none,
        attack,
        decay,
        release
    };
    juce::Rectangle<float> plotBounds() const;
    std::array<juce::Point<float>, 3> envelopeHandles(juce::Rectangle<float> plot) const;
    Handle handleAt(juce::Point<float> position) const;
    std::vector<const char*> draggedIds() const;
    static constexpr float holdWidth = 0.16f;
    Handle hovered = Handle::none, dragging = Handle::none;
    int dragSlot = -1;

    juce::AudioProcessorValueTreeState& parameters;
    RouteUnits routeUnits;
    const Frame* frame = nullptr;
    int slot = -1, focusedRoute = -1;
    dsp::ModulatorSettings modulator;
    // Envelope stage widths along the plot (attack, decay, hold, release), 0..1.
    float attackEnd = 0.0f, decayEnd = 0.0f, holdEnd = 0.0f, releaseEnd = 1.0f;
};

} // namespace elementary::ui
