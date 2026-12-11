#include "plugin/FrontPanel.h"

#include "core/ParameterIds.h"

namespace elementary
{
namespace
{

constexpr int headerHeight = 76;
constexpr int presetHeight = 60;
constexpr int keysHeight = 150;
constexpr int keysPanelWidth = 300;
constexpr int keysCaptionHeight = 34;
constexpr int rule = ui::sizes::rule;
constexpr const char* viewProperty = "ui.view";           // saved with the project, like the parameters
constexpr const char* synthOpenProperty = "ui.synthOpen"; // v1.3.1, saved with the project
constexpr const char* scrollProperty = "ui.scroll";

struct ElementTab
{
    const char* name;
    const char* role;
};
constexpr ElementTab elementTabs[] = {
    {"BASSLINE", "rhythm"}, {"ACID", "sequence"}, {"LEAD", "theme"}, {"PAD", "mood"}};

juce::String hostName()
{
    const juce::PluginHostType host;
    if (host.isCubase() || host.isNuendo())
        return "Cubase";
    return "Host";
}

void paintScrew(juce::Graphics& g, juce::Point<float> centre)
{
    const auto screw = juce::Rectangle<float>(13.0f, 13.0f).withCentre(centre);
    g.setColour(ui::colours::ledOff);
    g.fillEllipse(screw);
    g.setColour(ui::colours::ink.withAlpha(0.6f));
    g.drawEllipse(screw, 1.2f);
}

} // namespace

FrontPanel::FrontPanel(PluginProcessor& processorToEdit)
    : processor(processorToEdit)
    , genreAttachment(processorToEdit.getParameters(), ids::genre, genre)
    , performView(processorToEdit.getParameters())
    , synthView(processorToEdit.getParameters())
    , playStrip(processorToEdit.getParameters(), processorToEdit.getPatternBank())
    , seqEditor(processorToEdit.getParameters(), processorToEdit.getPatternBank())
    , tempoPill(*processorToEdit.getParameters().getParameter(ids::internalTempo),
                *processorToEdit.getParameters().getParameter(ids::masterGain), hostName())
    , keyboard(processorToEdit.getKeyboardState())
    , keysPanel(keyboard)
#if ELEMENTARY_IS_DEV
    , labView(processorToEdit.getLabTap())
#endif
{
    setLookAndFeel(&theme);
    ui::neverTakeFocus(*this);

    genre.addItemList(choices::genreNames, 1);
    genre.setSelectedItemIndex(
        juce::roundToInt(processor.getParameters().getRawParameterValue(ids::genre)->load()),
        juce::dontSendNotification);
    genre.setTooltip("Genre voices the Factors: the same Punch sounds different in Goa and in techno");
    addAndMakeVisible(genre);

    for (auto* button : {&performButton, &synthButton})
    {
        ui::giveLed(*button);
        addAndMakeVisible(*button);
    }
    performButton.onClick = [this]
    {
        showView(View::page);
        pageScroller.setViewPosition(0, 0);
    };
    synthButton.onClick = [this]
    {
        showView(View::page);
        setSynthOpen(true, true);
    };
    performButton.setTooltip("The Perform view, at the top of the page");
    synthButton.setTooltip("Opens the Synth section under Perform and scrolls to it");
#if ELEMENTARY_IS_DEV
    ui::giveLed(labButton);
    labButton.setTooltip("The Lab: measurements and visuals (dev build only)");
    labButton.onClick = [this] { showView(View::lab); };
    addAndMakeVisible(labButton);
    addChildComponent(labView);
#endif

    performView.onOpenSynth = [this] { setSynthOpen(!synthOpen, !synthOpen); };
    page.addAndMakeVisible(performView);
    page.addChildComponent(synthView);
    pageScroller.setViewedComponent(&page, false);
    pageScroller.setScrollBarsShown(true, false);
    pageScroller.setScrollBarThickness(8);
    addChildComponent(pageScroller);
    addAndMakeVisible(playStrip);
    addAndMakeVisible(tempoPill);
    addAndMakeVisible(presetBar);

    // The SEQ pattern editor opens over the current view and closes back to it.
    addChildComponent(seqEditor);
    playStrip.onEditPattern = [this](int slot)
    {
        seqEditor.open(slot);
        seqEditor.setVisible(true);
        seqEditor.toFront(false);
    };
    seqEditor.onClose = [this] { seqEditor.setVisible(false); };
    seqEditor.onEdited = [this] { processor.patternsEdited(); };

    keysPanel.pitch.onChange = [this](float value) { processor.setScreenPitchWheel(value); };
    keysPanel.mod.onChange = [this](float value) { processor.setScreenModWheel(value); };
    addAndMakeVisible(keysPanel);
    keyboard.setAvailableRange(36, 84); // C1 to C5
    addAndMakeVisible(keyboard);

    for (auto* child : getChildren())
        if (child != &keyboard)
            ui::neverTakeFocusDeep(*child);

    // Closed unless the project says otherwise; a project saved on the old Synth page opens on it.
    const auto& state = processor.getParameters().state;
    const auto saved = state.getProperty(viewProperty).toString();
    synthOpen = saved == "synth" || static_cast<bool>(state.getProperty(synthOpenProperty, false));
    savedScroll = saved == "synth" ? -2 : static_cast<int>(state.getProperty(scrollProperty, 0));
    setSize(designWidth, designHeight);
    showView(saved == "lab" && PluginProcessor::isDevBuild ? View::lab : View::page);
    timerCallback();
    startTimerHz(30);
}

FrontPanel::~FrontPanel()
{
    setLookAndFeel(nullptr);
}

void FrontPanel::showView(View newView)
{
    view = newView;
    pageScroller.setVisible(view == View::page);
#if ELEMENTARY_IS_DEV
    labButton.setToggleState(view == View::lab, juce::dontSendNotification);
    labView.setSampleRate(processor.getRunningSampleRate());
    labView.setVisible(view == View::lab);
#endif
    processor.getParameters().state.setProperty(viewProperty, view == View::lab ? "lab" : "perform", nullptr);
    if (view == View::page)
    {
        performView.refresh(frame, false);
        if (synthOpen)
            synthView.refresh(frame, false);
    }
    presetBar.setPageLabel(view == View::lab ? "Lab" : "");
}

int FrontPanel::synthTop() const
{
    // Scrolled to the Synth section, the Advanced row stays in sight above it.
    return juce::jmax(0, performView.getBottom() - ui::PerformView::advancedRowHeight);
}

void FrontPanel::setSynthOpen(bool open, bool scrollToIt)
{
    synthOpen = open;
    processor.getParameters().state.setProperty(synthOpenProperty, open, nullptr);
    performView.setAdvancedOpen(open);
    synthView.setVisible(open);
    if (open)
        synthView.refresh(frame, false);
    layoutPage();
    if (scrollToIt)
        pageScroller.setViewPosition(0, synthTop());
}

void FrontPanel::layoutPage()
{
    const int width = contentArea.getWidth();
    const int performHeight = contentArea.getHeight();
    const int height = performHeight + (synthOpen ? rule + synthView.heightNeeded() : 0);
    const int inner = width - (height > contentArea.getHeight() ? pageScroller.getScrollBarThickness() : 0);
    performView.setBounds(0, 0, inner, performHeight);
    synthView.setBounds(0, performHeight + rule, inner, synthView.heightNeeded());
    page.setSize(inner, height);
}

void FrontPanel::keepKeyboardFocus()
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

void FrontPanel::leaveKeysToHost()
{
    // In a DAW (v1.2.0-rc.4, Saar: the space bar must stay Cubase's): no click anywhere in the
    // window may take the keyboard, or the plugin's view becomes the key target and Cubase's
    // shortcuts (space = play/stop) stop working while it is in front. Only the preset name
    // box takes the keys, while it is open. Re-applied twice a second for rows and tags added
    // since.
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        return;
    if (--focusCheckCountdown > 0)
        return;
    focusCheckCountdown = 15;
    std::function<void(juce::Component&)> apply = [&apply](juce::Component& c)
    {
        if (dynamic_cast<juce::TextEditor*>(&c) != nullptr)
            return;
        ui::neverTakeFocus(c);
        for (auto* child : c.getChildren())
            apply(*child);
    };
    apply(*getTopLevelComponent());
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent();
        focused != nullptr && dynamic_cast<juce::TextEditor*>(focused) == nullptr &&
        getTopLevelComponent()->isParentOf(focused))
        focused->giveAwayKeyboardFocus();
}

