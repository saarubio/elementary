#include "ui/PresetBar.h"

namespace elementary::ui
{
namespace
{

constexpr int arrowWidth = 42;
constexpr int gap = 6;

// rc.6: "Save the kick with this preset?", over the whole window, the rest dimmed and blocked.
class KickQuestion final : public juce::Component
{
public:
    KickQuestion(bool kickIsOn, bool suggestWithKick, std::function<void(int)> onAnswer)
        : answer(std::move(onAnswer))
        , kickOn(kickIsOn)
    {
        int index = 0;
        for (auto* button : {&withButton, &withoutButton, &cancelButton})
        {
            const bool primary = (index == 0 && suggestWithKick) || (index == 1 && !suggestWithKick);
            button->setColour(juce::TextButton::buttonColourId, primary ? colours::ink : colours::paper);
            button->setColour(juce::TextButton::textColourOffId, primary ? colours::kick : colours::ink);
            const int choice = index++;
            button->onClick = [this, choice]
            {
                if (answer)
                    answer(choice);
            };
            addAndMakeVisible(*button);
            neverTakeFocus(*button);
        }
        withButton.setTooltip("Loading this preset will set the kick: on or off, and every kick knob");
        withoutButton.setTooltip("Loading this preset will leave your kick as it is");
        setInterceptsMouseClicks(true, true);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(colours::ink.withAlpha(0.45f));
        const auto box = card().toFloat();
        g.setColour(colours::kick);
        g.fillRoundedRectangle(box, 8.0f);
        g.setColour(colours::ink);
        g.drawRoundedRectangle(box.reduced(0.75f), 8.0f, 1.5f);
        auto inside = card().reduced(24, 18);
        g.setFont(font(17.0f, true));
        g.drawText("Save the kick with this preset?", inside.removeFromTop(26),
                   juce::Justification::centredLeft);
        inside.removeFromTop(8);
        g.setFont(font(12.5f));
        g.drawFittedText("With the kick: loading the preset sets the kick too (on or off, and every kick "
                         "knob). Without: loading it leaves your kick as it is.",
                         inside.removeFromTop(40), juce::Justification::topLeft, 3);
        g.setFont(font(12.0f, true));
        g.drawText(juce::String("The kick is ") + (kickOn ? "on" : "off") + " now.", inside.removeFromTop(18),
                   juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto row = card().reduced(24, 18).removeFromBottom(28);
        withButton.setBounds(row.removeFromLeft(150));
        row.removeFromLeft(10);
        withoutButton.setBounds(row.removeFromLeft(150));
        cancelButton.setBounds(row.removeFromRight(100));
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!card().contains(e.getPosition()) && answer)
            answer(2); // a click outside: cancel
    }

private:
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre(480, 196); }

    std::function<void(int)> answer;
    bool kickOn = false;
    juce::TextButton withButton{"WITH KICK"}, withoutButton{"WITHOUT KICK"}, cancelButton{"CANCEL"};
};

} // namespace

PresetBar::~PresetBar() = default;

void PresetBar::askKickThen(std::function<bool(bool withKick)> save)
{
    if (!presets.kickElement())
    {
        message = save(false) ? juce::String() : juce::String("Could not save the preset");
        changed();
        return;
    }
    auto* window = getTopLevelComponent();
    const bool kickOn = presets.kickIsOn();
    // Suggest what the preset already does; a new one with the kick if it is on.
    const bool suggest = presets.current() != juce::File() ? presets.currentHasKick() : kickOn;
    juce::Component::SafePointer<PresetBar> safe(this);
    auto question = std::make_unique<KickQuestion>(
        kickOn, suggest,
        [safe, save](int choice)
        {
            // Closed after this click has finished.
            juce::MessageManager::callAsync(
                [safe, save, choice]
                {
                    if (safe == nullptr)
                        return;
                    auto& bar = *safe;
                    bar.closeKickQuestion();
                    if (choice < 2)
                        bar.message =
                            save(choice == 0) ? juce::String() : juce::String("Could not save the preset");
                    bar.changed();
                });
        });
    question->setBounds(window->getLocalBounds());
    window->addAndMakeVisible(*question);
    question->toFront(false);
    kickQuestion = std::move(question);
}

void PresetBar::closeKickQuestion()
{
    kickQuestion.reset();
}

