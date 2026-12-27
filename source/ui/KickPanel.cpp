#include "ui/KickPanel.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{
constexpr int padding = 22;
constexpr int headerHeight = 50;
constexpr double pictureRate = 24000.0; // enough for a picture of one beat
constexpr const char* showBassProperty = "ui.kickShowBass";
constexpr int firstUserId = 100, saveId = 900, firstDeleteId = 1000; // rc.11: the kick menu's ids

bool same(const dsp::KickSettings& a, const dsp::KickSettings& b)
{
    const float x[] = {a.fundamentalHz, a.levelGain,  a.snapSemitones, a.snapMs,  a.sweepSemitones,
                       a.sweepMs,       a.curve,      a.holdMs,        a.fadeMs,  a.fadeShape,
                       a.subGain,       a.warmth,     a.clickGain,     a.clickHz, a.clickMs,
                       a.driveGain,     a.outputGain, a.duckDepth,     a.splitHz, a.gapMs};
    const float y[] = {b.fundamentalHz, b.levelGain,  b.snapSemitones, b.snapMs,  b.sweepSemitones,
                       b.sweepMs,       b.curve,      b.holdMs,        b.fadeMs,  b.fadeShape,
                       b.subGain,       b.warmth,     b.clickGain,     b.clickHz, b.clickMs,
                       b.driveGain,     b.outputGain, b.duckDepth,     b.splitHz, b.gapMs};
    for (size_t i = 0; i < std::size(x); ++i)
        if (std::abs(x[i] - y[i]) > 1.0e-6f)
            return false;
    return true;
}

// rc.3: factory kicks. The first three are Saar's own kicks, fitted (analysis by synthesis); one
// is the starting point of Sonic Academy Kick 3 as Saar showed it (a pitch line from the top
// down to the note, an amp held, then dropped). Tune and Level stay yours.
constexpr const char* presetIds[] = {
    ids::kickSnap,        ids::kickSnapTime, ids::kickSweep,     ids::kickSweepTime, ids::kickCurve,
    ids::kickHold,        ids::kickFade,     ids::kickFadeShape, ids::kickClick,     ids::kickClickTone,
    ids::kickClickLength, ids::kickSub,      ids::kickWarmth,    ids::kickDrive};
struct KickPreset
{
    const char* name;
    float values[14]; // in the order of presetIds
};
constexpr KickPreset kickPresets[] = {
    {"Rolling (Saar k1)",
     {23.5f, 5.1f, 48.9f, 101.0f, 0.0f, 123.0f, 100.0f, 1.45f, -36.6f, 3000.0f, 3.1f, 4.8f, 5.0f, 0.0f}},
    {"Deep (Saar k2)",
     {13.2f, 5.2f, 64.6f, 77.0f, 0.0f, 51.0f, 97.0f, 3.3f, -34.4f, 1340.0f, 3.2f, 5.8f, 7.0f, 0.0f}},
    {"Laser (Saar)",
     {10.2f, 2.4f, 54.9f, 70.5f, 0.0f, 89.0f, 46.0f, 3.2f, -27.5f, 2060.0f, 0.5f, -0.1f, 7.0f, 0.0f}},
    {"Tight roll",
     {25.0f, 4.0f, 46.0f, 75.0f, 0.0f, 60.0f, 60.0f, 2.0f, -32.0f, 3000.0f, 2.0f, 3.0f, 5.0f, 0.0f}},
    {"Prog long",
     {18.0f, 6.0f, 42.0f, 120.0f, 0.0f, 160.0f, 140.0f, 2.0f, -40.0f, 2500.0f, 3.0f, 3.0f, 5.0f, 0.0f}},
    {"Kick 3 start",
     {63.0f, 0.3f, 37.0f, 186.0f, 100.0f, 300.0f, 120.0f, 1.0f, -60.0f, 3000.0f, 3.0f, 0.0f, 0.0f, 0.0f}},
    {"Goa 909",
     {30.0f, 3.0f, 20.0f, 45.0f, 0.0f, 2.0f, 180.0f, 0.5f, -24.0f, 4000.0f, 3.0f, 0.0f, 10.0f, 25.0f}},
    {"Driven",
     {23.5f, 5.1f, 48.9f, 101.0f, 0.0f, 123.0f, 100.0f, 1.45f, -36.6f, 3000.0f, 3.1f, 4.8f, 5.0f, 55.0f}},
};
} // namespace

