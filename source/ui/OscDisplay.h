#pragma once

#include "dsp/EngineSettings.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace elementary::ui
{

// A small LCD above each oscillator's knobs (v0.10): one cycle of its wave, measured from
// 0 degrees (where the wave rises through zero), with a marker where every note starts and
// a band over the start range when Random spreads it. Free-running shows no start point.
class OscDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void refresh(const dsp::OscillatorSettings& settings);
    void paint(juce::Graphics& g) override;

private:
    dsp::OscillatorSettings shown;
    bool first = true;
};

} // namespace elementary::ui
