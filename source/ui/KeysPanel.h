#pragma once

#include "ui/PianoKeyboard.h"
#include "ui/Theme.h"

#include <functional>

namespace elementary::ui
{

// A performance wheel. The pitch wheel springs back to the centre when let go;
// the mod wheel stays where you leave it.
class Wheel final : public juce::Component
{
public:
    Wheel(juce::String name, bool springsBack);

    std::function<void(float)> onChange; // pitch: -1..1, mod: 0..1
    void setValue(float newValue);       // shows a value from the engine (a controller's wheel)

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<float> wheelArea() const;
    void moveTo(float newValue);

    juce::String name;
    bool springsBack;
    float value = 0.0f;
    float dragStartValue = 0.0f;
    bool dragging = false;
};

// Left of the keyboard: OCT - / OCT + with the octave readout, and the two wheels.
class KeysPanel final : public juce::Component
{
public:
    explicit KeysPanel(PianoKeyboard& keyboard);

    Wheel pitch{"PITCH", true};
    Wheel mod{"MOD", false};

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    PianoKeyboard& keyboard;
    juce::TextButton down{"OCT-"}, up{"OCT+"};
    juce::Rectangle<int> readout;
};

} // namespace elementary::ui