void FrontPanel::timerCallback()
{
    keepKeyboardFocus();
    leaveKeysToHost();

    // One frame, computed exactly as the audio thread computes the sound.
    const auto& snapshot = processor.getSnapshot();
    const double bpm = processor.getCurrentBpm();
    const double ppq = processor.getCurrentPpq();
    frame.inputs = snapshot.factorInputs(bpm, ppq);
    frame.derived = factors::evaluate(frame.inputs);
    snapshot.read(frame.effective, bpm, ppq);
    for (int i = 0; i < factors::numLinkables; ++i)
        frame.linked[static_cast<size_t>(i)] = snapshot.isFactorDriven(factors::linkableAt(i));
    frame.playStep = processor.getPlayStep();
    frame.gateStep = processor.getGateStep();
    frame.filterEnvelopeNow = processor.getFilterEnvelopeNow();
    for (int i = 0; i < modulation::numModulators; ++i)
    {
        frame.modulatorNow[static_cast<size_t>(i)] = processor.getModulatorNow(i);
        frame.modulatorPhaseNow[static_cast<size_t>(i)] = processor.getModulatorPhaseNow(i);
    }
    frame.bpm = bpm;
    playStrip.refresh(frame);
    if (seqEditor.isVisible())
        seqEditor.refresh(frame);
    tempoPill.setState(bpm, processor.isTempoFromHost());
    keysPanel.pitch.setValue(processor.getPitchWheel());
    keysPanel.mod.setValue(processor.getModWheel());

    if (view == View::page)
    {
        performView.refresh(frame, true);
        if (synthOpen)
            synthView.refresh(frame, true);
        // Where the page stands: saved with the project, and the view switch follows it.
        const int y = pageScroller.getViewPositionY();
        const bool inSynth = synthOpen && y >= synthTop() - contentArea.getHeight() / 3;
        performButton.setToggleState(!inSynth, juce::dontSendNotification);
        synthButton.setToggleState(inSynth, juce::dontSendNotification);
        if (y != static_cast<int>(processor.getParameters().state.getProperty(scrollProperty, 0)))
            processor.getParameters().state.setProperty(scrollProperty, y, nullptr);
    }
    else
    {
        performButton.setToggleState(false, juce::dontSendNotification);
        synthButton.setToggleState(false, juce::dontSendNotification);
    }
#if ELEMENTARY_IS_DEV
    labView.refresh(frame);
#endif

    presetBar.setCharacter(factors::describe(frame.inputs));
    if (static_cast<int>(frame.inputs.element) != shownElement) // a tab, a preset, automation
    {
        shownElement = static_cast<int>(frame.inputs.element);
        repaint(headerArea);
    }
    presetBar.refresh();
}

