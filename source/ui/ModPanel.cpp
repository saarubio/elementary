#include "ui/ModPanel.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{

constexpr int padding = 16;
constexpr int headerHeight = 46;
constexpr int rowHeight = 40;
constexpr int scopeGap = 8;
constexpr int badgeWidth = 46;
constexpr int controlsWidth = 286; // v1.6: 12 px to the tags (the row is narrower, aligned to the columns)
constexpr int tagHeight = 26;
constexpr int closeWidth = 16;

// A cross of two strokes; upright it is the +.
void drawCross(juce::Graphics& g, juce::Point<float> centre, float half, float thickness, juce::Colour colour,
               bool upright = false)
{
    g.setColour(colour);
    juce::Path cross;
    if (upright)
    {
        cross.addLineSegment({centre.x - half, centre.y, centre.x + half, centre.y}, thickness);
        cross.addLineSegment({centre.x, centre.y - half, centre.x, centre.y + half}, thickness);
    }
    else
    {
        const float d = half * 0.8f;
        cross.addLineSegment({centre.x - d, centre.y - d, centre.x + d, centre.y + d}, thickness);
        cross.addLineSegment({centre.x - d, centre.y + d, centre.x + d, centre.y - d}, thickness);
    }
    g.fillPath(cross);
}

void drawSquareButton(juce::Graphics& g, juce::Rectangle<float> area, bool isCross)
{
    g.setColour(colours::paper);
    g.fillRect(area);
    g.setColour(colours::ink);
    g.drawRect(area, 1.5f);
    drawCross(g, area.getCentre(), 6.0f, 2.0f, colours::ink, !isCross);
}

// The bypass button (v1.4.1): a power symbol, lit in the modulator's colour when it plays.
void drawBypassButton(juce::Graphics& g, juce::Rectangle<float> area, bool bypassed, juce::Colour colour)
{
    g.setColour(bypassed ? colours::paper : colours::ink);
    g.fillRect(area);
    g.setColour(colours::ink);
    g.drawRect(area, 1.5f);
    const auto centre = area.getCentre().translated(0.0f, 0.5f);
    const float radius = area.getWidth() * 0.27f;
    juce::Path symbol;
    symbol.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, juce::degreesToRadians(35.0f),
                         juce::degreesToRadians(325.0f), true);
    symbol.startNewSubPath(centre.x, centre.y - radius * 1.35f);
    symbol.lineTo(centre.x, centre.y - radius * 0.25f);
    g.setColour(bypassed ? colours::ink.withAlpha(0.45f) : colour);
    g.strokePath(symbol,
                 juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Colour typeColour(modulation::Type type)
{
    return type == modulation::Type::envelope   ? colours::envelopes
           : type == modulation::Type::velocity ? colours::filter
                                                : colours::lfos;
}

juce::String depthText(float depth)
{
    const int percent = juce::roundToInt(depth * 100.0f);
    return (percent > 0 ? "+" : "") + juce::String(percent) + "%";
}

const char* groupName(modulation::Group group)
{
    switch (group)
    {
    case modulation::Group::filter:
        return "Filter";
    case modulation::Group::amp:
        return "Amp";
    case modulation::Group::oscillators:
        return "Oscillators";
    case modulation::Group::modulation:
        return "Mod envelope and voice";
    case modulation::Group::effects:
        return "Effects";
    case modulation::Group::play:
        return "Duck and gate";
    case modulation::Group::none:
        break;
    }
    return "";
}

// The sliders in a tag's callout: a thick track that fills in a colour, from the middle for
// Depth (right = up, left = down) and from the left for Smooth; a square thumb.
class CalloutSliderLook final : public juce::LookAndFeel_V4
{
public:
    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float position, float,
                          float, juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
        const auto track = bounds.withSizeKeepingCentre(bounds.getWidth(), 10.0f);
        g.setColour(colours::panel);
        g.fillRoundedRectangle(track, 3.0f);
        const bool fromMiddle = slider.getMinimum() < 0.0;
        const float start = fromMiddle ? track.getCentreX() : track.getX();
        g.setColour(slider.findColour(juce::Slider::trackColourId));
        g.fillRoundedRectangle(juce::Rectangle<float>(juce::jmin(start, position), track.getY(),
                                                      std::abs(position - start), track.getHeight()),
                               3.0f);
        g.setColour(colours::ink);
        g.drawRoundedRectangle(track, 3.0f, 1.5f);
        if (fromMiddle)
            g.fillRect(track.getCentreX() - 1.0f, track.getY() - 4.0f, 2.0f, track.getHeight() + 8.0f);
        const auto thumb = juce::Rectangle<float>(14.0f, 22.0f).withCentre({position, track.getCentreY()});
        g.setColour(colours::paper);
        g.fillRect(thumb);
        g.setColour(colours::ink);
        g.drawRect(thumb, 2.0f);
    }
};

