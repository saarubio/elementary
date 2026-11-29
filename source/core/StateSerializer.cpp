#include "core/StateSerializer.h"

#include "core/Choices.h"
#include "core/FactorModel.h"
#include "core/ModRouting.h"
#include "core/ParameterIds.h"

namespace elementary::state
{
namespace
{

const juce::Identifier rootType{"ElementaryState"};
const juce::Identifier schemaProperty{"schema"};
const juce::Identifier pluginVersionProperty{"pluginVersion"};
const juce::Identifier parameterType{"PARAM"};
const juce::Identifier idProperty{"id"};
const juce::Identifier valueProperty{"value"};

// Sets a saved parameter's plain value, adding it if the project predates it.
void setSavedValue(juce::ValueTree& parameters, const juce::String& id, float value)
{
    auto child = parameters.getChildWithProperty(idProperty, id);
    if (!child.isValid())
    {
        child = juce::ValueTree(parameterType);
        child.setProperty(idProperty, id, nullptr);
        parameters.appendChild(child, nullptr);
    }
    child.setProperty(valueProperty, value, nullptr);
}

// One step per schema bump: migrate(tree, 1) turns schema 1 into schema 2, and so on.
// Steps are never edited after release; they only get added.
void migrateOneStep(juce::ValueTree& parameters, int fromSchema)
{
    switch (fromSchema)
    {
    case 1:
        // v0.3 adds the Factors. A project made before them keeps its own values:
        // every Link switch starts off, so the Factors change nothing.
        for (int i = 0; i < factors::numLinkables; ++i)
            setSavedValue(parameters, factors::linkIdFor(factors::linkableAt(i)), 0.0f);
        // Before v0.3, Supersaw on Osc 2 played a single saw. Keep that sound.
        if (const auto osc2 = parameters.getChildWithProperty(idProperty, ids::osc2Wave);
            osc2.isValid() && juce::roundToInt(static_cast<float>(osc2.getProperty(valueProperty))) ==
                                  static_cast<int>(choices::OscWave::supersaw))
            setSavedValue(parameters, ids::osc2Wave, static_cast<float>(choices::OscWave::saw));
        break;
    case 2:
        // v0.12 saves edited SEQ patterns as a child of the parameter tree ("SeqEdits").
        // A project from before has none: it plays the factory patterns. Nothing to change.
        break;
    case 3:
    {
        // v1.1: each LFO had one target (Cutoff, Pitch, Osc mix, Width, Volume) and a depth.
        // Those become routes 1-3, which apply them exactly as before; the old parameters stay
        // in the list but do nothing now. LFO 3 stays an LFO only if it was in use (new sounds
        // start with two).
        auto savedFloat = [&parameters](const char* id, float fallback)
        {
            const auto child = parameters.getChildWithProperty(idProperty, id);
            return child.isValid() ? static_cast<float>(child.getProperty(valueProperty)) : fallback;
        };
        const choices::LfoTarget oldDefaults[ids::numLfos] = {
            choices::LfoTarget::cutoff, choices::LfoTarget::volume, choices::LfoTarget::width};
        int route = 0;
        bool lfo3InUse = false;
        for (int i = 0; i < ids::numLfos; ++i)
        {
            const float depth = savedFloat(ids::lfoDepth[i], 0.0f);
            if (depth < 0.0005f) // the engine skipped these before v1.1 too
                continue;
            const int oldTarget =
                juce::roundToInt(savedFloat(ids::lfoTarget[i], static_cast<float>(oldDefaults[i])));
            setSavedValue(parameters, ids::routeSource[route], static_cast<float>(i + 1));
            setSavedValue(
                parameters, ids::routeTarget[route],
                static_cast<float>(modulation::destination::cutoff + juce::jlimit(0, 4, oldTarget)));
            setSavedValue(parameters, ids::routeDepth[route], depth);
            ++route;
            lfo3InUse = lfo3InUse || i == 2;
        }
        // UNI's default became on in v1.1: keep each old LFO's polarity as it was (off if unsaved).
        for (int i = 0; i < ids::numLfos; ++i)
            setSavedValue(parameters, ids::lfoUnipolar[i], savedFloat(ids::lfoUnipolar[i], 0.0f));
        setSavedValue(parameters, ids::modType[0], static_cast<float>(modulation::Type::lfo));
        setSavedValue(parameters, ids::modType[1], static_cast<float>(modulation::Type::lfo));
        setSavedValue(parameters, ids::modType[2],
                      static_cast<float>(lfo3InUse ? modulation::Type::lfo : modulation::Type::off));
        setSavedValue(parameters, ids::modType[3], static_cast<float>(modulation::Type::off));
        break;
    }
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