void FrontPanel::paint(juce::Graphics& g)
{
    using namespace ui;
    g.fillAll(colours::panel);

    // Rules between the rows.
    g.setColour(colours::ink);
    for (const auto& area : {headerArea, presetArea, contentArea, playArea})
        g.fillRect(0, area.getBottom(), getWidth(), rule);
    g.fillRect(keysPanel.getRight(), keysPanel.getY(), rule, keysPanel.getHeight());
    g.drawRect(getLocalBounds(), rule);

    // Header: screws, the name over the five Factor colours, the element tabs.
    auto header = headerArea.reduced(14, 0);
    paintScrew(g, {static_cast<float>(header.getX() + 8), static_cast<float>(header.getCentreY())});
    paintScrew(g, {static_cast<float>(header.getRight() - 8), static_cast<float>(header.getCentreY())});
    header.removeFromLeft(30);
    auto name = header.removeFromLeft(252).withSizeKeepingCentre(252, 44);
    g.setColour(colours::ink);
    g.setFont(font(27.0f, true).withExtraKerningFactor(0.32f));
    g.drawText("ELEMENTARY", name.removeFromTop(34), juce::Justification::centredLeft);
    auto bars = name.removeFromTop(5).withWidth(236);
    for (const auto colour : colours::factors)
    {
        g.setColour(colour);
        g.fillRect(bars.removeFromLeft(46));
        bars.removeFromLeft(2);
    }
    // The DEV tag (dev build) and the version under it.
    auto badge = header.removeFromLeft(50).withSizeKeepingCentre(48, 44);
    if (PluginProcessor::isDevBuild)
        drawTag(g, badge.removeFromTop(20).withSizeKeepingCentre(40, 18).toFloat(), "DEV", 9.5f);
    g.setColour(colours::quiet);
    g.setFont(font(9.5f));
    g.drawText("v" + juce::String(JucePlugin_VersionString), badge,
               PluginProcessor::isDevBuild ? juce::Justification::centredTop : juce::Justification::centred);
    g.setColour(colours::ink);
    g.fillRect(header.removeFromLeft(18).withSizeKeepingCentre(rule, 44));

    for (int i = 0; i < 4; ++i)
    {
        auto tab = header.removeFromLeft(115).withSizeKeepingCentre(108, 52).toFloat();
        tabAreas[static_cast<size_t>(i)] = tab.toNearestInt();
        const bool active = i == static_cast<int>(frame.inputs.element);
        const bool available = i <= static_cast<int>(choices::Element::pad); // v1.5: all four
        g.setColour(active ? colours::ink : colours::paper);
        g.fillRect(tab);
        drawFrame(g, tab);
        drawLed(g,
                juce::Rectangle<float>(10.0f, 10.0f).withPosition(tab.getRight() - 18.0f, tab.getY() + 8.0f),
                active, colours::factors[0]);
        auto text = tab.reduced(12.0f, 7.0f);
        g.setColour(active ? colours::panel : colours::ink.withAlpha(available ? 1.0f : 0.45f));
        g.setFont(labelFont(13.0f));
        g.drawText(elementTabs[i].name, text.removeFromTop(text.getHeight() / 2),
                   juce::Justification::bottomLeft);
        g.setFont(font(11.0f));
        g.drawText(elementTabs[i].role, text, juce::Justification::topLeft);
    }

    drawPanelLabel(g, "Genre", genre.getBounds().withY(genre.getY() - 18).withHeight(16),
                   juce::Justification::bottomLeft, 10.0f);

    // Preset row: the sound's name on a display, the view switch on the right.
    auto preset = presetArea.reduced(24, 0);
    drawPanelLabel(g, "Preset", preset.removeFromLeft(100), juce::Justification::centredLeft, 11.5f);
    drawPanelLabel(g, "View", performButton.getBounds().withX(performButton.getX() - 72).withWidth(60),
                   juce::Justification::centredRight, 11.5f);

    // Keys caption.
    drawPanelLabel(g, "Keys", keysCaption.withWidth(60), juce::Justification::centredLeft, 11.5f);
    g.setColour(colours::ink);
    g.setFont(font(12.0f));
    g.drawText("highlighted octave plays the engine" + separator() + "Z / X shift it",
               keysCaption.withTrimmedLeft(62), juce::Justification::centredLeft);
}