// One tag's settings in a small callout, two sliders one above the other: Depth (from the knob,
// right = up, left = down) and Smooth (how slowly the knob follows its modulator). The header
// wears the modulator's colour, the target its section's.
class DepthEditor final : public juce::Component
{
public:
    DepthEditor(juce::AudioProcessorValueTreeState& parameters, int route, const juce::String& source,
                const juce::String& target, juce::Colour sourceColourToUse, juce::Colour targetColourToUse,
                std::function<juce::String()> rangeTextToUse)
        : rangeText(std::move(rangeTextToUse))
        , sourceName(source)
        , targetName(target)
        , sourceColour(sourceColourToUse)
        , targetColour(targetColourToUse)
        , smoothParameter(*parameters.getParameter(ids::routeSmooth[route]))
        , depthAttachment(parameters, ids::routeDepth[route], depth)
        , smoothAttachment(parameters, ids::routeSmooth[route], smooth)
    {
        depth.setColour(juce::Slider::trackColourId, targetColour.darker(0.15f));
        smooth.setColour(juce::Slider::trackColourId, sourceColour.darker(0.15f));
        for (auto* slider : {&depth, &smooth})
        {
            slider->setLookAndFeel(&look);
            slider->setSliderStyle(juce::Slider::LinearHorizontal);
            slider->setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
            slider->setDoubleClickReturnValue(true, 0.0);
            slider->onValueChange = [this] { repaint(); };
            addAndMakeVisible(*slider);
        }
        neverTakeFocusDeep(*this);
        setSize(310, 186);
    }

    ~DepthEditor() override
    {
        depth.setLookAndFeel(nullptr);
        smooth.setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        // Its own card underneath, so it reads on any callout background.
        g.setColour(colours::paper);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.0f);

        // Header: the modulator's badge, an arrow, the target in its section's colour.
        auto header = getLocalBounds().reduced(10, 8).removeFromTop(28);
        const auto sourceBox = header.removeFromLeft(textWidth(labelFont(11.5f), sourceName) + 20).toFloat();
        g.setColour(colours::ink);
        g.fillRect(sourceBox);
        g.setColour(sourceColour);
        g.setFont(labelFont(11.5f));
        g.drawText(sourceName, sourceBox, juce::Justification::centred);
        g.setColour(colours::ink);
        g.setFont(font(15.0f, true));
        g.drawText(arrowRight(), header.removeFromLeft(28), juce::Justification::centred);
        const auto targetBox =
            header.withWidth(juce::jmin(header.getWidth(), textWidth(font(12.5f, true), targetName) + 22))
                .toFloat();
        g.setColour(targetColour);
        g.fillRoundedRectangle(targetBox, 4.0f);
        g.setColour(colours::ink);
        g.drawRoundedRectangle(targetBox.reduced(0.75f), 4.0f, 1.5f);
        g.setFont(font(12.5f, true));
        g.drawText(targetName, targetBox, juce::Justification::centred, true);

        auto row = [&g](juce::Rectangle<int> line, const juce::String& name, const juce::String& value)
        {
            g.setColour(colours::ink);
            g.setFont(labelFont(10.0f));
            g.drawText(name, line, juce::Justification::centredLeft);
            g.setFont(font(14.0f, true));
            g.drawText(value, line, juce::Justification::centredRight);
        };
        row(depthLabel, "Depth", depthText(static_cast<float>(depth.getValue())));
        // The knob's real range at this depth (v1.1.1).
        if (rangeText)
        {
            g.setColour(colours::ink);
            g.setFont(font(11.5f, true));
            g.drawText(rangeText(), rangeLine, juce::Justification::centredLeft, true);
        }
        row(smoothLabel, "Smooth", smoothParameter.getCurrentValueAsText());
        g.setColour(colours::quiet);
        g.setFont(font(10.5f));
        g.drawText("from the knob: right = up, left = down" + separator() + "double-click = 0",
                   getLocalBounds().reduced(12, 6).removeFromBottom(14), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12, 8);
        area.removeFromTop(38);
        depthLabel = area.removeFromTop(18);
        depth.setBounds(area.removeFromTop(26).expanded(4, 0));
        rangeLine = area.removeFromTop(18);
        area.removeFromTop(4);
        smoothLabel = area.removeFromTop(18);
        smooth.setBounds(area.removeFromTop(26).expanded(4, 0));
    }

private:
    std::function<juce::String()> rangeText;
    juce::Rectangle<int> rangeLine;
    juce::String sourceName, targetName;
    juce::Colour sourceColour, targetColour;
    juce::RangedAudioParameter& smoothParameter;
    CalloutSliderLook look;
    juce::Slider depth, smooth;
    juce::AudioProcessorValueTreeState::SliderAttachment depthAttachment, smoothAttachment;
    juce::Rectangle<int> depthLabel, smoothLabel;
};

} // namespace

