#pragma once

#include "ui/Theme.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace elementary::ui
{

// On-screen keyboard played from the computer keys (A S D F ... = white keys,
// W E T Y U = black keys). Z / X shift the octave; the playable range is tinted.
class PianoKeyboard final : public juce::MidiKeyboardComponent
{
public:
    explicit PianoKeyboard(juce::MidiKeyboardState& keyboardState)
        : juce::MidiKeyboardComponent(keyboardState, horizontalKeyboard)
        , state(keyboardState)
    {
        setWantsKeyboardFocus(true);
        setKeyPressBaseOctave(baseOctave);
        for (auto* child : getChildren()) // the scroll arrows must not steal focus from the keys
            neverTakeFocus(*child);
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        const auto character = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        if (character == 'z')
            return shiftOctave(-1);
        if (character == 'x')
            return shiftOctave(+1);
        return juce::MidiKeyboardComponent::keyPressed(key);
    }

protected:
    void drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                       juce::Colour lineColour, juce::Colour textColour) override
    {
        juce::MidiKeyboardComponent::drawWhiteNote(note, g, area, isDown, isOver, lineColour, textColour);
        if (!isDown && note >= baseOctave * 12 && note < baseOctave * 12 + 17)
        {
            g.setColour(colours::title.withAlpha(0.14f));
            g.fillRect(area.reduced(1.0f, 0.0f));
        }
    }

private:
    bool shiftOctave(int delta)
    {
        const int newOctave = juce::jlimit(2, 7, baseOctave + delta);
        if (newOctave != baseOctave)
        {
            state.allNotesOff(1); // release held computer keys so nothing hangs across the shift
            baseOctave = newOctave;
            setKeyPressBaseOctave(baseOctave);
            repaint();
        }
        return true;
    }

    juce::MidiKeyboardState& state;
    int baseOctave = 4; // C2 in Cubase naming: bass range
};

} // namespace elementary::ui