juce::String FrontPanel::getTooltip()
{
    const auto mouse = getMouseXYRelative();
    const char* tips[] = {
        "Bassline: the five Factors shape a rolling bass",
        "Acid: a 303 line, shaped by Squelch, Accent, Slide, Dirt and Evolve",
        "Lead: a melodic lead, shaped by Saws, Bite, Shape, Expression and Space",
        "Pad: chords that fill the space, shaped by Tone, Width, Movement, Swell and Space"};
    for (size_t i = 0; i < tabAreas.size(); ++i)
        if (tabAreas[i].contains(mouse))
            return tips[i];
    return {};
}

void FrontPanel::mouseDown(const juce::MouseEvent& e)
{
    // The element tabs (v1.2, Lead v1.4): each keeps its own sound, saved in the project.
    for (int i = 0; i <= static_cast<int>(choices::Element::pad); ++i)
        if (tabAreas[static_cast<size_t>(i)].contains(e.getPosition()))
        {
            presetManager.switchElement(static_cast<choices::Element>(i));
            repaint(headerArea);
            repaint(presetArea);
            return;
        }
}

bool FrontPanel::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && seqEditor.isVisible())
    {
        seqEditor.setVisible(false);
        return true;
    }
    if (key == juce::KeyPress::spaceKey &&
        processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        processor.releaseLatch();
        return true;
    }
    return false;
}

