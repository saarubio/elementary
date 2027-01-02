#pragma once

#include "core/PresetLibrary.h"
#include "plugin/PluginProcessor.h"

// User presets (v1.0.1), as the front panel uses them. A preset is the whole sound: every
// parameter (Factors, Link switches, every knob, the play strip) and the edited SEQ patterns.
// Only the standalone tempo is left out, and the window's own settings (view, size).
// Loading sets each parameter as one user gesture, so Cubase sees (and can record) the
// change and marks the project as changed. The project remembers which preset it came from;
// the name is marked when the sound no longer matches the file.
// v1.7.0-rc.6: a preset with the kick sets it when loaded; one without leaves the kick as it is.
// v1.8: the kick is an element of its own: a Kick preset holds the kick, the others never do.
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
    bool save(bool withKick); // over the loaded preset
    bool saveAs(const juce::String& name, bool withKick);

    // v1.8.0-rc.2, Jam: each element's kept sound into its Jam engine (after a switch, a load).
    void refreshJam();
    // rc.3: JAM on or off. On: every element latches (Saar); off: everything stops.
    void setJamMode(bool on);
    // rc.17 (Saar: back to the last jam after Jam off and on): pausing, or leaving Jam, remembers
    // the keys every element played from, with the project; resuming plays them again from bar 1,
    // turning Jam on when it is off.
    void pauseJam();
    void resumeJam();
    bool canResumeJam() const;
    // Jams (Saar: "save global preset, all elements"): every element's sound, the patterns, the
    // kick and the jam's mix, in ~/Music/Elementary/Presets/Jams.
    juce::Array<juce::File> listJams() const { return library.list("Jams"); }
    juce::String nextJamName() const; // "Jam #1", "Jam #2"...
    juce::File currentJam() const;    // rc.15: the jam last loaded or saved; none: an empty file
    bool saveJam(const juce::String& name);
    bool loadJam(const juce::File& file);
    bool kickElement() const; // Bassline or Acid: the elements with a kick
    bool currentHasKick() const { return baselineWithKick; }
    bool removeCurrent();

private:
    juce::ValueTree initialSound() const;
    juce::ValueTree initialSound(choices::Element element) const;
    juce::ValueTree captureSound(bool withKick) const;
    juce::String fingerprintNow() const;
    juce::String fingerprintOf(const juce::ValueTree& parameters) const;
    void apply(const juce::ValueTree& parameters, bool withPatterns = true);
    void setCurrent(const juce::File& file, const juce::String& fingerprint, bool withKick);
    bool skipped(const juce::String& parameterId, bool withKick = true) const;

    void rememberJamKeys();
    juce::ValueTree jamLatched(juce::ValueTree sound) const; // rc.4
    PluginProcessor& processor;
    presets::PresetLibrary library;
    juce::String baseline;        // the fingerprint of the loaded preset
    bool baselineWithKick = true; // the loaded preset has the kick (else the kick is not compared)
};

} // namespace elementary
