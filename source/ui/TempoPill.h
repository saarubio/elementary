#pragma once

#include "ui/Controls.h"

namespace elementary::ui
{

// The tempo display in the header. It follows the host; with no host tempo (the
// standalone app) drag it up or down to set our own tempo, double-click for 145.
// v1.3.1 (Saar: an overall gain next to the BPM): the right half is the master Gain, the same
// parameter as the Master cell's knob. Drag it up or down, double-click for -6 dB.
class TempoPill final : public juce::Component, public juce::TooltipClient
{
public:
    TempoPill(juce::RangedAudioParameter& internalTempo, juce::RangedAudioParameter& masterGain,
              juce::String hostName)
        : tempo(internalTempo)
        , gain(masterGain)
        , host(std::move(hostName))
    {
        neverTakeFocus(*this);
    }

    void setState(double bpm, bool fromHost)
    {
        const int tenths = juce::roundToInt(bpm * 10.0);
        const float db = gain.convertFrom0to1(gain.getValue());
        if (tenths == shownTenths && fromHost == hostTempo && juce::approximatelyEqual(db, shownDb))
            return;
        shownTenths = tenths;
        hostTempo = fromHost;
        shownDb = db;
        repaint();
    }

    void resized() override
    {
        auto inner = getLocalBounds().reduced(12, 6);
        gainArea = inner.removeFromRight(84).withTrimmedLeft(8);
        tempoArea = inner;
    }

    void paint(juce::Graphics& g) override
    {
        drawLcd(g, getLocalBounds().toFloat());

        // Tempo: the number over "BPM" and where it comes from.
        auto tempoText = tempoArea;
        g.setColour(colours::lcdInk);
        g.setFont(font(24.0f, true));
        g.drawText(juce::String(shownTenths / 10) + "." + juce::String(shownTenths % 10),
                   tempoText.removeFromTop(26), juce::Justification::centredLeft);
        auto source = tempoText;
        drawPanelLabel(g, "BPM", source.removeFromLeft(30), juce::Justification::centredLeft, 10.0f,
                       colours::lcdInk);
        drawLed(g, source.removeFromLeft(8).withSizeKeepingCentre(8, 8).toFloat(), true,
                hostTempo ? colours::liveLed : colours::ledOn);
        source.removeFromLeft(5);
        drawPanelLabel(g, hostTempo ? host : juce::String("internal"), source,
                       juce::Justification::centredLeft, 9.5f, colours::lcdInk);

        // The rule between them, then Gain: its value over a bar along its travel.
        g.setColour(colours::lcdInk.withAlpha(0.35f));
        g.fillRect(gainArea.getX() - 5, gainArea.getY() + 2, 1, gainArea.getHeight() - 4);
        auto gainText = gainArea;
        drawPanelLabel(g, "GAIN", gainText.removeFromTop(14), juce::Justification::centredLeft, 10.0f,
                       colours::lcdInk);
        g.setColour(colours::lcdInk);
        g.setFont(font(14.0f, true));
        const auto value = (shownDb > 0.05f ? "+" : "") + juce::String(shownDb, 1) + " dB";
        g.drawText(value, gainText.removeFromTop(18), juce::Justification::centredLeft);
        auto bar = gainText.withSizeKeepingCentre(gainText.getWidth(), 4).toFloat();
        g.setColour(colours::lcdInk.withAlpha(0.25f));
        g.fillRect(bar);
        g.setColour(colours::lcdInk);
        g.fillRect(bar.withWidth(bar.getWidth() * gain.convertTo0to1(shownDb)));
    }

    juce::String getTooltip() override
    {
        if (gainArea.contains(getMouseXYRelative()))
            return "Overall gain (the Master Gain): drag up or down, double-click for -6 dB";
        return hostTempo ? "Tempo from " + host : "Drag up or down to set the tempo; double-click for 145";
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const bool draggable = gainArea.contains(e.getPosition()) || !hostTempo;
        setMouseCursor(draggable ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragging = gainArea.contains(e.getPosition()) ? Target::gain
                   : hostTempo                        ? Target::none
                                                      : Target::tempo;
        if (auto* parameter = target())
        {
            dragStart = parameter->convertFrom0to1(parameter->getValue());
            parameter->beginChangeGesture();
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        const auto moved = static_cast<float>(e.getDistanceFromDragStartY());
        if (dragging == Target::tempo)
            tempo.setValueNotifyingHost(
                tempo.convertTo0to1(juce::jlimit(60.0f, 200.0f, std::round(dragStart - moved / 4.0f))));
        else if (dragging == Target::gain)
        {
            const auto& range = gain.getNormalisableRange();
            const float db = juce::jlimit(range.start, range.end, dragStart - moved * 0.2f);
            gain.setValueNotifyingHost(gain.convertTo0to1(std::round(db * 10.0f) / 10.0f));
        }
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (auto* parameter = target())
            parameter->endChangeGesture();
        dragging = Target::none;
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (gainArea.contains(e.getPosition()))
            setAsGesture(gain, -6.0f);
        else if (!hostTempo)
            setAsGesture(tempo, 145.0f);
    }

private:
    enum class Target
    {
        none,
        tempo,
        gain
    };
    juce::RangedAudioParameter* target() noexcept
    {
        return dragging == Target::tempo ? &tempo : dragging == Target::gain ? &gain : nullptr;
    }

    juce::RangedAudioParameter& tempo;
    juce::RangedAudioParameter& gain;
    juce::String host;
    juce::Rectangle<int> tempoArea, gainArea;
    int shownTenths = 0;
    float shownDb = 0.0f;
    bool hostTempo = false;
    Target dragging = Target::none;
    float dragStart = 0.0f;
};

} // namespace elementary::ui
