#include "ui/KeysPanel.h"

namespace elementary::ui
{

// ---------------------------------------------------------------------------------------------
// Wheel

Wheel::Wheel(juce::String wheelName, bool shouldSpringBack)
    : name(std::move(wheelName))
    , springsBack(shouldSpringBack)
{
    neverTakeFocus(*this);
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

void Wheel::setValue(float newValue)
{
    if (dragging || std::abs(newValue - value) < 1.0e-3f)
        return;
    value = newValue;
    repaint();
}

juce::Rectangle<float> Wheel::wheelArea() const
{
    return getLocalBounds().toFloat().withTrimmedBottom(20.0f).reduced(2.0f, 0.0f);
}

void Wheel::paint(juce::Graphics& g)
{
    const auto frame = wheelArea();
    g.setColour(colours::paper);
    g.fillRect(frame);
    drawFrame(g, frame);

    // The wheel itself: a dark ridged drum.
    const auto drum = frame.reduced(6.0f);
    g.setColour(colours::ink);
    g.fillRect(drum);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    for (float y = drum.getY() + 3.0f; y < drum.getBottom(); y += 5.0f)
        g.fillRect(drum.getX() + 3.0f, y, drum.getWidth() - 6.0f, 1.5f);

    // Position mark: centre for pitch, bottom for mod.
    const float position = springsBack ? 0.5f - value * 0.5f : 1.0f - value;
    const float y = drum.getY() + 4.0f + (drum.getHeight() - 8.0f) * position;
    g.setColour(springsBack ? colours::paper : colours::ledOn);
    g.fillRect(drum.getX() + 2.0f, y - 1.5f, drum.getWidth() - 4.0f, 3.0f);

    drawPanelLabel(g, name, getLocalBounds().removeFromBottom(16), juce::Justification::centred, 10.5f);
}

void Wheel::moveTo(float newValue)
{
    value = springsBack ? juce::jlimit(-1.0f, 1.0f, newValue) : juce::jlimit(0.0f, 1.0f, newValue);
    repaint();
    if (onChange)
        onChange(value);
}

void Wheel::mouseDown(const juce::MouseEvent&)
{
    dragging = true;
    dragStartValue = value;
}

void Wheel::mouseDrag(const juce::MouseEvent& e)
{
    const float travel = wheelArea().getHeight() - 12.0f;
    const float delta = -static_cast<float>(e.getDistanceFromDragStartY()) / juce::jmax(1.0f, travel);
    moveTo(dragStartValue + delta * (springsBack ? 2.0f : 1.0f));
}

void Wheel::mouseUp(const juce::MouseEvent&)
{
    dragging = false;
    if (springsBack)
        moveTo(0.0f);
}

// ---------------------------------------------------------------------------------------------
// KeysPanel

KeysPanel::KeysPanel(PianoKeyboard& keyboardToControl)
    : keyboard(keyboardToControl)
{
    neverTakeFocus(*this);
    down.onClick = [this] { keyboard.shiftOctave(-1); };
    up.onClick = [this] { keyboard.shiftOctave(+1); };
    down.setTooltip("Octave down (Z)");
    up.setTooltip("Octave up (X)");
    keyboard.onOctaveChanged = [this] { repaint(readout); };
    for (juce::Component* c : {static_cast<juce::Component*>(&down), static_cast<juce::Component*>(&up),
                               static_cast<juce::Component*>(&pitch), static_cast<juce::Component*>(&mod)})
        addAndMakeVisible(*c);
    neverTakeFocusDeep(*this);
}

void KeysPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    drawLcd(g, readout.toFloat());
    g.setColour(colours::lcdInk);
    g.setFont(font(13.0f, true));
    g.drawText(keyboard.octaveName(), readout, juce::Justification::centred);
}

void KeysPanel::resized()
{
    // OCT -, OCT + and the readout stacked on the left; the wheels full height on the right.
    auto area = getLocalBounds().reduced(20, 14);
    auto column = area.removeFromLeft(78);
    const int row = (column.getHeight() - 16) / 3;
    down.setBounds(column.removeFromTop(row));
    column.removeFromTop(8);
    up.setBounds(column.removeFromTop(row));
    column.removeFromTop(8);
    readout = column;

    area.removeFromLeft(28);
    pitch.setBounds(area.removeFromLeft(62));
    area.removeFromLeft(24);
    mod.setBounds(area.removeFromLeft(62));
}

} // namespace elementary::ui