KickPanel::KickPanel(juce::AudioProcessorValueTreeState& parametersToUse)
    : parameters(parametersToUse)
    , onAttachment(parametersToUse, ids::kickOn, onButton)
{
    neverTakeFocus(*this);
    onButton.setClickingTogglesState(true);
    onButton.setColour(juce::TextButton::buttonColourId, colours::paper);
    onButton.setColour(juce::TextButton::buttonOnColourId, colours::ink);
    onButton.setColour(juce::TextButton::textColourOffId, colours::ink);
    onButton.setColour(juce::TextButton::textColourOnId, colours::kick);
    giveLed(onButton);
    onButton.setTooltip(
        "Kick on or off: it plays on every beat while a pattern plays (output 2 when it is on "
        "in Cubase, else mixed into output 1)");
    addAndMakeVisible(onButton);

    loadUserKicks();
    rebuildMenu();
    presets.setTextWhenNothingSelected("Custom");
    presets.setTooltip("Kicks: the factory ones (your three fitted, Kick 3's start and more), then yours; "
                       "Save kick... keeps this one (Tune and Level stay yours)");
    presets.onChange = [this]
    {
        const int id = presets.getSelectedId();
        if (id >= 1 && id <= static_cast<int>(std::size(kickPresets)))
            applyPreset(id - 1);
        else if (id >= firstUserId && id < firstUserId + static_cast<int>(userKicks.size()))
            applyValues(userKicks[static_cast<size_t>(id - firstUserId)].values.data());
        else if (id == saveId)
            openNaming();
        else if (id >= firstDeleteId && id < firstDeleteId + static_cast<int>(userKicks.size()))
            deleteUserKick(id - firstDeleteId);
        else
            return;
        // Back to the kick the knobs now match (an action item never stays selected).
        juce::Component::SafePointer<KickPanel> safe(this);
        juce::MessageManager::callAsync(
            [safe]
            {
                if (safe != nullptr)
                    safe->presets.setSelectedId(safe->matchingPreset(), juce::dontSendNotification);
            });
    };
    addAndMakeVisible(presets);

    // The name box for Save kick...: over the menu while open.
    nameBox.setFont(font(13.0f, true));
    nameBox.setColour(juce::TextEditor::backgroundColourId, colours::paper);
    nameBox.setColour(juce::TextEditor::textColourId, colours::ink);
    nameBox.setColour(juce::TextEditor::outlineColourId, colours::ink);
    nameBox.setColour(juce::TextEditor::focusedOutlineColourId, colours::ink);
    nameBox.setIndents(8, 5);
    nameBox.setInputRestrictions(40);
    nameBox.setTextToShowWhenEmpty("Name this kick, then Return", colours::quiet);
    nameBox.onReturnKey = [this] { closeNaming(true); };
    nameBox.onEscapeKey = [this] { closeNaming(false); };
    addChildComponent(nameBox);
    saveButton.onClick = [this] { closeNaming(true); };
    cancelButton.onClick = [this] { closeNaming(false); };
    addChildComponent(saveButton);
    addChildComponent(cancelButton);

    matchButton.setTooltip("Match the bass: the kick on the bass's note (as KEY), and the bass's lows ducked "
                           "under it (Duck 80, Split 160 Hz) until the second bass 16th");
    matchButton.onClick = [this] { matchToBass(); };
    addAndMakeVisible(matchButton);

    bassButton.setClickingTogglesState(true);
    bassButton.setColour(juce::TextButton::buttonOnColourId, colours::paper);
    bassButton.setColour(juce::TextButton::textColourOnId, colours::ink);
    giveLed(bassButton);
    bassButton.setTooltip("Show the bass with the kick, live; red where the two cancel each other");
    bassButton.setToggleState(static_cast<bool>(parameters.state.getProperty(showBassProperty, false)),
                              juce::dontSendNotification);
    bassButton.onClick = [this]
    {
        parameters.state.setProperty(showBassProperty, bassButton.getToggleState(), nullptr);
        repaint();
    };
    addAndMakeVisible(bassButton);

    tune = std::make_unique<Menu>(parameters, ids::kickTune, "Tune");
    addAndMakeVisible(*tune);

    // rc.4: KEY tunes the kick to the note the pattern plays from (the held key): the kick and the
    // bass on the same note, the first thing that keeps the lows from fighting.
    keyButton.setTooltip("Tune the kick to the note the bass plays from (play a pattern first)");
    keyButton.setColour(juce::TextButton::buttonOnColourId, colours::paper);
    keyButton.setColour(juce::TextButton::textColourOnId, colours::ink);
    giveLed(keyButton); // lit when the kick already sits on the bass's note
    keyButton.onClick = [this]
    {
        if (playedRoot < 0)
            return;
        // E1..E2: the kick's tail sits in the bass's lowest octave, whatever octave you hold.
        const int index = ((playedRoot - 28) % 12 + 12) % 12;
        auto* parameter = parameters.getParameter(ids::kickTune);
        setAsGesture(*parameter, static_cast<float>(index));
    };
    addAndMakeVisible(keyButton);

    // Three rows: the pitch, the amp and the tone, the click and the output.
    struct Spec
    {
        const char* id;
        const char* name;
        const char* tip;
    };
    const Spec specs[] = {
        {ids::kickSnap, "Snap", "Snap: how far above the sweep the attack starts (semitones): the zap"},
        {ids::kickSnapTime, "Snap t", "Snap time: how fast the snap falls (ms)"},
        {ids::kickSweep, "Sweep", "Sweep: how far above the note the body's drop starts (semitones)"},
        {ids::kickSweepTime, "Sweep t", "Sweep time: how long the body takes to land on the note (ms)"},
        {ids::kickCurve, "Curve",
         "Curve: 0 = the drop bends early (your kicks), 100 = a straight line (Kick 3's "
         "start)"},
        {ids::kickHold, "Hold", "Hold: how long the body stays at full level (ms)"},
        {ids::kickFade, "Fade",
         "Fade: how long it then takes to fall silent (ms); with Hold never past an 8th"},
        {ids::kickFadeShape, "Shape", "Fade shape: low = falls away early, high = stays up, then drops late"},
        {ids::kickSub, "Sub", "Sub: the lows under about 90 Hz, lifted or lowered"},
        {ids::kickWarmth, "Warmth", "Warmth: a touch of 2nd harmonic (clean, no clipping)"},
        {ids::kickClick, "Click", "Click: the click layer's level (Off at the bottom)"},
        {ids::kickClickTone, "Tone", "Click tone: where the click sits (kept under 6 kHz)"},
        {ids::kickClickLength, "Click t", "Click length (ms)"},
        {ids::kickDrive, "Drive",
         "Drive: 0 = clean (your kicks are clean); up = a soft clip on the loud start"},
        {ids::kickLevel, "Level", "The kick's main gain, down to Off (outputs 1 and 2)"},
        {ids::kickDuck, "Duck",
         "Duck: how far the bass's lows dip under each kick, on the kick's own shape (its top plays "
         "on)"},
        {ids::kickSplit, "Split", "Split: below this the bass dips (about 160 Hz keeps the squelch)"},
        {ids::kickGap, "Gap", "Gap: how much later than the kick's end the bass's lows are fully back (ms)"},
    };
    for (const auto& spec : specs)
    {
        knobs.push_back(std::make_unique<Knob>(parameters, spec.id, spec.name));
        knobs.back()->setTooltip(spec.tip);
        addAndMakeVisible(*knobs.back());
    }
    neverTakeFocusDeep(*this);
}

