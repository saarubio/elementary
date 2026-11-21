#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace elementary::ui
{

namespace colours
{
const juce::Colour background{0xffffffff};
const juce::Colour title{0xff1d5fd1};
const juce::Colour text{0xff15161a};
const juce::Colour quiet{0xff5a5f6b};
const juce::Colour line{0xffdfe4ec};
const juce::Colour devBadge{0xfff6ad73};

const juce::Colour oscillators{0xfff3e36b};
const juce::Colour filter{0xffa8cdee};
const juce::Colour envelopes{0xffa6dc7c};
const juce::Colour lfos{0xffc3adf5};
const juce::Colour effects{0xfff6ad73};
} // namespace colours

// Controls never take keyboard focus: it stays on the piano keyboard, so the
// computer keys keep playing notes while you turn knobs.
inline void neverTakeFocus(juce::Component& component)
{
    component.setWantsKeyboardFocus(false);
    component.setMouseClickGrabsKeyboardFocus(false);
}

// Knobs and menus drawn to sit on the coloured rows: dark ink on colour.
class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme()
    {
        setColour(juce::Slider::textBoxTextColourId, colours::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxHighlightColourId, colours::title.withAlpha(0.2f));
        setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, colours::text);
        setColour(juce::ComboBox::backgroundColourId, juce::Colours::white);
        setColour(juce::ComboBox::textColourId, colours::text);
        setColour(juce::ComboBox::outlineColourId, colours::text.withAlpha(0.2f));
        setColour(juce::ComboBox::arrowColourId, colours::quiet);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colours::white);
        setColour(juce::PopupMenu::textColourId, colours::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::title.withAlpha(0.15f));
        setColour(juce::PopupMenu::highlightedTextColourId, colours::text);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider&) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float lineWidth = juce::jmax(3.0f, radius * 0.18f);
        const float arcRadius = radius - lineWidth * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = startAngle + position * (endAngle - startAngle);

        juce::Path track;
        track.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour(colours::text.withAlpha(0.15f));
        g.strokePath(track, juce::PathStrokeType(lineWidth, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        juce::Path value;
        value.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        g.setColour(colours::text);
        g.strokePath(value, juce::PathStrokeType(lineWidth, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        g.setColour(juce::Colours::white);
        g.fillEllipse(
            juce::Rectangle<float>(radius * 2.0f - lineWidth * 2.4f, radius * 2.0f - lineWidth * 2.4f)
                .withCentre(centre));

        const float pointerLength = arcRadius - lineWidth * 1.2f;
        const juce::Point<float> tip(centre.x + pointerLength * std::sin(angle),
                                     centre.y - pointerLength * std::cos(angle));
        g.setColour(colours::text);
        g.drawLine({centre, tip}, 2.0f);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return juce::FontOptions(12.0f, juce::Font::bold);
    }
    juce::Font getPopupMenuFont() override { return juce::FontOptions(13.0f); }
};

} // namespace elementary::ui
