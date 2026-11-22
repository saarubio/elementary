#pragma once

#include "ui/Controls.h"

namespace elementary::ui
{

// The tempo in the header. It follows the host; with no host tempo (the standalone
// app) drag it up or down to set our own tempo, double-click for 145.
class TempoPill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit TempoPill(juce::RangedAudioParameter& internalTempo)
        : tempo(internalTempo)
    {
        neverTakeFocus(*this);
    }

    void setState(double bpm, bool fromHost)
    {
        const int rounded = juce::roundToInt(bpm);
        if (rounded == shownBpm && fromHost == hostTempo)
            return;
        shownBpm = rounded;
        hostTempo = fromHost;
        setMouseCursor(hostTempo ? juce::MouseCursor::NormalCursor : juce::MouseCursor::UpDownResizeCursor);
        setTooltip(hostTempo ? "Tempo from the host"
                             : "Drag up or down to set the tempo; double-click for 145");
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto pill = getLocalBounds();
        g.setColour(colours::cardInset);
        g.fillRoundedRectangle(pill.toFloat(), 10.0f);
        if (!hostTempo && isMouseOverOrDragging())
        {
            g.setColour(colours::title.withAlpha(0.4f));
            g.drawRoundedRectangle(pill.toFloat().reduced(0.5f), 10.0f, 1.0f);
        }
        pill.reduce(12, 0);
        g.setColour(hostTempo ? colours::liveDot : colours::quiet.withAlpha(0.5f));
        g.fillEllipse(pill.removeFromLeft(8).withSizeKeepingCentre(8, 8).toFloat());
        pill.removeFromLeft(8);
        g.setColour(colours::text);
        g.setFont(numberFont(16.0f, true));
        g.drawText(juce::String(shownBpm), pill.removeFromLeft(36), juce::Justification::centredLeft);
        g.setColour(colours::quiet);
        g.setFont(uiFont(9.5f));
        g.drawText("BPM", pill.removeFromTop(pill.getHeight() / 2 + 1), juce::Justification::bottomLeft);
        g.drawText(hostTempo ? "from host" : "drag to set", pill, juce::Justification::topLeft);
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

    void mouseDown(const juce::MouseEvent&) override
    {
        if (hostTempo)
            return;
        dragStart = tempo.convertFrom0to1(tempo.getValue());
        tempo.beginChangeGesture();
        dragging = true;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragging)
            return;
        const float bpm = juce::jlimit(
            60.0f, 200.0f, std::round(dragStart - static_cast<float>(e.getDistanceFromDragStartY()) / 4.0f));
        tempo.setValueNotifyingHost(tempo.convertTo0to1(bpm));
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (!dragging)
            return;
        dragging = false;
        tempo.endChangeGesture();
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (!hostTempo)
            setAsGesture(tempo, 145.0f);
    }

private:
    juce::RangedAudioParameter& tempo;
    int shownBpm = 0;
    bool hostTempo = false;
    bool dragging = false;
    float dragStart = 145.0f;
};

} // namespace elementary::ui
