#include "plugin/FrontPanel.h"

#include "core/ParameterIds.h"

namespace elementary
{
namespace
{

constexpr int headerHeight = 76;
constexpr int jamHeaderHeight = headerHeight + FrontPanel::jamExtraHeight; // rc.5: the Jam mixer in the tabs
constexpr int presetHeight = 60;
constexpr int keysHeight = 150;
constexpr int keysPanelWidth = 300;
constexpr int keysCaptionHeight = 34;
constexpr int rule = ui::sizes::rule;
constexpr const char* viewProperty = "ui.view"; // saved with the project, like the parameters
constexpr const char* scrollProperty = "ui.scroll";

struct ElementTab
{
    const char* name;
    const char* role;
};
constexpr ElementTab elementTabs[] = {
    {"BASSLINE", "rhythm"}, {"ACID", "sequence"}, {"LEAD", "theme"}, {"PAD", "mood"}, {"KICK", "beat"}};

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

    // v1.6 (Saar): one page, Perform on top and the Synth always open under it; the switch is
    // Synth | Lab (the stable build has no Lab, so no switch).
    ui::giveLed(synthButton);
    synthButton.onClick = [this] { showView(View::page); };
    synthButton.setTooltip("The synth: Perform on top, the whole Synth under it");
    if (PluginProcessor::isDevBuild)
        addAndMakeVisible(synthButton);
#if ELEMENTARY_IS_DEV
    ui::giveLed(labButton);
    labButton.setTooltip("The Lab: measurements and visuals (dev build only)");
    labButton.onClick = [this] { showView(View::lab); };
    addAndMakeVisible(labButton);
    addChildComponent(labView);
#endif

    page.addAndMakeVisible(performView);
    page.addAndMakeVisible(synthView);
    pageScroller.setViewedComponent(&page, false);
    pageScroller.setScrollBarsShown(true, false);
    pageScroller.setScrollBarThickness(8);
    addChildComponent(pageScroller);
    addAndMakeVisible(playStrip);
    addAndMakeVisible(tempoPill);
    addAndMakeVisible(presetBar);

    // The SEQ pattern editor opens over the current view and closes back to it.
    addChildComponent(seqEditor);
    playStrip.onPlayStop = [this](bool play)
    {
        if (play)
            processor.playPattern();
        else
            processor.stopPattern();
    };
    playStrip.onEditPattern = [this](int slot)
    {
        seqEditor.open(slot);
        seqEditor.setVisible(true);
        seqEditor.toFront(false);
        seqEditor.takeKeys(); // rc.10: the arrows, Backspace and Delete
    };
    seqEditor.onClose = [this] { seqEditor.setVisible(false); };

    // rc.3, Jam (Saar, simpler): JAM is a mode. On: every element latched on its own player, the
    // tabs only choose what you see and play, and a slim mixer under the preset row.
    addChildComponent(jamPanel);
    ui::giveLed(jamButton);
    jamButton.setTooltip("Jam: every element plays on, latched, on one grid, while you move between them "
                         "(Cubase stopped). The square in a tab turns that element on or off. Off: "
                         "everything stops");
    jamButton.onClick = [this]
    {
        presetManager.setJamMode(!processor.isJamMode());
        fitToJam();
    };
    addAndMakeVisible(jamButton);
    jamPlay.pauses = true;
    jamPlay.onClick = [this] { toggleJamPlay(); };
    addAndMakeVisible(jamPlay);
    jamsButton.setTooltip("Jams: load one, or save every element's sound, the patterns and the mix");
    jamsButton.onClick = [this]
    {
        ui::JamPanel::showJamsMenu(jamsButton, presetManager,
                                   [this]
                                   {
                                       processor.loadJamState();
                                       if (jamPanel.onOctave)
                                           jamPanel.onOctave(-1, 0);
                                       resized();
                                   });
    };
    addChildComponent(jamsButton);
    jamPanel.onOctave = [this](int element, int)
    {
        // The keyboard follows the element in front (all of them after a jam is loaded).
        if (element < 0 || element == static_cast<int>(frame.inputs.element))
            keyboard.setOctave(ui::JamPanel::octave(processor.getParameters().state,
                                                    static_cast<int>(frame.inputs.element)));
        keysPanel.repaint();
    };
    seqEditor.onEdited = [this] { processor.patternsEdited(); };

    keysPanel.pitch.onChange = [this](float value) { processor.setScreenPitchWheel(value); };
    keysPanel.mod.onChange = [this](float value) { processor.setScreenModWheel(value); };
    addAndMakeVisible(keysPanel);
    keyboard.setAvailableRange(36, 84); // C1 to C5
    addAndMakeVisible(keyboard);

