#pragma once

#include "plugin/PresetManager.h"
#include "ui/Theme.h"

#include <functional>
#include <memory>

namespace elementary::ui
{

// The preset row's display (v1.0.1): the element, the loaded preset's name (marked "*" once
// the sound moves away from it) and the Factors' description of the sound. Click the display
// for the menu (the presets, Save, Save as, Delete, Init, the folder); the arrows step through
// the presets. Naming a preset and confirming a delete happen right on the display. Saving on
// Bassline or Acid asks first, in a modal over the window, whether the kick is saved too (rc.6).
class PresetBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PresetBar(PresetManager& presets);

    void setCharacter(const juce::String& text);
    void setPageLabel(const juce::String& text); // "Synth page" / "Lab" / ""
    void refresh();                              // from the panel's timer: the "*" mark

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

    // The naming and delete boxes are open (so Esc and Return belong to them).
    bool isEditing() const { return mode != Mode::none || kickQuestion != nullptr; }
    ~PresetBar() override;

private:
    enum class Mode
    {
        none,
        naming,
        deleting
    };

    void showMenu();
    void openNaming();
    void openDeleting();
    void close();
    void confirm();
    void updateConfirmText();
    void changed();
    // rc.6: on Bassline and Acid, saving asks whether the kick goes into the preset.
    void askKickThen(std::function<bool(bool withKick)> save);
    void closeKickQuestion();

    PresetManager& presets;
    juce::TextButton previous{"<"}, next{">"};
    juce::TextEditor nameEditor;
    juce::TextButton confirmButton{"SAVE"}, cancelButton{"CANCEL"};
    juce::Rectangle<int> display;

    Mode mode = Mode::none;
    juce::String character, pageLabel, shownName, message;
    bool shownChanged = false;
    int refreshCount = 0;
    std::unique_ptr<juce::Component> kickQuestion; // the modal, over the whole window
};

} // namespace elementary::ui