PresetBar::PresetBar(PresetManager& presetsToUse)
    : presets(presetsToUse)
{
    for (auto* button : {&previous, &next, &confirmButton, &cancelButton})
    {
        addAndMakeVisible(*button);
        neverTakeFocus(*button);
    }
    previous.setTooltip("Previous preset");
    next.setTooltip("Next preset");
    previous.onClick = [this]
    {
        if (presets.step(-1))
            changed();
    };
    next.onClick = [this]
    {
        if (presets.step(1))
            changed();
    };
    confirmButton.onClick = [this] { confirm(); };
    cancelButton.onClick = [this] { close(); };

    addChildComponent(nameEditor);
    nameEditor.setFont(font(16.0f, true));
    nameEditor.setColour(juce::TextEditor::backgroundColourId, colours::paper);
    nameEditor.setColour(juce::TextEditor::textColourId, colours::ink);
    nameEditor.setColour(juce::TextEditor::outlineColourId, colours::ink);
    nameEditor.setColour(juce::TextEditor::focusedOutlineColourId, colours::ink);
    nameEditor.setColour(juce::TextEditor::highlightColourId, colours::lcdShade);
    nameEditor.setColour(juce::TextEditor::highlightedTextColourId, colours::ink);
    nameEditor.setColour(juce::CaretComponent::caretColourId, colours::ink);
    nameEditor.setIndents(10, 7);
    nameEditor.setInputRestrictions(64);
    nameEditor.setTextToShowWhenEmpty("Type a name for this sound, then Return", colours::quiet);
    nameEditor.onReturnKey = [this] { confirm(); };
    nameEditor.onEscapeKey = [this] { close(); };
    nameEditor.onTextChange = [this] { updateConfirmText(); };
    confirmButton.setVisible(false);
    cancelButton.setVisible(false);

    setTooltip("Click for presets: load, Save, Save as, Delete");
    setRepaintsOnMouseActivity(true);
    refresh();
}

void PresetBar::setCharacter(const juce::String& text)
{
    if (text != character)
    {
        character = text;
        repaint(display);
    }
}

void PresetBar::setPageLabel(const juce::String& text)
{
    if (text != pageLabel)
    {
        pageLabel = text;
        repaint(display);
    }
}

void PresetBar::refresh()
{
    // The "*" compares every parameter: a few times a second is plenty.
    const auto name = presets.currentName();
    const bool isChanged = (refreshCount++ % 6 == 0) ? presets.isChanged() : shownChanged;
    if (name != shownName || isChanged != shownChanged)
    {
        shownName = name;
        shownChanged = isChanged;
        repaint(display);
    }
}

void PresetBar::changed()
{
    message.clear();
    refreshCount = 0;
    refresh();
    repaint();
}

void PresetBar::resized()
{
    auto area = getLocalBounds();
    next.setBounds(area.removeFromRight(arrowWidth));
    area.removeFromRight(gap);
    previous.setBounds(area.removeFromRight(arrowWidth));
    area.removeFromRight(gap * 2);
    display = area;

    auto box = display.reduced(4);
    cancelButton.setBounds(box.removeFromRight(100));
    box.removeFromRight(gap);
    confirmButton.setBounds(box.removeFromRight(100));
    box.removeFromRight(gap);
    nameEditor.setBounds(box);
}

void PresetBar::paint(juce::Graphics& g)
{
    drawLcd(g, display.toFloat());
    auto inside = display.reduced(18, 0);

    if (mode == Mode::deleting)
    {
        g.setColour(colours::lcdInk);
        g.setFont(font(15.0f, true));
        g.drawText("Delete \"" + shownName + "\"?", inside.withTrimmedRight(220),
                   juce::Justification::centredLeft, true);
        return;
    }
    if (mode == Mode::naming)
        return; // the name editor covers the display

    drawPanelLabel(g, presets.element(), inside.removeFromLeft(100), juce::Justification::centredLeft, 12.0f,
                   colours::lcdInk);
    g.setColour(colours::lcdInk);
    g.fillRect(inside.removeFromLeft(14).withSizeKeepingCentre(sizes::rule, 24));

    // The menu mark on the right, darker under the mouse.
    auto mark = inside.removeFromRight(16).toFloat().withSizeKeepingCentre(10.0f, 6.0f);
    juce::Path triangle;
    triangle.addTriangle(mark.getTopLeft(), mark.getTopRight(), {mark.getCentreX(), mark.getBottom()});
    g.setColour(isMouseOver() ? colours::ink : colours::lcdInk.withAlpha(0.6f));
    g.fillPath(triangle);
    inside.removeFromRight(8);

    if (pageLabel.isNotEmpty())
        drawPanelLabel(g, pageLabel, inside.removeFromRight(110), juce::Justification::centredRight, 10.5f,
                       colours::lcdInk);

    g.setColour(colours::lcdInk);
    if (message.isNotEmpty())
    {
        g.setFont(font(14.0f, true));
        g.drawText(message, inside, juce::Justification::centredLeft, true);
        return;
    }
    if (shownName.isEmpty())
    {
        g.setFont(font(17.0f, true));
        g.drawText(character, inside, juce::Justification::centredLeft, true);
        return;
    }
    // A preset: its name, then the Factors' description in small type while it fits.
    const auto nameFont = font(17.0f, true);
    const auto name = shownName + (shownChanged ? " *" : "");
    const int nameWidth = juce::jmin(inside.getWidth(), textWidth(nameFont, name) + 4);
    g.setFont(nameFont);
    g.drawText(name, inside.removeFromLeft(nameWidth), juce::Justification::centredLeft, true);
    if (inside.getWidth() > 80)
    {
        g.setFont(font(12.0f));
        g.setColour(colours::lcdInk.withAlpha(0.7f));
        g.drawText(separator() + character, inside, juce::Justification::centredLeft, true);
    }
}

