#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdint>
#include <optional>

// Elementary's look: a piece of studio hardware. A warm cream panel divided by
// black rules, one monospace face, black knobs whose caps take the colour of the
// Factor driving them, pale green LCD displays and square switches with LEDs.

namespace elementary::ui
{

namespace colours
{
const juce::Colour panel{0xffece8df};    // the cream front panel
const juce::Colour paper{0xfff7f5ef};    // buttons, menus, white keys
const juce::Colour ink{0xff16171b};      // rules, text, knobs
const juce::Colour quiet{0xff5e5c55};    // secondary text
const juce::Colour lcd{0xffd3dbcb};      // display glass
const juce::Colour lcdInk{0xff222a24};   // display text and curves
const juce::Colour lcdShade{0xffb9c2b1}; // filled areas on a display
const juce::Colour accent{0xff2552d9};   // keys in play, slider thumbs, gate steps
const juce::Colour ledOn{0xfff08a4b};
const juce::Colour ledOff{0xffcbc7bc};
const juce::Colour liveLed{0xff35b257}; // tempo from the host

const juce::Colour oscillators{0xfff3e37c};
const juce::Colour filter{0xffa9ccef};
const juce::Colour envelopes{0xffafe28c};
const juce::Colour lfos{0xffc9b6f2};
const juce::Colour effects{0xfff5b07d};
const juce::Colour kick{0xffef6f5e};     // v1.7: the Kick's red
const juce::Colour kickDeep{0xffb3261e}; // its waveform and its accents

// The five Factor colours, in slot order. The same colour always means the same slot.
const juce::Colour factors[5] = {oscillators, filter, envelopes, lfos, effects};
} // namespace colours

namespace sizes
{
inline constexpr int rule = 2; // black panel rules
} // namespace sizes

// The interface font (JetBrains Mono, embedded).
juce::Font font(float height, bool bold = false);

// Uppercase, letter-spaced panel lettering.
juce::Font labelFont(float height, bool bold = true);

// " · " between values. Source files stay ASCII, so non-ASCII text is built from UTF-8 bytes.
inline juce::String separator()
{
    return juce::String::fromUTF8(" \xc2\xb7 ");
}
inline juce::String arrowRight()
{
    return juce::String::fromUTF8("\xe2\x86\x92");
}
inline juce::String triangleRight()
{
    return juce::String::fromUTF8("\xe2\x96\xb8");
}
inline juce::String triangleDown()
{
    return juce::String::fromUTF8("\xe2\x96\xbe");
}

inline int textWidth(const juce::Font& f, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt(f, text);
}

// The colour of the Factor that drives a control: the first Factor in the mask.
std::optional<juce::Colour> driverColour(std::uint8_t mask);

// Panel drawing helpers.
void drawLcd(juce::Graphics& g, juce::Rectangle<float> area);
void drawTag(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, float height = 11.0f);
void drawLed(juce::Graphics& g, juce::Rectangle<float> square, bool on,
             juce::Colour onColour = colours::ledOn);
void drawPanelLabel(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area,
                    juce::Justification justification = juce::Justification::centredLeft,
                    float height = 11.0f, juce::Colour colour = colours::ink);
void drawFrame(juce::Graphics& g, juce::Rectangle<float> area, float thickness = 2.0f);

// Controls never take keyboard focus: it stays on the piano keyboard, so the
// computer keys keep playing notes while you turn knobs.
inline void neverTakeFocus(juce::Component& component)
{
    component.setWantsKeyboardFocus(false);
    component.setMouseClickGrabsKeyboardFocus(false);
}

// The same for a component and everything inside it (menus and sliders own labels).
inline void neverTakeFocusDeep(juce::Component& component)
{
    neverTakeFocus(component);
    for (auto* child : component.getChildren())
        neverTakeFocusDeep(*child);
}

// Marks a button as one with a small LED square before its text.
inline void giveLed(juce::Button& button)
{
    button.getProperties().set("led", true);
}

// The look and feel for every standard JUCE control used by Elementary.
//  - Rotary sliders are hardware knobs. A knob's rotarySliderFillColourId sets its cap:
//    colours::ink draws an all-black knob, any other colour a coloured cap.
//  - Vertical sliders are the long-throw Factor faders; horizontal ones a line and a thumb.
class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme();

    juce::Typeface::Ptr getTypefaceForFont(const juce::Font& font) override;

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider& slider) override;

    int getSliderThumbRadius(juce::Slider& slider) override;
    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float minPos, float maxPos, juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& background,
                              bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool highlighted, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return labelFont(11.5f); }

    juce::Font getComboBoxFont(juce::ComboBox&) override { return labelFont(11.5f, false); }
    void drawComboBox(juce::Graphics& g, int width, int height, bool down, int, int, int, int,
                      juce::ComboBox& box) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;
    juce::Font getPopupMenuFont() override { return font(13.0f); }
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawCallOutBoxBackground(juce::CallOutBox& box, juce::Graphics& g, const juce::Path& path,
                                  juce::Image& cachedImage) override;
    int getCallOutBoxBorderSize(const juce::CallOutBox& box) override;

    static constexpr int faderCapHeight = 30;
};

} // namespace elementary::ui
