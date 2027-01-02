#include "core/StateSerializer.h"

#include "core/Levels.h"
#include "core/ParameterIds.h"

namespace elementary::state
{
namespace
{

const juce::Identifier rootType{"ElementaryState"};
const juce::Identifier schemaProperty{"schema"};
const juce::Identifier pluginVersionProperty{"pluginVersion"};

const juce::Identifier idProperty{"id"};
const juce::Identifier valueProperty{"value"};

// Schema 5 to 6: a Level was the plain gain of an untrimmed wave; now a fader over equally loud
// waves. The knob that gives the same gain (100% at most: a square stood up to 4.8 dB higher).
void convertLevels(juce::ValueTree sound)
{
    const auto find = [&sound](const char* id) { return sound.getChildWithProperty(idProperty, id); };
    const auto convert =
        [&find](const char* levelId, const char* waveId, choices::OscWave defaultWave, bool sub)
    {
        auto level = find(levelId);
        if (!level.isValid())
            return;
        auto wave = defaultWave;
        if (const auto saved = find(waveId); saved.isValid())
        {
            const int index = juce::roundToInt(static_cast<float>(saved.getProperty(valueProperty)));
            wave = sub ? choices::toOscWave(static_cast<choices::SubWave>(index))
                       : static_cast<choices::OscWave>(index);
        }
        level.setProperty(valueProperty, levels::knobFor(level.getProperty(valueProperty), wave), nullptr);
    };
    convert(ids::osc1Level, ids::osc1Wave, choices::OscWave::saw, false);
    convert(ids::osc2Level, ids::osc2Wave, choices::OscWave::square, false);
    convert(ids::subLevel, ids::subWave, choices::OscWave::sine, true);
}

} // namespace

juce::ValueTree wrap(const juce::ValueTree& parameters)
{
    juce::ValueTree root(rootType);
    root.setProperty(schemaProperty, currentSchemaVersion, nullptr);
    root.setProperty(pluginVersionProperty, JucePlugin_VersionString, nullptr);
    root.appendChild(parameters.createCopy(), nullptr);
    return root;
}

std::optional<juce::ValueTree> unwrap(const juce::ValueTree& saved, const juce::Identifier& parametersType)
{
    if (!saved.hasType(rootType))
        return std::nullopt;

    auto parameters = saved.getChildWithName(parametersType).createCopy();
    if (!parameters.isValid())
        return std::nullopt;

    if (static_cast<int>(saved.getProperty(schemaProperty, 0)) < 6)
    {
        convertLevels(parameters);
        // The elements kept beside the one in front (a project, a jam).
        for (auto kept : parameters.getChildWithName("ElementMemory"))
            convertLevels(kept);
    }

    // No other migrations before v2.0 (Saar, 2026-12-14): what the state has is loaded as it is.
    // IDs this version does not know are skipped by the value tree state; missing ones keep their
    // defaults.
    return parameters;
}

} // namespace elementary::state
