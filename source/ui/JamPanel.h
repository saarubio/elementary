#pragma once

#include "plugin/PluginProcessor.h"
#include "plugin/PresetManager.h"
#include "ui/Controls.h"

#include <array>
#include <functional>

namespace elementary::ui
{

// v1.8.0-rc.2, Jam (Saar): over the page, from the JAM button. One strip per element: JAM (play
// along while Cubase is stopped; the element in front always plays), its level in the mix, and
// its octave (each element keeps its own; the keys play every jamming element at its own). On
// top, the jams: every element's sound, the patterns and this mix, saved and loaded together.
class JamPanel final : public juce::Component
{
public:
    JamPanel(PluginProcessor& processor, PresetManager& presets);

    std::function<void()> onClose;
    std::function<void(int element, int octave)> onOctave; // the keyboard follows the one in front

    void refresh(int frontElement, bool cubasePlays);
    void paint(juce::Graphics& g) override;
    void resized() override;

    // The jam state, kept with the project (as "ui." properties: never inside an element preset).
    static bool isOn(const juce::ValueTree& state, int element);
    static float gainDb(const juce::ValueTree& state, int element);
    static int octave(const juce::ValueTree& state, int element); // the keyboard's base octave, 3..6
    static void setOctave(juce::ValueTree& state, int element, int octave);
    static void apply(const juce::ValueTree& state, PluginProcessor& processor);

private:
    struct Strip
    {
        juce::TextButton jam{"JAM"};
        juce::Slider level{juce::Slider::LinearVertical, juce::Slider::NoTextBox};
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
    juce::Rectangle<int> header, note;
    int front = 0;
    bool plays = false;
};

} // namespace elementary::ui
