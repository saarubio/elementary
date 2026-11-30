#pragma once

#include "core/PresetLibrary.h"
#include "plugin/PluginProcessor.h"

// User presets (v1.0.1), as the front panel uses them. A preset is the whole sound: every
// parameter (Factors, Link switches, every knob, the play strip) and the edited SEQ patterns.
// Only the standalone tempo is left out, and the window's own settings (view, size).
// Loading sets each parameter as one user gesture, so Cubase sees (and can record) the
// change and marks the project as changed. The project remembers which preset it came from;
// the name is marked when the sound no longer matches the file.
// Message thread only.

namespace elementary
{

class PresetManager
{
public:
    explicit PresetManager(PluginProcessor& processor,
                           presets::PresetLibrary library = presets::PresetLibrary());

    juce::String element() const; // the folder: "Bassline"
    juce::Array<juce::File> list() const { return library.list(element()); }
    juce::File current() const; // empty when no preset is loaded
    juce::String currentName() const;
    juce::File fileFor(const juce::String& name) const { return library.fileFor(element(), name); }
    juce::File folder() const { return library.folderFor(element()); }

    // True when the sound differs from the loaded preset. Cheap enough for a UI timer.
    bool isChanged() const;

    bool load(const juce::File& file);
    void loadInit(); // the element's default sound (element and genre kept)
    // v1.2: the element tabs. The element being left is remembered in the project; the one
    // arriving comes back as it was left, or starts from its own sound the first time.
    void switchElement(choices::Element element);
    choices::Element currentElement() const;
    bool step(int direction); // the arrows: next or previous preset, wrapping around
    bool save();              // over the loaded preset
    bool saveAs(const juce::String& name);
    bool removeCurrent();

private:
    juce::ValueTree initialSound() const;
    juce::ValueTree initialSound(choices::Element element) const;
    juce::ValueTree captureSound() const;
    juce::String fingerprintNow() const;
    juce::String fingerprintOf(const juce::ValueTree& parameters) const;
    void apply(const juce::ValueTree& parameters, bool withPatterns = true);
    void setCurrent(const juce::File& file, const juce::String& fingerprint);
    bool skipped(const juce::String& parameterId) const;

    PluginProcessor& processor;
    presets::PresetLibrary library;
    juce::String baseline; // the fingerprint of the loaded preset
};

} // namespace elementary
