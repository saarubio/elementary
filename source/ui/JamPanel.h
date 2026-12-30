#pragma once

#include "plugin/PluginProcessor.h"
#include "plugin/PresetManager.h"
#include "ui/Controls.h"

#include <array>
#include <functional>

namespace elementary::ui
{

// v1.8.0-rc.4, the Jam mixer, in the element tabs themselves (Saar), while JAM is on. In each tab
// under its name: its octave and its level on a vertical fader. Its ON is the square in the tab's
// corner (rc.5; FrontPanel draws it and calls toggleOn). Lies over the header; clicks on a tab's empty part
// go through to the tab.
class JamPanel final : public juce::Component
{
public:
    JamPanel(PluginProcessor& processor, PresetManager& presets);

    std::function<void(int element, int octave)> onOctave; // the keyboard follows the one in front

    void toggleOn(int element); // rc.5: the tab's square (lit = in the jam)
    void setTabs(const std::array<juce::Rectangle<int>, PluginProcessor::numElements>& tabs);
    void refresh(int frontElement, bool cubasePlays);
    void paint(juce::Graphics& g) override;
    void resized() override {}

    // The jam state, kept with the project (as "ui." properties: never inside an element preset).
    static bool isOn(const juce::ValueTree& state, int element); // ticked (default: all)
    static float gainDb(const juce::ValueTree& state, int element);
    static int octave(const juce::ValueTree& state, int element); // the keyboard's base octave, 3..6
    static void setOctave(juce::ValueTree& state, int element, int octave);
    static void apply(const juce::ValueTree& state, PluginProcessor& processor);

    // The jams (every element's sound, the patterns and this mix): the JAMS button's menu.
    static void showJamsMenu(juce::Component& target, PresetManager& presets,
                             std::function<void()> afterLoad);

private:
    struct Strip
    {
        juce::Slider level{juce::Slider::LinearBarVertical, juce::Slider::NoTextBox};
        juce::TextButton down{"-"}, up{"+"};
        juce::Rectangle<int> octaveText, levelText;
    };
    void changed();

    PluginProcessor& processor;
    PresetManager& presets;
    std::array<Strip, PluginProcessor::numElements> strips;
    int front = 0;
};

} // namespace elementary::ui
