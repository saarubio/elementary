#include "core/ParameterLayout.h"

#include "core/ParameterIds.h"

namespace elementary
{
namespace
{

using Range = juce::NormalisableRange<float>;

juce::String formatMilliseconds(float ms, int)
{
    if (ms < 1000.0f)
        return juce::String(ms, ms < 10.0f ? 1 : 0) + " ms";
    return juce::String(ms / 1000.0f, 2) + " s";
}

juce::String formatHertz(float hz, int)
{
    if (hz < 1000.0f)
        return juce::String(juce::roundToInt(hz)) + " Hz";
    return juce::String(hz / 1000.0f, 2) + " kHz";
}

juce::String formatPercent(float value, int)
{
    return juce::String(juce::roundToInt(value * 100.0f)) + "%";
}

juce::String formatDecibels(float db, int)
{
    return juce::String(db, 1) + " dB";
}

// A range whose default sits at a natural-feeling knob position.
Range skewedRange(float min, float max, float centre)
{
    Range range(min, max);
    range.setSkewForCentre(centre);
    return range;
}

std::unique_ptr<juce::AudioParameterFloat> makeFloat(const char* id, const char* name, Range range,
                                                     float defaultValue,
                                                     std::function<juce::String(float, int)> toText)
{
    return std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{id, ids::introducedIn_0_1}, name, range, defaultValue,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(std::move(toText)));
}

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(makeFloat(ids::masterGain, "Gain", Range(-48.0f, 6.0f, 0.1f), -6.0f, formatDecibels));

    layout.add(
        makeFloat(ids::shapeCutoff, "Cutoff", skewedRange(20.0f, 20000.0f, 1000.0f), 2000.0f, formatHertz));
    layout.add(makeFloat(ids::shapeResonance, "Resonance", Range(0.0f, 1.0f), 0.2f, formatPercent));

    layout.add(
        makeFloat(ids::shapeAttack, "Attack", skewedRange(0.5f, 10000.0f, 200.0f), 2.0f, formatMilliseconds));
    layout.add(
        makeFloat(ids::shapeDecay, "Decay", skewedRange(5.0f, 10000.0f, 400.0f), 300.0f, formatMilliseconds));
    layout.add(makeFloat(ids::shapeSustain, "Sustain", Range(0.0f, 1.0f), 0.7f, formatPercent));
    layout.add(makeFloat(ids::shapeRelease, "Release", skewedRange(5.0f, 20000.0f, 500.0f), 200.0f,
                         formatMilliseconds));

    return layout;
}

} // namespace elementary
