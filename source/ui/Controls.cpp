#include "ui/Controls.h"

namespace elementary::ui
{
namespace
{

std::optional<factors::Linkable> findLinkable(const char* parameterId)
{
    for (int i = 0; i < factors::numLinkables; ++i)
        if (juce::String(factors::parameterIdFor(factors::linkableAt(i))) == parameterId)
            return factors::linkableAt(i);
    return std::nullopt;
}

constexpr juce::uint32 automationBadgeMs = 2500;

} // namespace

// ---------------------------------------------------------------------------------------------
// ParameterBinding

ParameterBinding::ParameterBinding(juce::AudioProcessorValueTreeState& parameters, const char* parameterId)
    : value(parameters.getParameter(parameterId))
    , linkableId(findLinkable(parameterId))
{
    jassert(value != nullptr);
    if (linkableId)
    {
        link =
            dynamic_cast<juce::AudioParameterBool*>(parameters.getParameter(factors::linkIdFor(*linkableId)));
        jassert(link != nullptr);
    }
}

std::uint8_t ParameterBinding::drivers() const noexcept
{
    return linkableId ? factors::driversOf(choices::Element::bassline, *linkableId) : std::uint8_t{0};
}

float ParameterBinding::shownNormalised(const Frame& frame) const noexcept
{
    if (isLinked())
        return value->convertTo0to1(frame.derived[*linkableId]);
    return value->getValue();
}

void ParameterBinding::beginEdit(const Frame& frame)
{
    if (isLinked())
        takeOver(frame);
    value->beginChangeGesture();
}

void ParameterBinding::setNormalised(float normalised)
{
    value->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, normalised));
}

void ParameterBinding::endEdit()
{
    value->endChangeGesture();
}

void ParameterBinding::takeOver(const Frame& frame)
{
    if (!isLinked())
        return;
    // One gesture: copy what is heard into the parameter, then switch the link off.
    value->beginChangeGesture();
    value->setValueNotifyingHost(value->convertTo0to1(frame.derived[*linkableId]));
    value->endChangeGesture();
    link->beginChangeGesture();
    link->setValueNotifyingHost(0.0f);
    link->endChangeGesture();
}

void ParameterBinding::relink()
{
    if (link == nullptr || link->get())
        return;
    link->beginChangeGesture();
    link->setValueNotifyingHost(1.0f);
    link->endChangeGesture();
}

// ---------------------------------------------------------------------------------------------
// LinkButton

LinkButton::LinkButton(Look lookToUse)
    : look(lookToUse)
{
    neverTakeFocus(*this);
    setRepaintsOnMouseActivity(true);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void LinkButton::setState(bool isLinked, juce::Colour factorColour)
{
    if (isLinked == linked && factorColour == colour)
        return;
    linked = isLinked;
    colour = factorColour;
    setTooltip(linked ? "Linked to the Factors: drag the knob or click to take it over"
                      : "Your value: click to hand it back to the Factors");
    repaint();
}

void LinkButton::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const bool hover = isMouseOver();

    if (look == Look::dot)
    {
        const auto dot = bounds.withSizeKeepingCentre(8.0f, 8.0f);
        if (linked)
        {
            g.setColour(colour);
            g.fillEllipse(dot);
            g.setColour(colours::text.withAlpha(0.25f));
            g.drawEllipse(dot, 0.8f);
        }
        else
        {
            g.setColour(colour.withAlpha(hover ? 1.0f : 0.7f));
            g.drawEllipse(dot.reduced(0.5f), 1.4f);
        }
        return;
    }

    const auto circle = bounds.withSizeKeepingCentre(18.0f, 18.0f);
    g.setColour(linked ? colours::title : (hover ? colours::title.withAlpha(0.12f) : colours::cardInset));
    g.fillEllipse(circle);
    if (!linked)
    {
        g.setColour(colours::quiet.withAlpha(0.6f));
        g.drawEllipse(circle.reduced(0.5f), 1.0f);
    }

    // Chain: two rounded links at 45 degrees, broken apart when unlinked.
    const auto ink = linked ? juce::Colours::white : colours::quiet;
    const auto centre = circle.getCentre();
    const float gap = linked ? 0.0f : 1.5f;
    juce::Path chain;
    chain.addRoundedRectangle(-5.5f - gap, -2.2f, 6.5f, 4.4f, 2.2f);
    chain.addRoundedRectangle(-1.0f + gap, -2.2f, 6.5f, 4.4f, 2.2f);
    chain.applyTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::pi / 4.0f)
                             .translated(centre.x, centre.y));
    g.setColour(ink);
    g.strokePath(chain, juce::PathStrokeType(1.4f));
}

void LinkButton::mouseUp(const juce::MouseEvent& e)
{
    if (getLocalBounds().contains(e.getPosition()) && onClick)
        onClick();
}

// ---------------------------------------------------------------------------------------------
// Knob