void PresetBar::mouseDown(const juce::MouseEvent& e)
{
    if (mode == Mode::none && display.contains(e.getPosition()))
        showMenu();
}

void PresetBar::showMenu()
{
    enum Items
    {
        saveItem = 1,
        saveAsItem,
        deleteItem,
        initItem,
        folderItem,
        firstPreset = 100
    };
    const auto files = presets.list();
    const auto current = presets.current();

    juce::PopupMenu menu;
    menu.addSectionHeader(presets.element() + " presets");
    if (files.isEmpty())
        menu.addItem(-1, "No presets saved yet", false);
    for (int i = 0; i < files.size(); ++i)
        menu.addItem(firstPreset + i, presets::PresetLibrary::nameOf(files[i]), true, files[i] == current);
    menu.addSeparator();
    menu.addItem(saveItem, current == juce::File() ? juce::String("Save") : "Save \"" + shownName + "\"",
                 current != juce::File() && shownChanged);
    menu.addItem(saveAsItem, "Save as...");
    menu.addItem(deleteItem,
                 current == juce::File() ? juce::String("Delete") : "Delete \"" + shownName + "\"...",
                 current != juce::File());
    menu.addSeparator();
    menu.addItem(initItem, "Init (the default " + presets.element() + " sound)");
    menu.addItem(folderItem, "Show the presets folder");

    juce::Component::SafePointer<PresetBar> safe(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(display)),
        [safe, files](int result)
        {
            if (safe == nullptr || result == 0)
                return;
            auto& bar = *safe;
            if (result >= firstPreset && result - firstPreset < files.size())
            {
                if (!bar.presets.load(files[result - firstPreset]))
                    bar.message = "Could not read that preset";
            }
            else if (result == saveItem)
            {
                bar.askKickThen([&presets = bar.presets](bool withKick) { return presets.save(withKick); });
                return;
            }
            else if (result == saveAsItem)
                bar.openNaming();
            else if (result == deleteItem)
                bar.openDeleting();
            else if (result == initItem)
                bar.presets.loadInit();
            else if (result == folderItem)
            {
                bar.presets.folder().createDirectory();
                bar.presets.folder().revealToUser();
            }
            const auto keep = bar.message;
            bar.changed();
            bar.message = keep;
        });
}

void PresetBar::openNaming()
{
    mode = Mode::naming;
    nameEditor.setText(presets.currentName(), false);
    nameEditor.selectAll();
    // The panel keeps every control off the keyboard so the computer keys play notes. The name
    // box is the one exception, and only while it is open.
    nameEditor.setWantsKeyboardFocus(true);
    nameEditor.setMouseClickGrabsKeyboardFocus(true);
    nameEditor.setVisible(true);
    confirmButton.setVisible(true);
    cancelButton.setVisible(true);
    previous.setEnabled(false);
    next.setEnabled(false);
    updateConfirmText();
    nameEditor.grabKeyboardFocus();
    repaint();
}

void PresetBar::openDeleting()
{
    mode = Mode::deleting;
    confirmButton.setButtonText("DELETE");
    confirmButton.setVisible(true);
    cancelButton.setVisible(true);
    previous.setEnabled(false);
    next.setEnabled(false);
    repaint();
}

void PresetBar::updateConfirmText()
{
    // Typing the name of a preset that exists turns SAVE into REPLACE.
    const auto clean = presets::PresetLibrary::cleanName(nameEditor.getText());
    confirmButton.setEnabled(clean.isNotEmpty());
    confirmButton.setButtonText(clean.isNotEmpty() && presets.fileFor(clean).existsAsFile() ? "REPLACE"
                                                                                            : "SAVE");
}

void PresetBar::confirm()
{
    if (mode == Mode::naming)
    {
        if (presets::PresetLibrary::cleanName(nameEditor.getText()).isEmpty())
            return;
        const auto name = nameEditor.getText();
        close();
        askKickThen([this, name](bool withKick) { return presets.saveAs(name, withKick); });
    }
    else if (mode == Mode::deleting)
    {
        const bool removed = presets.removeCurrent();
        close();
        message = removed ? juce::String() : juce::String("Could not delete the preset");
    }
    repaint();
}

void PresetBar::close()
{
    mode = Mode::none;
    nameEditor.giveAwayKeyboardFocus();
    nameEditor.setVisible(false);
    neverTakeFocus(nameEditor);
    confirmButton.setVisible(false);
    cancelButton.setVisible(false);
    previous.setEnabled(true);
    next.setEnabled(true);
    changed();
}

} // namespace elementary::ui
