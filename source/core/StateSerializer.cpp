#include "core/StateSerializer.h"

namespace elementary::state
{
namespace
{

const juce::Identifier rootType{"ElementaryState"};
const juce::Identifier schemaProperty{"schema"};
const juce::Identifier pluginVersionProperty{"pluginVersion"};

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

    // No migrations before v2.0 (Saar, 2026-12-14): what the state has is loaded as it is. IDs
    // this version does not know are skipped by the value tree state; missing ones keep their
    // defaults.
    return parameters;
}

} // namespace elementary::state