ModPanel::ModPanel(juce::AudioProcessorValueTreeState& parametersToUse)
    : parameters(parametersToUse)
    , scope(parametersToUse)
{
    addAndMakeVisible(scope);
    for (int i = 0; i < modulation::numModulators; ++i)
    {
        auto& slot = slots[static_cast<size_t>(i)];
        slot.shape = std::make_unique<Menu>(parameters, ids::slotLfoShape(i), "Shape", false);
        slot.rate = std::make_unique<Menu>(parameters, ids::slotLfoRate(i), "Rate", false);
        slot.phase = std::make_unique<Knob>(parameters, ids::slotLfoPhase(i), "Phase", Knob::Style::compact);
        slot.phase->setTooltip("Where in its cycle the LFO is on the beat (or at each note with RTRG)");
        auto ledButton = [this](const char* text, const char* id, const char* tip,
                                std::unique_ptr<juce::TextButton>& button,
                                std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& attach)
        {
            button = std::make_unique<juce::TextButton>(text);
            button->setClickingTogglesState(true);
            button->setColour(juce::TextButton::buttonOnColourId, colours::paper);
            button->setColour(juce::TextButton::textColourOnId, colours::ink);
            giveLed(*button);
            button->setTooltip(tip);
            attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(parameters, id,
                                                                                            *button);
            addChildComponent(*button);
        };
        ledButton("RTRG", ids::slotLfoRetrigger(i),
                  "Retrigger: the cycle restarts on every note. Off: it follows the bar", slot.retrigger,
                  slot.retriggerAttachment);
        ledButton("FLOW", ids::lfoFlow[i],
                  "Glide between random values. Each slot has its own repeatable curve in song time.",
                  slot.flow, slot.flowAttachment);
        ledButton("UNI", ids::slotLfoUnipolar(i),
                  "Unipolar: swings one way, up from the knob. Off: both ways around it", slot.unipolar,
                  slot.unipolarAttachment);
        ledButton("NOTE", ids::modPerNote[i],
                  "NOTE: each note has its own envelope on Cutoff, Pitch, Osc mix, Width and Volume (a knob "
                  "follows the newest note). Off: one envelope for all, restarted by every note",
                  slot.perNote, slot.perNoteAttachment);
        const char* envelopeIds[] = {ids::modEnvelopeAttack[i], ids::modEnvelopeDecay[i],
                                     ids::modEnvelopeSustain[i], ids::modEnvelopeRelease[i]};
        const char* envelopeNames[] = {"Att", "Dec", "Sus", "Rel"}; // v1.6: short, beside NOTE
        for (size_t k = 0; k < slot.envelope.size(); ++k)
        {
            slot.envelope[k] =
                std::make_unique<Knob>(parameters, envelopeIds[k], envelopeNames[k], Knob::Style::compact);
            addChildComponent(*slot.envelope[k]);
        }
        slot.envelope[0]->setTooltip("Attack: starts on every note");
        slot.envelope[3]->setTooltip("Release: when the last key is let go");
        addChildComponent(*slot.shape);
        addChildComponent(*slot.rate);
        addChildComponent(*slot.phase);
    }
    addButton.setTooltip("Add an LFO, an envelope or velocity (up to four)");
    addButton.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.addItem(1, "LFO");
        menu.addItem(2, "Envelope");
        menu.addItem(3, "Velocity");
        juce::Component::SafePointer<ModPanel> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addButton),
                           [safe](int result)
                           {
                               if (safe != nullptr && result > 0)
                                   safe->addModulator(result == 1   ? modulation::Type::lfo
                                                      : result == 2 ? modulation::Type::envelope
                                                                    : modulation::Type::velocity);
                           });
    };
    addChildComponent(addButton);
    neverTakeFocusDeep(*this);
}

modulation::Type ModPanel::typeOf(int slot) const
{
    const auto* parameter = parameters.getParameter(ids::modType[slot]);
    return static_cast<modulation::Type>(juce::roundToInt(parameter->convertFrom0to1(parameter->getValue())));
}

int ModPanel::routeValue(const char* const* routeIds, int route) const
{
    const auto* parameter = parameters.getParameter(routeIds[route]);
    return juce::roundToInt(parameter->convertFrom0to1(parameter->getValue()));
}

float ModPanel::depthOf(int route) const
{
    const auto* parameter = parameters.getParameter(ids::routeDepth[route]);
    return parameter->convertFrom0to1(parameter->getValue());
}

int ModPanel::freeRoute() const
{
    for (int r = 0; r < modulation::numRoutes; ++r)
        if (routeValue(ids::routeSource, r) == 0 || routeValue(ids::routeTarget, r) == 0)
            return r;
    return -1;
}

bool ModPanel::isBypassed(int slot) const
{
    return parameters.getRawParameterValue(ids::modBypass[slot])->load() >= 0.5f;
}

juce::String ModPanel::signature() const
{
    juce::String text;
    for (int i = 0; i < modulation::numModulators; ++i)
        text << static_cast<int>(typeOf(i)) << (isBypassed(i) ? "b" : "")
             << (slots[static_cast<size_t>(i)].flow->isVisible() ? "f" : "") << ",";
    for (int r = 0; r < modulation::numRoutes; ++r)
        text << routeValue(ids::routeSource, r) << ":" << routeValue(ids::routeTarget, r) << ":"
             << juce::roundToInt(depthOf(r) * 100.0f) << ",";
    return text;
}

