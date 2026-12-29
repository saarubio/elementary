#pragma once

#include "core/ParameterIds.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <map>
#include <memory>

namespace elementary
{

// v1.8.0-rc.2, Jam: another element's sound, as it was left (its kept tree), for a second engine
// to play while you edit the one in front. One plain value per parameter, written on the message
// thread, read by the audio thread (atomics, so a value is never half-written). The kick's
// parameters, the genre and the standalone tempo are shared: they are read from the live
// parameters (an element's kept sound never holds them).
class JamStore
{
public:
    explicit JamStore(juce::AudioProcessorValueTreeState& live)
        : parameters(live)
    {
        for (auto* parameter : live.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            {
                const auto id = ranged->getParameterID();
                if (shared(id))
                    continue;
                auto value =
                    std::make_unique<std::atomic<float>>(ranged->convertFrom0to1(ranged->getDefaultValue()));
                values.emplace(id, std::move(value));
            }
    }

    static bool shared(const juce::String& id)
    {
        return id.startsWith("kick.") || id == ids::genre || id == ids::internalTempo;
    }

    // The sound: a parameter tree's PARAM children ("id", "value"); one it lacks takes its default.
    void load(const juce::ValueTree& sound)
    {
        for (auto* parameter : parameters.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            {
                const auto it = values.find(ranged->getParameterID());
                if (it == values.end())
                    continue;
                const auto saved = sound.getChildWithProperty("id", ranged->getParameterID());
                it->second->store(saved.isValid() ? static_cast<float>(saved.getProperty("value"))
                                                  : ranged->convertFrom0to1(ranged->getDefaultValue()));
            }
    }

    const std::atomic<float>* lookup(const juce::String& id) const
    {
        if (const auto it = values.find(id); it != values.end())
            return it->second.get();
        return parameters.getRawParameterValue(id);
    }

private:
    juce::AudioProcessorValueTreeState& parameters;
    std::map<juce::String, std::unique_ptr<std::atomic<float>>> values;
};

} // namespace elementary
