#pragma once

#include "ui/Theme.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace elementary::ui
{

// On-screen keyboard played from the computer keys (A S D F ... = white keys,
// W E T Y U = black keys). Z / X (or OCT - / OCT +) shift the octave; the keys the
// computer keyboard plays are highlighted in blue.
class PianoKeyboard final : public juce::MidiKeyboardComponent
{
public:
    std::function<void()> onOctaveChanged;

    explicit PianoKeyboard(juce::MidiKeyboardState& keyboardState)
        : juce::MidiKeyboardComponent(keyboardState, horizontalKeyboard)
        , state(keyboardState)
    {
        setWantsKeyboardFocus(true);
        setKeyPressBaseOctave(baseOctave);
        setScrollButtonsVisible(false);
        setColour(whiteNoteColourId, colours::paper);
        setColour(blackNoteColourId, colours::ink);
        setColour(keySeparatorLineColourId, colours::ink.withAlpha(0.35f));
        setColour(mouseOverKeyOverlayColourId, colours::accent.withAlpha(0.15f));
        setColour(keyDownOverlayColourId, colours::accent.withAlpha(0.6f));
        setColour(textLabelColourId, colours::ink);
        setColour(shadowColourId, juce::Colours::transparentBlack);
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

    bool shiftOctave(int delta)
    {
        const int newOctave = juce::jlimit(lowestOctave, highestOctave, baseOctave + delta);
        if (newOctave != baseOctave)
        {
            state.allNotesOff(1); // release held computer keys so nothing hangs across the shift
            baseOctave = newOctave;
            setKeyPressBaseOctave(baseOctave);
            repaint();
            if (onOctaveChanged)
                onOctaveChanged();
        }
        return true;
    }

    // v1.8.0-rc.2: each element keeps its own octave; switching elements brings it back.
    int octave() const { return baseOctave; }
    void setOctave(int newOctave)
    {
        if (const int target = juce::jlimit(lowestOctave, highestOctave, newOctave); target != baseOctave)
        {
            state.allNotesOff(1);
            baseOctave = target;
            setKeyPressBaseOctave(baseOctave);
            repaint();
        }
    }

    // "C2" in Cubase naming (middle C = C3), for the octave readout.
    juce::String octaveName() const { return "C" + juce::String(baseOctave - 2); }

protected:
    void drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                       juce::Colour lineColour, juce::Colour textColour) override
    {
        if (!isDown && inPlayableRange(note))
        {
            g.setColour(colours::accent.withAlpha(0.14f));
            g.fillRect(area);
        }
        juce::MidiKeyboardComponent::drawWhiteNote(note, g, area, isDown, isOver, lineColour, textColour);
    }

    void drawBlackNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                       juce::Colour) override
    {
        // Flat black keys; the ones the computer keyboard plays are blue.
        auto fill = inPlayableRange(note) ? colours::accent : colours::ink;
        if (isDown)
            fill = fill.brighter(0.5f);
        else if (isOver)
            fill = fill.brighter(0.15f);
        g.setColour(fill);
        g.fillRect(area);
        g.setColour(colours::ink.withAlpha(0.35f));
        g.fillRect(area.removeFromBottom(5.0f)); // the key's front edge
    }

private:
    bool inPlayableRange(int note) const noexcept
    {
        return note >= baseOctave * 12 && note < baseOctave * 12 + 17;
    }

    static constexpr int lowestOctave = 3;  // C1
    static constexpr int highestOctave = 6; // C4

    juce::MidiKeyboardState& state;
    int baseOctave = 4; // C2 in Cubase naming: bass range
};

} // namespace elementary::ui
