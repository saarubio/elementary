#include "plugin/PluginEditor.h"

#include "core/ParameterIds.h"

namespace elementary
{
namespace
{

constexpr int editorWidth = 1260;
constexpr int editorHeight = 880;
constexpr int margin = 16;
constexpr int gap = 12;
constexpr int headerHeight = 56;
constexpr int characterHeight = 52;
constexpr int keyboardHeight = 72;
constexpr const char* viewProperty = "ui.view"; // saved with the project, like the parameters

struct ElementTab
{
    const char* name;
    const char* role;
    juce::Colour dot;
};
const ElementTab elementTabs[] = {{"Bassline", "Rhythm", ui::colours::factorCards[0]},
                                  {"Acid", "Sequence", ui::colours::envelopes},
                                  {"Lead", "Theme", ui::colours::lfos},
                                  {"Pad", "Mood", ui::colours::filter}};

void styleToggle(juce::TextButton& button)
{
    button.setClickingTogglesState(false);
    button.setColour(juce::TextButton::buttonColourId, ui::colours::cardInset);
    button.setColour(juce::TextButton::buttonOnColourId, ui::colours::card);
    button.setColour(juce::TextButton::textColourOffId, ui::colours::quiet);
    button.setColour(juce::TextButton::textColourOnId, ui::colours::text);
    button.setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
}

} // namespace

PluginEditor::PluginEditor(PluginProcessor& processorToEdit)
    : juce::AudioProcessorEditor(processorToEdit)
    , processor(processorToEdit)
    , genreAttachment(processorToEdit.getParameters(), ids::genre, genre)
    , performView(processorToEdit.getParameters())
    , synthView(processorToEdit.getParameters())
    , playStrip(processorToEdit.getParameters())
    , tempoPill(*processorToEdit.getParameters().getParameter(ids::internalTempo))
    , keyboard(processorToEdit.getKeyboardState())
{
    setLookAndFeel(&theme);
    ui::neverTakeFocus(*this);

    genre.addItemList(choices::genreNames, 1);
    genre.setSelectedItemIndex(
        juce::roundToInt(processor.getParameters().getRawParameterValue(ids::genre)->load()),
        juce::dontSendNotification);
    genre.setTooltip("Genre voices the Factors: the same Punch sounds different in Goa and in techno");
    addAndMakeVisible(genre);

    styleToggle(performButton);
    styleToggle(synthButton);
    performButton.setConnectedEdges(juce::Button::ConnectedOnRight);
    synthButton.setConnectedEdges(juce::Button::ConnectedOnLeft);
    performButton.onClick = [this] { showView(false); };
    synthButton.onClick = [this] { showView(true); };
    addAndMakeVisible(performButton);
    addAndMakeVisible(synthButton);

    performView.onOpenSynth = [this] { showView(true); };
    addChildComponent(performView);
    // The Synth view scrolls when the window is shorter than it (the window becomes resizable in v1.0).
    synthScroller.setViewedComponent(&synthView, false);
    synthScroller.setScrollBarsShown(true, false);
    synthScroller.setScrollBarThickness(8);
    synthScroller.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId,
                                                   ui::colours::quiet.withAlpha(0.35f));
    addChildComponent(synthScroller);
    addAndMakeVisible(playStrip);
    addAndMakeVisible(tempoPill);

    keyboard.setAvailableRange(24, 96);
    addAndMakeVisible(keyboard);

    for (auto* child : getChildren())
        if (child != &keyboard)
            ui::neverTakeFocusDeep(*child);

    setSize(editorWidth, editorHeight);
    showView(processor.getParameters().state.getProperty(viewProperty).toString() == "synth");
    timerCallback();
    startTimerHz(30);
}

PluginEditor::~PluginEditor()
{
    setLookAndFeel(nullptr);
}

