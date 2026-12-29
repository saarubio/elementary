#pragma once

#include "ui/Controls.h"
#include "ui/EnvelopeEditor.h"
#include "ui/KickPanel.h"
#include "ui/LevelBar.h"
#include "ui/ModPanel.h"
#include "ui/ModRow.h"
#include "ui/OscDisplay.h"

#include <memory>
#include <vector>

namespace elementary::ui
{

// The full synth: a MOD row (trance gate and LFOs), then the signal flow in four numbered columns
// (1 Oscillators -> 2 Filter -> 3 Envelopes -> 4 Effects). Every parameter is here;
// coloured dots mark the ones a Factor drives (tap a dot to relink or take over).
class SynthView final : public juce::Component
{
public:
    explicit SynthView(juce::AudioProcessorValueTreeState& parameters);
    ~SynthView() override;

    void refresh(const Frame& frame, bool animate);

    void paint(juce::Graphics& g) override;
    void resized() override;

    // The height that shows everything without scrolling.
    int heightNeeded() const;
    // v1.8: the Kick element's page is its Kick section alone (over everything else); Bassline and
    // Acid have the Kick duck row on top. Returns true when it changed.
    bool setElementLayout(bool kickPage, bool duckRow);

private:
    struct Cell;
    struct Group;
    struct Column;

    std::vector<std::unique_ptr<Column>> columns;
    KickPanel kickPanel;
    DuckPanel duckPanel;
    bool kickPage = false, duckShown = false;
    TranceGatePanel gatePanel;
    ModPanel modPanel;
    Knob* osc1Unison = nullptr;
    Knob* osc2Unison = nullptr;
    Knob* osc1Phase = nullptr;
    Knob* osc2Phase = nullptr;
    Knob* osc1Random = nullptr;
    Knob* osc2Random = nullptr;
};

} // namespace elementary::ui
