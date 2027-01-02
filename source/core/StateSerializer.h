#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <optional>

namespace elementary::state
{

// The saved layout's version. Before v2.0 there are no migrations (Saar, 2026-12-14: no effort
// for backward compatibility at this stage), with one exception he asked for (2027-01-02, "I have
// a couple of jams I like"); from v2.0, a bump comes with a migration step.
//   5: v1.5.2, the cleanup (schemas 1 to 4 and their migrations removed)
//   6: v1.8.0-rc.16, the Osc and Sub Levels as core/Levels.h reads them. Older sounds have theirs
//      converted as they are read, to the same mix; the files stay as they are.
inline constexpr int currentSchemaVersion = 6;

// Wraps the parameter tree with the schema version and the plugin version that saved it.
juce::ValueTree wrap(const juce::ValueTree& parameters);

// Unwraps a saved state.
// Returns nothing if the data is not an Elementary state at all.
std::optional<juce::ValueTree> unwrap(const juce::ValueTree& saved, const juce::Identifier& parametersType);

} // namespace elementary::state
