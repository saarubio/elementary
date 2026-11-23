#include "lab/LabView.h"

namespace elementary::lab
{
namespace
{

using namespace ui;

constexpr int headerHeight = 30;
constexpr int inset = 14;
constexpr int scoreHeight = 106;

enum Panel
{
    spectrumPanel,
    phasePanel,
    levelsPanel,
    referencePanel,
    startsPanel,
    envelopePanel,
    clicksPanel,
    testsPanel
};

// A panel's header label, and the LCD area below it.
juce::Rectangle<float> panelScreen(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                                   const juce::String& note = {})
{
    auto header = area.reduced(inset, 0).removeFromTop(headerHeight);
    drawPanelLabel(g, title, header, juce::Justification::centredLeft, 10.5f);
    if (note.isNotEmpty())
    {
        g.setColour(colours::quiet);
        g.setFont(font(10.0f));
        g.drawText(note, header.withTrimmedLeft(textWidth(labelFont(10.5f), title.toUpperCase()) + 12),
                   juce::Justification::centredLeft);
    }
    const auto screen =
        area.reduced(inset, 0).withTrimmedTop(headerHeight).withTrimmedBottom(inset).toFloat();
    drawLcd(g, screen);
    return screen.reduced(6.0f);
}

void screenText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                juce::Justification justification, float size = 10.0f, bool bold = false)
{
    g.setColour(colours::lcdInk);
    g.setFont(font(size, bold));
    g.drawFittedText(text, area.toNearestInt(), justification, text.containsChar('\n') ? 4 : 1, 1.0f);
}

// A horizontal meter on the LCD: value within [min, max]. Centred meters grow from zero.
void meterBar(juce::Graphics& g, juce::Rectangle<float> area, float value, float min, float max,
              const juce::String& label, const juce::String& text, bool warn, bool centred = false)
{
    auto top = area.removeFromTop(13.0f);
    screenText(g, label, top, juce::Justification::centredLeft, 9.5f, true);
    screenText(g, text, top, juce::Justification::centredRight, 9.5f, true);
    auto bar = area.removeFromTop(10.0f);
    g.setColour(colours::lcdShade);
    g.fillRect(bar);
    const float x = juce::jmap(juce::jlimit(min, max, value), min, max, bar.getX(), bar.getRight());
    g.setColour(warn ? colours::ledOn.darker(0.2f) : colours::lcdInk);
    if (centred)
    {
        const float zero = juce::jmap(0.0f, min, max, bar.getX(), bar.getRight());
        g.fillRect(
            juce::Rectangle<float>(juce::jmin(zero, x), bar.getY(), std::abs(x - zero), bar.getHeight()));
        g.setColour(colours::lcdInk.withAlpha(0.5f));
        g.fillRect(zero - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
    }
    else
    {
        g.fillRect(bar.withRight(x));
    }
}

juce::String db(float value, int decimals = 1)
{
    return value <= -95.0f ? juce::String("-inf") : juce::String(value, decimals);
}

} // namespace

LabView::LabView(LabTap& tapToRead)
    : tap(tapToRead)
    , analysis(tapToRead)
{
    neverTakeFocus(*this);
    resetButton.setTooltip("Clear the averages, the click list and integrated loudness");
    resetButton.onClick = [this] { analysis.reset(); };
    loadButton.setTooltip("Load a reference track (WAV or AIFF, up to 60 s) to compare against");
    loadButton.onClick = [this] { loadReference(); };
    testButton.setTooltip("Render test signals with the current patch and measure them");
    testButton.onClick = [this] { runTests(); };
    for (auto* b : {&resetButton, &loadButton, &testButton})
        addAndMakeVisible(*b);
    neverTakeFocusDeep(*this);
}

LabView::~LabView()
{
    if (listening) // only the Lab that opened the tap closes it (hosts may overlap two editors)
        tap.setOpen(false);
}

void LabView::refresh(const ui::Frame& frame)
{
    settings = frame.effective;
}

void LabView::visibilityChanged()
{
    // Listening while the Lab is the chosen view; closing the plugin window destroys it.
    if (isVisible() && !listening)
    {
        listening = true;
        tap.setOpen(true);
        analysis.open();
        lastTestsMs = 0.0; // run them on the first update, once the settings are known
        startTimerHz(30);
    }
    else if (!isVisible() && listening)
    {
        listening = false;
        stopTimer();
        tap.setOpen(false);
    }
}

void LabView::runTests()
{
    tests = analysis.runSelfTests(settings);
    lastTestsMs = juce::Time::getMillisecondCounterHiRes();
    repaint();
}

void LabView::timerCallback()
{
    analysis.update();
    // About 35 ms of rendering, so not every frame: often enough to follow the knobs.
    if (juce::Time::getMillisecondCounterHiRes() - lastTestsMs > 3000.0)
        runTests();
    health = healthScore(analysis, tests, settings);
    match = matchScore(analysis);
    repaint();
}

void LabView::loadReference()
{
    chooser = std::make_unique<juce::FileChooser>("Reference track", juce::File(), "*.wav;*.aif;*.aiff");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             const auto file = fc.getResult();
                             if (file.existsAsFile() && !analysis.loadReference(file))
                                 juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                                                        "Reference",
                                                                        "Could not read that file.");
                             repaint();
                         });
}