Knob::Knob(juce::AudioProcessorValueTreeState& parameters, const char* parameterId,
           const juce::String& knobName, Style knobStyle, const juce::String& knobCategory)
    : bindingState(parameters, parameterId)
    , name(knobName)
    , category(knobCategory.toUpperCase())
    , style(knobStyle)
{
    neverTakeFocus(*this);

    slider.setRange(0.0, 1.0);
    slider.setScrollWheelEnabled(false); // a wheel over a knob should scroll the page, not change the sound
    slider.setDoubleClickReturnValue(true, bindingState.parameter().getDefaultValue());
    slider.setColour(juce::Slider::backgroundColourId,
                     style == Style::shape ? colours::cardInset : colours::card);
    slider.setPopupDisplayEnabled(false, false, nullptr);
    slider.onDragStart = [this]
    {
        if (lastFrame == nullptr)
            return;
        editing = true;
        bindingState.beginEdit(*lastFrame);
    };
    slider.onValueChange = [this]
    {
        if (updating)
            return;
        const auto normalised = static_cast<float>(slider.getValue());
        if (editing)
        {
            bindingState.setNormalised(normalised);
        }
        else if (lastFrame != nullptr) // double-click to default: its own gesture
        {
            bindingState.beginEdit(*lastFrame);
            bindingState.setNormalised(normalised);
            bindingState.endEdit();
        }
        shown = normalised;
        repaint();
    };
    slider.onDragEnd = [this]
    {
        if (!editing)
            return;
        editing = false;
        bindingState.endEdit();
    };
    neverTakeFocus(slider);
    addAndMakeVisible(slider);

    if (bindingState.isLinkable())
    {
        linkButton = std::make_unique<LinkButton>(style == Style::shape ? LinkButton::Look::icon
                                                                        : LinkButton::Look::dot);
        linkButton->onClick = [this] { toggleLink(); };
        addAndMakeVisible(*linkButton);
    }

    shown = bindingState.parameter().getValue();
    slider.setValue(shown, juce::dontSendNotification);
}

void Knob::toggleLink()
{
    if (lastFrame == nullptr)
        return;
    if (bindingState.isLinked())
        bindingState.takeOver(*lastFrame);
    else
        bindingState.relink();
    refresh(*lastFrame, true);
}

juce::String Knob::driverNames(const Frame& frame) const
{
    const auto mask = bindingState.drivers();
    const auto& info = factors::infoFor(frame.inputs.element);
    juce::StringArray names;
    for (int i = 0; i < factors::numFactors; ++i)
        if ((mask & (1u << i)) != 0)
            names.add(info[static_cast<size_t>(i)].name);
    return names.joinIntoString(" + ");
}

void Knob::refresh(const Frame& frame, bool animate)
{
    lastFrame = &frame;
    const bool linked = bindingState.isLinked();

    // A host lane moving a linked knob is ignored: say so for a moment.
    const float parameterValue = bindingState.parameter().getValue();
    if (linked && !editing && lastParameterValue >= 0.0f &&
        std::abs(parameterValue - lastParameterValue) > 1.0e-4f)
        automatedUntilMs = juce::Time::getMillisecondCounter() + automationBadgeMs;
    lastParameterValue = parameterValue;

    if (!editing)
    {
        const float target = bindingState.shownNormalised(frame);
        const float next = animate ? shown + (target - shown) * 0.35f : target;
        shown = std::abs(target - next) < 0.002f ? target : next;
        const juce::ScopedValueSetter<bool> guard(updating, true);
        slider.setValue(shown, juce::dontSendNotification);
    }

    const auto ink = linked ? driverInk(bindingState.drivers()) : colours::text;
    slider.setColour(juce::Slider::rotarySliderFillColourId, ink);
    if (linkButton != nullptr)
        linkButton->setState(linked, driverInk(bindingState.drivers()));

    juce::String newCaption;
    if (style == Style::shape && bindingState.isLinkable())
    {
        if (!linked)
            newCaption = "your value";
        else if (juce::Time::getMillisecondCounter() < automatedUntilMs)
            newCaption = "automated, but linked";
        else
            newCaption = "from " + driverNames(frame);
    }

    // Show the value the Factors set when linked, the parameter's own text otherwise.
    const auto text = bindingState.textFor(editing ? static_cast<float>(slider.getValue())
                                                   : bindingState.shownNormalised(frame));
    if (text != shownText || newCaption != caption)
    {
        shownText = text;
        caption = newCaption;
        repaint();
    }
}

