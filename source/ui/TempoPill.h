#pragma once

#include "ui/Controls.h"

namespace elementary::ui
{

// The tempo display in the header. It follows the host; with no host tempo (the
// standalone app) drag it up or down to set our own tempo, double-click for 145.
class TempoPill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    TempoPill(juce::RangedAudioParameter& internalTempo, juce::String hostName)
        : tempo(internalTempo)
        , host(std::move(hostName))
    {
        neverTakeFocus(*this);
    }

    void setState(double bpm, bool fromHost)
    {
        const int tenths = juce::roundToInt(bpm * 10.0);
        if (tenths == shownTenths && fromHost == hostTempo)
            return;
        shownTenths = tenths;
        hostTempo = fromHost;
        setMouseCursor(hostTempo ? juce::MouseCursor::NormalCursor : juce::MouseCursor::UpDownResizeCursor);
        setTooltip(hostTempo ? "Tempo from " + host
                             : "Drag up or down to set the tempo; double-click for 145");
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds();
        drawLcd(g, area.toFloat());
        auto inner = area.reduced(14, 6);
        auto right = inner.removeFromRight(78);
        g.setColour(colours::lcdInk);
        g.setFont(font(26.0f, true));
        g.drawText(juce::String(shownTenths / 10) + "." + juce::String(shownTenths % 10), inner,
                   juce::Justification::centredLeft);

        drawPanelLabel(g, "BPM", right.removeFromTop(right.getHeight() / 2), juce::Justification::bottomLeft,
                       10.5f, colours::lcdInk);
        drawLed(g, right.removeFromLeft(8).withSizeKeepingCentre(8, 8).toFloat().translated(0.0f, -1.0f),
                true, hostTempo ? colours::liveLed : colours::ledOn);
        right.removeFromLeft(5);
        drawPanelLabel(g, hostTempo ? host : juce::String("internal"), right.translated(0, -1),
                       juce::Justification::centredLeft, 10.0f, colours::lcdInk);
    }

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
    juce::String host;
    int shownTenths = 0;
    bool hostTempo = false;
    bool dragging = false;
    float dragStart = 145.0f;
};

} // namespace elementary::ui