void LabView::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    g.setColour(colours::ink);
    g.fillRect(0, panels[spectrumPanel].getBottom(), getWidth(), sizes::rule);
    for (const auto& p : panels)
        if (p.getRight() < getWidth() - 2)
            g.fillRect(p.getRight(), p.getY(), sizes::rule, p.getHeight());

    g.fillRect(0, healthArea.getBottom(), getWidth(), sizes::rule);
    g.fillRect(healthArea.getRight(), healthArea.getY(), sizes::rule, healthArea.getHeight());
    paintScore(g, healthArea, "Health", health, "is anything broken? taste is not judged");
    paintScore(g, matchArea, "Match", match, "how close to the reference track");

    paintSpectrum(g, panels[spectrumPanel]);
    paintPhase(g, panels[phasePanel]);
    paintLevels(g, panels[levelsPanel]);
    paintReference(g, panels[referencePanel]);
    paintStarts(g, panels[startsPanel]);
    paintEnvelope(g, panels[envelopePanel]);
    paintClicksAndCpu(g, panels[clicksPanel]);
    paintTests(g, panels[testsPanel]);
}

void LabView::paintScore(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                         const Score& score, const juce::String& explanation) const
{
    auto screen = panelScreen(g, area, title, explanation);

    // The number, big, with a bar under it.
    auto left = screen.removeFromLeft(118.0f);
    screen.removeFromLeft(12.0f);
    const bool warn = score.valid && score.value < 80.0f;
    screenText(g, score.valid ? juce::String(juce::roundToInt(score.value)) : juce::String("--"),
               left.removeFromTop(left.getHeight() - 12.0f), juce::Justification::centredLeft, 30.0f, true);
    auto bar = left.withHeight(8.0f);
    g.setColour(colours::lcdShade);
    g.fillRect(bar);
    g.setColour(warn ? colours::ledOn.darker(0.2f) : colours::lcdInk);
    g.fillRect(bar.withWidth(bar.getWidth() * (score.valid ? score.value : 0.0f) / 100.0f));

    // Why it is not 100 (or why there is no score yet), with the panel to look at.
    auto reasons = score.valid ? score.topReasons(3) : std::vector<juce::String>{};
    if (score.status.isNotEmpty())
        reasons.insert(reasons.begin(), score.status);
    if (reasons.empty())
        reasons.push_back("Nothing to fix");
    const float lineHeight = juce::jmin(15.0f, screen.getHeight() / static_cast<float>(reasons.size()));
    for (size_t i = 0; i < reasons.size(); ++i)
    {
        const bool isStatus = i == 0 && score.status.isNotEmpty();
        screenText(g, (isStatus ? "" : "- ") + reasons[i], screen.removeFromTop(lineHeight),
                   juce::Justification::centredLeft, 9.5f, isStatus);
    }
}

