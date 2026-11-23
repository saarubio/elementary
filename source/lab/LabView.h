#pragma once

#include "lab/LabAnalysis.h"
#include "ui/Controls.h"

#include <memory>

namespace elementary::lab
{

// The LAB page (Elementary Dev only): one visual per measurement, on LCD panels.
//  Row 1: spectrum (live, average, reference) | phase scope with correlation and
//         low-end mono | levels (LUFS, true peak, DC, crest) | reference comparison
//  Row 2: note starts overlaid | envelope trace | clicks and CPU | self-tests
class LabView final : public juce::Component, private juce::Timer
{
public:
    explicit LabView(LabTap& tap);
    ~LabView() override;

    void setSampleRate(double sampleRate) { analysis.setSampleRate(sampleRate); }
    void refresh(const ui::Frame& frame); // keeps the settings the self-tests use
    void visibilityChanged() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    void paintSpectrum(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintPhase(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintLevels(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintReference(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintStarts(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintEnvelope(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintClicksAndCpu(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintTests(juce::Graphics& g, juce::Rectangle<int> area) const;

    void loadReference();

    LabTap& tap;
    LabAnalysis analysis;
    dsp::EngineSettings settings;
    std::vector<TestResult> tests;
    juce::TextButton resetButton{"RESET"}, loadButton{"LOAD WAV"}, testButton{"RUN TESTS"};
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<juce::Rectangle<int>, 8> panels;
    bool listening = false;
};

} // namespace elementary::lab