int ModPanel::connect(int slot, int destination, float depth)
{
    const int route = freeRoute();
    if (route < 0)
        return -1;
    setAsGesture(*parameters.getParameter(ids::routeTarget[route]), static_cast<float>(destination));
    setAsGesture(*parameters.getParameter(ids::routeDepth[route]), depth);
    setAsGesture(*parameters.getParameter(ids::routeSource[route]), static_cast<float>(slot + 1));
    shownSignature = signature(); // lay the new tag out now, so its depth opens next to it
    layoutRows();
    repaint();
    return route;
}

void ModPanel::disconnect(int route)
{
    setAsGesture(*parameters.getParameter(ids::routeSource[route]), 0.0f);
    setAsGesture(*parameters.getParameter(ids::routeTarget[route]), 0.0f);
    setAsGesture(*parameters.getParameter(ids::routeDepth[route]), 0.0f);
    setAsGesture(*parameters.getParameter(ids::routeSmooth[route]), 0.0f);
}

void ModPanel::addModulator(modulation::Type type)
{
    for (int i = 0; i < modulation::numModulators; ++i)
        if (typeOf(i) == modulation::Type::off)
        {
            // A new modulator starts fresh, not with whatever this slot had last time.
            for (const char* id :
                 {ids::slotLfoShape(i), ids::slotLfoRate(i), ids::slotLfoRetrigger(i), ids::slotLfoPhase(i),
                  ids::slotLfoUnipolar(i), ids::lfoFlow[i], ids::modEnvelopeAttack[i],
                  ids::modEnvelopeDecay[i], ids::modEnvelopeSustain[i], ids::modEnvelopeRelease[i],
                  ids::modPerNote[i]})
            {
                auto& parameter = *parameters.getParameter(id);
                setAsGesture(parameter, parameter.convertFrom0to1(parameter.getDefaultValue()));
            }
            setAsGesture(*parameters.getParameter(ids::modType[i]), static_cast<float>(type));
            return;
        }
}

void ModPanel::removeModulator(int slot)
{
    for (int r = 0; r < modulation::numRoutes; ++r)
        if (routeValue(ids::routeSource, r) == slot + 1)
            disconnect(r);
    setAsGesture(*parameters.getParameter(ids::modType[slot]), static_cast<float>(modulation::Type::off));
}

juce::Component& ModPanel::calloutParent()
{
    // The highest component that still wears Elementary's look: the front panel, which also
    // carries the window's scale. (Not the top of the window: in the standalone app that is the
    // app's own window, whose default look drew the callout dark - fixed in rc.3.)
    juce::Component* component = this;
    while (auto* parent = component->getParentComponent())
    {
        if (dynamic_cast<Theme*>(&parent->getLookAndFeel()) == nullptr)
            break;
        component = parent;
    }
    return *component;
}

void ModPanel::showDepth(int route)
{
    const int source = routeValue(ids::routeSource, route);
    if (source < 1)
        return;
    const auto type = typeOf(source - 1);
    const auto& destination = modulation::destinationAt(routeValue(ids::routeTarget, route));
    juce::Rectangle<int> area = slots[static_cast<size_t>(source - 1)].more; // behind "+N" (v1.6)
    for (const auto& tag : tags)
        if (tag.route == route)
            area = tag.bounds;
    auto& parent = calloutParent();
    juce::CallOutBox::launchAsynchronously(
        std::make_unique<DepthEditor>(parameters, route,
                                      juce::String(modulation::typeBadge(type)) + " " + juce::String(source),
                                      destination.name, typeColour(type), routeColour(route),
                                      [safe = juce::Component::SafePointer<ModPanel>(this), route]
                                      { return safe != nullptr ? safe->rangeText(route) : juce::String(); }),
        parent.getLocalArea(this, area), &parent);
}

juce::String ModPanel::rangeText(int route) const
{
    // "Cutoff 412 Hz to 2.1 kHz" for the tag dialog, by the same rules as the scope.
    if (lastFrame == nullptr || routeValue(ids::routeSource, route) < 1)
        return {};
    const int slot = routeValue(ids::routeSource, route) - 1;
    const int destination = routeValue(ids::routeTarget, route);
    const float depth = depthOf(route);
    const auto& modulator = lastFrame->effective.modulators[static_cast<size_t>(slot)];
    const bool bothWays = modulator.type == modulation::Type::lfo && !modulator.lfo.unipolar;
    const auto& units = scope.units();
    const auto from = units.at(*lastFrame, destination, depth, bothWays ? -1.0f : 0.0f, -1.0f);
    const auto to = units.at(*lastFrame, destination, depth, 1.0f, 1.0f);
    return juce::String(modulation::destinationAt(destination).name) + "  " + from.text + " " + arrowRight() +
           " " + to.text;
}

