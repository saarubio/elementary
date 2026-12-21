#include "ui/Controls.h"

#include "core/ModRouting.h"
#include "core/ParameterIds.h"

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
    return linkableId ? factors::driversOf(element, *linkableId) : std::uint8_t{0};
}

float ParameterBinding::shownNormalised(const Frame& frame) const noexcept
{
    follow(frame);
    if (isLinked())
        return value->convertTo0to1(frame.derived[*linkableId]);
    return value->getValue();
}

void ParameterBinding::beginEdit(const Frame& frame)
{
    follow(frame);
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
    follow(frame);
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
    // A small square in the driving Factor's colour: filled = linked, empty = your value.
    const float side = look == Look::icon ? 16.0f : 11.0f;
    const auto square = getLocalBounds().toFloat().withSizeKeepingCentre(side, side);
    g.setColour(linked ? colour : (isMouseOver() ? colour.withAlpha(0.35f) : colours::paper));
    g.fillRect(square);
    g.setColour(colours::ink);
    g.drawRect(square, 1.5f);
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
    slider.setColour(juce::Slider::backgroundColourId, colours::panel);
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
    bindingState.follow(frame);
    const bool linked = bindingState.isLinked();
    // A knob this element's Factors do not drive is simply yours: no link mark (v1.2).
    if (linkButton != nullptr)
        linkButton->setVisible(bindingState.drivers() != 0);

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

    // The cap shows who owns the knob: the driving Factor's colour when linked, black when it is yours.
    const auto factor = driverColour(bindingState.drivers());
    const auto ink = linked && factor ? *factor : colours::ink;
    slider.setColour(juce::Slider::rotarySliderFillColourId, ink);
    if (linkButton != nullptr)
        linkButton->setState(linked, driverColour(bindingState.drivers()).value_or(colours::ink));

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
    const float position =
        editing ? static_cast<float>(slider.getValue()) : bindingState.shownNormalised(frame);
    auto text = bindingState.textFor(position);
    if (textOverride)
        if (const auto other = textOverride(bindingState.parameter().convertFrom0to1(position), frame);
            other.isNotEmpty())
            text = other;
    if (text != shownText || newCaption != caption)
    {
        shownText = text;
        caption = newCaption;
        repaint();
    }
    updateArcs(frame);
}