void KickPanel::applyPreset(int index)
{
    const auto& p = kickPresets[static_cast<size_t>(
        juce::jlimit(0, static_cast<int>(std::size(kickPresets)) - 1, index))];
    for (size_t k = 0; k < std::size(presetIds); ++k)
        setAsGesture(*parameters.getParameter(presetIds[k]), p.values[k]);
}

int KickPanel::matchingPreset() const
{
    const auto matches = [this](const float* values)
    {
        for (size_t k = 0; k < std::size(presetIds); ++k)
        {
            const auto* parameter = parameters.getParameter(presetIds[k]);
            const float now = parameters.getRawParameterValue(presetIds[k])->load();
            // Within the parameter's own rounding (a step of its travel).
            const float travel =
                parameter->getNormalisableRange().end - parameter->getNormalisableRange().start;
            if (std::abs(now - values[k]) > 0.002f * travel + 0.05f)
                return false;
        }
        return true;
    };
    for (size_t i = 0; i < std::size(kickPresets); ++i)
        if (matches(kickPresets[i].values))
            return static_cast<int>(i) + 1;
    for (size_t i = 0; i < userKicks.size(); ++i)
        if (matches(userKicks[i].values.data()))
            return firstUserId + static_cast<int>(i);
    return 0;
}

juce::File KickPanel::kicksFolder()
{
    return juce::File::getSpecialLocation(juce::File::userMusicDirectory)
        .getChildFile("Elementary")
        .getChildFile("Kicks");
}

