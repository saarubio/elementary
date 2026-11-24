#include "ui/LevelBar.h"

namespace elementary::ui
{

LevelBar::LevelBar(juce::AudioProcessorValueTreeState& parameters, const char* parameterId,
                   const juce::String& barName)
    : binding(parameters, parameterId)
    , name(barName)
{
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    shown = binding.parameter().getValue();
}

void LevelBar::refresh(const Frame& frame)
{
    lastFrame = &frame;
    if (dragging)
        return;
    const float target = binding.shownNormalised(frame);
    if (std::abs(target - shown) > 1.0e-4f)
    {
        shown = target;
        repaint();
    }
}

juce::Rectangle<float> LevelBar::track() const
{
    auto area = getLocalBounds().toFloat();
    area.removeFromTop(13.0f);    // the name
    area.removeFromBottom(12.0f); // the value
    return area.withSizeKeepingCentre(juce::jmin(16.0f, area.getWidth()), area.getHeight());
}

void LevelBar::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    drawPanelLabel(g, name, area.removeFromTop(13.0f).toNearestInt(), juce::Justification::centred, 9.5f);
    g.setColour(colours::ink);
    g.setFont(font(9.5f));
    g.drawText(binding.textFor(shown), area.removeFromBottom(12.0f), juce::Justification::centred);

    const auto bar = track();
    drawLcd(g, bar);
    const auto inside = bar.reduced(3.0f);
    g.setColour(colours::lcdInk);
    g.fillRect(inside.withTop(inside.getBottom() - inside.getHeight() * shown));
}

void LevelBar::mouseDown(const juce::MouseEvent&)
{
    if (lastFrame == nullptr)
        return;
    dragging = true;
    dragStart = shown;
    binding.beginEdit(*lastFrame);
}

void LevelBar::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging)
        return;
    // Relative, like a knob: the bar never jumps to where you clicked.
    const float travel = juce::jmax(20.0f, track().getHeight());
    shown = juce::jlimit(0.0f, 1.0f,
                         dragStart - static_cast<float>(e.getDistanceFromDragStartY()) / (travel * 1.5f));
    binding.setNormalised(shown);
    repaint();
}

void LevelBar::mouseUp(const juce::MouseEvent&)
{
    if (!dragging)
        return;
    dragging = false;
    binding.endEdit();
}

void LevelBar::mouseDoubleClick(const juce::MouseEvent&)
{
    if (lastFrame == nullptr)
        return;
    binding.beginEdit(*lastFrame);
    shown = binding.parameter().getDefaultValue();
    binding.setNormalised(shown);
    binding.endEdit();
    repaint();
}

} // namespace elementary::ui
