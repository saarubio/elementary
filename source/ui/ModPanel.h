#pragma once

#include "core/ModRouting.h"
#include "ui/Controls.h"
#include "ui/ModScope.h"

#include <array>
#include <memory>

namespace elementary::ui
{

// The modulation section (v1.1), on the Synth page where the three LFOs were. Up to four
// modulators, each an LFO or an envelope, one line each: its controls, then a tag for every
// knob it moves. Click a tag for its depth, its x to remove it, + to add a target (a menu of
// every knob a route can reach). "+ ADD" makes a new LFO, envelope or velocity; a modulator's x removes
// it with its targets. Eight connections in all, shared by the modulators.
class ModPanel final : public juce::Component, public juce::TooltipClient
{
public:
    explicit ModPanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    juce::String getTooltip() override;

    static constexpr int preferredHeight = 352; // v1.1.1: four rows and the scope

    // Also used by tests: connects a modulator to a destination
    // on the first free route. Returns the route, or -1 when all eight are in use.
    int connect(int slot, int destination, float depth = 0.5f);
    void disconnect(int route);
    void addModulator(modulation::Type type);
    void removeModulator(int slot);
    void showDepth(int route);       // the depth editor for one tag
    void focus(int slot, int route); // what the scope shows: a modulator, and one of its tags

private:
    struct Slot
    {
        std::unique_ptr<Menu> shape, rate;
        std::unique_ptr<Knob> phase;
        std::unique_ptr<juce::TextButton> retrigger, unipolar, flow,
            perNote; // perNote: an envelope's NOTE (v1.6)
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> retriggerAttachment,
            unipolarAttachment, flowAttachment, perNoteAttachment;
        juce::Rectangle<int> controls;                 // v1.6: where a velocity row says what it is
        std::array<std::unique_ptr<Knob>, 4> envelope; // attack, decay, sustain, release
        juce::Rectangle<int> bounds, badge, bypass, tags, add, removeArea; // bypass: v1.4.1
        juce::Rectangle<int> more; // v1.6: the "+N" chip when there are more than three targets
        std::vector<int> hidden;   // the routes behind it
    };
    struct Tag
    {
        int route = -1;
        juce::Rectangle<int> bounds, close;
    };

    modulation::Type typeOf(int slot) const;
    bool isBypassed(int slot) const;
    void showHiddenTargets(int slot);
    int routeValue(const char* const* ids, int route) const;
    float depthOf(int route) const;
    int freeRoute() const;
    juce::String signature() const;
    void layoutRows();
    void showTargetMenu(int slot);
    juce::Component& calloutParent();

    juce::AudioProcessorValueTreeState& parameters;
    std::array<Slot, modulation::numModulators> slots;
    juce::TextButton addButton{"+ ADD MODULATOR"};
    std::vector<Tag> tags;
    juce::String shownSignature;
    ModScope scope;
    const Frame* lastFrame = nullptr;
    int focusedSlot = -1, focusedRoute = -1; // what the scope shows (v1.1.1)
    int slotOf(int route) const;
    juce::String rangeText(int route) const;
    int hoveredTag = -1;
    bool hoveredClose = false;
};

} // namespace elementary::ui