void KickPanel::loadUserKicks()
{
    userKicks.clear();
    auto files = kicksFolder().findChildFiles(juce::File::findFiles, false, "*.elmkick");
    files.sort();
    for (const auto& file : files)
        if (const auto xml = juce::XmlDocument::parse(file); xml != nullptr && xml->hasTagName("Kick"))
        {
            UserKick kick;
            kick.name = file.getFileNameWithoutExtension();
            kick.file = file;
            for (size_t k = 0; k < std::size(presetIds); ++k)
            {
                const auto* parameter = parameters.getParameter(presetIds[k]);
                const auto& range = parameter->getNormalisableRange();
                // A value the file lacks takes the parameter's default.
                const float fallback = range.convertFrom0to1(parameter->getDefaultValue());
                kick.values[k] =
                    juce::jlimit(range.start, range.end,
                                 static_cast<float>(xml->getDoubleAttribute(
                                     juce::String(presetIds[k]).replaceCharacter('.', '_'), fallback)));
            }
            userKicks.push_back(kick);
            if (userKicks.size() >= 400)
                break;
        }
}

void KickPanel::rebuildMenu()
{
    presets.clear(juce::dontSendNotification);
    for (size_t i = 0; i < std::size(kickPresets); ++i)
        presets.addItem(kickPresets[i].name, static_cast<int>(i) + 1);
    if (!userKicks.empty())
    {
        presets.addSeparator();
        presets.addSectionHeading("Your kicks");
        for (size_t i = 0; i < userKicks.size(); ++i)
            presets.addItem(userKicks[i].name, firstUserId + static_cast<int>(i));
    }
    presets.addSeparator();
    presets.addItem("Save kick...", saveId);
    const int matched = matchingPreset();
    if (matched >= firstUserId)
        presets.addItem("Delete \"" + userKicks[static_cast<size_t>(matched - firstUserId)].name + "\"",
                        firstDeleteId + matched - firstUserId);
    presets.setSelectedId(matched, juce::dontSendNotification);
    menuFor = matched;
}

void KickPanel::applyValues(const float* values)
{
    for (size_t k = 0; k < std::size(presetIds); ++k)
        setAsGesture(*parameters.getParameter(presetIds[k]), values[k]);
}

void KickPanel::openNaming()
{
    naming = true;
    presets.setVisible(false);
    nameBox.setText({}, false);
    for (auto* c : {static_cast<juce::Component*>(&nameBox), static_cast<juce::Component*>(&saveButton),
                    static_cast<juce::Component*>(&cancelButton)})
        c->setVisible(true);
    nameBox.setWantsKeyboardFocus(true);
    nameBox.setMouseClickGrabsKeyboardFocus(true);
    nameBox.grabKeyboardFocus();
    resized();
}

void KickPanel::closeNaming(bool save)
{
    const auto name = juce::File::createLegalFileName(nameBox.getText().trim());
    if (save && name.isEmpty())
        return;
    if (save)
    {
        juce::XmlElement xml("Kick");
        for (size_t k = 0; k < std::size(presetIds); ++k)
            xml.setAttribute(juce::String(presetIds[k]).replaceCharacter('.', '_'),
                             parameters.getRawParameterValue(presetIds[k])->load());
        kicksFolder().createDirectory();
        xml.writeTo(kicksFolder().getChildFile(name + ".elmkick"));
        loadUserKicks();
    }
    naming = false;
    nameBox.giveAwayKeyboardFocus();
    for (auto* c : {static_cast<juce::Component*>(&nameBox), static_cast<juce::Component*>(&saveButton),
                    static_cast<juce::Component*>(&cancelButton)})
        c->setVisible(false);
    presets.setVisible(true);
    rebuildMenu();
}

void KickPanel::deleteUserKick(int index)
{
    if (index < 0 || index >= static_cast<int>(userKicks.size()))
        return;
    const auto kick = userKicks[static_cast<size_t>(index)];
    juce::Component::SafePointer<KickPanel> safe(this);
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle("Delete kick")
                                     .withMessage("Delete your kick \"" + kick.name + "\"?")
                                     .withButton("Delete")
                                     .withButton("Cancel")
                                     .withAssociatedComponent(this),
                                 [safe, kick](int result)
                                 {
                                     if (safe == nullptr || result != 1)
                                         return;
                                     kick.file.deleteFile();
                                     safe->loadUserKicks();
                                     safe->rebuildMenu();
                                 });
}

