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

bool same(const dsp::KickSettings& a, const dsp::KickSettings& b)
{
    const float x[] = {a.fundamentalHz, a.levelGain,       a.biteSemitones, a.biteMs,    a.punchSemitones,
                       a.punchMs,       a.settleSemitones, a.settleMs,      a.sag,       a.bodyMs,
                       a.endMs,         a.clickGain,       a.clickMs,       a.driveGain, a.balanceGain};
    const float y[] = {b.fundamentalHz, b.levelGain,       b.biteSemitones, b.biteMs,    b.punchSemitones,
                       b.punchMs,       b.settleSemitones, b.settleMs,      b.sag,       b.bodyMs,
                       b.endMs,         b.clickGain,       b.clickMs,       b.driveGain, b.balanceGain};
    for (size_t i = 0; i < std::size(x); ++i)
        if (std::abs(x[i] - y[i]) > 1.0e-6f)
            return false;
    return true;
}

// rc.2 (Saar): factory kicks, as Punch, Boom, Length, Drive. Tune and Level stay yours.
struct KickPreset
{
    const char* name;
    float punch, boom, length, drive;
};
constexpr KickPreset kickPresets[] = {
    {"Full-on", 55, 50, 45, 25},     // the default: a tight psy kick
    {"Laser", 100, 8, 6, 35},        // small, sharp, a zap and gone
    {"Tight click", 85, 25, 22, 30}, // clicky, short, for busy rolling bass
    {"Zap", 95, 45, 32, 55},         // the laser with a body
    {"Prog boom", 35, 80, 70, 20},   // rounder, longer, for one-note progressive bass
    {"Goa 909", 30, 65, 58, 15},     // the 90s: a slower, lower drop
    {"Driven", 65, 55, 48, 85},      // saturated, dense
    {"Soft round", 12, 60, 55, 5},   // a thump, no click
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

    for (size_t i = 0; i < std::size(kickPresets); ++i)
        presets.addItem(kickPresets[i].name, static_cast<int>(i) + 1);
    presets.setTextWhenNothingSelected("Custom");
    presets.setTooltip("Factory kicks: they set Punch, Boom, Length and Drive (Tune and Level stay)");
    presets.onChange = [this]
    {
        if (const int id = presets.getSelectedId(); id > 0)
            applyPreset(id - 1);
    };
    addAndMakeVisible(presets);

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

    const std::pair<const char*, const char*> specs[] = {{ids::kickPunch, "Punch"},
                                                         {ids::kickBoom, "Boom"},
                                                         {ids::kickLength, "Length"},
                                                         {ids::kickDrive, "Drive"},
                                                         {ids::kickLevel, "Level"}};
    const char* tips[] = {"Punch: from a soft thump to a laser-sharp, clicky attack",
                          "Boom: from a short, tight drop to a long, deep body",
                          "Length: how long the body rings, from a quarter of a 16th to nearly an 8th "
                          "(never past it), at any tempo",
                          "Drive: from clean to saturated (a soft clip on the loud start; the tail stays "
                          "clean)",
                          "The kick's level (the Factors keep it steady on their own)"};
    for (size_t i = 0; i < std::size(specs); ++i)
    {
        knobs.push_back(std::make_unique<Knob>(parameters, specs[i].first, specs[i].second));
        knobs.back()->setTooltip(tips[i]);
        addAndMakeVisible(*knobs.back());
    }
    neverTakeFocusDeep(*this);
}

void KickPanel::applyPreset(int index)
{
    const auto& p = kickPresets[static_cast<size_t>(
        juce::jlimit(0, static_cast<int>(std::size(kickPresets)) - 1, index))];
    const std::pair<const char*, float> values[] = {{ids::kickPunch, p.punch},
                                                    {ids::kickBoom, p.boom},
                                                    {ids::kickLength, p.length},
                                                    {ids::kickDrive, p.drive}};
    for (const auto& [id, value] : values)
        setAsGesture(*parameters.getParameter(id), value);
}

int KickPanel::matchingPreset() const
{
    const auto value = [this](const char* id) { return parameters.getRawParameterValue(id)->load(); };
    for (size_t i = 0; i < std::size(kickPresets); ++i)
    {
        const auto& p = kickPresets[i];
        if (std::abs(value(ids::kickPunch) - p.punch) < 0.5f &&
            std::abs(value(ids::kickBoom) - p.boom) < 0.5f &&
            std::abs(value(ids::kickLength) - p.length) < 0.5f &&
            std::abs(value(ids::kickDrive) - p.drive) < 0.5f)
            return static_cast<int>(i);
    }
    return -1;
}

void KickPanel::refresh(const Frame& frame, bool animate)
{
    tune->refresh(frame);
    for (auto& knob : knobs)
        knob->refresh(frame, animate);
    const int preset = matchingPreset();
    if (presets.getSelectedId() != preset + 1)
        presets.setSelectedId(preset + 1, juce::dontSendNotification);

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
    g.drawText((live && position >= 0.0f ? "Live" : "One beat") + separator() + "tail " +
                   juce::String(s.fundamentalHz, 1) + " Hz" + separator() + "body to -40 dB " +
                   juce::String(juce::roundToInt(s.bodyMs)) + " ms" + separator() + "ends " +
                   juce::String(juce::roundToInt(s.endMs)) + " ms (" +
                   juce::String(static_cast<double>(s.endMs) / sixteenthMs, 2) + " sixteenths)" +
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
    const auto endSample =
        juce::jmin(count, static_cast<int>(static_cast<double>(s.endMs) * 0.001 * pictureRate));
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
}

void KickPanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    auto header = area.removeFromTop(headerHeight);
    onButton.setBounds(header.removeFromLeft(150).withSizeKeepingCentre(150, 30));
    header.removeFromLeft(12);
    presets.setBounds(header.removeFromLeft(160).withSizeKeepingCentre(160, 28));
    area.removeFromBottom(12);
    auto controls = area.removeFromLeft(470);
    controls = controls.withSizeKeepingCentre(controls.getWidth(), Knob::synthHeight);
    tune->setBounds(controls.removeFromLeft(96));
    controls.removeFromLeft(16);
    for (auto& knob : knobs)
        knob->setBounds(controls.removeFromLeft(70));
    area.removeFromLeft(16);
    scopeArea = area.withTrimmedTop(-headerHeight + 10);
    bassButton.setBounds(scopeArea.getRight() - 12 - 64, scopeArea.getY() + 6, 64, 22);
}

} // namespace elementary::ui