void PluginEditor::showView(bool synth)
{
    synthShown = synth;
    performView.setVisible(!synth);
    synthScroller.setVisible(synth);
    performButton.setToggleState(!synth, juce::dontSendNotification);
    synthButton.setToggleState(synth, juce::dontSendNotification);
    processor.getParameters().state.setProperty(viewProperty, synth ? "synth" : "perform", nullptr);
    if (synth)
        synthView.refresh(frame, false);
    else
        performView.refresh(frame, false);
    repaint(characterArea);
}

void PluginEditor::keepKeyboardFocus()
{
    // Standalone app: keep the computer keys playing notes, even after a menu was used.
    // In Cubase we never take focus, so Cubase's own shortcuts keep working.
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone &&
        juce::Process::isForegroundProcess() && isShowing() && !keyboard.hasKeyboardFocus(false))
    {
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        if (focused == nullptr || dynamic_cast<juce::TextEditor*>(focused) == nullptr)
            keyboard.grabKeyboardFocus();
    }
}

void PluginEditor::timerCallback()
{
    keepKeyboardFocus();

    // One frame, computed exactly as the audio thread computes the sound.
    const auto& snapshot = processor.getSnapshot();
    const double bpm = processor.getCurrentBpm();
    frame.inputs = snapshot.factorInputs(bpm);
    frame.derived = factors::evaluate(frame.inputs);
    snapshot.read(frame.effective, bpm);
    for (int i = 0; i < factors::numLinkables; ++i)
        frame.linked[static_cast<size_t>(i)] = snapshot.isLinked(factors::linkableAt(i));
    frame.playStep = processor.getPlayStep();
    frame.gateStep = processor.getGateStep();
    playStrip.refresh(frame);
    tempoPill.setState(bpm, processor.isTempoFromHost());

    if (synthShown)
        synthView.refresh(frame, true);
    else
        performView.refresh(frame, true);

    const auto character = factors::describe(frame.inputs);
    if (character != characterText)
    {
        characterText = character;
        repaint(characterArea);
    }
}

