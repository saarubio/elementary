#include "ui/KickPanel.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{
constexpr int padding = 22;
constexpr int headerHeight = 50;
constexpr double pictureRate = 24000.0; // enough for a picture of one beat

bool same(const dsp::KickSettings& a, const dsp::KickSettings& b)
{
    const float x[] = {a.fundamentalHz, a.levelGain,       a.biteSemitones, a.biteMs,   a.punchSemitones,
                       a.punchMs,       a.settleSemitones, a.settleMs,      a.sag,      a.bodyMs,
                       a.endMs,         a.clickGain,       a.clickMs,       a.driveGain};
    const float y[] = {b.fundamentalHz, b.levelGain,       b.biteSemitones, b.biteMs,   b.punchSemitones,
                       b.punchMs,       b.settleSemitones, b.settleMs,      b.sag,      b.bodyMs,
                       b.endMs,         b.clickGain,       b.clickMs,       b.driveGain};
    for (size_t i = 0; i < std::size(x); ++i)
        if (std::abs(x[i] - y[i]) > 1.0e-6f)
            return false;
    return true;
}
} // namespace

KickPanel::KickPanel(juce::AudioProcessorValueTreeState& parameters)
    : onAttachment(parameters, ids::kickOn, onButton)
{
    neverTakeFocus(*this);
    onButton.setClickingTogglesState(true);
    onButton.setColour(juce::TextButton::buttonColourId, colours::paper);
    onButton.setColour(juce::TextButton::buttonOnColourId, colours::ink);
    onButton.setColour(juce::TextButton::textColourOffId, colours::ink);
    onButton.setColour(juce::TextButton::textColourOnId, colours::panel);
    giveLed(onButton);
    onButton.setTooltip(
        "Kick on or off: it plays on every beat while a pattern plays (output 2 when it is on "
        "in Cubase, else mixed into output 1)");
    addAndMakeVisible(onButton);

    tune = std::make_unique<Menu>(parameters, ids::kickTune, "Tune");
    addAndMakeVisible(*tune);

    const std::pair<const char*, const char*> specs[] = {{ids::kickPunch, "Punch"},
                                                         {ids::kickBoom, "Boom"},
                                                         {ids::kickLength, "Length"},
                                                         {ids::kickDrive, "Drive"},
                                                         {ids::kickLevel, "Level"}};
    const char* tips[] = {"Punch: from a soft thump to a snappy, clicky attack",
                          "Boom: from a short, tight drop to a long, deep body",
                          "Length: how long the body rings, in 16ths of the tempo (never past an 8th)",
                          "Drive: from clean to saturated (a soft clip)", "The kick's level"};
    for (size_t i = 0; i < std::size(specs); ++i)
    {
        knobs.push_back(std::make_unique<Knob>(parameters, specs[i].first, specs[i].second));
        knobs.back()->setTooltip(tips[i]);
        addAndMakeVisible(*knobs.back());
    }
    neverTakeFocusDeep(*this);
}

void KickPanel::refresh(const Frame& frame, bool animate)
{
    tune->refresh(frame);
    for (auto& knob : knobs)
        knob->refresh(frame, animate);
    // The kick as the engine plays it, re-drawn when a setting or the tempo changes.
    auto settings = frame.effective.kick;
    const bool nowOn = settings.on;
    settings.on = true;
    if (!same(settings, shownSettings) || std::abs(frame.bpm - shownBpm) > 1.0e-6 || nowOn != on ||
        wave.empty())
    {
        shownSettings = settings;
        shownBpm = frame.bpm;
        on = nowOn;
        renderPicture();
        repaint();
    }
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
    g.fillAll(colours::panel);
    paintScope(g, scopeArea.toFloat());
}

void KickPanel::paintScope(juce::Graphics& g, juce::Rectangle<float> area) const
{
    drawLcd(g, area);
    auto inner = area.reduced(12.0f, 8.0f);
    const auto& s = shownSettings;
    const double sixteenthMs = 15000.0 / juce::jlimit(40.0, 300.0, shownBpm);

    // Header: the key, and where the body and the kick end, in ms and in 16ths.
    const auto header = inner.removeFromTop(15.0f);
    g.setColour(colours::lcdInk);
    g.setFont(font(11.0f, true));
    g.drawText("One beat" + separator() + "tail " + juce::String(s.fundamentalHz, 1) + " Hz" + separator() +
                   "body to -40 dB " + juce::String(juce::roundToInt(s.bodyMs)) + " ms" + separator() +
                   "ends " + juce::String(juce::roundToInt(s.endMs)) + " ms (" +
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
    if (wave.empty())
        return;

    // The waveform, centred.
    const int count = static_cast<int>(wave.size());
    const float mid = plot.getCentreY() - 6.0f, half = plot.getHeight() * 0.42f;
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
    g.setColour(colours::lcdInk.withAlpha(on ? 0.85f : 0.35f));
    g.fillPath(shape);

    // The pitch, on a log scale from 30 Hz to 2 kHz, until the kick ends: it falls onto the key.
    juce::Path line;
    const auto yOf = [&plot](float hz)
    {
        const float t = std::log2(juce::jlimit(30.0f, 2000.0f, hz) / 30.0f) / std::log2(2000.0f / 30.0f);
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
    g.setColour(colours::accent.withAlpha(on ? 1.0f : 0.4f));
    g.strokePath(line, juce::PathStrokeType(2.0f));
    const float keyY = yOf(s.fundamentalHz);
    const float dashes[] = {4.0f, 4.0f};
    g.drawDashedLine(juce::Line<float>(plot.getX(), keyY, plot.getRight(), keyY), dashes, 2, 1.0f);
    g.setFont(font(10.0f, true));
    g.drawText("key", juce::Rectangle<float>(plot.getRight() - 40.0f, keyY - 13.0f, 38.0f, 12.0f),
               juce::Justification::centredRight);
}

void KickPanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    auto header = area.removeFromTop(headerHeight);
    onButton.setBounds(header.removeFromLeft(150).withSizeKeepingCentre(150, 30));
    area.removeFromBottom(12);
    auto controls = area.removeFromLeft(470);
    controls = controls.withSizeKeepingCentre(controls.getWidth(), Knob::synthHeight);
    tune->setBounds(controls.removeFromLeft(96));
    controls.removeFromLeft(16);
    for (auto& knob : knobs)
        knob->setBounds(controls.removeFromLeft(70));
    area.removeFromLeft(16);
    scopeArea = area.withTrimmedTop(-headerHeight + 10);
}

} // namespace elementary::ui