    // v1.8.0-rc.2: the keyboard's octave is the element's own.
    keyboard.onOctaveChanged = [this]
    {
        auto state = processor.getParameters().state;
        ui::JamPanel::setOctave(state, static_cast<int>(frame.inputs.element), keyboard.octave());
        processor.loadJamState();
        keysPanel.repaint();
    };
    processor.loadJamState();
    presetManager.refreshJam();

    for (auto* child : getChildren())
        if (child != &keyboard)
            ui::neverTakeFocusDeep(*child);

    const auto& state = processor.getParameters().state;
    const auto saved = state.getProperty(viewProperty).toString();
    savedScroll = static_cast<int>(state.getProperty(scrollProperty, 0));
    setSize(designWidth, designHeightFor(processor.isJamMode()));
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
    synthButton.setToggleState(view == View::page, juce::dontSendNotification);
    if (view == View::page)
    {
        performView.refresh(frame, false);
        synthView.refresh(frame, false);
    }
    presetBar.setPageLabel(view == View::lab ? "Lab" : "");
}

void FrontPanel::layoutPage()
{
    const int width = contentArea.getWidth();
    if (kickPage) // v1.8: the Kick element is its Kick section alone, filling the page
    {
        performView.setVisible(false);
        const int height = juce::jmax(contentArea.getHeight(), synthView.heightNeeded());
        synthView.setBounds(0, 0, width, height);
        page.setSize(width, height);
        return;
    }
    performView.setVisible(true);
    // The Perform section leaves the trance gate's title in sight below it: there is more to scroll to.
    const int performHeight = contentArea.getHeight() - 46;
    const int height = performHeight + rule + synthView.heightNeeded();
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
    // rc.10: the open pattern editor takes the keys too (arrows, Backspace, Delete); any other key
    // it passes on to Cubase.
    std::function<void(juce::Component&)> apply = [&apply](juce::Component& c)
    {
        if (dynamic_cast<juce::TextEditor*>(&c) != nullptr)
            return;
        if (auto* editor = dynamic_cast<ui::SeqEditor*>(&c); editor != nullptr && editor->isVisible())
            return;
        ui::neverTakeFocus(c);
        for (auto* child : c.getChildren())
            apply(*child);
    };
    apply(*getTopLevelComponent());
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent();
        focused != nullptr && dynamic_cast<juce::TextEditor*>(focused) == nullptr &&
        !(focused == &seqEditor && seqEditor.isVisible()) && getTopLevelComponent()->isParentOf(focused))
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
    frame.kickScope = &processor.getKickScope();
    frame.playedRoot = processor.getPlayedRoot();
    frame.patternRunning = processor.isPatternRunning();
    playStrip.refresh(frame);
    if (seqEditor.isVisible())
        seqEditor.refresh(frame);
    // rc.9: the pattern editor's KEYS: while it is open and on, the keys write steps.
    const bool listening = seqEditor.isVisible() && seqEditor.isListening();
    processor.setSeqListening(listening);
    for (int key = processor.popSeqKey(); key >= 0; key = processor.popSeqKey())
        if (listening)
            seqEditor.keyPlayed(key, frame.playedRoot);
    tempoPill.setState(bpm, processor.isTempoFromHost());
    keysPanel.pitch.setValue(processor.getPitchWheel());
    keysPanel.mod.setValue(processor.getModWheel());

    if (view == View::page)
    {
        performView.refresh(frame, true);
        synthView.refresh(frame, true);
        // Where the page stands: saved with the project.
        const int y = pageScroller.getViewPositionY();
        if (y != static_cast<int>(processor.getParameters().state.getProperty(scrollProperty, 0)))
            processor.getParameters().state.setProperty(scrollProperty, y, nullptr);
    }
#if ELEMENTARY_IS_DEV
    labView.refresh(frame);
#endif

