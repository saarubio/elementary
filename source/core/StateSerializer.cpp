#include "core/StateSerializer.h"

namespace elementary::state
{
namespace
{

const juce::Identifier rootType{"ElementaryState"};
const juce::Identifier schemaProperty{"schema"};
const juce::Identifier pluginVersionProperty{"pluginVersion"};

// One step per schema bump: migrate(tree, 1) turns schema 1 into schema 2, and so on.
// Steps are never edited after release; they only get added.
void migrateOneStep(juce::ValueTree& /*parameters*/, int fromSchema)
{
    switch (fromSchema)
    {
    default:
        jassertfalse; // A schema bump was made without a migration step.
        break;
    }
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

    const int savedSchema = saved.getProperty(schemaProperty, 1);

    // A project saved by a NEWER Elementary: load what we recognise, ignore the rest.
    // Unknown parameter IDs are skipped by the value tree state, so nothing breaks.
    for (int schema = savedSchema; schema < currentSchemaVersion; ++schema)
        migrateOneStep(parameters, schema);

    return parameters;
}

} // namespace elementary::state