void ModPanel::showTargetMenu(int slot)
{
    juce::PopupMenu menu;
    if (freeRoute() < 0)
        menu.addItem(-1, "All " + juce::String(modulation::numRoutes) + " connections are in use", false);
    else
    {
        std::array<bool, modulation::numDestinations> taken{};
        for (int r = 0; r < modulation::numRoutes; ++r)
            if (routeValue(ids::routeSource, r) == slot + 1)
                taken[static_cast<size_t>(juce::jlimit(0, modulation::numDestinations - 1,
                                                       routeValue(ids::routeTarget, r)))] = true;
        for (auto group :
             {modulation::Group::filter, modulation::Group::amp, modulation::Group::oscillators,
              modulation::Group::modulation, modulation::Group::effects, modulation::Group::play})
        {
            juce::PopupMenu sub;
            // v1.6: Length is read at each step; an envelope restarts there, so it is not offered.
            const bool envelope = typeOf(slot) == modulation::Type::envelope;
            for (int d = 1; d < modulation::numDestinations; ++d)
                if (modulation::destinationAt(d).group == group &&
                    !(envelope && modulation::destinationAt(d).speed == modulation::Speed::perStep))
                    sub.addItem(d, modulation::destinationAt(d).name, !taken[static_cast<size_t>(d)],
                                taken[static_cast<size_t>(d)]);
            menu.addSubMenu(groupName(group), sub);
        }
    }
    juce::Component::SafePointer<ModPanel> safe(this);
    const auto area = slots[static_cast<size_t>(slot)].add;
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(area)),
        [safe, slot](int result)
        {
            if (safe == nullptr || result <= 0)
                return;
            const int route = safe->connect(slot, result);
            if (route >= 0)
                safe->showDepth(route); // set the depth right away
        });
}

// v1.6: the targets behind the "+N" chip; choosing one opens its depth and smooth, as its tag would.
void ModPanel::showHiddenTargets(int slot)
{
    const auto& entry = slots[static_cast<size_t>(slot)];
    juce::PopupMenu menu;
    for (const int route : entry.hidden)
        menu.addItem(route + 1,
                     juce::String(modulation::destinationAt(routeValue(ids::routeTarget, route)).name) +
                         separator() + depthText(depthOf(route)));
    juce::Component::SafePointer<ModPanel> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(
                           localAreaToGlobal(entry.more)),
                       [safe, slot](int result)
                       {
                           if (safe == nullptr || result <= 0)
                               return;
                           safe->focus(slot, result - 1);
                           safe->showDepth(result - 1);
                       });
}

int ModPanel::slotOf(int route) const
{
    return route < 0 ? -1 : routeValue(ids::routeSource, route) - 1;
}

void ModPanel::focus(int slot, int route)
{
    if (slot != focusedSlot || route != focusedRoute)
    {
        focusedSlot = slot;
        focusedRoute = route;
        repaint();
    }
}

void ModPanel::refresh(const Frame& frame, bool animate)
{
    lastFrame = &frame;
    for (int i = 0; i < modulation::numModulators; ++i)
    {
        auto& slot = slots[static_cast<size_t>(i)];
        const auto type = typeOf(i);
        if (type == modulation::Type::lfo)
        {
            slot.shape->refresh(frame);
            slot.flow->setVisible(frame.effective.modulators[static_cast<size_t>(i)].lfo.shape ==
                                  choices::LfoShape::sampleAndHold);
            slot.rate->refresh(frame);
            slot.phase->refresh(frame, animate);
        }
        else if (type == modulation::Type::envelope)
            for (auto& knob : slot.envelope)
                knob->refresh(frame, animate);
    }
    const auto now = signature();
    if (now != shownSignature)
    {
        shownSignature = now;
        layoutRows();
        repaint();
    }

    // The scope follows the hovered tag, else the focused one, else the first modulator.
    if (focusedSlot < 0 || typeOf(focusedSlot) == modulation::Type::off)
    {
        focusedSlot = -1;
        for (int i = 0; i < modulation::numModulators && focusedSlot < 0; ++i)
            if (typeOf(i) != modulation::Type::off)
                focusedSlot = i;
        focusedRoute = -1;
    }
    if (focusedRoute >= 0 && slotOf(focusedRoute) != focusedSlot)
        focusedRoute = -1;
    const int hovered = hoveredTag >= 0 && hoveredTag < static_cast<int>(tags.size())
                            ? tags[static_cast<size_t>(hoveredTag)].route
                            : -1;
    if (hovered >= 0)
        scope.show(frame, slotOf(hovered), hovered);
    else
        scope.show(frame, focusedSlot, focusedRoute);
}

void ModPanel::resized()
{
    layoutRows();
}

