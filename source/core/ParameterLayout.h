#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace elementary
{

// Builds every host-visible parameter. The order here is the order Cubase lists them.
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace elementary
