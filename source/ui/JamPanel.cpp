#include "ui/JamPanel.h"

namespace elementary::ui
{
namespace
{
juce::Identifier key(const char* what, int element)
{
    return juce::Identifier("ui.jam." + juce::String(what) + "." + juce::String(element));
}

} // namespace

bool JamPanel::isOn(const juce::ValueTree& state, int element)
{
    return static_cast<bool>(state.getProperty(key("on", element), true));
}

float JamPanel::gainDb(const juce::ValueTree& state, int element)
{
    return static_cast<float>(state.getProperty(key("gain", element), 0.0f));
}

int JamPanel::octave(const juce::ValueTree& state, int element)
{
    return juce::jlimit(3, 6, static_cast<int>(state.getProperty(key("octave", element), 4)));
}

void JamPanel::setOctave(juce::ValueTree& state, int element, int newOctave)
{
    state.setProperty(key("octave", element), juce::jlimit(3, 6, newOctave), nullptr);
}

void JamPanel::apply(const juce::ValueTree&, PluginProcessor& processor)
{
    processor.loadJamState();
}

JamPanel::JamPanel(PluginProcessor& processorToUse, PresetManager& presetsToUse)
    : processor(processorToUse)
    , presets(presetsToUse)
{
    neverTakeFocus(*this);
    setInterceptsMouseClicks(false, true); // a tab's empty part still chooses the element
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        auto& strip = strips[static_cast<size_t>(e)];
        strip.jam.setClickingTogglesState(true);
        strip.jam.setColour(juce::TextButton::buttonOnColourId, colours::paper);
        strip.jam.setColour(juce::TextButton::textColourOnId, colours::ink);
        giveLed(strip.jam);
        strip.jam.setTooltip(
            "On: this element plays in the jam. Off: it falls silent (on again: it plays on)");
        strip.jam.onClick = [this, e]
        {
            processor.getParameters().state.setProperty(
                key("on", e), strips[static_cast<size_t>(e)].jam.getToggleState(), nullptr);
            changed();
        };
        strip.level.setRange(-60.0, 6.0, 0.1);
        strip.level.setSkewFactorFromMidPoint(-12.0);
        strip.level.setDoubleClickReturnValue(true, 0.0);
        strip.level.setColour(juce::Slider::trackColourId, colours::accent);
        strip.level.setColour(juce::Slider::thumbColourId, colours::accent); // the bar
        strip.level.setSliderStyle(juce::Slider::LinearBarVertical);
        strip.level.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        strip.level.setTooltip("Its level in the jam (double-click: 0 dB)");
        strip.level.onValueChange = [this, e]
        {
            processor.getParameters().state.setProperty(
                key("gain", e), strips[static_cast<size_t>(e)].level.getValue(), nullptr);
            changed();
        };
        for (auto* button : {&strip.down, &strip.up})
        {
            const int delta = button == &strip.down ? -1 : 1;
            button->setTooltip(delta < 0 ? "Its octave down" : "Its octave up");
            button->onClick = [this, e, delta]
            {
                auto state = processor.getParameters().state;
                setOctave(state, e, octave(state, e) + delta);
                if (onOctave)
                    onOctave(e, octave(state, e));
                changed();
            };
        }
        for (auto* c :
             std::initializer_list<juce::Component*>{&strip.jam, &strip.level, &strip.down, &strip.up})
            addAndMakeVisible(c);
    }
    neverTakeFocusDeep(*this);
}