void KickPanel::matchToBass()
{
    // The kick on the bass's note (as KEY); the bass's lows ducked under it and back by the
    // second bass 16th: the Gap holds them down past a short kick's end.
    if (playedRoot >= 0)
        setAsGesture(*parameters.getParameter(ids::kickTune),
                     static_cast<float>(((playedRoot - 28) % 12 + 12) % 12));
    const auto s = dsp::makeKick(true, 0, 0.0f, 0.0f, 1.0f, 0.0f, 10.0f, 0.0f,
                                 parameters.getRawParameterValue(ids::kickHold)->load(),
                                 parameters.getRawParameterValue(ids::kickFade)->load(), 1.0f, -60.0f,
                                 3000.0f, 1.0f, 0.0f, 0.0f, 0.0f, 80.0f, 160.0f, 0.0f, bpmNow);
    const auto twoSixteenths = static_cast<float>(30000.0 / juce::jlimit(40.0, 300.0, bpmNow));
    setAsGesture(*parameters.getParameter(ids::kickDuck), 80.0f);
    setAsGesture(*parameters.getParameter(ids::kickSplit), 160.0f);
    setAsGesture(*parameters.getParameter(ids::kickGap),
                 juce::jlimit(0.0f, 200.0f, std::round(twoSixteenths - dsp::KickVoice::endMs(s))));
}

void KickPanel::refresh(const Frame& frame, bool animate)
{
    tune->refresh(frame);
    playedRoot = frame.playedRoot;
    keyButton.setEnabled(playedRoot >= 0);
    if (playedRoot >= 0)
    {
        const int index = ((playedRoot - 28) % 12 + 12) % 12;
        const bool matched =
            juce::roundToInt(parameters.getRawParameterValue(ids::kickTune)->load()) == index ||
            (index == 0 && juce::roundToInt(parameters.getRawParameterValue(ids::kickTune)->load()) == 12);
        keyButton.setToggleState(matched, juce::dontSendNotification);
    }
    for (auto& knob : knobs)
        knob->refresh(frame, animate);
    bpmNow = frame.bpm;
    matchButton.setEnabled(playedRoot >= 0);
    if (!naming && !presets.isPopupActive())
    {
        const int preset = matchingPreset();
        if (preset != menuFor)
            rebuildMenu(); // the Delete item follows the kick shown
        else if (presets.getSelectedId() != preset)
            presets.setSelectedId(preset, juce::dontSendNotification);
    }

    // The kick as the settings make it, re-drawn when a setting or the tempo changes.
    auto settings = frame.effective.kick;
    const bool nowOn = settings.on;
    settings.on = true;
    bool changed = false;
    if (!same(settings, shownSettings) || std::abs(frame.bpm - shownBpm) > 1.0e-6 || nowOn != on ||
        wave.empty())
    {
        shownSettings = settings;
        shownBpm = frame.bpm;
        on = nowOn;
        renderPicture();
        changed = true;
    }

    // The live beat.
    if (frame.kickScope != nullptr)
    {
        const auto& scope = *frame.kickScope;
        const float now = scope.position.load(std::memory_order_relaxed);
        if (now >= 0.0f || std::abs(now - position) > 1.0e-6f)
        {
            for (size_t c = 0; c < kickLow.size(); ++c)
            {
                kickLow[c] = scope.kickLow[c].load(std::memory_order_relaxed);
                kickHigh[c] = scope.kickHigh[c].load(std::memory_order_relaxed);
                bassLow[c] = scope.bassLow[c].load(std::memory_order_relaxed);
                bassHigh[c] = scope.bassHigh[c].load(std::memory_order_relaxed);
                agreement[c] = scope.agreement[c].load(std::memory_order_relaxed);
            }
            if (now >= 0.0f)
                live = true;
            position = now;
            changed = true;
        }
    }
    if (changed)
        repaint(scopeArea);
}

void KickPanel::renderPicture()
{
    const double beatSeconds = 60.0 / juce::jlimit(40.0, 300.0, shownBpm);
    const auto num = static_cast<int>(beatSeconds * pictureRate);
    wave.assign(static_cast<size_t>(num), 0.0f);
    pitch.assign(static_cast<size_t>(num), 0.0f);
    dsp::KickVoice::renderHit(shownSettings, pictureRate, wave.data(), pitch.data(), num);
}

void KickPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::kick);
    // rc.5: Level is the kick's main gain: it stands out, on a card of its own.
    if (!knobs.empty())
    {
        const auto card = knobs[14]->getBounds().toFloat().expanded(5.0f, 4.0f);
        g.setColour(colours::paper);
        g.fillRoundedRectangle(card, 5.0f);
        g.setColour(colours::kickDeep);
        g.drawRoundedRectangle(card, 5.0f, 1.5f);
    }
    const char* names[] = {"Pitch", "Amp \u00b7 tone", "Click \u00b7 out", "Bass"};
    for (size_t row = 0; row < rowLabels.size(); ++row)
        drawPanelLabel(g, juce::CharPointer_UTF8(names[row]), rowLabels[row],
                       juce::Justification::centredLeft, 10.5f);
    paintScope(g, scopeArea.toFloat());
}

void KickPanel::paintScope(juce::Graphics& g, juce::Rectangle<float> area) const
{
    drawLcd(g, area);
    auto inner = area.reduced(12.0f, 8.0f);
    const auto& s = shownSettings;
    const double sixteenthMs = 15000.0 / juce::jlimit(40.0, 300.0, shownBpm);

    // Header: the key, and where the body and the kick end, in ms and in 16ths.
    auto header = inner.removeFromTop(15.0f);
    header.removeFromRight(70.0f); // BASS
    g.setColour(colours::lcdInk);
    g.setFont(font(11.0f, true));
    const float endMs = dsp::KickVoice::endMs(s);
    g.drawText((live && position >= 0.0f ? "Live" : "One beat") + separator() + "note " +
                   juce::String(s.fundamentalHz, 1) + " Hz, reached at " +
                   juce::String(juce::roundToInt(s.sweepMs)) + " ms" + separator() + "holds " +
                   juce::String(juce::roundToInt(s.holdMs)) + " ms, ends " +
                   juce::String(juce::roundToInt(endMs)) + " ms (" +
                   juce::String(static_cast<double>(endMs) / sixteenthMs, 2) + " sixteenths)" +
                   (on ? juce::String() : separator() + "off"),
               header, juce::Justification::centredLeft, true);
    inner.removeFromTop(4.0f);
    const auto plot = inner;

    // The four 16ths: the kick's and the bass's three.
    for (int k = 0; k < 4; ++k)
    {
        const float x = plot.getX() + plot.getWidth() * static_cast<float>(k) / 4.0f;
        if (k > 0)
        {
            g.setColour(colours::lcdInk.withAlpha(0.25f));
            g.fillRect(x, plot.getY(), 1.0f, plot.getHeight());
        }
        g.setColour(colours::lcdInk.withAlpha(0.7f));
        g.setFont(labelFont(9.5f));
        g.drawText(k == 0 ? "KICK" : "BASS " + juce::String(k),
                   juce::Rectangle<float>(x + 4.0f, plot.getBottom() - 13.0f, 60.0f, 12.0f),
                   juce::Justification::centredLeft);
    }
    if (live)
        paintLive(g, plot);
    else
        paintHit(g, plot);
}

