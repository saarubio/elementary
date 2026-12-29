#include "ui/JamPanel.h"

namespace elementary::ui
{
namespace
{
constexpr int padding = 22;
constexpr int headerHeight = 60;
const char* names[] = {"BASSLINE", "ACID", "LEAD", "PAD", "KICK"};

juce::Identifier key(const char* what, int element)
{
    return juce::Identifier("ui.jam." + juce::String(what) + "." + juce::String(element));
}

juce::Colour colourOf(int element)
{
    return element == static_cast<int>(choices::Element::kick)
               ? colours::kick
               : colours::factors[static_cast<size_t>(element)];
}
} // namespace

bool JamPanel::isOn(const juce::ValueTree& state, int element)
{
    return static_cast<bool>(state.getProperty(key("on", element), false));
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
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        auto& strip = strips[static_cast<size_t>(e)];
        strip.jam.setClickingTogglesState(true);
        strip.jam.setColour(juce::TextButton::buttonOnColourId, colours::paper);
        strip.jam.setColour(juce::TextButton::textColourOnId, colours::ink);
        giveLed(strip.jam);
        strip.jam.setTooltip("Jam: plays along with the element in front while Cubase is stopped");
        strip.jam.onClick = [this, e]
        {
            processor.getParameters().state.setProperty(
                key("on", e), strips[static_cast<size_t>(e)].jam.getToggleState(), nullptr);
            changed();
        };
        strip.level.setRange(-60.0, 6.0, 0.1);
        strip.level.setSkewFactorFromMidPoint(-12.0);
        strip.level.setDoubleClickReturnValue(true, 0.0);
        strip.level.setColour(juce::Slider::thumbColourId, colours::accent);
        strip.level.setColour(juce::Slider::trackColourId, colours::ink.withAlpha(0.6f));
        strip.level.setColour(juce::Slider::backgroundColourId, colours::lcdShade);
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

    jamMenu.setTextWhenNothingSelected("Jams: load...");
    jamMenu.setTooltip("Your jams: every element's sound, the patterns and this mix");
    jamMenu.onChange = [this]
    {
        const int index = jamMenu.getSelectedId() - 1;
        if (index >= 0 && index < jams.size() && presets.loadJam(jams[index]))
        {
            apply(processor.getParameters().state, processor);
            if (onOctave)
                onOctave(-1, 0); // every element's octave may have changed
        }
        jamMenu.setSelectedId(0, juce::dontSendNotification);
        repaint();
    };
    addAndMakeVisible(jamMenu);
    saveButton.setTooltip("Save this jam: every element's sound, the patterns and this mix (Jam #1...)");
    saveButton.onClick = [this] { openNaming(true); };
    closeButton.onClick = [this]
    {
        if (onClose)
            onClose();
    };
    confirmButton.onClick = [this]
    {
        if (presets.saveJam(nameBox.getText()))
            rebuildJamMenu();
        openNaming(false);
    };
    cancelButton.onClick = [this] { openNaming(false); };
    for (auto* c : std::initializer_list<juce::Component*>{&saveButton, &closeButton})
        addAndMakeVisible(c);
    for (auto* c : std::initializer_list<juce::Component*>{&confirmButton, &cancelButton, &nameBox})
        addChildComponent(c);
    nameBox.setFont(font(13.0f, true));
    nameBox.setColour(juce::TextEditor::backgroundColourId, colours::paper);
    nameBox.setColour(juce::TextEditor::textColourId, colours::ink);
    nameBox.setColour(juce::TextEditor::outlineColourId, colours::ink);
    nameBox.setIndents(8, 5);
    nameBox.setInputRestrictions(40);
    nameBox.onReturnKey = [this] { confirmButton.triggerClick(); };
    nameBox.onEscapeKey = [this] { openNaming(false); };
    neverTakeFocusDeep(*this);
    rebuildJamMenu();
}

void JamPanel::openNaming(bool open)
{
    nameBox.setVisible(open);
    confirmButton.setVisible(open);
    cancelButton.setVisible(open);
    jamMenu.setVisible(!open);
    saveButton.setVisible(!open);
    if (open)
    {
        nameBox.setText(presets.nextJamName(), false);
        nameBox.selectAll();
        nameBox.setWantsKeyboardFocus(true);
        nameBox.setMouseClickGrabsKeyboardFocus(true);
        nameBox.grabKeyboardFocus();
    }
    else
        nameBox.giveAwayKeyboardFocus();
}

void JamPanel::rebuildJamMenu()
{
    jams = presets.listJams();
    jamMenu.clear(juce::dontSendNotification);
    for (int i = 0; i < jams.size(); ++i)
        jamMenu.addItem(jams[i].getFileNameWithoutExtension(), i + 1);
    jamMenu.setTextWhenNothingSelected(jams.isEmpty() ? "No jams saved yet" : "Jams: load...");
}

void JamPanel::changed()
{
    apply(processor.getParameters().state, processor);
    repaint();
}

void JamPanel::refresh(int frontElement, bool cubasePlays)
{
    const auto& state = processor.getParameters().state;
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        auto& strip = strips[static_cast<size_t>(e)];
        strip.jam.setToggleState(e == frontElement || isOn(state, e), juce::dontSendNotification);
        strip.jam.setEnabled(e != frontElement);
        if (!strip.level.isMouseButtonDown())
            strip.level.setValue(gainDb(state, e), juce::dontSendNotification);
    }
    if (frontElement != front || cubasePlays != plays)
    {
        front = frontElement;
        plays = cubasePlays;
        repaint();
    }
    repaint(header); // the octaves and levels read out below are cheap to redraw
    for (auto& strip : strips)
        repaint(strip.octaveText), repaint(strip.levelText);
}

void JamPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    g.setColour(colours::ink);
    g.fillRect(getLocalBounds().removeFromTop(sizes::rule));
    auto tag = header.withWidth(120).withSizeKeepingCentre(120, 30).toFloat();
    g.fillRect(tag);
    g.setColour(colours::panel);
    g.setFont(labelFont(12.0f));
    g.drawText("JAM", tag, juce::Justification::centred);
    g.setColour(colours::ink);
    g.setFont(font(11.5f, true));
    g.drawFittedText(plays
                         ? "Cubase is playing: only the element in front plays (each track records its own)."
                         : "Cubase stopped: the ticked elements play with the one in front, from the same "
                           "keys, each at its own octave.",
                     note, juce::Justification::centredLeft, 2);

    const auto& state = processor.getParameters().state;
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        const auto& strip = strips[static_cast<size_t>(e)];
        g.setColour(colourOf(e).withAlpha(e == front || isOn(state, e) ? 1.0f : 0.45f));
        g.fillRect(strip.bounds);
        g.setColour(colours::ink);
        g.drawRect(strip.bounds, sizes::rule);
        g.fillRect(strip.title.toFloat());
        g.setColour(colourOf(e));
        g.setFont(labelFont(12.0f));
        g.drawText(names[e], strip.title, juce::Justification::centred);
        g.setColour(colours::ink);
        g.setFont(font(11.0f, true));
        if (e == front)
            g.drawText("IN FRONT", strip.title.translated(0, strip.title.getHeight() + 2),
                       juce::Justification::centred);
        const float db = gainDb(state, e);
        g.drawText(db <= -59.95f ? juce::String("Off") : juce::String(db, 1) + " dB", strip.levelText,
                   juce::Justification::centred);
        const int oct = octave(state, e);
        g.setFont(font(13.0f, true));
        g.drawText("C" + juce::String(oct - 2), strip.octaveText, juce::Justification::centred);
        drawPanelLabel(g, "Octave", strip.octaveText.translated(0, -18), juce::Justification::centred, 9.5f);
    }
}

void JamPanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    header = area.removeFromTop(headerHeight);
    auto top = header;
    top.removeFromLeft(136);
    closeButton.setBounds(top.removeFromRight(84).withSizeKeepingCentre(84, 30));
    top.removeFromRight(8);
    saveButton.setBounds(top.removeFromRight(110).withSizeKeepingCentre(110, 30));
    cancelButton.setBounds(saveButton.getBounds().withWidth(84));
    top.removeFromRight(8);
    const auto menuArea = top.removeFromRight(220).withSizeKeepingCentre(220, 30);
    jamMenu.setBounds(menuArea);
    nameBox.setBounds(menuArea.withTrimmedRight(70));
    confirmButton.setBounds(menuArea.withLeft(menuArea.getRight() - 64));
    note = top.reduced(8, 0);
    area.removeFromBottom(16);
    const int width = area.getWidth() / PluginProcessor::numElements;
    for (auto& strip : strips)
    {
        strip.bounds = area.removeFromLeft(width).reduced(6, 0);
        auto inside = strip.bounds.reduced(14, 12);
        strip.title = inside.removeFromTop(28);
        inside.removeFromTop(22);
        strip.jam.setBounds(inside.removeFromTop(32).withSizeKeepingCentre(100, 32));
        inside.removeFromTop(10);
        auto octaveRow = inside.removeFromBottom(34);
        inside.removeFromBottom(24);
        strip.down.setBounds(octaveRow.removeFromLeft(36));
        strip.up.setBounds(octaveRow.removeFromRight(36));
        strip.octaveText = octaveRow;
        strip.levelText = inside.removeFromBottom(20);
        strip.level.setBounds(inside.withSizeKeepingCentre(40, inside.getHeight()));
    }
}

} // namespace elementary::ui