void JamPanel::setTabs(const std::array<juce::Rectangle<int>, PluginProcessor::numElements>& tabs)
{
    for (size_t e = 0; e < strips.size(); ++e)
    {
        auto& strip = strips[e];
        // Under the tab's name: ON, the octave and the level in dB on the left; the fader right.
        auto area = tabs[e].reduced(6, 6).withTrimmedTop(38);
        strip.level.setBounds(area.removeFromRight(18).reduced(0, 2));
        area.removeFromRight(4);
        strip.jam.setBounds(area.removeFromTop(22));
        area.removeFromTop(6);
        auto octaveRow = area.removeFromTop(20);
        strip.down.setBounds(octaveRow.removeFromLeft(16));
        strip.up.setBounds(octaveRow.removeFromRight(16));
        strip.octaveText = octaveRow;
        area.removeFromTop(4);
        strip.levelText = area.removeFromTop(14);
    }
    repaint();
}

void JamPanel::changed()
{
    apply(processor.getParameters().state, processor);
    repaint();
}

void JamPanel::refresh(int frontElement, bool)
{
    auto state = processor.getParameters().state;
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        // A note on an unticked element in front ticks it (the audio thread did): the box follows.
        if (processor.isJamOn(e) != isOn(state, e))
            state.setProperty(key("on", e), processor.isJamOn(e), nullptr);
        auto& strip = strips[static_cast<size_t>(e)];
        strip.jam.setToggleState(isOn(state, e), juce::dontSendNotification);
        if (!strip.level.isMouseButtonDown())
            strip.level.setValue(gainDb(state, e), juce::dontSendNotification);
    }
    if (frontElement != front)
    {
        front = frontElement;
        repaint();
    }
    for (auto& strip : strips)
        repaint(strip.octaveText.getUnion(strip.levelText));
}

void JamPanel::paint(juce::Graphics& g)
{
    const auto& state = processor.getParameters().state;
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        const auto& strip = strips[static_cast<size_t>(e)];
        // The fader's slot (the bar fills it from below).
        const auto slot = strip.level.getBounds().toFloat().expanded(1.5f);
        g.setColour(colours::lcdShade);
        g.fillRect(slot);
        g.setColour(colours::ink);
        g.drawRect(slot, 1.5f);
        const bool kick = e == static_cast<int>(choices::Element::kick);
        g.setColour(e == front ? (kick ? colours::kick : colours::panel) : colours::ink);
        g.setFont(font(11.0f, true));
        g.drawText("C" + juce::String(octave(state, e) - 2), strip.octaveText, juce::Justification::centred);
        g.setFont(font(9.5f, true));
        const float db = gainDb(state, e);
        g.drawText(db <= -59.95f ? juce::String("Off") : juce::String(db, 1) + " dB", strip.levelText,
                   juce::Justification::centred);
    }
}

void JamPanel::showJamsMenu(juce::Component& target, PresetManager& presets, std::function<void()> afterLoad)
{
    const auto jams = presets.listJams();
    juce::PopupMenu menu;
    menu.addSectionHeader("Jams: every element's sound, the patterns and the mix");
    if (jams.isEmpty())
        menu.addItem(-1, "No jams saved yet", false);
    for (int i = 0; i < jams.size(); ++i)
        menu.addItem(100 + i, jams[i].getFileNameWithoutExtension());
    menu.addSeparator();
    menu.addItem(1, "Save jam...");
    juce::Component::SafePointer<juce::Component> safe(&target);
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(&target),
        [safe, &presets, jams, afterLoad](int result)
        {
            if (safe == nullptr || result == 0)
                return;
            if (result >= 100 && result - 100 < jams.size())
            {
                if (presets.loadJam(jams[result - 100]) && afterLoad)
                    afterLoad();
                return;
            }
            if (result != 1)
                return;
            auto* window = new juce::AlertWindow(
                "Save jam", "A name for this jam:", juce::MessageBoxIconType::NoIcon, safe.getComponent());
            window->addTextEditor("name", presets.nextJamName());
            window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
            window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            window->enterModalState(true,
                                    juce::ModalCallbackFunction::create(
                                        [window, &presets](int button)
                                        {
                                            if (button == 1)
                                                presets.saveJam(window->getTextEditorContents("name"));
                                        }),
                                    true);
        });
}

} // namespace elementary::ui
