#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <optional>

// User presets on disk (v1.0.1). One file per preset, in the same wrapped XML as a project's
// state (schema number and all), so presets migrate exactly like projects do. Each element
// keeps its own folder: ~/Music/Elementary/Presets/Bassline/<name>.elmpreset.
// Message thread only: nothing here is touched by the audio thread.

namespace elementary::presets
{

class PresetLibrary
{
public:
    explicit PresetLibrary(juce::File rootFolder = defaultRoot());

    static juce::File defaultRoot();
    static constexpr const char* extension = ".elmpreset";

    juce::File folderFor(const juce::String& element) const;

    // Every preset of the element, sorted by name (case-insensitive, numbers in order).
    juce::Array<juce::File> list(const juce::String& element) const;

    // Where a preset with this name is saved; the name is made safe for a file name.
    juce::File fileFor(const juce::String& element, const juce::String& name) const;

    static juce::String nameOf(const juce::File& file);
    static juce::String cleanName(const juce::String& typed); // what fileFor would use, "" if nothing left

    // Writes the whole file first, then swaps it in, so a failed save never leaves half a preset.
    bool save(const juce::File& file, const juce::ValueTree& wrappedState) const;
    static std::optional<juce::ValueTree> read(const juce::File& file);
    static bool remove(const juce::File& file);

private:
    juce::File root;
};

} // namespace elementary::presets