void Knob::updateArcs(const Frame& frame)
{
    // The ranges something moves this knob over, and where it has it right now. Cutoff: the
    // filter envelope; every knob: the routes that reach it (v1.1), on the knob's own travel.
    const auto& id = bindingState.parameter().getParameterID();
    const auto& s = frame.effective;
    const bool sounding = frame.filterEnvelopeNow >= 0.0f;
    const float at = shown;
    std::vector<ModArc> newArcs;
    namespace knob = choices::cutoffKnob;
    // v1.2: Acid's routes stop near 6 kHz; Env Amount reaches the whole travel (v1.2.0-rc.3).
    const float ceiling = knob::sweepCeiling(s.element);

    if (id == ids::shapeCutoff && std::abs(s.envAmount) > 0.005f)
        newArcs.push_back({at, at + knob::offset(at, s.envAmount, 1.0f), colours::ledOn.darker(0.15f),
                           sounding ? at + knob::offset(at, s.envAmount, frame.filterEnvelopeNow) : -1.0f});

    for (const auto& route : s.routes)
    {
        if (!route.isActive() || std::abs(route.depth) < 0.005f)
            continue;
        const auto& destination = modulation::destinationAt(route.destination);
        const bool reaches = (destination.parameterId != nullptr && id == destination.parameterId) ||
                             (route.destination == modulation::destination::width &&
                              (id == ids::osc1Width || id == ids::osc2Width));
        if (!reaches)
            continue;
        const auto& modulator = s.modulators[static_cast<size_t>(route.source - 1)];
        const bool oneWay = modulator.type != modulation::Type::lfo || modulator.lfo.unipolar;
        const float now = frame.modulatorNow[static_cast<size_t>(route.source - 1)] * route.depth;
        const float low = juce::jmin(0.0f, route.depth, oneWay ? 0.0f : -route.depth);
        const float high = juce::jmax(0.0f, route.depth, oneWay ? 0.0f : -route.depth);
        const auto colour = modulator.type == modulation::Type::envelope   ? colours::envelopes.darker(0.6f)
                            : modulator.type == modulation::Type::velocity ? colours::filter.darker(0.6f)
                                                                           : colours::lfos.darker(0.6f);
        if (route.destination == modulation::destination::cutoff)
            newArcs.push_back({at + knob::offset(at, low, 1.0f, ceiling),
                               at + knob::offset(at, high, 1.0f, ceiling), colour,
                               sounding ? at + knob::offset(at, now, 1.0f, ceiling) : -1.0f});
        else
            newArcs.push_back({juce::jlimit(0.0f, 1.0f, at + low), juce::jlimit(0.0f, 1.0f, at + high),
                               colour, sounding ? juce::jlimit(0.0f, 1.0f, at + now) : -1.0f});
    }

    // Gentle: each dot glides (about 40 ms at 30 frames a second) and fades in and out.
    dots.resize(newArcs.size());
    bool moving = false;
    for (size_t i = 0; i < newArcs.size(); ++i)
    {
        auto& dot = dots[i];
        const auto& arc = newArcs[i];
        const float before = dot.position, beforeAlpha = dot.alpha;
        if (arc.now >= 0.0f)
        {
            dot.position = dot.alpha < 0.01f ? arc.now : dot.position + (arc.now - dot.position) * 0.55f;
            dot.alpha += (1.0f - dot.alpha) * 0.35f;
        }
        else
        {
            dot.alpha *= 0.85f;
            if (dot.alpha < 0.01f)
                dot.alpha = 0.0f;
        }
        moving = moving || std::abs(dot.position - before) > 1.0e-4f ||
                 std::abs(dot.alpha - beforeAlpha) > 1.0e-3f;
    }

    // Compare without the live position, which changes every frame.
    auto sameRanges = [](const std::vector<ModArc>& a, const std::vector<ModArc>& b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs(a[i].from - b[i].from) > 1.0e-5f || std::abs(a[i].to - b[i].to) > 1.0e-5f ||
                a[i].colour != b[i].colour)
                return false;
        return true;
    };
    const bool rangesChanged = !sameRanges(newArcs, arcs);
    arcs = std::move(newArcs);
    if (rangesChanged || moving)
        repaint();
}

void Knob::paint(juce::Graphics& g)
{
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    auto area = getLocalBounds();

    if (style == Style::compact)
    {
        // Value to the right of the knob, its name in small letters above (v1.1.1).
        area.removeFromLeft(area.getHeight() + 5);
        auto text = area.withSizeKeepingCentre(area.getWidth(), 26);
        drawPanelLabel(g, name, text.removeFromTop(11), juce::Justification::centredLeft, 8.5f,
                       colours::ink.withAlpha(0.7f * alpha));
        g.setFont(font(11.0f, true));
        g.setColour(colours::ink.withAlpha(alpha));
        g.drawText(shownText, text, juce::Justification::centredLeft);
        return;
    }

    if (style == Style::synth)
    {
        area.removeFromTop(synthKnobSize);
        drawPanelLabel(g, name, area.removeFromTop(13), juce::Justification::centred, 9.5f,
                       colours::ink.withAlpha(alpha));
        g.setFont(font(9.5f));
        g.setColour(colours::ink.withAlpha(alpha));
        g.drawText(shownText, area.removeFromTop(12), juce::Justification::centred);
        return;
    }

    // Shape: the section ("VCF") over the name, the link square beside it, the value under the knob.
    auto labels = area.removeFromTop(34);
    const int labelWidth = juce::jmax(textWidth(labelFont(12.0f), name.toUpperCase()), 40);
    auto block = labels.withSizeKeepingCentre(labelWidth + 24, labels.getHeight());
    auto text = block.removeFromLeft(labelWidth);
    drawPanelLabel(g, category, text.removeFromTop(15), juce::Justification::bottomLeft, 9.5f,
                   colours::quiet);
    drawPanelLabel(g, name, text, juce::Justification::centredLeft, 12.0f);

    auto value = area.removeFromBottom(18);
    g.setFont(font(12.0f, true));
    g.setColour(caption.startsWith("automated") ? colours::ledOn.darker(0.4f) : colours::ink);
    g.drawText(caption.startsWith("automated") ? caption : shownText, value, juce::Justification::centred);
}

