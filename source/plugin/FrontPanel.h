#pragma once

#include "plugin/PluginProcessor.h"
#include "plugin/PresetManager.h"
#include "ui/Controls.h"
#include "ui/JamPanel.h"
#include "ui/KeysPanel.h"
#include "ui/PerformView.h"
#include "ui/PianoKeyboard.h"
#include "ui/PlayStrip.h"
#include "ui/PresetBar.h"
#include "ui/SeqEditor.h"
#include "ui/SynthView.h"
#include "ui/TempoPill.h"
#if ELEMENTARY_IS_DEV
#include "lab/LabView.h"
#endif
#include "ui/Theme.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>

namespace elementary
{

// The front panel: header (element tabs, Genre, tempo), the preset row with the view
// switch, the current view, the play strip and the keys. A 30 Hz timer computes one Frame with
// the same code the audio thread uses and hands it to the visible view. Always laid out at
// its design size; the PluginEditor scales it to the window (v1.0).
class FrontPanel final : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    explicit FrontPanel(PluginProcessor& processor);

    static constexpr int designWidth = 1260;
    static constexpr int designHeight = 900; // Jam off
    static constexpr int jamExtraHeight =
        64; // rc.5: the element tabs grow in Jam (the Perform faders do not)
    static int designHeightFor(bool jam) noexcept { return designHeight + (jam ? jamExtraHeight : 0); }
    std::function<void()> onDesignHeightChanged; // the editor resizes its window
    ~FrontPanel() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    // Space in the standalone app stops a latched pattern. In a DAW every key the plugin
    // does not use goes back to the host, so Cubase keeps its space = play/stop.
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseDown(const juce::MouseEvent& e) override; // the element tabs
    juce::String getTooltip() override;                 // the element tabs say when they arrive

private:
    void fitToJam();
    void toggleJamPlay(); // rc.17
    int shownJamTicks = -1;
    juce::Rectangle<int> ledArea(int element) const;
    void timerCallback() override;
    // v1.3.1 (Saar: going to the Synth page was friction): one page that scrolls, the Perform
    // view on top and the Synth section under it (v1.6: always open). The play strip and
    // the keys stay put below it. The Lab (dev build) is still its own view.
    enum class View
    {
        page,
        lab // Elementary Dev only
    };
    void showView(View view);
    void layoutPage();
    void keepKeyboardFocus();
    void leaveKeysToHost();
    int focusCheckCountdown = 0;

    PluginProcessor& processor;
    ui::Theme theme;
    ui::Frame frame;
    juce::TooltipWindow tooltips{this, 600};

    juce::ComboBox genre;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment genreAttachment;
    juce::TextButton synthButton{"SYNTH"}, labButton{"LAB"};

    ui::PerformView performView;
    ui::SynthView synthView;
    juce::Component page; // the Perform view, then the Synth section
    juce::Viewport pageScroller;
    int savedScroll = -1;
    ui::PlayStrip playStrip;
    ui::SeqEditor seqEditor;
    ui::TempoPill tempoPill;
    PresetManager presetManager{processor};
    ui::PresetBar presetBar{presetManager};
    ui::PianoKeyboard keyboard;
    ui::KeysPanel keysPanel;
    ui::JamPanel jamPanel{processor, presetManager};       // v1.8.0-rc.2
    juce::TextButton jamButton{"JAM"}, jamsButton{"JAMS"}; // rc.4: the jams menu (load, save)
    ui::TransportButton jamPlay;                           // rc.17: pause the jam, or back to the last one
#if ELEMENTARY_IS_DEV
    lab::LabView labView;
#endif

    View view = View::page;
    bool kickPage = false; // v1.8: the Kick element is on
    juce::Rectangle<int> headerArea, presetArea, presetDisplay, contentArea, playArea, keysCaption;
    std::array<juce::Rectangle<int>, 5> tabAreas;
    int shownElement = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FrontPanel)
};

} // namespace elementary
