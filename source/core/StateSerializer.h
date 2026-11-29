#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <optional>

namespace elementary::state
{

// Bump when the saved layout changes, and add a migration step in StateSerializer.cpp.
// Old projects must always load: a newer Elementary reads every older schema.
//   1: v0.1 and v0.2
//   2: v0.3, Factors and Link switches
//   3: v0.12, edited SEQ patterns
//   4: v1.1, modulation routes (each LFO's own target and depth become routes)
inline constexpr int currentSchemaVersion = 4;

// Wraps the parameter tree with the schema version and the plugin version that saved it.
juce::ValueTree wrap(const juce::ValueTree& parameters);

// Unwraps a saved state, migrating it to the current schema.
// Returns nothing if the data is not an Elementary state at all.
std::optional<juce::ValueTree> unwrap(const juce::ValueTree& saved, const juce::Identifier& parametersType);

} // namespace elementary::state
