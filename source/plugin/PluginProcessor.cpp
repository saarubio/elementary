#include "plugin/PluginProcessor.h"

#include "core/ParameterIds.h"
#include "core/ParameterLayout.h"
#include "core/StateSerializer.h"
#include "plugin/PluginEditor.h"

namespace elementary
{
namespace
{

const juce::Identifier parametersType{"Parameters"};

} // namespace

PluginProcessor::PluginProcessor()
    : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , parameters(*this, nullptr, parametersType, createParameterLayout())
{
    auto raw = [this](const char* id) { return parameters.getRawParameterValue(id); };

    voiceParameters.cutoffHz = raw(ids::shapeCutoff);
    voiceParameters.resonance = raw(ids::shapeResonance);
    voiceParameters.attackMs = raw(ids::shapeAttack);
    voiceParameters.decayMs = raw(ids::shapeDecay);
    voiceParameters.sustain = raw(ids::shapeSustain);
    voiceParameters.releaseMs = raw(ids::shapeRelease);
    gainDb = raw(ids::masterGain);
    releaseMs = voiceParameters.releaseMs;

    synth.addSound(new dsp::PlaceholderSound());
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice(new dsp::PlaceholderVoice(voiceParameters));
}

void PluginProcessor::prepareToPlay(double sampleRate, int maximumBlockSize)
{
    synth.setCurrentPlaybackSampleRate(sampleRate);
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<dsp::PlaceholderVoice*>(synth.getVoice(i)))
            voice->prepare(sampleRate, maximumBlockSize);

    gain.reset(sampleRate, 0.05);
    gain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(gainDb->load(), -48.0f));
}

void PluginProcessor::releaseResources()
{
    synth.allNotesOff(0, false);
}

void PluginProcessor::reset()
{
    // Hosts call this on transport jumps and offline renders: silence everything.
    synth.allNotesOff(0, false);
    keyboardState.reset();
}

bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void PluginProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    if (numSamples == 0) // Some hosts send empty blocks to flush parameter changes.
        return;

    keyboardState.processNextMidiBuffer(midi, 0, numSamples, true);
    synth.renderNextBlock(buffer, midi, 0, numSamples);

    gain.setTargetValue(juce::Decibels::decibelsToGain(gainDb->load(), -48.0f));
    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float g = gain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.getWritePointer(channel)[sample] *= g;
    }
}

double PluginProcessor::getTailLengthSeconds() const
{
    return static_cast<double>(releaseMs->load()) / 1000.0;
}

void PluginProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (auto xml = state::wrap(parameters.copyState()).createXml())
        copyXmlToBinary(*xml, destination);
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr)
        return;

    if (auto restored = state::unwrap(juce::ValueTree::fromXml(*xml), parametersType))
        parameters.replaceState(*restored);
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor(*this);
}

} // namespace elementary

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new elementary::PluginProcessor();
}