    // v1.8: the Kick has no Factors: what plays it, and where it ends.
    if (frame.inputs.element == choices::Element::kick)
        presetBar.setCharacter(
            juce::String(frame.effective.kickFromMidi ? "Kick, played from MIDI notes"
                                                      : "Kick, on every beat") +
            ", " + juce::String(juce::roundToInt(dsp::KickVoice::endMs(frame.effective.kick))) + " ms long");
    else
        presetBar.setCharacter(factors::describe(frame.inputs));
    if (static_cast<int>(frame.inputs.element) != shownElement) // a tab, a preset, automation
    {
        shownElement = static_cast<int>(frame.inputs.element);
        // v1.8.0-rc.2: the keyboard at this element's octave.
        keyboard.setOctave(ui::JamPanel::octave(processor.getParameters().state, shownElement));
        keysPanel.repaint();
        // v1.8: the Kick element is its Kick page; Bassline and Acid have the Kick duck row.
        kickPage = frame.inputs.element == choices::Element::kick;
        if (synthView.setElementLayout(kickPage, frame.inputs.element == choices::Element::bassline ||
                                                     frame.inputs.element == choices::Element::acid) ||
            true)
            layoutPage();
        repaint(headerArea);
    }
    presetBar.refresh();
    const bool jamMode = processor.isJamMode();
    if (jamMode != jamPanel.isVisible()) // a project or a jam loaded with Jam on or off
        fitToJam();
    if (jamMode)
    {
        jamPanel.refresh(static_cast<int>(frame.inputs.element), processor.isHostPlaying());
        int ticks = 0; // the tabs' squares follow (a note on an unticked element ticks it)
        for (int i = 0; i < PluginProcessor::numElements; ++i)
            ticks |= processor.isJamOn(i) ? 1 << i : 0;
        if (ticks != shownJamTicks)
        {
            shownJamTicks = ticks;
            repaint(headerArea);
        }
    }
    jamButton.setToggleState(jamMode, juce::dontSendNotification);
    const bool jamPlays = processor.isJamPlaying() && !processor.isHostPlaying();
    jamPlay.setEnabled(jamPlays || presetManager.canResumeJam());
    if (jamPlay.playing != jamPlays)
    {
        jamPlay.playing = jamPlays;
        jamPlay.repaint();
    }
    jamPlay.setTooltip(jamPlays ? "Pause the jam" : "Play the last jam again, where you left it");
    playStrip.setJamMode(jamMode);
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
    // rc.10: the release candidate under the version (from the git tag at build time), so a
    // tester can tell which build they run.
    const juce::String label(ELEMENTARY_VERSION_LABEL);
    const auto stage = label.fromFirstOccurrenceOf("-", false, false);
    const auto justification =
        PluginProcessor::isDevBuild ? juce::Justification::centredTop : juce::Justification::centred;
    if (stage.isEmpty())
        g.drawText("v" + juce::String(JucePlugin_VersionString), badge, justification);
    else
        g.drawFittedText("v" + juce::String(JucePlugin_VersionString) + "\n" + stage, badge, justification, 2,
                         1.0f);
    g.setColour(colours::ink);
    g.fillRect(header.removeFromLeft(18).withSizeKeepingCentre(rule, 44));