void Knob::paint(juce::Graphics& g)
{
    const bool enabled = isEnabled();
    const float alpha = enabled ? 1.0f : 0.4f;
    auto area = getLocalBounds();

    if (style == Style::synth)
    {
        g.setColour(colours::text.withAlpha(alpha));
        g.setFont(uiFont(10.5f));
        g.drawText(name, area.removeFromTop(13), juce::Justification::centred);
        g.setFont(numberFont(10.0f));
        g.setColour(colours::quiet.withAlpha(alpha));
        g.drawText(shownText, area.removeFromBottom(13), juce::Justification::centred);
        return;
    }

    if (style == Style::compact)
    {
        area.removeFromLeft(area.getHeight() + 4);
        g.setFont(numberFont(10.5f));
        g.setColour(colours::text.withAlpha(alpha));
        g.drawText(shownText, area, juce::Justification::centredLeft);
        return;
    }

    g.setColour(colours::cardInset);
    g.fillRoundedRectangle(area.toFloat(), 10.0f);

    auto text = area.reduced(8, 6);
    text.removeFromLeft(54);
    text.removeFromRight(18);
    g.setColour(colours::quiet);
    g.setFont(uiFont(9.0f));
    g.drawText(category, text.removeFromTop(12), juce::Justification::centredLeft);
    g.setColour(colours::text);
    g.setFont(uiFont(13.0f, true));
    g.drawText(name, text.removeFromTop(16), juce::Justification::centredLeft);
    g.setFont(numberFont(12.0f));
    g.drawText(shownText, text.removeFromTop(15), juce::Justification::centredLeft);
    g.setColour(caption.startsWith("automated") ? colours::effects.darker(0.4f) : colours::quiet);
    g.setFont(uiFont(9.5f));
    g.drawFittedText(caption, text.withWidth(text.getWidth() + 18), juce::Justification::topLeft, 2, 1.0f);
}

void Knob::resized()
{
    auto area = getLocalBounds();
    if (style == Style::synth)
    {
        area.removeFromTop(13);
        area.removeFromBottom(13);
        if (linkButton != nullptr) // top-right corner of the knob, clear of the label
            linkButton->setBounds(area.getRight() - 12, area.getY() - 2, 12, 12);
        slider.setBounds(area.withSizeKeepingCentre(juce::jmin(area.getWidth(), area.getHeight()),
                                                    juce::jmin(area.getWidth(), area.getHeight())));
        return;
    }

    if (style == Style::compact)
    {
        slider.setBounds(area.removeFromLeft(area.getHeight()).reduced(1));
        return;
    }

    if (linkButton != nullptr)
        linkButton->setBounds(area.getRight() - 26, 4, 22, 22);
    slider.setBounds(area.reduced(6).removeFromLeft(48).withSizeKeepingCentre(46, 46));
}

// ---------------------------------------------------------------------------------------------
// Menu

Menu::Menu(juce::AudioProcessorValueTreeState& parameters, const char* parameterId,
           const juce::String& menuName, bool shouldShowLabel)
    : bindingState(parameters, parameterId)
    , name(menuName)
    , showLabel(shouldShowLabel)
{
    neverTakeFocus(*this);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&bindingState.parameter()))
        box.addItemList(choice->choices, 1);
    box.onChange = [this]
    {
        if (updating || box.getSelectedItemIndex() < 0)
            return;
        if (lastFrame == nullptr)
            return;
        auto& parameter = bindingState.parameter();
        bindingState.beginEdit(*lastFrame);
        bindingState.setNormalised(parameter.convertTo0to1(static_cast<float>(box.getSelectedItemIndex())));
        bindingState.endEdit();
    };
    neverTakeFocusDeep(box);
    addAndMakeVisible(box);

    if (bindingState.isLinkable())
    {
        linkButton = std::make_unique<LinkButton>(LinkButton::Look::dot);
        linkButton->onClick = [this] { toggleLink(); };
        addAndMakeVisible(*linkButton);
    }
}

void Menu::toggleLink()
{
    if (lastFrame == nullptr)
        return;
    if (bindingState.isLinked())
        bindingState.takeOver(*lastFrame);
    else
        bindingState.relink();
    refresh(*lastFrame);
}

void Menu::refresh(const Frame& frame)
{
    lastFrame = &frame;
    const bool linked = bindingState.isLinked();
    const auto index =
        juce::roundToInt(bindingState.parameter().convertFrom0to1(bindingState.shownNormalised(frame)));
    if (index != box.getSelectedItemIndex())
    {
        const juce::ScopedValueSetter<bool> guard(updating, true);
        box.setSelectedItemIndex(index, juce::dontSendNotification);
    }
    box.setEnabled(!linked); // linked: the Factors choose; tap the dot to take it over
    if (linkButton != nullptr)
        linkButton->setState(linked, driverInk(bindingState.drivers()));
}

void Menu::paint(juce::Graphics& g)
{
    if (!showLabel)
        return;
    g.setColour(colours::text);
    g.setFont(uiFont(10.5f));
    g.drawText(name, getLocalBounds().removeFromBottom(14), juce::Justification::centred);
}

void Menu::resized()
{
    auto area = getLocalBounds();
    if (linkButton != nullptr)
        linkButton->setBounds(area.getRight() - 12, 0, 12, 12);
    if (showLabel)
    {
        area.removeFromBottom(14);
        box.setBounds(area.withSizeKeepingCentre(area.getWidth(), 24).translated(0, 4));
    }
    else
    {
        box.setBounds(area.withSizeKeepingCentre(area.getWidth(), 24));
    }
}

} // namespace elementary::ui