void LabView::paintSpectrum(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto screen =
        panelScreen(g, area, "Spectrum", "live" + separator() + "average" + separator() + "reference");
    constexpr float floorDb = -90.0f;
    auto xFor = [&screen](float hz)
    { return screen.getX() + screen.getWidth() * std::log(hz / 20.0f) / std::log(1000.0f); };
    auto yFor = [&screen](float level)
    { return screen.getY() + screen.getHeight() * (-juce::jlimit(floorDb, 0.0f, level) / -floorDb); };

    g.setColour(colours::lcdInk.withAlpha(0.12f));
    for (const float hz : {100.0f, 1000.0f, 10000.0f})
        g.drawVerticalLine(juce::roundToInt(xFor(hz)), screen.getY(), screen.getBottom());
    for (const float level : {-24.0f, -48.0f, -72.0f})
        g.drawHorizontalLine(juce::roundToInt(yFor(level)), screen.getX(), screen.getRight());

    auto curve = [&](const std::array<float, displayBands>& bands, float offset)
    {
        juce::Path p;
        for (int b = 0; b < displayBands; ++b)
        {
            const juce::Point<float> point(xFor(LabAnalysis::bandFrequency(b)),
                                           yFor(bands[static_cast<size_t>(b)] + offset));
            if (b == 0)
                p.startNewSubPath(point);
            else
                p.lineTo(point);
        }
        return p;
    };

    auto live = curve(analysis.liveSpectrum(), 0.0f);
    auto fill = live;
    fill.lineTo(screen.getRight(), screen.getBottom());
    fill.lineTo(screen.getX(), screen.getBottom());
    fill.closeSubPath();
    g.setColour(colours::lcdShade);
    g.fillPath(fill);
    g.setColour(colours::lcdInk);
    g.strokePath(live, juce::PathStrokeType(1.2f));

    g.setColour(colours::accent);
    g.strokePath(curve(analysis.averageSpectrum(), 0.0f), juce::PathStrokeType(2.0f));

    const auto& ref = analysis.reference();
    if (ref.loaded)
    {
        // Matched to our loudness, so the shapes compare, not the levels.
        const float offset = analysis.integratedLufs() > -69.0f ? analysis.integratedLufs() - ref.lufs : 0.0f;
        g.setColour(colours::ledOn.darker(0.15f));
        g.strokePath(curve(ref.spectrumDb, offset), juce::PathStrokeType(2.0f));
    }

    auto labels = screen.removeFromBottom(12.0f);
    for (const auto& [hz, text] :
         {std::pair{100.0f, "100"}, std::pair{1000.0f, "1k"}, std::pair{10000.0f, "10k"}})
        screenText(g, text, juce::Rectangle<float>(xFor(hz) + 3.0f, labels.getY(), 30.0f, 12.0f),
                   juce::Justification::centredLeft, 9.0f);
}

