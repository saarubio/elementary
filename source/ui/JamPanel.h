#pragma once

#include "plugin/PluginProcessor.h"
#include "plugin/PresetManager.h"
#include "ui/Controls.h"

#include <array>
#include <functional>

namespace elementary::ui
{

// v1.8.0-rc.3, the Jam mixer (Saar: smaller, never over the element's controls): a bar under the
// preset row while JAM is on. Per element: its tick (playing in the jam: untick to stop it), its
// level and its octave. At the end, the jams: every element's sound, the patterns and this mix,
// saved and loaded together.
class JamPanel final : public juce::Component
{
public:
    JamPanel(PluginProcessor& processor, PresetManager& presets);

    std::function<void(int element, int octave)> onOctave; // the keyboard follows the one in front

    void refresh(int frontElement, bool cubasePlays);
    static constexpr int preferredHeight = 58;
    void paint(juce::Graphics& g) override;
    void resized() override;

    // The jam state, kept with the project (as "ui." properties: never inside an element preset).
    static bool isOn(const juce::ValueTree& state, int element); // ticked (default: all)
    static float gainDb(const juce::ValueTree& state, int element);
    static int octave(const juce::ValueTree& state, int element); // the keyboard's base octave, 3..6
    static void setOctave(juce::ValueTree& state, int element, int octave);
    static void apply(const juce::ValueTree& state, PluginProcessor& processor);

private:
    struct Strip
    {
        juce::TextButton jam{"ON"};
        juce::Slider level{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};
        juce::TextButton down{"-"}, up{"+"};
        juce::Rectangle<int> bounds, title, octaveText, levelText;
    };
    void changed();
    void rebuildJamMenu();
    void openNaming(bool open);

    PluginProcessor& processor;
    PresetManager& presets;
    std::array<Strip, PluginProcessor::numElements> strips;
    juce::ComboBox jamMenu;
    juce::TextButton saveButton{"SAVE JAM"}, closeButton{"CLOSE"}, confirmButton{"SAVE"},
        cancelButton{"CANCEL"};
    juce::TextEditor nameBox;
    juce::Array<juce::File> jams;
    juce::Rectangle<int> jamsArea;
    int front = 0;
    bool plays = false;
};

} // namespace elementary::ui