// The beat as it played: the kick in red, the bass (BASS on) in blue, red shading where they
// cancel, and the playhead.
void KickPanel::paintLive(juce::Graphics& g, juce::Rectangle<float> plot) const
{
    const bool withBass = bassButton.getToggleState();
    const float mid = plot.getCentreY() - 6.0f, half = plot.getHeight() * 0.40f;
    float peak = 1.0e-4f;
    for (size_t c = 0; c < kickLow.size(); ++c)
    {
        peak = juce::jmax(peak, std::abs(kickLow[c]), std::abs(kickHigh[c]));
        if (withBass)
            peak = juce::jmax(peak, std::abs(bassLow[c]), std::abs(bassHigh[c]));
    }
    const auto count = static_cast<float>(kickLow.size());
    const float width = plot.getWidth() / count;
    const auto band = [&](const Column& low, const Column& high, juce::Colour colour)
    {
        juce::Path shape;
        for (size_t c = 0; c < low.size(); ++c)
        {
            const float x = plot.getX() + static_cast<float>(c) * width;
            shape.addRectangle(x, mid - high[c] / peak * half, width + 0.5f,
                               juce::jmax(1.0f, (high[c] - low[c]) / peak * half));
        }
        g.setColour(colour);
        g.fillPath(shape);
    };
    if (withBass)
    {
        // Where they cancel: a red wash behind, deeper the more they work against each other.
        for (size_t c = 0; c < agreement.size(); ++c)
            if (agreement[c] < -0.2f)
            {
                g.setColour(colours::kickDeep.withAlpha(juce::jmin(0.55f, -agreement[c] * 0.6f)));
                g.fillRect(plot.getX() + static_cast<float>(c) * width, plot.getY(), width + 0.5f,
                           plot.getHeight() - 16.0f);
            }
        band(bassLow, bassHigh, colours::accent.withAlpha(0.65f));
    }
    band(kickLow, kickHigh, colours::kickDeep.withAlpha(on ? 0.9f : 0.4f));
    if (position >= 0.0f)
    {
        const float x = plot.getX() + plot.getWidth() * juce::jlimit(0.0f, 1.0f, position);
        g.setColour(colours::lcdInk.withAlpha(0.6f));
        g.fillRect(x - 0.75f, plot.getY(), 1.5f, plot.getHeight());
    }
    if (withBass)
    {
        g.setColour(colours::lcdInk);
        g.setFont(font(10.0f, true));
        g.drawText("kick", plot.withTrimmedTop(2.0f).withHeight(12.0f).withTrimmedRight(70.0f),
                   juce::Justification::topRight);
        g.setColour(colours::accent);
        g.drawText("bass", plot.withTrimmedTop(2.0f).withHeight(12.0f).withTrimmedRight(36.0f),
                   juce::Justification::topRight);
        g.setColour(colours::kickDeep);
        g.drawText("cancel", plot.withTrimmedTop(2.0f).withHeight(12.0f), juce::Justification::topRight);
    }
}

// The hit as the settings make it (before any kick has played): the waveform and its pitch
// falling onto the key.
void KickPanel::paintHit(juce::Graphics& g, juce::Rectangle<float> plot) const
{
    if (wave.empty())
        return;
    const auto& s = shownSettings;
    const int count = static_cast<int>(wave.size());
    const float mid = plot.getCentreY() - 6.0f, half = plot.getHeight() * 0.40f;
    float peak = 1.0e-6f;
    for (float v : wave)
        peak = juce::jmax(peak, std::abs(v));
    juce::Path shape;
    const int columns = juce::jmax(1, static_cast<int>(plot.getWidth()));
    for (int c = 0; c < columns; ++c)
    {
        const int from = c * count / columns, to = juce::jmax(from + 1, (c + 1) * count / columns);
        float low = 0.0f, high = 0.0f;
        for (int i = from; i < to && i < count; ++i)
        {
            low = juce::jmin(low, wave[static_cast<size_t>(i)]);
            high = juce::jmax(high, wave[static_cast<size_t>(i)]);
        }
        const float x = plot.getX() + static_cast<float>(c);
        shape.addRectangle(x, mid - high / peak * half, 1.0f, juce::jmax(1.0f, (high - low) / peak * half));
    }
    g.setColour(colours::kickDeep.withAlpha(on ? 0.85f : 0.35f));
    g.fillPath(shape);

    // The pitch, on a log scale from 30 Hz to 6 kHz, until the kick ends: it falls onto the key.
    juce::Path line;
    const auto yOf = [&plot](float hz)
    {
        const float t = std::log2(juce::jlimit(30.0f, 6000.0f, hz) / 30.0f) / std::log2(6000.0f / 30.0f);
        return plot.getBottom() - 16.0f - t * (plot.getHeight() - 22.0f);
    };
    const auto endSample = juce::jmin(
        count, static_cast<int>(static_cast<double>(dsp::KickVoice::endMs(s)) * 0.001 * pictureRate));
    for (int c = 0; c < columns; ++c)
    {
        const int i = c * count / columns;
        if (i >= endSample)
            break;
        const float x = plot.getX() + static_cast<float>(c), y = yOf(pitch[static_cast<size_t>(i)]);
        if (c == 0)
            line.startNewSubPath(x, y);
        else
            line.lineTo(x, y);
    }
    g.setColour(colours::ink.withAlpha(on ? 0.9f : 0.4f));
    g.strokePath(line, juce::PathStrokeType(1.6f));
    const float keyY = yOf(s.fundamentalHz);
    const float dashes[] = {4.0f, 4.0f};
    g.drawDashedLine(juce::Line<float>(plot.getX(), keyY, plot.getRight(), keyY), dashes, 2, 1.0f);
    g.setFont(font(10.0f, true));
    g.drawText("pitch onto the key",
               juce::Rectangle<float>(plot.getRight() - 140.0f, keyY - 13.0f, 138.0f, 12.0f),
               juce::Justification::centredRight);

    // rc.3 (Saar: "you have the pitch and the amp"): the amp, held then faded, over the top half.
    juce::Path amp;
    const float top = plot.getY() + 18.0f, bottom = plot.getCentreY() - 6.0f;
    for (int c = 0; c < columns; ++c)
    {
        const float ms = static_cast<float>(static_cast<double>(c) / columns * count / pictureRate * 1000.0);
        const float y = bottom - (bottom - top) * dsp::KickVoice::amplitudeAt(s, ms);
        if (c == 0)
            amp.startNewSubPath(plot.getX(), y);
        else
            amp.lineTo(plot.getX() + static_cast<float>(c), y);
    }
    g.setColour(colours::kickDeep);
    g.strokePath(amp, juce::PathStrokeType(1.6f));

    // rc.4: the bass's lows under it: down while the kick holds, back after the Gap.
    if (s.duckDepth > 0.0f)
    {
        juce::Path bass;
        for (int c = 0; c < columns; ++c)
        {
            const float ms =
                static_cast<float>(static_cast<double>(c) / columns * count / pictureRate * 1000.0);
            const float y = bottom - (bottom - top) * (1.0f - dsp::KickDucker::dipAt(s, ms));
            if (c == 0)
                bass.startNewSubPath(plot.getX(), y);
            else
                bass.lineTo(plot.getX() + static_cast<float>(c), y);
        }
        g.setColour(colours::accent);
        g.strokePath(bass, juce::PathStrokeType(1.4f));
        g.drawText("bass lows", juce::Rectangle<float>(plot.getRight() - 120.0f, top - 14.0f, 118.0f, 12.0f),
                   juce::Justification::centredRight);
    }
    g.drawText("amp", juce::Rectangle<float>(plot.getX() + 6.0f, top - 14.0f, 60.0f, 12.0f),
               juce::Justification::centredLeft);
}

void KickPanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    auto header = area.removeFromTop(headerHeight);
    onButton.setBounds(header.removeFromLeft(150).withSizeKeepingCentre(150, 30));
    header.removeFromLeft(12);
    const auto menuArea = header.removeFromLeft(160);
    presets.setBounds(menuArea.withSizeKeepingCentre(160, 28));
    nameBox.setBounds(menuArea.withSizeKeepingCentre(160, 28));
    header.removeFromLeft(8);
    saveButton.setBounds(header.removeFromLeft(64).withSizeKeepingCentre(64, 28));
    header.removeFromLeft(6);
    cancelButton.setBounds(header.removeFromLeft(76).withSizeKeepingCentre(76, 28));
    area.removeFromBottom(12);
    // Four rows: [label][Tune, KEY or nothing][five knobs].
    auto controls = area.removeFromLeft(500);
    const int rowHeight = controls.getHeight() / static_cast<int>(rowLabels.size());
    size_t next = 0;
    for (size_t row = 0; row < rowLabels.size(); ++row)
    {
        auto line =
            controls.removeFromTop(rowHeight).withSizeKeepingCentre(controls.getWidth(), Knob::synthHeight);
        rowLabels[row] = line.removeFromLeft(70);
        auto first = line.removeFromLeft(100);
        if (row == 0)
            tune->setBounds(first.withTrimmedRight(8));
        if (row == 3)
        {
            keyButton.setBounds(first.withTrimmedRight(16).withSizeKeepingCentre(first.getWidth() - 16, 28));
            // MATCH after the duck's three knobs, in the row's two free places
            auto rest = line.withTrimmedLeft(3 * 64 + 8);
            matchButton.setBounds(rest.removeFromLeft(112).withSizeKeepingCentre(112, 28));
        }
        for (int k = 0; k < 5 && next < knobs.size(); ++k)
            knobs[next++]->setBounds(line.removeFromLeft(64));
    }
    area.removeFromLeft(16);
    scopeArea = area.withTrimmedTop(-headerHeight + 10);
    bassButton.setBounds(scopeArea.getRight() - 12 - 64, scopeArea.getY() + 6, 64, 22);
}

} // namespace elementary::ui