void LabView::paintPhase(juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto screen = panelScreen(g, area, "Phase");
    auto content = screen;
    const float side = juce::jmin(content.getWidth(), content.getHeight() - 78.0f);
    const auto scope = content.removeFromTop(side).withSizeKeepingCentre(side, side);
    const auto centre = scope.getCentre();
    const float radius = side * 0.5f;

    // Goniometer: mono is a vertical line, wide stereo spreads sideways, out of phase lies flat.
    g.setColour(colours::lcdInk.withAlpha(0.15f));
    g.drawLine(centre.x, scope.getY(), centre.x, scope.getBottom(), 1.0f);
    g.drawLine(scope.getX(), centre.y, scope.getRight(), centre.y, 1.0f);
    g.drawLine(centre.x - radius, centre.y - radius, centre.x + radius, centre.y + radius, 1.0f); // L
    g.drawLine(centre.x - radius, centre.y + radius, centre.x + radius, centre.y - radius, 1.0f); // R
    screenText(g, "L", juce::Rectangle<float>(scope.getX(), scope.getY(), 12.0f, 12.0f),
               juce::Justification::centred, 9.0f);
    screenText(g, "R", juce::Rectangle<float>(scope.getRight() - 12.0f, scope.getY(), 12.0f, 12.0f),
               juce::Justification::centred, 9.0f);

    const auto& points = analysis.scopePoints();
    float peak = 1.0e-4f;
    for (const auto& p : points)
        peak = juce::jmax(peak, std::abs(p.x), std::abs(p.y));
    const float scale = radius * 0.92f / peak; // auto-scaled to the loudest point
    g.setColour(colours::lcdInk.withAlpha(0.55f));
    for (const auto& p : points)
        g.fillRect(centre.x + p.x * scale - 0.75f, centre.y - p.y * scale - 0.75f, 1.5f, 1.5f);

    content.removeFromTop(8.0f);
    const float corr = analysis.correlation();
    meterBar(g, content.removeFromTop(26.0f), corr, -1.0f, 1.0f, "CORRELATION", juce::String(corr, 2),
             corr < 0.0f, true);
    content.removeFromTop(6.0f);
    const float low = analysis.lowSideRatio() * 100.0f;
    meterBar(g, content.removeFromTop(26.0f), low, 0.0f, 50.0f, "LOW END SIDE <150 HZ",
             juce::String(low, 1) + "%",
             low > 5.0f); // the share of the sub that is stereo; above ~5% it thins out in mono
}

void LabView::paintLevels(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto screen = panelScreen(g, area, "Levels");
    const float tp = analysis.truePeakDb();
    meterBar(g, screen.removeFromTop(26.0f), analysis.momentaryLufs(), -40.0f, 0.0f, "LUFS M",
             db(analysis.momentaryLufs()), false);
    screen.removeFromTop(5.0f);
    meterBar(g, screen.removeFromTop(26.0f), analysis.shortTermLufs(), -40.0f, 0.0f, "LUFS S",
             db(analysis.shortTermLufs()), false);
    screen.removeFromTop(5.0f);
    meterBar(g, screen.removeFromTop(26.0f), analysis.integratedLufs(), -40.0f, 0.0f, "LUFS I",
             db(analysis.integratedLufs()), false);
    screen.removeFromTop(5.0f);
    meterBar(g, screen.removeFromTop(26.0f), tp, -40.0f, 3.0f, "TRUE PEAK", db(tp) + " dB", tp > -1.0f);
    screen.removeFromTop(5.0f);
    meterBar(g, screen.removeFromTop(26.0f), analysis.crestDb(), 0.0f, 24.0f, "CREST (PUNCH)",
             juce::String(analysis.crestDb(), 1) + " dB", false);
    screen.removeFromTop(5.0f);
    const float dc = juce::jmax(analysis.dcDb(0), analysis.dcDb(1));
    meterBar(g, screen.removeFromTop(26.0f), dc, -96.0f, 0.0f, "DC OFFSET", db(dc) + " dB", dc > -60.0f);
}