void FrontPanel::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop(headerHeight);
    area.removeFromTop(rule);
    presetArea = area.removeFromTop(presetHeight);
    area.removeFromTop(rule);

    auto keys = area.removeFromBottom(keysHeight);
    area.removeFromBottom(rule);
    playArea = area.removeFromBottom(ui::PlayStrip::preferredHeight);
    playStrip.setBounds(playArea);
    area.removeFromBottom(rule);
    contentArea = area;

    keysPanel.setBounds(keys.removeFromLeft(keysPanelWidth));
    keys.removeFromLeft(rule);
    keysCaption = keys.removeFromTop(keysCaptionHeight).reduced(24, 0);
    keyboard.setBounds(keys.withTrimmedBottom(rule).withTrimmedRight(rule));
    keyboard.setKeyWidth(static_cast<float>(keyboard.getWidth()) / 29.0f); // C1..C5: 29 white keys

    auto header = headerArea.reduced(14, 0);
    header.removeFromRight(26); // screw
    tempoPill.setBounds(header.removeFromRight(206).withSizeKeepingCentre(206, 52));
    header.removeFromRight(16);
    genre.setBounds(header.removeFromRight(158).withSizeKeepingCentre(158, 34).translated(0, 9));

    auto preset = presetArea.reduced(24, 0);
    const int toggleWidth = PluginProcessor::isDevBuild ? 330 : 260;
    auto toggle = preset.removeFromRight(toggleWidth).withSizeKeepingCentre(toggleWidth, 42);
    const int each = PluginProcessor::isDevBuild ? 110 : 130;
    performButton.setBounds(toggle.removeFromLeft(each));
    synthButton.setBounds(toggle.removeFromLeft(each).translated(-rule, 0).withWidth(each + rule));
#if ELEMENTARY_IS_DEV
    labButton.setBounds(toggle.translated(-2 * rule, 0).withWidth(each + 2 * rule));
#endif
    preset.removeFromLeft(100);
    preset.removeFromRight(96); // the "View" label
    presetDisplay = preset.withSizeKeepingCentre(preset.getWidth(), 42);
    presetBar.setBounds(presetDisplay);

    seqEditor.setBounds(contentArea);
    pageScroller.setBounds(contentArea);
#if ELEMENTARY_IS_DEV
    labView.setBounds(contentArea);
#endif
    performView.setAdvancedOpen(synthOpen);
    synthView.setVisible(synthOpen);
    layoutPage();
    if (savedScroll != -1) // first layout: where the project left the page
    {
        pageScroller.setViewPosition(0, savedScroll == -2 ? synthTop() : savedScroll);
        savedScroll = -1;
    }
}

} // namespace elementary