void ModPanel::layoutRows()
{
    auto area = getLocalBounds().reduced(padding, 0);
    // Header: + ADD on the right (v1.1.1), the title and count paint around it.
    addButton.setBounds(area.removeFromTop(headerHeight).removeFromRight(150).withSizeKeepingCentre(150, 28));
    scope.setBounds(area.removeFromBottom(area.getHeight() - rowHeight * modulation::numModulators - scopeGap)
                        .withTrimmedBottom(12));
    tags.clear();
    int shown = 0;
    for (int i = 0; i < modulation::numModulators; ++i)
    {
        auto& slot = slots[static_cast<size_t>(i)];
        const auto type = typeOf(i);
        const bool isLfo = type == modulation::Type::lfo, isEnvelope = type == modulation::Type::envelope;
        const bool isVelocity = type == modulation::Type::velocity; // v1.6
        for (juce::Component* c :
             {static_cast<juce::Component*>(slot.shape.get()), static_cast<juce::Component*>(slot.rate.get()),
              static_cast<juce::Component*>(slot.phase.get()),
              static_cast<juce::Component*>(slot.retrigger.get()),
              static_cast<juce::Component*>(slot.unipolar.get())})
            c->setVisible(isLfo);
        for (auto& knob : slot.envelope)
            knob->setVisible(isEnvelope);
        if (!isLfo)
            slot.flow->setVisible(false);
        slot.flow->setAlpha(isBypassed(i) ? 0.45f : 1.0f);
        slot.perNote->setVisible(isEnvelope);
        slot.perNote->setAlpha(isBypassed(i) ? 0.45f : 1.0f);
        const float alpha = isBypassed(i) ? 0.45f : 1.0f;
        for (juce::Component* c :
             {static_cast<juce::Component*>(slot.shape.get()), static_cast<juce::Component*>(slot.rate.get()),
              static_cast<juce::Component*>(slot.phase.get()),
              static_cast<juce::Component*>(slot.retrigger.get()),
              static_cast<juce::Component*>(slot.unipolar.get())})
            c->setAlpha(alpha);
        for (auto& knob : slot.envelope)
            knob->setAlpha(alpha);
        if (!(isLfo || isEnvelope || isVelocity))
        {
            slot.bounds = slot.badge = slot.bypass = slot.tags = slot.add = slot.removeArea = slot.more =
                slot.controls = {};
            slot.hidden.clear();
            continue;
        }

        slot.bounds = area.removeFromTop(rowHeight);
        ++shown;
        auto line = slot.bounds.withSizeKeepingCentre(slot.bounds.getWidth(), 32);
        slot.badge = line.removeFromLeft(badgeWidth);
        line.removeFromLeft(5);
        slot.bypass = line.removeFromLeft(tagHeight).withSizeKeepingCentre(tagHeight, tagHeight);
        line.removeFromLeft(6);
        slot.removeArea = line.removeFromRight(tagHeight).withSizeKeepingCentre(tagHeight, tagHeight);
        line.removeFromRight(4);
        const bool flowVisible = isLfo && slot.flow->isVisible();
        auto controls = line.removeFromLeft(controlsWidth + (flowVisible ? 30 : 0));
        slot.controls = controls;
        if (isLfo)
        {
            slot.shape->setBounds(controls.removeFromLeft(flowVisible ? 50 : 70));
            controls.removeFromLeft(3);
            slot.rate->setBounds(controls.removeFromLeft(56));
            controls.removeFromLeft(3);
            slot.unipolar->setBounds(controls.removeFromLeft(40).withSizeKeepingCentre(40, 26));
            controls.removeFromLeft(2);
            slot.retrigger->setBounds(controls.removeFromLeft(48).withSizeKeepingCentre(48, 26));
            controls.removeFromLeft(2);
            if (flowVisible)
                slot.flow->setBounds(controls.removeFromRight(50).withSizeKeepingCentre(48, 26));
            slot.phase->setBounds(controls);
        }
        else if (isEnvelope)
        {
            slot.perNote->setBounds(controls.removeFromLeft(44).withSizeKeepingCentre(44, 26));
            controls.removeFromLeft(2);
            const int each = controls.getWidth() / 4;
            for (auto& knob : slot.envelope)
                knob->setBounds(controls.removeFromLeft(each).withSizeKeepingCentre(
                    each, 23)); // v1.6: room for the value
        }
        line.removeFromLeft(8);
        slot.tags = line;

        // Tags: this modulator's routes, then a +. They share the width if many.
        std::vector<int> routes;
        for (int r = 0; r < modulation::numRoutes; ++r)
            if (routeValue(ids::routeSource, r) == i + 1 && routeValue(ids::routeTarget, r) > 0)
                routes.push_back(r);
        auto row = slot.tags.withSizeKeepingCentre(slot.tags.getWidth(), tagHeight);
        slot.add = row.removeFromRight(tagHeight);
        row.removeFromRight(4);
        // Tags in fixed columns, so they line up from row to row. v1.6: when there are more than fit,
        // the tags keep their size and a "+N" chip in the last column lists the rest.
        slot.more = {};
        slot.hidden.clear();
        // As many columns as fit at a readable width (about 55 px), two to three.
        const int columns = juce::jlimit(2, 3, (row.getWidth() + 3) / 58);
        const int width = (row.getWidth() - 3 * (columns - 1)) / columns;
        const auto fit = static_cast<size_t>(columns);
        const size_t shownCount = routes.size() > fit ? fit - 1 : routes.size();
        for (size_t k = shownCount; k < routes.size(); ++k)
            slot.hidden.push_back(routes[k]);
        for (size_t k = 0; k < shownCount; ++k)
        {
            Tag tag;
            tag.route = routes[k];
            tag.bounds = row.removeFromLeft(width);
            tag.close = tag.bounds.withLeft(tag.bounds.getRight() - closeWidth - 2);
            row.removeFromLeft(3);
            tags.push_back(tag);
        }
        if (!slot.hidden.empty())
            slot.more = row.removeFromLeft(width);
    }
    addButton.setEnabled(shown < modulation::numModulators);
    addButton.setVisible(true);
}

void ModPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::lfos);
    auto header = getLocalBounds().reduced(padding, 0).removeFromTop(headerHeight);
    const auto title = header.removeFromLeft(56).withSizeKeepingCentre(56, 28).toFloat();
    g.setColour(colours::ink);
    g.fillRect(title);
    g.setColour(colours::lfos);
    g.setFont(labelFont(11.5f));
    g.drawText("MOD", title, juce::Justification::centred);
    int used = 0;
    for (int r = 0; r < modulation::numRoutes; ++r)
        used += (routeValue(ids::routeSource, r) > 0 && routeValue(ids::routeTarget, r) > 0) ? 1 : 0;
    header.removeFromRight(160); // + ADD
    drawPanelLabel(g,
                   "LFOs and envelopes " + arrowRight() + " any knob" + separator() + juce::String(used) +
                       " of " + juce::String(modulation::numRoutes) + " connections",
                   header, juce::Justification::centredRight, 10.0f);

    for (int i = 0; i < modulation::numModulators; ++i)
    {
        const auto& slot = slots[static_cast<size_t>(i)];
        if (slot.bounds.isEmpty())
            continue;
        g.setColour(colours::ink);
        g.fillRect(slot.bounds.getX(), slot.bounds.getY(), slot.bounds.getWidth(), sizes::rule);
        const auto type = typeOf(i);
        const auto badge = slot.badge.withSizeKeepingCentre(slot.badge.getWidth(), 28).toFloat();
        g.fillRect(badge);
        if (i == focusedSlot) // the modulator the scope shows: a pointer to its left
        {
            juce::Path pointer;
            pointer.addTriangle(badge.getX() - 9.0f, badge.getCentreY() - 5.0f, badge.getX() - 9.0f,
                                badge.getCentreY() + 5.0f, badge.getX() - 3.0f, badge.getCentreY());
            g.fillPath(pointer);
        }
        const bool bypassed = isBypassed(i);
        const auto colour = typeColour(type);
        g.setColour(bypassed ? colour.withAlpha(0.45f) : colour);
        g.setFont(font(12.5f, true));
        g.drawText(juce::String(modulation::typeBadge(type)) + " " + juce::String(i + 1), badge,
                   juce::Justification::centred);
        if (type == modulation::Type::velocity) // v1.6: no controls, a line saying what it is
        {
            g.setColour(colours::ink.withAlpha(bypassed ? 0.4f : 0.75f));
            g.setFont(font(11.0f));
            g.drawText("each note's velocity, soft to hard", slot.controls.withTrimmedLeft(4),
                       juce::Justification::centredLeft, true);
        }
        drawBypassButton(g, slot.bypass.toFloat(), bypassed, colour);

        // The + for a new target and the x that removes the modulator: the same square, the same
        // stroke, so they read as a pair (v1.2).
        drawSquareButton(g, slot.add.toFloat(), false);
        drawSquareButton(g, slot.removeArea.toFloat(), true);
        if (!slot.more.isEmpty())
        {
            // v1.6: the "+N" chip, drawn like a tag in ink.
            const auto chip = slot.more.toFloat().withTrimmedBottom(3.0f);
            g.setColour(colours::paper);
            g.fillRect(chip);
            drawFrame(g, chip);
            g.setColour(colours::ink);
            g.setFont(font(11.0f, true));
            g.drawText("+" + juce::String(static_cast<int>(slot.hidden.size())), chip,
                       juce::Justification::centred);
        }
        if (slot.hidden.empty() && std::none_of(tags.begin(), tags.end(), [&slot](const Tag& t)
                                                { return slot.tags.contains(t.bounds); }))
        {
            g.setColour(colours::ink.withAlpha(0.55f));
            g.setFont(font(11.0f));
            g.drawText("no targets: + adds one", slot.tags.withRight(slot.add.getX() - 6),
                       juce::Justification::centredRight);
        }
    }

    for (size_t t = 0; t < tags.size(); ++t)
    {
        const auto& tag = tags[t];
        const auto box = tag.bounds.toFloat();
        const bool hovered = static_cast<int>(t) == hoveredTag;
        const auto& destination = modulation::destinationAt(routeValue(ids::routeTarget, tag.route));
        // The connection's own colour (the same on the scope and in its dialog).
        const auto fill = routeColour(tag.route);
        g.setColour(hovered && !hoveredClose ? fill.brighter(0.25f) : fill);
        g.fillRoundedRectangle(box, 4.0f);
        g.setColour(colours::ink);
        const bool inScope = tag.route == focusedRoute;
        g.drawRoundedRectangle(box.reduced(inScope ? 1.25f : 0.75f), 4.0f, inScope ? 2.5f : 1.5f);
        // The short name, then the x.
        auto text = tag.bounds.withTrimmedLeft(6).withTrimmedRight(closeWidth + 1).withTrimmedBottom(4);
        g.setFont(font(10.5f, true));
        g.drawText(destination.shortName, text, juce::Justification::centredLeft, true);
        // The depth as a small bar along the bottom: from the middle, right = up, left = down.
        const float depth = depthOf(tag.route);
        const auto track = box.reduced(6.0f, 0.0f)
                               .removeFromBottom(6.0f)
                               .withSizeKeepingCentre(box.getWidth() - 12.0f, 2.0f);
        g.setColour(colours::ink.withAlpha(0.2f));
        g.fillRect(track);
        const float half = track.getWidth() / 2.0f;
        g.setColour(colours::ink);
        g.fillRect(juce::Rectangle<float>(track.getCentreX() + juce::jmin(0.0f, depth) * half, track.getY(),
                                          std::abs(depth) * half, track.getHeight()));
        // Its x, always there (v1.2), red under the mouse.
        drawCross(g, tag.close.toFloat().withTrimmedBottom(3.0f).getCentre(), 3.5f, 1.8f,
                  hovered && hoveredClose ? colours::ledOn.darker(0.3f) : colours::ink);
    }

    // A bypassed modulator's tags stay, faded: the connections are kept for when it comes back.
    for (int i = 0; i < modulation::numModulators; ++i)
        if (const auto& slot = slots[static_cast<size_t>(i)]; !slot.bounds.isEmpty() && isBypassed(i))
        {
            g.setColour(colours::lfos.withAlpha(0.6f));
            g.fillRect(slot.tags.withRight(slot.add.getX() - 2));
        }
}