void LabView::paintReference(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto screen = panelScreen(g, area, "Reference");
    const auto& ref = analysis.reference();
    if (!ref.loaded)
    {
        screenText(g,
                   "Load a WAV of a track you love:\nits spectrum, loudness, punch and\nlow-end mono appear "
                   "next to yours.",
                   screen, juce::Justification::centred, 10.0f);
        return;
    }
    screenText(g, ref.name, screen.removeFromTop(14.0f), juce::Justification::centredLeft, 10.0f, true);
    auto row = [&](const juce::String& name, const juce::String& ours, const juce::String& theirs)
    {
        auto line = screen.removeFromTop(13.0f);
        screenText(g, name, line, juce::Justification::centredLeft, 9.5f);
        screenText(g, ours, line.withTrimmedRight(line.getWidth() * 0.3f), juce::Justification::centredRight,
                   9.5f, true);
        screenText(g, theirs, line, juce::Justification::centredRight, 9.5f);
    };
    row("", "OURS", "REF");
    row("LUFS I", db(analysis.integratedLufs()), db(ref.lufs));
    row("Crest", juce::String(analysis.crestDb(), 1), juce::String(ref.crestDb, 1));
    row("Correlation", juce::String(analysis.correlation(), 2), juce::String(ref.correlation, 2));
    row("Low side %", juce::String(analysis.lowSideRatio() * 100.0f, 1),
        juce::String(ref.lowSideRatio * 100.0f, 1));

    // Octave bands: how much louder (up) or quieter (down) we are than the reference.
    screen.removeFromTop(6.0f);
    const auto diffs = analysis.octaveDifferences();
    auto bars = screen.withTrimmedBottom(12.0f);
    const float zero = bars.getCentreY();
    const float width = bars.getWidth() / octaveBands;
    g.setColour(colours::lcdInk.withAlpha(0.4f));
    g.fillRect(bars.getX(), zero - 0.5f, bars.getWidth(), 1.0f);
    const char* names[octaveBands] = {"31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"};
    for (int o = 0; o < octaveBands; ++o)
    {
        const float d = juce::jlimit(-12.0f, 12.0f, diffs[static_cast<size_t>(o)]);
        const float h = d / 12.0f * bars.getHeight() * 0.5f;
        const auto bar = juce::Rectangle<float>(bars.getX() + o * width + 2.0f, h > 0 ? zero - h : zero,
                                                width - 4.0f, std::abs(h));
        g.setColour(std::abs(d) > 3.0f ? colours::ledOn.darker(0.2f) : colours::lcdInk);
        g.fillRect(bar);
        screenText(g, names[o],
                   juce::Rectangle<float>(bars.getX() + o * width, bars.getBottom(), width, 12.0f),
                   juce::Justification::centred, 8.5f);
    }
}

void LabView::paintStarts(juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto& starts = analysis.noteStarts();
    const float diff = analysis.startDifferencePercent();
    const auto verdict = starts.size() < 2 ? juce::String("play a few notes")
                         : diff < 5.0f     ? "alike: " + juce::String(diff, 1) + "%"
                                           : "differ: " + juce::String(diff, 1) + "%";
    auto screen = panelScreen(g, area, "Note starts", "first 30 ms" + separator() + verdict);
    if (starts.empty())
        return;
    float peak = 1.0e-4f;
    for (const auto& s : starts)
        for (const float x : s)
            peak = juce::jmax(peak, std::abs(x));
    g.setColour(colours::lcdInk.withAlpha(0.15f));
    g.drawHorizontalLine(juce::roundToInt(screen.getCentreY()), screen.getX(), screen.getRight());

    // Oldest first, fainter; the newest on top, solid.
    for (int k = static_cast<int>(starts.size()) - 1; k >= 0; --k)
    {
        const auto& s = starts[static_cast<size_t>(k)];
        juce::Path p;
        const int stride = juce::jmax(1, static_cast<int>(s.size()) / static_cast<int>(screen.getWidth()));
        for (size_t i = 0; i < s.size(); i += static_cast<size_t>(stride))
        {
            const juce::Point<float> point(screen.getX() + screen.getWidth() * static_cast<float>(i) /
                                                               static_cast<float>(s.size()),
                                           screen.getCentreY() - s[i] / peak * screen.getHeight() * 0.46f);
            if (i == 0)
                p.startNewSubPath(point);
            else
                p.lineTo(point);
        }
        g.setColour(k == 0 ? colours::lcdInk : colours::accent.withAlpha(0.35f));
        g.strokePath(p, juce::PathStrokeType(k == 0 ? 1.4f : 1.0f));
    }
}

