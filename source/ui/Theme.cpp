#include "ui/Theme.h"

#include <BinaryData.h>

namespace elementary::ui
{
namespace
{

const juce::Typeface::Ptr& regularFace()
{
    static const auto face = juce::Typeface::createSystemTypefaceFor(
        elementary_resources::JetBrainsMonoRegular_ttf, elementary_resources::JetBrainsMonoRegular_ttfSize);
    return face;
}

const juce::Typeface::Ptr& boldFace()
{
    static const auto face = juce::Typeface::createSystemTypefaceFor(
        elementary_resources::JetBrainsMonoBold_ttf, elementary_resources::JetBrainsMonoBold_ttfSize);
    return face;
}

} // namespace

juce::Font font(float height, bool bold)
{
    return juce::FontOptions(bold ? boldFace() : regularFace()).withHeight(height);
}

juce::Font labelFont(float height, bool bold)
{
    return font(height, bold).withExtraKerningFactor(0.12f);
}

std::optional<juce::Colour> driverColour(std::uint8_t mask)
{
    for (int i = 0; i < 5; ++i)
        if ((mask & (1u << i)) != 0)
            return colours::factors[i];
    return std::nullopt;
}

void drawLcd(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(colours::lcd);
    g.fillRect(area);
    drawFrame(g, area);
}

void drawFrame(juce::Graphics& g, juce::Rectangle<float> area, float thickness)
{
    g.setColour(colours::ink);
    g.drawRect(area, thickness);
}

void drawTag(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, float height)
{
    g.setColour(colours::ink);
    g.fillRect(area);
    g.setColour(colours::panel);
    g.setFont(labelFont(height));
    g.drawText(text, area, juce::Justification::centred);
}

void drawLed(juce::Graphics& g, juce::Rectangle<float> square, bool on, juce::Colour onColour)
{
    g.setColour(on ? onColour : colours::ledOff);
    g.fillRect(square);
}

void drawPanelLabel(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area,
                    juce::Justification justification, float height, juce::Colour colour)
{
    g.setColour(colour);
    g.setFont(labelFont(height));
    g.drawText(text.toUpperCase(), area, justification);
}

Theme::Theme()
{
    setColour(juce::ResizableWindow::backgroundColourId, colours::panel);
    setColour(juce::Slider::textBoxTextColourId, colours::ink);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::rotarySliderFillColourId, colours::ink);
    setColour(juce::Slider::trackColourId, colours::ink);
    setColour(juce::Slider::thumbColourId, colours::accent);
    setColour(juce::Label::textColourId, colours::ink);
    setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::backgroundColourId, colours::paper);
    setColour(juce::ComboBox::textColourId, colours::ink);
    setColour(juce::ComboBox::outlineColourId, colours::ink);
    setColour(juce::ComboBox::arrowColourId, colours::ink);
    setColour(juce::PopupMenu::backgroundColourId, colours::paper);
    setColour(juce::PopupMenu::textColourId, colours::ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::ink);
    setColour(juce::PopupMenu::highlightedTextColourId, colours::panel);
    setColour(juce::TextButton::buttonColourId, colours::paper);
    setColour(juce::TextButton::buttonOnColourId, colours::ink);
    setColour(juce::TextButton::textColourOffId, colours::ink);
    setColour(juce::TextButton::textColourOnId, colours::panel);
    setColour(juce::TooltipWindow::backgroundColourId, colours::ink);
    setColour(juce::TooltipWindow::textColourId, colours::panel);
    setColour(juce::TooltipWindow::outlineColourId, colours::ink);
    setColour(juce::ScrollBar::thumbColourId, colours::ink.withAlpha(0.35f));
}

juce::Typeface::Ptr Theme::getTypefaceForFont(const juce::Font& f)
{
    // Everything JUCE draws for us (menus, tooltips, labels) uses the panel face too.
    return f.isBold() ? boldFace() : regularFace();
}

void Theme::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                             float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
    const float size = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float outer = size * 0.5f;
    const float body = outer * 0.74f;
    const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

    // Tick ring: eleven marks across the travel.
    g.setColour(colours::ink.withAlpha(0.75f * alpha));
    for (int i = 0; i <= 10; ++i)
    {
        const float angle = startAngle + (endAngle - startAngle) * static_cast<float>(i) / 10.0f;
        const float inner = outer * (i % 5 == 0 ? 0.80f : 0.84f);
        const juce::Point<float> a(centre.x + inner * std::sin(angle), centre.y - inner * std::cos(angle));
        const juce::Point<float> b(centre.x + outer * 0.97f * std::sin(angle),
                                   centre.y - outer * 0.97f * std::cos(angle));
        g.drawLine({a, b}, i % 5 == 0 ? 1.4f : 1.0f);
    }

    // Body: black with a faint edge highlight, like a machined cap.
    const auto knob = juce::Rectangle<float>(body * 2.0f, body * 2.0f).withCentre(centre);
    g.setColour(colours::ink.withAlpha(alpha));
    g.fillEllipse(knob);
    g.setColour(juce::Colours::white.withAlpha(0.18f * alpha));
    g.drawEllipse(knob.reduced(1.2f), 1.0f);

    const auto cap = slider.findColour(juce::Slider::rotarySliderFillColourId);
    const bool coloured = cap != colours::ink;
    if (coloured)
    {
        g.setColour(cap.withAlpha(alpha));
        g.fillEllipse(knob.reduced(body * 0.24f));
    }

    const float angle = startAngle + position * (endAngle - startAngle);
    const float from = coloured ? body * 0.15f : body * 0.30f;
    const float to = coloured ? body * 0.70f : body * 0.88f;
    const juce::Point<float> p1(centre.x + from * std::sin(angle), centre.y - from * std::cos(angle));
    const juce::Point<float> p2(centre.x + to * std::sin(angle), centre.y - to * std::cos(angle));
    g.setColour((coloured ? colours::ink : colours::paper).withAlpha(alpha));
    g.drawLine({p1, p2}, juce::jmax(2.0f, size * 0.06f));
}