void ModPanel::mouseDown(const juce::MouseEvent& e)
{
    const auto position = e.getPosition();
    for (const auto& tag : tags)
        if (tag.bounds.contains(position))
        {
            if (tag.close.contains(position))
                disconnect(tag.route);
            else
            {
                focus(slotOf(tag.route), tag.route);
                showDepth(tag.route);
            }
            return;
        }
    for (int i = 0; i < modulation::numModulators; ++i)
        if (slots[static_cast<size_t>(i)].more.contains(position))
        {
            showHiddenTargets(i);
            return;
        }
    for (int i = 0; i < modulation::numModulators; ++i)
        if (slots[static_cast<size_t>(i)].removeArea.contains(position))
        {
            removeModulator(i);
            return;
        }
    for (int i = 0; i < modulation::numModulators; ++i)
        if (slots[static_cast<size_t>(i)].bypass.contains(position))
        {
            setAsGesture(*parameters.getParameter(ids::modBypass[i]), isBypassed(i) ? 0.0f : 1.0f);
            return;
        }
    // A click anywhere else on a row shows that modulator in the scope.
    for (int i = 0; i < modulation::numModulators; ++i)
        if (slots[static_cast<size_t>(i)].bounds.contains(position) &&
            !slots[static_cast<size_t>(i)].add.contains(position))
        {
            focus(i, -1);
            return;
        }
    for (int i = 0; i < modulation::numModulators; ++i)
        if (slots[static_cast<size_t>(i)].add.contains(position))
        {
            showTargetMenu(i);
            return;
        }
}

void ModPanel::mouseMove(const juce::MouseEvent& e)
{
    int over = -1;
    bool close = false;
    for (size_t t = 0; t < tags.size(); ++t)
        if (tags[t].bounds.contains(e.getPosition()))
        {
            over = static_cast<int>(t);
            close = tags[t].close.contains(e.getPosition());
        }
    if (over != hoveredTag || close != hoveredClose)
    {
        hoveredTag = over;
        hoveredClose = close;
        setMouseCursor(over >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

juce::String ModPanel::getTooltip()
{
    // A tag's full name and settings; the + and the rest say what they do.
    const auto mouse = getMouseXYRelative();
    for (const auto& tag : tags)
        if (tag.bounds.contains(mouse))
        {
            const auto& smooth = *parameters.getParameter(ids::routeSmooth[tag.route]);
            return juce::String(modulation::destinationAt(routeValue(ids::routeTarget, tag.route)).name) +
                   separator() + depthText(depthOf(tag.route)) + separator() + "smooth " +
                   smooth.getCurrentValueAsText() + ". Click for depth and smooth, x removes it";
        }
    for (const auto& slot : slots)
    {
        if (slot.add.contains(mouse))
            return "Add a target: any knob this modulator can move";
        if (slot.more.contains(mouse))
            return "More targets: click for the list, then pick one for its depth and smooth";
        if (slot.removeArea.contains(mouse))
            return "Remove this modulator and its targets";
        if (slot.bypass.contains(mouse))
            return "Bypass: its targets go back to where their knobs stand; click again to bring it back";
    }
    return {};
}

void ModPanel::mouseExit(const juce::MouseEvent&)
{
    hoveredTag = -1;
    hoveredClose = false;
    repaint();
}

} // namespace elementary::ui