void LabView::paintEnvelope(juce::Graphics& g, juce::Rectangle<int> area) const
{
    // (juce::String(value, 0) prints every digit, so whole numbers are rounded explicitly.)
    const auto note = "measured A " + juce::String(juce::roundToInt(analysis.measuredAttackMs())) + " ms" +
                      separator() + "D " + juce::String(juce::roundToInt(analysis.measuredDecayMs())) +
                      " ms" + separator() + "knobs A " + juce::String(settings.ampAttackMs, 1) + " D " +
                      juce::String(juce::roundToInt(settings.ampDecayMs));
    auto screen = panelScreen(g, area, "Envelope", note);
    const auto& trace = analysis.envelopeTrace();
    if (trace.empty())
        return;
    const float peak = *std::max_element(trace.begin(), trace.end());
    const float lengthMs = juce::jmax(300.0f, static_cast<float>(trace.size()) * LabAnalysis::traceStepMs);
    auto xFor = [&](float ms) { return screen.getX() + screen.getWidth() * ms / lengthMs; };
    auto yFor = [&](float level)
    { return screen.getY() + screen.getHeight() * juce::jlimit(0.0f, 1.0f, (peak - level) / 60.0f); };

    g.setColour(colours::lcdInk.withAlpha(0.12f));
    for (const float level : {-12.0f, -24.0f, -36.0f, -48.0f})
        g.drawHorizontalLine(juce::roundToInt(yFor(peak + level)), screen.getX(), screen.getRight());

    // Where the knobs say the attack and decay end, dashed.
    for (const float ms : {settings.ampAttackMs, settings.ampAttackMs + settings.ampDecayMs})
    {
        juce::Path marker;
        marker.startNewSubPath(xFor(ms), screen.getY());
        marker.lineTo(xFor(ms), screen.getBottom());
        const float dashes[] = {3.0f, 3.0f};
        juce::PathStrokeType(1.0f).createDashedStroke(marker, marker, dashes, 2);
        g.setColour(colours::ledOn.darker(0.2f));
        g.fillPath(marker);
    }

    juce::Path p;
    for (size_t i = 0; i < trace.size(); ++i)
    {
        const juce::Point<float> point(xFor(static_cast<float>(i) * LabAnalysis::traceStepMs),
                                       yFor(trace[i]));
        if (i == 0)
            p.startNewSubPath(point);
        else
            p.lineTo(point);
    }
    g.setColour(colours::lcdInk);
    g.strokePath(p, juce::PathStrokeType(1.6f));
    screenText(g, "0 dB", screen.withHeight(12.0f), juce::Justification::topRight, 8.5f);
    screenText(g, "-60", screen.withTrimmedTop(screen.getHeight() - 12.0f), juce::Justification::bottomRight,
               8.5f);
}

void LabView::paintClicksAndCpu(juce::Graphics& g, juce::Rectangle<int> area) const
{
    const int unexpected = analysis.unexpectedClicks();
    auto screen = panelScreen(g, area, "Clicks & CPU",
                              juce::String(unexpected) + " unexpected click" + (unexpected == 1 ? "" : "s") +
                                  " in 10 s");

    // Clicks: the last 10 s, now on the right. Grey = at a note start (expected), orange = elsewhere.
    auto timeline = screen.removeFromTop(screen.getHeight() * 0.35f);
    screenText(g, "CLICKS", timeline.removeFromTop(12.0f), juce::Justification::centredLeft, 9.0f, true);
    g.setColour(colours::lcdShade);
    g.fillRect(timeline);
    for (const auto& click : analysis.recentClicks())
    {
        const float x = timeline.getRight() - timeline.getWidth() * click.secondsAgo / 10.0f;
        g.setColour(click.atNoteStart ? colours::lcdInk.withAlpha(0.35f) : colours::ledOn.darker(0.2f));
        g.fillRect(x - 1.0f, timeline.getY(), 2.0f, timeline.getHeight());
    }

    screen.removeFromTop(8.0f);
    const auto& cpu = analysis.cpuHistory();
    const auto& peaks = analysis.cpuPeakHistory();
    const float now = cpu.empty() ? 0.0f : cpu.back() * 100.0f;
    auto title = screen.removeFromTop(12.0f);
    screenText(g, "CPU (OF REAL TIME)", title, juce::Justification::centredLeft, 9.0f, true);
    screenText(g, juce::String(now, 1) + "%", title, juce::Justification::centredRight, 9.0f, true);
    float top = 0.25f; // the scale grows with the load
    for (const float p : peaks)
        top = juce::jmax(top, p * 1.2f);
    g.setColour(colours::lcdShade);
    g.fillRect(screen);
    auto line = [&](const std::deque<float>& values)
    {
        juce::Path p;
        for (size_t i = 0; i < values.size(); ++i)
        {
            const juce::Point<float> point(
                screen.getRight() - screen.getWidth() * static_cast<float>(values.size() - 1 - i) /
                                        static_cast<float>(cpuHistoryLength),
                screen.getBottom() - screen.getHeight() * juce::jlimit(0.0f, 1.0f, values[i] / top));
            if (i == 0)
                p.startNewSubPath(point);
            else
                p.lineTo(point);
        }
        return p;
    };
    g.setColour(colours::lcdInk.withAlpha(0.35f));
    g.strokePath(line(peaks), juce::PathStrokeType(1.0f));
    g.setColour(colours::lcdInk);
    g.strokePath(line(cpu), juce::PathStrokeType(1.5f));
}