int Theme::getSliderThumbRadius(juce::Slider& slider)
{
    return slider.isVertical() ? faderCapHeight / 2 : 8;
}

void Theme::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                             float minPos, float maxPos, juce::Slider::SliderStyle style,
                             juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();

    if (style == juce::Slider::LinearVertical)
    {
        // Long-throw fader: a black rail, a scale on both sides, a black cap with a white line.
        const float cx = bounds.getCentreX();
        const float top = bounds.getY() - static_cast<float>(faderCapHeight) / 2.0f + 4.0f;
        const float bottom = bounds.getBottom() + static_cast<float>(faderCapHeight) / 2.0f - 4.0f;
        g.setColour(colours::ink);
        for (int i = 0; i <= 9; ++i)
        {
            const float ty = bounds.getY() + bounds.getHeight() * static_cast<float>(i) / 9.0f;
            g.fillRect(cx - 32.0f, ty - 1.0f, 14.0f, 2.0f);
            g.fillRect(cx + 18.0f, ty - 1.0f, 14.0f, 2.0f);
        }
        g.fillRect(cx - 3.0f, top, 6.0f, bottom - top);

        const auto capArea =
            juce::Rectangle<float>(48.0f, static_cast<float>(faderCapHeight)).withCentre({cx, sliderPos});
        g.setColour(colours::ink.withAlpha(0.25f));
        g.fillRect(capArea.translated(0.0f, 4.0f)); // shadow
        g.setColour(colours::ink);
        g.fillRect(capArea);
        g.setColour(colours::paper);
        g.fillRect(capArea.withSizeKeepingCentre(capArea.getWidth() - 14.0f, 2.0f));
        return;
    }

    if (style == juce::Slider::LinearHorizontal)
    {
        const float cy = bounds.getCentreY();
        g.setColour(colours::ink);
        g.fillRect(bounds.getX(), cy - 2.0f, bounds.getWidth(), 4.0f);
        const auto thumb = juce::Rectangle<float>(16.0f, 16.0f).withCentre({sliderPos, cy});
        g.setColour(slider.findColour(juce::Slider::thumbColourId));
        g.fillEllipse(thumb);
        return;
    }

    LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minPos, maxPos, style, slider);
}

void Theme::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                 bool highlighted, bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();
    auto fill = on ? button.findColour(juce::TextButton::buttonOnColourId)
                   : button.findColour(juce::TextButton::buttonColourId);
    if (highlighted && !on)
        fill = fill.darker(0.05f);
    g.setColour(fill.withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));
    g.fillRect(bounds);
    drawFrame(g, bounds);
}

void Theme::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    auto area = button.getLocalBounds();
    const bool on = button.getToggleState();
    g.setFont(getTextButtonFont(button, area.getHeight()));
    g.setColour(button.findColour(on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                    .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));

    if (button.getProperties()["led"])
    {
        const auto textWidth =
            juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), button.getButtonText());
        auto content = area.withSizeKeepingCentre(textWidth + 16, area.getHeight());
        drawLed(g, content.removeFromLeft(8).withSizeKeepingCentre(8, 8).toFloat(), on);
        content.removeFromLeft(8);
        g.setColour(
            button.findColour(on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
        g.drawText(button.getButtonText(), content, juce::Justification::centredLeft);
        return;
    }
    g.drawText(button.getButtonText(), area, juce::Justification::centred);
}

void Theme::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int,
                         juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int>(width, height).toFloat();
    const float alpha = box.isEnabled() ? 1.0f : 0.45f;
    g.setColour(colours::paper.withAlpha(alpha));
    g.fillRect(bounds);
    g.setColour(colours::ink.withAlpha(alpha));
    g.drawRect(bounds, 2.0f);

    const float x = static_cast<float>(width) - 11.0f;
    const float y = static_cast<float>(height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath(x - 4.0f, y - 2.0f);
    chevron.lineTo(x, y + 2.0f);
    chevron.lineTo(x + 4.0f, y - 2.0f);
    g.strokePath(chevron, juce::PathStrokeType(1.5f));
}

void Theme::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(2, 2, box.getWidth() - 20, box.getHeight() - 4);
    label.setFont(getComboBoxFont(box));
    label.setBorderSize({1, 7, 1, 1});
    label.setColour(juce::Label::textColourId, colours::ink.withAlpha(box.isEnabled() ? 1.0f : 0.45f));
}

void Theme::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(colours::paper);
    g.setColour(colours::ink);
    g.drawRect(0, 0, width, height, 2);
}

void Theme::drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics& g, const juce::Path& path,
                                     juce::Image&)
{
    // A paper card with a black rule, like the panel's own boxes (v1.1: the depth of a tag).
    g.setColour(colours::paper);
    g.fillPath(path);
    g.setColour(colours::ink);
    g.strokePath(path, juce::PathStrokeType(2.0f));
}

int Theme::getCallOutBoxBorderSize(const juce::CallOutBox&)
{
    return 14;
}

} // namespace elementary::ui