void Knob::paintOverChildren(juce::Graphics& g)
{
    if (arcs.empty())
        return;
    const auto rotary = slider.getRotaryParameters();
    const auto bounds = slider.getBounds().toFloat();
    // On the tick ring itself (the knob sits at the top of its cell, so outside it would be cut).
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f * 0.92f;
    const auto centre = bounds.getCentre();
    float ring = radius;
    for (const auto& arc : arcs) // each range on its own ring, the next one inside
    {
        const float a =
            rotary.startAngleRadians + arc.from * (rotary.endAngleRadians - rotary.startAngleRadians);
        const float b =
            rotary.startAngleRadians + arc.to * (rotary.endAngleRadians - rotary.startAngleRadians);
        juce::Path path;
        path.addCentredArc(centre.x, centre.y, ring, ring, 0.0f, juce::jmin(a, b), juce::jmax(a, b), true);
        g.setColour(arc.colour.withAlpha(isEnabled() ? 1.0f : 0.4f));
        g.strokePath(path,
                     juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // The live dot: where the modulator has the sound now, on this arc's ring.
        const size_t index = static_cast<size_t>(&arc - arcs.data());
        if (index < dots.size() && dots[index].alpha > 0.0f)
        {
            const float angle = rotary.startAngleRadians +
                                dots[index].position * (rotary.endAngleRadians - rotary.startAngleRadians);
            const juce::Point<float> p(centre.x + ring * std::sin(angle), centre.y - ring * std::cos(angle));
            g.setColour(colours::paper.withAlpha(dots[index].alpha));
            g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre(p));
            g.setColour(arc.colour.withAlpha(dots[index].alpha));
            g.fillEllipse(juce::Rectangle<float>(4.5f, 4.5f).withCentre(p));
        }
        ring -= 3.5f;
    }
}

void Knob::resized()
{
    auto area = getLocalBounds();
    if (style == Style::compact)
    {
        slider.setBounds(area.removeFromLeft(area.getHeight()));
        return;
    }

    if (style == Style::synth)
    {
        auto knob = area.removeFromTop(synthKnobSize);
        slider.setBounds(knob.withSizeKeepingCentre(synthKnobSize, synthKnobSize));
        if (linkButton != nullptr) // top-right of the knob
            linkButton->setBounds(slider.getRight() - 4, knob.getY() - 2, 14, 14);
        return;
    }

    auto labels = area.removeFromTop(34);
    area.removeFromBottom(18);
    const int labelWidth = juce::jmax(textWidth(labelFont(12.0f), name.toUpperCase()), 40);
    if (linkButton != nullptr)
        linkButton->setBounds(labels.withSizeKeepingCentre(labelWidth + 24, labels.getHeight())
                                  .removeFromRight(20)
                                  .withTrimmedTop(10)
                                  .withHeight(22));
    const int size = juce::jmin(area.getWidth(), area.getHeight());
    slider.setBounds(area.withSizeKeepingCentre(size, size));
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
        const int chosen = box.getSelectedItemIndex();
        bindingState.beginEdit(*lastFrame);
        bindingState.setNormalised(parameter.convertTo0to1(static_cast<float>(chosen)));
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
    bindingState.follow(frame);
    const bool linked = bindingState.isLinked();
    if (linkButton != nullptr)
        linkButton->setVisible(bindingState.drivers() != 0);
    auto index =
        juce::roundToInt(bindingState.parameter().convertFrom0to1(bindingState.shownNormalised(frame)));
    if (index != box.getSelectedItemIndex())
    {
        const juce::ScopedValueSetter<bool> guard(updating, true);
        box.setSelectedItemIndex(index, juce::dontSendNotification);
    }
    box.setEnabled(!linked); // linked: the Factors choose; tap the dot to take it over
    if (linkButton != nullptr)
        linkButton->setState(linked, driverColour(bindingState.drivers()).value_or(colours::ink));
}

