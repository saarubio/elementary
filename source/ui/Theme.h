#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdint>

namespace elementary::ui
{

namespace colours
{
const juce::Colour background{0xffeceef2}; // page behind the cards
const juce::Colour card{0xffffffff};
const juce::Colour cardInset{0xfff3f4f7};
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

// The five Factor cards (backgrounds) and the ring colour that marks a knob they drive.
const juce::Colour factorCards[5] = {juce::Colour(0xfff3e36b), juce::Colour(0xffa8cdee),
                                     juce::Colour(0xffa6dc7c), juce::Colour(0xffc9b5f5),
                                     juce::Colour(0xfff6ad73)};
const juce::Colour factorInk[5] = {juce::Colour(0xffc2a800), juce::Colour(0xff4f8fd1),
                                   juce::Colour(0xff4c9a2a), juce::Colour(0xff8e6ad8),
                                   juce::Colour(0xffe0782f)};
const juce::Colour liveDot{0xff35b257};
} // namespace colours

// " · " between values. Source files stay ASCII, so non-ASCII text is built from UTF-8 bytes.
inline juce::String separator()
{
    return juce::String::fromUTF8(" \xc2\xb7 ");
}

// Numbers use a monospace face so values do not jitter while they change.
inline juce::Font numberFont(float height, bool bold = false)
{
    return juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height,
                             bold ? juce::Font::bold : juce::Font::plain);
}

inline juce::Font uiFont(float height, bool bold = false)
{
    return juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain);
}

// The colour of the Factor that drives a control: the first Factor in the mask.
inline juce::Colour driverInk(std::uint8_t mask)
{
    for (int i = 0; i < 5; ++i)
        if ((mask & (1u << i)) != 0)
            return colours::factorInk[i];
    return colours::text;
}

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

// Knobs and menus drawn to sit on the coloured rows: dark ink on colour.
class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme()
    {
        setColour(juce::Slider::textBoxTextColourId, colours::text);
        setColour(juce::Slider::rotarySliderFillColourId, colours::text);
        setColour(juce::Slider::backgroundColourId, juce::Colours::white);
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
                          float startAngle, float endAngle, juce::Slider& slider) override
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
        const auto ink = slider.findColour(juce::Slider::rotarySliderFillColourId);
        g.setColour(ink);
        g.strokePath(value, juce::PathStrokeType(lineWidth, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        g.setColour(slider.findColour(juce::Slider::backgroundColourId));
        g.fillEllipse(
            juce::Rectangle<float>(radius * 2.0f - lineWidth * 2.4f, radius * 2.0f - lineWidth * 2.4f)
                .withCentre(centre));

        const float pointerLength = arcRadius - lineWidth * 1.2f;
        const juce::Point<float> tip(centre.x + pointerLength * std::sin(angle),
                                     centre.y - pointerLength * std::cos(angle));
        g.setColour(colours::text);
        g.drawLine({centre, tip}, juce::jmax(1.5f, radius * 0.1f));
    }

    // Vertical sliders are the Factor faders: a ruled track and a solid handle.
    int getSliderThumbRadius(juce::Slider& slider) override
    {
        return slider.isVertical() ? faderHandleHeight / 2 : LookAndFeel_V4::getSliderThumbRadius(slider);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float minPos, float maxPos, juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minPos, maxPos, style,
                                             slider);
            return;
        }

        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
        const auto track = bounds.withSizeKeepingCentre(juce::jmin(46.0f, bounds.getWidth()),
                                                        bounds.getHeight() + faderHandleHeight - 8.0f);
        g.setColour(colours::text.withAlpha(0.08f));
        g.fillRoundedRectangle(track, 10.0f);
        g.setColour(colours::text.withAlpha(0.07f));
        for (float lineY = track.getY() + 8.0f; lineY < track.getBottom() - 4.0f; lineY += 9.0f)
            g.drawHorizontalLine(juce::roundToInt(lineY), track.getX() + 6.0f, track.getRight() - 6.0f);

        auto filled = track.withTop(sliderPos);
        g.setColour(colours::text.withAlpha(0.10f));
        g.fillRoundedRectangle(filled, 10.0f);

        const auto handle =
            juce::Rectangle<float>(track.getWidth() - 4.0f, static_cast<float>(faderHandleHeight))
                .withCentre({track.getCentreX(), sliderPos});
        g.setColour(colours::text);
        g.fillRoundedRectangle(handle, 9.0f);
        g.setColour(juce::Colours::white);
        g.fillRoundedRectangle(
            handle.withSizeKeepingCentre(handle.getWidth() - 16.0f, 4.0f).withY(handle.getY() + 9.0f), 2.0f);
    }

    static constexpr int faderHandleHeight = 52;

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return juce::FontOptions(11.5f, juce::Font::bold);
    }

    // Compact menus: a small chevron, so short names fit in narrow cells.
    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<int>(width, height).toFloat().reduced(0.5f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId)
                        .withMultipliedAlpha(box.isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        const float x = static_cast<float>(width) - 11.0f;
        const float y = static_cast<float>(height) * 0.5f;
        juce::Path chevron;
        chevron.startNewSubPath(x - 3.5f, y - 1.5f);
        chevron.lineTo(x, y + 2.0f);
        chevron.lineTo(x + 3.5f, y - 1.5f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId).withAlpha(box.isEnabled() ? 1.0f : 0.4f));
        g.strokePath(chevron,
                     juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(1, 1, box.getWidth() - 18, box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
        label.setBorderSize({1, 6, 1, 1});
    }
    juce::Font getTextButtonFont(juce::TextButton&, int) override
    {
        return juce::FontOptions(12.5f, juce::Font::bold);
    }
    juce::Font getPopupMenuFont() override { return juce::FontOptions(13.0f); }
};

} // namespace elementary::ui