    for (int i = 0; i < 5; ++i) // v1.8: five, the Kick last
    {
        const auto tab = tabAreas[static_cast<size_t>(i)].toFloat();
        const bool active = i == static_cast<int>(frame.inputs.element);
        const bool kickTab = i == static_cast<int>(choices::Element::kick);
        // The Kick in its red (Saar: keep the red vibe).
        g.setColour(active ? colours::ink : (kickTab ? colours::kick : colours::paper));
        g.fillRect(tab);
        drawFrame(g, tab);
        // rc.5: in Jam the square is the element's ON (lit = playing in the jam; click it).
        const bool lit = processor.isJamMode() ? processor.isJamOn(i) : active;
        drawLed(g, ledArea(i).toFloat(), lit,
                kickTab && !processor.isJamMode() ? colours::kickDeep : colours::factors[0]); // yellow = on
        auto text = tab.reduced(10.0f, 7.0f).withHeight(34.0f);
        g.setColour(active ? (kickTab ? colours::kick : colours::panel) : colours::ink);
        g.setFont(labelFont(12.0f));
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
    if (PluginProcessor::isDevBuild)
        drawPanelLabel(g, "View", synthButton.getBounds().withX(synthButton.getX() - 72).withWidth(60),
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

void FrontPanel::toggleJamPlay()
{
    if (processor.isJamPlaying())
        presetManager.pauseJam();
    else
        presetManager.resumeJam();
    fitToJam();
}

void FrontPanel::fitToJam()
{
    // rc.5 (Saar): the tabs are taller only in Jam; the window follows.
    const int height = designHeightFor(processor.isJamMode());
    if (getHeight() != height)
    {
        setSize(designWidth, height);
        if (onDesignHeightChanged)
            onDesignHeightChanged();
    }
    resized();
    repaint();
}

juce::Rectangle<int> FrontPanel::ledArea(int element) const
{
    const auto tab = tabAreas[static_cast<size_t>(element)];
    return {tab.getRight() - 18, tab.getY() + 8, 10, 10};
}

void FrontPanel::mouseDown(const juce::MouseEvent& e)
{
    // rc.5, Jam: the square in a tab's corner is its ON (lit = playing in the jam).
    if (processor.isJamMode())
        for (int i = 0; i <= static_cast<int>(choices::Element::kick); ++i)
            if (ledArea(i).expanded(8).contains(e.getPosition()))
            {
                jamPanel.toggleOn(i);
                repaint(headerArea);
                return;
            }
    // The element tabs (v1.2, Lead v1.4): each keeps its own sound, saved in the project.
    for (int i = 0; i <= static_cast<int>(choices::Element::kick); ++i)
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
    // rc.10: in the pattern editor, the arrows move the cursor; Backspace and Delete erase.
    if (seqEditor.isVisible())
    {
        if (key.isKeyCode(juce::KeyPress::leftKey) || key.isKeyCode(juce::KeyPress::rightKey))
        {
            seqEditor.moveCursor(key.isKeyCode(juce::KeyPress::leftKey) ? -1 : 1);
            return true;
        }
        if (key.isKeyCode(juce::KeyPress::backspaceKey))
        {
            seqEditor.eraseBeforeCursor();
            return true;
        }
        if (key.isKeyCode(juce::KeyPress::deleteKey))
        {
            seqEditor.eraseAtCursor();
            return true;
        }
    }
    if (key == juce::KeyPress::spaceKey &&
        processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        if (processor.isJamMode())
            toggleJamPlay();
        else
            processor.releaseLatch();
        return true;
    }
    return false;
}

void FrontPanel::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop(processor.isJamMode() ? jamHeaderHeight : headerHeight);
    area.removeFromTop(rule);
    presetArea = area.removeFromTop(presetHeight);
    area.removeFromTop(rule);

    auto keys = area.removeFromBottom(keysHeight);
    area.removeFromBottom(rule);
    jamPanel.setVisible(processor.isJamMode()); // rc.4: the Jam mixer lives in the tabs
    jamsButton.setVisible(processor.isJamMode());
    playArea = area.removeFromBottom(ui::PlayStrip::preferredHeight);
    playStrip.setBounds(playArea);
    area.removeFromBottom(rule);
    contentArea = area;

    keysPanel.setBounds(keys.removeFromLeft(keysPanelWidth));
    keys.removeFromLeft(rule);
    keysCaption = keys.removeFromTop(keysCaptionHeight).reduced(24, 0);
    keyboard.setBounds(keys.withTrimmedBottom(rule).withTrimmedRight(rule));
    keyboard.setKeyWidth(static_cast<float>(keyboard.getWidth()) / 29.0f); // C1..C5: 29 white keys

    // The element tabs (in paint's order: screw, name, badge, rule, then the tabs).
    {
        auto row = headerArea.reduced(14, 0);
        row.removeFromLeft(30 + 252 + 50 + 18);
        for (auto& tab : tabAreas)
            tab = row.removeFromLeft(94).withSizeKeepingCentre(88, headerArea.getHeight() - 16);
    }
    jamPanel.setBounds(headerArea);
    {
        std::array<juce::Rectangle<int>, 5> local;
        for (size_t i = 0; i < local.size(); ++i)
            local[i] = tabAreas[i] - headerArea.getPosition();
        jamPanel.setTabs(local);
    }
    auto header = headerArea.reduced(14, 0);
    header.removeFromRight(26); // screw
    tempoPill.setBounds(header.removeFromRight(206).withSizeKeepingCentre(206, 52));
    header.removeFromRight(16);
    genre.setBounds(header.removeFromRight(158).withSizeKeepingCentre(158, 34).translated(0, 9));

    auto preset = presetArea.reduced(24, 0);
    const int toggleWidth = PluginProcessor::isDevBuild ? 260 : 0;
    auto toggle = preset.removeFromRight(toggleWidth).withSizeKeepingCentre(toggleWidth, 42);
    const int each = 130;
    synthButton.setBounds(toggle.removeFromLeft(each));
#if ELEMENTARY_IS_DEV
    labButton.setBounds(toggle.translated(-rule, 0).withWidth(each + rule));
#endif
    preset.removeFromLeft(100);
    if (PluginProcessor::isDevBuild)
        preset.removeFromRight(96); // the "View" label
    auto jamArea = preset.removeFromRight(124).withSizeKeepingCentre(108, 42);
    jamPlay.setBounds(jamArea.removeFromRight(31));
    jamButton.setBounds(jamArea.withTrimmedRight(-rule)); // one button in two halves
    jamsButton.setBounds(preset.removeFromRight(96).withSizeKeepingCentre(80, 42));
    preset.removeFromRight(12);
    presetDisplay = preset.withSizeKeepingCentre(preset.getWidth(), 42);
    presetBar.setBounds(presetDisplay);

    seqEditor.setBounds(contentArea);
    pageScroller.setBounds(contentArea);
#if ELEMENTARY_IS_DEV
    labView.setBounds(contentArea);
#endif
    layoutPage();
    if (savedScroll != -1) // first layout: where the project left the page
    {
        pageScroller.setViewPosition(0, savedScroll);
        savedScroll = -1;
    }
}

} // namespace elementary