void Menu::paint(juce::Graphics& g)
{
    if (!showLabel)
        return;
    drawPanelLabel(g, name, getLocalBounds().removeFromBottom(14), juce::Justification::centred, 9.5f);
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

// ---------------------------------------------------------------------------------------------
// LabelledSlider

LabelledSlider::LabelledSlider(juce::AudioProcessorValueTreeState& parameters, const char* parameterId,
                               const juce::String& sliderName, bool showParameterText)
    : name(sliderName)
    , parameter(*parameters.getParameter(parameterId))
    , parameterText(showParameterText)
    , attachment(parameters, parameterId, slider)
{
    slider.setScrollWheelEnabled(false);
    addAndMakeVisible(slider);
    neverTakeFocusDeep(*this);
}

void LabelledSlider::refresh()
{
    // Values as plain numbers on the panel: "58", "100".
    const auto text = parameterText ? parameter.getCurrentValueAsText().removeCharacters(" ")
                                    : juce::String(juce::roundToInt(parameter.getValue() * 100.0f));
    if (text != shownText)
    {
        shownText = text;
        repaint();
    }
}

void LabelledSlider::setModulation(float low, float high)
{
    if (std::abs(low - modLow) > 1.0e-4f || std::abs(high - modHigh) > 1.0e-4f)
    {
        modLow = low;
        modHigh = high;
        repaint();
    }
}

void LabelledSlider::paint(juce::Graphics& g)
{
    auto top = getLocalBounds().removeFromTop(16);
    drawPanelLabel(g, name, top, juce::Justification::centredLeft, 10.5f);
    g.setColour(colours::ink);
    g.setFont(font(11.0f, true));
    g.drawText(shownText, top, juce::Justification::centredRight);
    if (modLow <= modHigh)
    {
        // v1.6: where the modulators take it, a bar under the track (the knobs' arcs, flattened).
        const auto track = slider.getBounds().toFloat().reduced(8.0f, 0.0f);
        const float x0 = track.getX() + track.getWidth() * modLow;
        const float x1 = track.getX() + track.getWidth() * modHigh;
        g.setColour(colours::lfos.darker(0.6f));
        g.fillRoundedRectangle(x0, track.getBottom() - 2.0f, juce::jmax(3.0f, x1 - x0), 3.0f, 1.5f);
    }
}

void LabelledSlider::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop(16);
    slider.setBounds(area.withSizeKeepingCentre(area.getWidth() + 8, 22));
}

// ---------------------------------------------------------------------------------------------
// ToggleSwitch

ToggleSwitch::ToggleSwitch(const juce::String& name)
    : juce::Button(name)
{
    setClickingTogglesState(true);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void ToggleSwitch::paintButton(juce::Graphics& g, bool highlighted, bool)
{
    auto area = getLocalBounds().toFloat();
    drawPanelLabel(g, getButtonText(), area.removeFromTop(16.0f).toNearestInt(), juce::Justification::centred,
                   10.5f);
    const bool on = getToggleState();
    const auto track = area.withSizeKeepingCentre(44.0f, 22.0f);
    g.setColour(on ? colours::ink : colours::paper);
    g.fillRoundedRectangle(track, 11.0f);
    g.setColour(colours::ink);
    g.drawRoundedRectangle(track.reduced(0.75f), 11.0f, 1.5f);
    const auto thumb =
        juce::Rectangle<float>(16.0f, 16.0f)
            .withCentre({on ? track.getRight() - 11.0f : track.getX() + 11.0f, track.getCentreY()});
    g.setColour(on ? colours::ledOn : (highlighted ? colours::ledOff.darker(0.1f) : colours::ledOff));
    g.fillEllipse(thumb);
    g.setColour(colours::ink);
    g.drawEllipse(thumb, 1.3f);
}

} // namespace elementary::ui