void LabView::paintTests(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto screen = panelScreen(g, area, "Self-tests");
    if (tests.empty())
    {
        screenText(
            g,
            "Run the tests: aliasing, envelope\ntiming, zipper noise and DC,\nmeasured on the current patch.",
            screen, juce::Justification::centred, 10.0f);
        return;
    }
    const float rowHeight = screen.getHeight() / static_cast<float>(tests.size());
    for (const auto& test : tests)
    {
        auto row = screen.removeFromTop(rowHeight).reduced(0.0f, 2.0f);
        auto top = row.removeFromTop(13.0f);
        drawLed(g, top.removeFromLeft(9.0f).withSizeKeepingCentre(8.0f, 8.0f), true,
                test.passed() ? colours::liveLed : colours::ledOn);
        top.removeFromLeft(5.0f);
        screenText(g, test.name.toUpperCase(), top, juce::Justification::centredLeft, 9.5f, true);
        screenText(g,
                   juce::String(test.value, 1) + " " + test.unit + "  (limit " +
                       juce::String(juce::roundToInt(test.limit)) + ")",
                   top, juce::Justification::centredRight, 9.5f);
        screenText(g, test.detail, row.removeFromTop(12.0f), juce::Justification::centredLeft, 8.5f);
    }
}

void LabView::resized()
{
    auto area = getLocalBounds();
    auto scores = area.removeFromTop(scoreHeight);
    area.removeFromTop(sizes::rule);
    healthArea = scores.removeFromLeft((scores.getWidth() - sizes::rule) / 2);
    scores.removeFromLeft(sizes::rule);
    matchArea = scores;

    auto top = area.removeFromTop((area.getHeight() - sizes::rule) / 2);
    area.removeFromTop(sizes::rule);
    auto bottom = area;

    auto take = [](juce::Rectangle<int>& row, int width)
    {
        auto r = row.removeFromLeft(width);
        row.removeFromLeft(sizes::rule);
        return r;
    };
    const int w = getWidth();
    panels[spectrumPanel] = take(top, w * 40 / 100);
    panels[phasePanel] = take(top, w * 19 / 100);
    panels[levelsPanel] = take(top, w * 18 / 100);
    panels[referencePanel] = top;
    panels[startsPanel] = take(bottom, w * 25 / 100);
    panels[envelopePanel] = take(bottom, w * 28 / 100);
    panels[clicksPanel] = take(bottom, w * 23 / 100);
    panels[testsPanel] = bottom;

    auto headerButton = [](juce::Rectangle<int> panel, int width)
    {
        return panel.reduced(inset, 0)
            .removeFromTop(headerHeight)
            .removeFromRight(width)
            .withSizeKeepingCentre(width, 22);
    };
    resetButton.setBounds(headerButton(panels[spectrumPanel], 64));
    loadButton.setBounds(headerButton(panels[referencePanel], 88));
    testButton.setBounds(headerButton(panels[testsPanel], 96));
}

} // namespace elementary::lab