void PluginEditor::paint(juce::Graphics& g)
{
    using namespace ui;
    g.fillAll(colours::background);

    // Header card
    g.setColour(colours::card);
    g.fillRoundedRectangle(headerArea.toFloat(), 14.0f);
    auto header = headerArea.reduced(16, 0);

    auto logo = header.removeFromLeft(26).withSizeKeepingCentre(26, 22);
    const float barHeights[] = {0.55f, 0.85f, 0.65f, 1.0f, 0.75f};
    for (int i = 0; i < 5; ++i)
    {
        const auto bar = logo.removeFromLeft(4);
        logo.removeFromLeft(1);
        const float h = static_cast<float>(bar.getHeight()) * barHeights[i];
        g.setColour(colours::factorCards[i].darker(0.15f));
        g.fillRoundedRectangle(bar.toFloat().withTop(static_cast<float>(bar.getBottom()) - h), 1.5f);
    }
    header.removeFromLeft(8);
    g.setColour(colours::title);
    g.setFont(uiFont(18.0f, true).withExtraKerningFactor(0.14f));
    g.drawText("ELEMENTARY", header.removeFromLeft(150), juce::Justification::centredLeft);

    // Element tabs: Bassline now; Acid, Lead and Pad arrive in later versions.
    auto tabs = header.removeFromLeft(4 * 104 + 8).withSizeKeepingCentre(4 * 104 + 8, 42);
    g.setColour(colours::cardInset);
    g.fillRoundedRectangle(tabs.toFloat(), 10.0f);
    tabs.reduce(4, 4);
    for (int i = 0; i < 4; ++i)
    {
        auto tab = tabs.removeFromLeft(104);
        const bool active = i == 0;
        if (active)
        {
            g.setColour(colours::card);
            g.fillRoundedRectangle(tab.toFloat(), 8.0f);
        }
        const float alpha = active ? 1.0f : 0.45f;
        auto inner = tab.reduced(10, 3);
        g.setColour(elementTabs[i].dot.withAlpha(alpha));
        g.fillEllipse(inner.removeFromLeft(8).withSizeKeepingCentre(8, 8).toFloat().translated(0.0f, -6.0f));
        inner.removeFromLeft(8);
        g.setColour(colours::text.withAlpha(alpha));
        g.setFont(uiFont(12.5f, true));
        g.drawText(elementTabs[i].name, inner.removeFromTop(inner.getHeight() / 2 + 2),
                   juce::Justification::bottomLeft);
        g.setColour(colours::quiet.withAlpha(alpha));
        g.setFont(uiFont(9.5f));
        g.drawText(active ? juce::String(elementTabs[i].role) : "soon", inner, juce::Justification::topLeft);
    }

    // DEV badge, right aligned (the tempo pill is its own component)
    auto right = headerArea.reduced(16, 0);
    if (PluginProcessor::isDevBuild)
    {
        auto badge = right.removeFromRight(44).withSizeKeepingCentre(44, 20).toFloat();
        g.setColour(colours::devBadge);
        g.fillRoundedRectangle(badge, 10.0f);
        g.setColour(colours::text);
        g.setFont(uiFont(10.0f, true));
        g.drawText("DEV", badge, juce::Justification::centred);
        right.removeFromRight(10);
    }
    g.setColour(colours::quiet);
    g.setFont(uiFont(11.5f));
    g.drawText("Genre", genre.getBounds().withX(genre.getX() - 48).withWidth(42),
               juce::Justification::centredRight);

    // Character line
    auto character = characterArea;
    g.setColour(colours::title);
    g.setFont(uiFont(10.5f, true).withExtraKerningFactor(0.14f));
    g.drawText("BASSLINE", character.removeFromLeft(84), juce::Justification::centredLeft);
    g.setColour(colours::text);
    g.setFont(uiFont(21.0f, true));
    g.drawText(characterText, character.removeFromLeft(520), juce::Justification::centredLeft);
    character.removeFromRight(performButton.getWidth() + synthButton.getWidth() + 12);
    g.setColour(colours::quiet);
    g.setFont(uiFont(11.5f));
    g.drawText(synthShown
                   ? "Coloured dots mark knobs a Factor drives" + ui::separator() + "tap one to relink"
                   : juce::String::fromUTF8("Drag a Factor \xe2\x80\x94 the linked Shape knobs follow"),
               character, juce::Justification::centredRight);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced(margin, gap);
    headerArea = area.removeFromTop(headerHeight);
    characterArea = area.removeFromTop(characterHeight).reduced(4, 0);
    keyboard.setBounds(area.removeFromBottom(keyboardHeight));
    keyboard.setKeyWidth(static_cast<float>(keyboard.getWidth()) /
                         43.0f); // C1..C7: 43 white keys fill the width
    area.removeFromBottom(gap - 2);
    playStrip.setBounds(area.removeFromBottom(ui::PlayStrip::preferredHeight));
    area.removeFromBottom(gap);
    contentArea = area;

    auto header = headerArea.reduced(16, 0);
    if (PluginProcessor::isDevBuild)
        header.removeFromRight(54);
    tempoPill.setBounds(header.removeFromRight(132).withSizeKeepingCentre(132, 40));
    header.removeFromRight(16);
    genre.setBounds(header.removeFromRight(176).withSizeKeepingCentre(176, 30));

    auto toggle = characterArea.withLeft(characterArea.getRight() - 160).withSizeKeepingCentre(160, 30);
    performButton.setBounds(toggle.removeFromLeft(80));
    synthButton.setBounds(toggle);

    performView.setBounds(contentArea);
    synthScroller.setBounds(contentArea.withTrimmedRight(-10)); // the scroll bar sits in the margin
    synthView.setSize(contentArea.getWidth(), juce::jmax(contentArea.getHeight(), synthView.heightNeeded()));
}

} // namespace elementary
