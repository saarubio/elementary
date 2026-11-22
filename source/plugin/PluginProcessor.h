#pragma once

#include "dsp/Engine.h"
#include "plugin/ParameterSnapshot.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>

namespace elementary
{

class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override = default;

    // Audio
    void prepareToPlay(double sampleRate, int maximumBlockSize) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;

    // Host information
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // Programs: Elementary has no host programs; state lives in getStateInformation.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    // State: saved inside the Cubase project
    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Editor
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }
    double getCurrentBpm() const noexcept { return currentBpm.load(); }
    bool isTempoFromHost() const noexcept { return tempoFromHost.load(); }
    const ParameterSnapshot& getSnapshot() const noexcept { return snapshot; }

    static constexpr bool isDevBuild = ELEMENTARY_IS_DEV != 0;

private:
    static constexpr double fallbackBpm = 120.0;

    juce::AudioProcessorValueTreeState parameters;
    ParameterSnapshot snapshot;
    juce::MidiKeyboardState keyboardState;
    dsp::Engine engine;
    dsp::EngineSettings settings;
    double sampleRate = 44100.0;
    double freeRunningPpq = 0.0;
    std::atomic<double> currentBpm{fallbackBpm};
    std::atomic<bool> tempoFromHost{false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};

} // namespace elementary
