#include "ui/OscDisplay.h"

#include "dsp/Oscillator.h"
#include "ui/Theme.h"

#include <cmath>

namespace elementary::ui
{
namespace
{

// The wave's value at a phase measured from its rising zero crossing (0..1).
float waveAt(choices::OscWave wave, double fromZero)
{
    double p = fromZero + dsp::zeroCrossingPhase(wave);
    p -= std::floor(p);
    switch (wave)
    {
    case choices::OscWave::saw:
    case choices::OscWave::supersaw:
        return static_cast<float>(2.0 * p - 1.0);
    case choices::OscWave::square:
        return p < 0.5 ? 1.0f : -1.0f;
    case choices::OscWave::triangle:
        return static_cast<float>(4.0 * std::abs(p - 0.5) - 1.0);
    case choices::OscWave::sine:
        break;
    }
    return static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * p));
}

bool differs(const dsp::OscillatorSettings& a, const dsp::OscillatorSettings& b)
{
    return a.wave != b.wave || a.resetPhase != b.resetPhase || std::abs(a.phase - b.phase) > 1.0e-4f ||
           std::abs(a.phaseRandom - b.phaseRandom) > 1.0e-4f || a.unison != b.unison ||
           std::abs(a.level - b.level) > 1.0e-3f;
}

} // namespace

void OscDisplay::refresh(const dsp::OscillatorSettings& settings)
{
    if (first || differs(settings, shown))
    {
        shown = settings;
        first = false;
        repaint();
    }
}

void OscDisplay::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawLcd(g, bounds);
    auto screen = bounds.reduced(6.0f, 4.0f);
    const float alpha = shown.level > 0.001f ? 1.0f : 0.45f; // a silent oscillator looks switched off

    auto xFor = [&screen](double phase)
    { return screen.getX() + screen.getWidth() * static_cast<float>(phase); };
    const float centreY = screen.getCentreY();
    const float amplitude = screen.getHeight() * 0.42f;

    // Where notes may start: the Random band (wrapping round the cycle), then the start line.
    if (shown.resetPhase)
    {
        const double spread = 0.5 * shown.phaseRandom;
        if (spread > 0.0005)
        {
            g.setColour(colours::lcdShade.withMultipliedAlpha(alpha));
            const double from = shown.phase - spread, to = shown.phase + spread;
            for (const double shift : {-1.0, 0.0, 1.0})
            {
                const double a = juce::jlimit(0.0, 1.0, from + shift), b = juce::jlimit(0.0, 1.0, to + shift);
                if (b > a)
                    g.fillRect(juce::Rectangle<float>(xFor(a), screen.getY(), xFor(b) - xFor(a),
                                                      screen.getHeight()));
            }
        }
    }

    g.setColour(colours::lcdInk.withAlpha(0.15f * alpha));
    g.drawHorizontalLine(juce::roundToInt(centreY), screen.getX(), screen.getRight());

    juce::Path wave;
    const int steps = juce::jmax(2, static_cast<int>(screen.getWidth()));
    for (int i = 0; i <= steps; ++i)
    {
        const double phase = static_cast<double>(i) / steps;
        const juce::Point<float> point(xFor(phase), centreY - waveAt(shown.wave, phase) * amplitude);
        if (i == 0)
            wave.startNewSubPath(point);
        else
            wave.lineTo(point);
    }
    g.setColour(colours::lcdInk.withAlpha(alpha));
    g.strokePath(wave, juce::PathStrokeType(1.5f));

    g.setFont(font(9.0f, true));
    if (shown.resetPhase)
    {
        const float x = xFor(shown.phase - std::floor(shown.phase));
        g.setColour(colours::ledOn.darker(0.2f).withMultipliedAlpha(alpha));
        g.fillRect(x - 1.0f, screen.getY(), 2.0f, screen.getHeight());
        g.fillEllipse(x - 3.0f, centreY - waveAt(shown.wave, shown.phase) * amplitude - 3.0f, 6.0f, 6.0f);
    }
    else
    {
        g.setColour(colours::lcdInk.withAlpha(0.7f * alpha));
        g.drawText("FREE", screen, juce::Justification::topRight);
    }

    const bool supersaw = shown.wave == choices::OscWave::supersaw;
    const int voices = supersaw ? 7 : shown.unison;
    if (voices > 1)
    {
        g.setColour(colours::lcdInk.withAlpha(0.7f * alpha));
        g.drawText("x" + juce::String(voices), screen, juce::Justification::bottomRight);
    }
}

} // namespace elementary::ui
