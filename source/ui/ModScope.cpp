#include "ui/ModScope.h"

#include "core/ParameterIds.h"
#include "dsp/Engine.h"
#include "dsp/Envelope.h"
#include "dsp/Lfo.h"

#include <cmath>

namespace elementary::ui
{
namespace
{

constexpr float labelColumn = 112.0f; // the units on the right

juce::String signedPercent(float value)
{
    const int percent = juce::roundToInt(value * 100.0f);
    return (percent > 0 ? "+" : "") + juce::String(percent) + "%";
}

juce::String timeText(double ms)
{
    if (ms < 1000.0)
        return juce::String(juce::roundToInt(ms)) + " ms";
    return juce::String(ms / 1000.0, 2) + " s";
}

juce::String hertzText(double hz)
{
    return juce::String(hz, hz < 10.0 ? 2 : 1) + " Hz";
}

// Level along an exponential stage from `from` to `to` over u = 0..1, aiming past `to` by
// `ratio` of the distance, as dsp::Envelope does (the same curve the Amp graph draws).
float stageLevel(float from, float to, float ratio, float u)
{
    const float aim = to + ratio * (to - from);
    return aim + (from - aim) * std::pow(ratio / (1.0f + ratio), u);
}

} // namespace

RouteUnits::Point RouteUnits::base(const Frame& frame, int destination) const
{
    return at(frame, destination, 0.0f, 0.0f, 1.0f);
}

RouteUnits::Point RouteUnits::at(const Frame& frame, int destination, float depth, float swing,
                                 float raw) const
{
    const float value = swing * depth;
    switch (destination)
    {
    case modulation::destination::cutoff:
    {
        namespace knob = choices::cutoffKnob;
        const float from = knob::toNormal(frame.effective.cutoffHz);
        const float y = juce::jlimit(
            0.0f, 1.0f, from + knob::offset(from, value, 1.0f, knob::sweepCeiling(frame.effective.element)));
        const auto* parameter = parameters.getParameter(ids::shapeCutoff);
        return {y, parameter->getText(parameter->convertTo0to1(knob::fromNormal(y)), 16)};
    }
    case modulation::destination::pitch:
    {
        const float semitones = value * 2.0f;
        return {0.5f + value * 0.5f, (semitones >= 0.0f ? "+" : "") + juce::String(semitones, 2) + " st"};
    }
    case modulation::destination::oscMix:
        return {0.5f + value * 0.5f, "mix " + signedPercent(value)};
    case modulation::destination::width:
        return {0.5f + value * 0.5f, "width " + signedPercent(value)};
    case modulation::destination::volume:
    {
        const float gain = 1.0f - std::abs(depth) * (0.5f - 0.5f * raw);
        return {gain, juce::String(juce::Decibels::gainToDecibels(gain, -60.0f), 1) + " dB"};
    }
    default:
        break;
    }
    const auto* id = modulation::destinationAt(destination).parameterId;
    const auto* parameter = id != nullptr ? parameters.getParameter(id) : nullptr;
    if (parameter == nullptr)
        return {};
    auto settings = frame.effective; // the knob after the Factors, as the engine starts from
    const float* field = dsp::Engine::fieldFor(settings, destination);
    const auto range = parameter->getNormalisableRange();
    const float from = field != nullptr ? range.convertTo0to1(juce::jlimit(range.start, range.end, *field))
                                        : parameter->getValue();
    const float y = juce::jlimit(0.0f, 1.0f, from + value);
    return {y, parameter->getText(y, 16)};
}

juce::Rectangle<float> ModScope::plotBounds() const
{
    // The same layout paint() uses: header line, then the plot left of the units column.
    auto area = getLocalBounds().toFloat().reduced(12.0f, 8.0f);
    area.removeFromTop(20.0f);
    area.removeFromRight(labelColumn + 8.0f);
    return area;
}

std::array<juce::Point<float>, 3> ModScope::envelopeHandles(juce::Rectangle<float> plot) const
{
    auto at = [&plot](float x, float y) {
        return juce::Point<float>(plot.getX() + plot.getWidth() * x, plot.getBottom() - plot.getHeight() * y);
    };
    return {at(attackEnd, 1.0f), at(decayEnd, modulator.sustain), at(releaseEnd, 0.0f)};
}

ModScope::Handle ModScope::handleAt(juce::Point<float> position) const
{
    if (slot < 0 || modulator.type != modulation::Type::envelope)
        return Handle::none;
    const auto points = envelopeHandles(plotBounds());
    Handle best = Handle::none;
    float bestDistance = 12.0f;
    for (size_t i = 0; i < points.size(); ++i)
        if (const float distance = points[i].getDistanceFrom(position); distance < bestDistance)
        {
            bestDistance = distance;
            best = static_cast<Handle>(i + 1);
        }
    return best;
}

void ModScope::mouseMove(const juce::MouseEvent& e)
{
    const auto handle = handleAt(e.position);
    if (handle != hovered)
    {
        hovered = handle;
        setMouseCursor(handle == Handle::none ? juce::MouseCursor::NormalCursor
                                              : juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
}

void ModScope::mouseExit(const juce::MouseEvent&)
{
    hovered = Handle::none;
    repaint();
}

void ModScope::mouseDown(const juce::MouseEvent& e)
{
    dragging = handleAt(e.position);
    if (dragging == Handle::none)
        return;
    dragSlot = slot;
    for (const char* id : draggedIds())
        parameters.getParameter(id)->beginChangeGesture();
}

std::vector<const char*> ModScope::draggedIds() const
{
    switch (dragging)
    {
    case Handle::attack:
        return {ids::modEnvelopeAttack[dragSlot]};
    case Handle::decay:
        return {ids::modEnvelopeDecay[dragSlot], ids::modEnvelopeSustain[dragSlot]};
    case Handle::release:
        return {ids::modEnvelopeRelease[dragSlot]};
    case Handle::none:
        break;
    }
    return {};
}

void ModScope::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging == Handle::none || dragSlot != slot)
        return;
    // Each stage's knob follows its share of a third of the width, as the graph draws it.
    const auto plot = plotBounds();
    const float x = (e.position.x - plot.getX()) / plot.getWidth();
    const float stage = (1.0f - holdWidth) / 3.0f;
    auto setTravel = [this](const char* id, float travel)
    { parameters.getParameter(id)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, travel)); };
    switch (dragging)
    {
    case Handle::attack:
        setTravel(ids::modEnvelopeAttack[slot], x / stage);
        break;
    case Handle::decay:
        setTravel(ids::modEnvelopeDecay[slot], (x - attackEnd) / stage);
        setTravel(ids::modEnvelopeSustain[slot], (plot.getBottom() - e.position.y) / plot.getHeight());
        break;
    case Handle::release:
        setTravel(ids::modEnvelopeRelease[slot], (x - holdEnd) / stage);
        break;
    case Handle::none:
        break;
    }
}

void ModScope::mouseUp(const juce::MouseEvent&)
{
    for (const char* id : draggedIds())
        parameters.getParameter(id)->endChangeGesture();
    dragging = Handle::none;
    repaint();
}

ModScope::ModScope(juce::AudioProcessorValueTreeState& parametersToUse)
    : parameters(parametersToUse)
    , routeUnits(parametersToUse)
{
    setRepaintsOnMouseActivity(true);
}

float ModScope::routeValue(const char* const* routeIds, int route) const
{
    const auto* parameter = parameters.getParameter(routeIds[route]);
    return parameter->convertFrom0to1(parameter->getValue());
}

void ModScope::show(const Frame& newFrame, int newSlot, int route)
{
    frame = &newFrame;
    slot = newSlot;
    focusedRoute = route;
    if (slot >= 0)
    {
        modulator = newFrame.effective.modulators[static_cast<size_t>(slot)];
        // The envelope's stages laid out like the Amp graph: each stage's share of a third of
        // the width follows its knob's travel, then a held sustain, then the release.
        auto travel = [this](const char* id)
        {
            const auto* parameter = parameters.getParameter(id);
            return parameter->getValue();
        };
        constexpr float hold = holdWidth;
        const float stage = (1.0f - hold) / 3.0f;
        attackEnd = stage * travel(ids::modEnvelopeAttack[slot]);
        decayEnd = attackEnd + stage * travel(ids::modEnvelopeDecay[slot]);
        holdEnd = decayEnd + hold;
        releaseEnd = holdEnd + stage * travel(ids::modEnvelopeRelease[slot]);
    }
    repaint();
}

void ModScope::sampleAt(float x, float& swing, float& raw) const
{
    if (modulator.type == modulation::Type::lfo)
    {
        raw = dsp::Lfo::shapeAt(modulator.lfo.shape,
                                static_cast<float>(std::fmod(x + modulator.lfo.phase + 1.0f, 1.0f)),
                                modulator.lfo.flow, static_cast<size_t>(slot));
        swing = modulator.lfo.unipolar ? 0.5f + 0.5f * raw : raw;
        return;
    }
    if (modulator.type == modulation::Type::velocity) // v1.6: soft to hard, left to right
    {
        swing = juce::jlimit(0.0f, 1.0f, x);
        raw = 2.0f * swing - 1.0f;
        return;
    }
    // Envelope: attack, decay to sustain, held, release.
    const float fall = dsp::Envelope::fallRatioFor(0.0f);
    float level = 0.0f;
    if (x < attackEnd)
        level = stageLevel(0.0f, 1.0f, 0.3f, x / juce::jmax(1.0e-4f, attackEnd));
    else if (x < decayEnd)
        level = stageLevel(1.0f, modulator.sustain, fall,
                           (x - attackEnd) / juce::jmax(1.0e-4f, decayEnd - attackEnd));
    else if (x < holdEnd)
        level = modulator.sustain;
    else if (x < releaseEnd)
        level = stageLevel(modulator.sustain, 0.0f, fall,
                           (x - holdEnd) / juce::jmax(1.0e-4f, releaseEnd - holdEnd));
    swing = juce::jlimit(0.0f, 1.0f, level);
    raw = 2.0f * swing - 1.0f;
}

void ModScope::paintEnvelopeStages(juce::Graphics& g, juce::Rectangle<float> plot) const
{
    // The four stages named under the curve, with their lengths from the knobs.
    const std::array<std::pair<float, float>, 4> spans{
        {{0.0f, attackEnd}, {attackEnd, decayEnd}, {decayEnd, holdEnd}, {holdEnd, releaseEnd}}};
    const char* letters[] = {"A", "D", "S", "R"};
    g.setFont(labelFont(9.5f));
    for (size_t i = 0; i < spans.size(); ++i)
    {
        const float x0 = plot.getX() + plot.getWidth() * spans[i].first;
        const float x1 = plot.getX() + plot.getWidth() * spans[i].second;
        g.setColour(colours::lcdInk.withAlpha(0.25f));
        if (i > 0)
            g.fillRect(x0, plot.getY(), 1.0f, plot.getHeight());
        g.setColour(colours::lcdInk.withAlpha(0.8f));
        g.drawText(letters[i],
                   juce::Rectangle<float>(x0, plot.getBottom() - 13.0f, juce::jmax(10.0f, x1 - x0), 12.0f),
                   juce::Justification::centred);
    }
}

void ModScope::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawLcd(g, bounds);
    if (frame == nullptr || slot < 0 || modulator.type == modulation::Type::off)
    {
        g.setColour(colours::lcdInk.withAlpha(0.6f));
        g.setFont(font(12.0f));
        g.drawText("Add an LFO, an envelope or velocity, then a target: its line shows here", bounds,
                   juce::Justification::centred);
        return;
    }
    const bool isLfo = modulator.type == modulation::Type::lfo;
    const bool isEnvelope = modulator.type == modulation::Type::envelope;
    const bool isVelocity = modulator.type == modulation::Type::velocity; // v1.6
    auto area = bounds.reduced(12.0f, 8.0f);

    // Header: what the modulator is, and its speed in time and in Hz at the tempo now.
    juce::String header =
        juce::String(modulation::typeBadge(modulator.type)) + " " + juce::String(slot + 1) + separator();
    if (isLfo)
    {
        const auto rateName = parameters.getParameter(ids::slotLfoRate(slot))->getCurrentValueAsText();
        const double ms = modulator.lfo.beats * 60000.0 / juce::jmax(20.0, frame->bpm);
        header << choices::lfoShapeNames[static_cast<int>(modulator.lfo.shape)];
        if (modulator.lfo.shape == choices::LfoShape::sampleAndHold && modulator.lfo.flow)
            header << " Flow";
        header << separator() << rateName << " = " << timeText(ms) << separator() << hertzText(1000.0 / ms)
               << " at " << juce::String(juce::roundToInt(frame->bpm)) << " BPM" << separator()
               << (modulator.lfo.unipolar ? "one way from the knob" : "both ways around the knob");
    }
    else if (isVelocity)
    {
        header << "soft (left) to hard (right)" << separator()
               << "each note its own on Cutoff, Pitch, Osc mix, Width, Volume; the newest note on a knob";
    }
    else if (modulator.perNote)
    {
        header << "NOTE: each note its own on Cutoff, Pitch, Osc mix, Width, Volume" << separator()
               << "the newest note on a knob";
    }
    else
    {
        header << "starts on every note" << separator() << "releases when the last key is let go";
    }
    g.setColour(colours::lcdInk);
    g.setFont(font(11.0f, true));
    g.drawText(header, area.removeFromTop(15.0f), juce::Justification::centredLeft, true);
    area.removeFromTop(5.0f);

    auto labels = area.removeFromRight(labelColumn);
    area.removeFromRight(8.0f);
    const auto plot = area;
    auto xAt = [&plot](float x) { return plot.getX() + plot.getWidth() * x; };
    auto yAt = [&plot](float y) { return plot.getBottom() - plot.getHeight() * y; };
    const int steps = juce::jmax(2, static_cast<int>(plot.getWidth()));

    // The modulator's own shape, faint, over the whole height.
    {
        juce::Path shape;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = static_cast<float>(i) / static_cast<float>(steps);
            float swing = 0.0f, raw = 0.0f;
            sampleAt(x, swing, raw);
            const float y = isLfo ? 0.5f + 0.5f * raw : swing;
            if (i == 0)
                shape.startNewSubPath(xAt(x), yAt(y));
            else
                shape.lineTo(xAt(x), yAt(y));
        }
        g.setColour(colours::lcdInk.withAlpha(0.28f));
        g.strokePath(shape, juce::PathStrokeType(1.4f));
    }
    if (isEnvelope)
    {
        paintEnvelopeStages(g, plot);
        // The handles to drag (v1.1.1): filled while hovered or dragged, the value on top.
        const auto points = envelopeHandles(plot);
        const Handle shown = dragging != Handle::none ? dragging : hovered;
        for (size_t i = 0; i < points.size(); ++i)
        {
            const auto square = juce::Rectangle<float>(9.0f, 9.0f).withCentre(points[i]);
            g.setColour(static_cast<size_t>(shown) == i + 1 ? colours::envelopes : colours::lcd);
            g.fillRect(square);
            g.setColour(colours::lcdInk);
            g.drawRect(square, 1.3f);
        }
        if (shown != Handle::none)
        {
            const auto text = [this](const char* id, const char* name)
            { return juce::String(name) + " " + parameters.getParameter(id)->getCurrentValueAsText(); };
            juce::String readout;
            if (shown == Handle::attack)
                readout = text(ids::modEnvelopeAttack[slot], "Attack");
            else if (shown == Handle::decay)
                readout = text(ids::modEnvelopeDecay[slot], "Decay") + separator() +
                          text(ids::modEnvelopeSustain[slot], "Sustain");
            else
                readout = text(ids::modEnvelopeRelease[slot], "Release");
            g.setColour(colours::lcdInk);
            g.setFont(font(11.0f, true));
            g.drawText(readout, plot.withHeight(14.0f), juce::Justification::topRight);
        }
    }

    // Where the playhead is: an LFO's place in its cycle (an envelope has no fixed place).
    // A velocity's place is the newest note's velocity (v1.6).
    const float playX = isLfo        ? frame->modulatorPhaseNow[static_cast<size_t>(slot)]
                        : isVelocity ? frame->modulatorNow[static_cast<size_t>(slot)]
                                     : -1.0f;

    // Every target of this modulator: the focused one bold in its colour, the others thin.
    std::vector<int> routes;
    for (int r = 0; r < modulation::numRoutes; ++r)
        if (juce::roundToInt(routeValue(ids::routeSource, r)) == slot + 1 &&
            juce::roundToInt(routeValue(ids::routeTarget, r)) > 0)
            routes.push_back(r);
    if (routes.empty())
    {
        g.setColour(colours::lcdInk.withAlpha(0.7f));
        g.setFont(font(11.0f));
        g.drawText("no targets yet: + adds one", labels, juce::Justification::centredLeft, true);
    }
    const int focus = std::find(routes.begin(), routes.end(), focusedRoute) != routes.end()
                          ? focusedRoute
                          : (routes.empty() ? -1 : routes.front());
    std::stable_sort(routes.begin(), routes.end(),
                     [focus](int a, int b) { return a != focus && b == focus; });

    for (int r : routes)
    {
        const int destination = juce::roundToInt(routeValue(ids::routeTarget, r));
        const float depth = routeValue(ids::routeDepth, r);
        const auto colour = routeColour(r);
        const bool focused = r == focus;
        juce::Path line;
        float low = 1.0f, high = 0.0f;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = static_cast<float>(i) / static_cast<float>(steps);
            float swing = 0.0f, raw = 0.0f;
            sampleAt(x, swing, raw);
            const float y = routeUnits.at(*frame, destination, depth, swing, raw).y;
            low = juce::jmin(low, y);
            high = juce::jmax(high, y);
            if (i == 0)
                line.startNewSubPath(xAt(x), yAt(y));
            else
                line.lineTo(xAt(x), yAt(y));
        }
        if (!focused)
        {
            // Every other tag moves too (Saar: simultaneous), lighter, with its own dot.
            g.setColour(colours::ink.withAlpha(0.7f));
            g.strokePath(line, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
            g.setColour(colour);
            g.strokePath(line, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
            const float nowSwing = frame->modulatorNow[static_cast<size_t>(slot)];
            const float nowRaw =
                isLfo ? (modulator.lfo.unipolar ? 2.0f * nowSwing - 1.0f : nowSwing) : 2.0f * nowSwing - 1.0f;
            const float y = routeUnits.at(*frame, destination, depth, nowSwing, nowRaw).y;
            const auto dot = juce::Rectangle<float>(7.0f, 7.0f)
                                 .withCentre({playX >= 0.0f ? xAt(playX) : plot.getRight() - 4.0f, yAt(y)});
            g.setColour(colour);
            g.fillEllipse(dot);
            g.setColour(colours::ink);
            g.drawEllipse(dot, 1.2f);
            continue;
        }

        // The knob where it stands: a dashed line, the line from there.
        const auto base = routeUnits.base(*frame, destination);
        const float dashes[] = {4.0f, 4.0f};
        g.setColour(colours::lcdInk.withAlpha(0.6f));
        g.drawDashedLine(juce::Line<float>(plot.getX(), yAt(base.y), plot.getRight(), yAt(base.y)), dashes, 2,
                         1.0f);
        g.setColour(colours::ink);
        g.strokePath(line,
                     juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(colour);
        g.strokePath(line,
                     juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Now: the playhead on the line (LFO), and the value the knob has this moment.
        const float nowSwing = frame->modulatorNow[static_cast<size_t>(slot)];
        const float nowRaw =
            isLfo ? (modulator.lfo.unipolar ? 2.0f * nowSwing - 1.0f : nowSwing) : 2.0f * nowSwing - 1.0f;
        const auto now = routeUnits.at(*frame, destination, depth, nowSwing, nowRaw);
        if (playX >= 0.0f)
        {
            g.setColour(colours::lcdInk.withAlpha(0.35f));
            g.fillRect(xAt(playX) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
        }
        const auto dot = juce::Rectangle<float>(9.0f, 9.0f)
                             .withCentre({playX >= 0.0f ? xAt(playX) : plot.getRight() - 4.0f, yAt(now.y)});
        g.setColour(colour);
        g.fillEllipse(dot);
        g.setColour(colours::ink);
        g.drawEllipse(dot, 1.5f);

        // The units: the range, from the knob's travel, and now.
        float swingLow = 0.0f, swingHigh = 0.0f, rawLow = -1.0f, rawHigh = 1.0f;
        if (isLfo)
        {
            swingLow = modulator.lfo.unipolar ? 0.0f : -1.0f;
            swingHigh = 1.0f;
        }
        else
            swingHigh = 1.0f;
        auto top = routeUnits.at(*frame, destination, depth, depth >= 0.0f ? swingHigh : swingLow,
                                 depth >= 0.0f ? rawHigh : rawLow);
        auto bottom = routeUnits.at(*frame, destination, depth, depth >= 0.0f ? swingLow : swingHigh,
                                    depth >= 0.0f ? rawLow : rawHigh);
        if (top.y < bottom.y)
            std::swap(top, bottom);
        juce::ignoreUnused(low, high);
        auto column = labels;
        const auto chip = column.removeFromTop(20.0f);
        g.setColour(colour);
        g.fillRoundedRectangle(chip, 3.0f);
        g.setColour(colours::ink);
        g.drawRoundedRectangle(chip.reduced(0.5f), 3.0f, 1.2f);
        g.setFont(font(11.0f, true));
        g.drawText(modulation::destinationAt(destination).name, chip.reduced(5.0f, 0.0f),
                   juce::Justification::centredLeft, true);
        column.removeFromTop(4.0f);
        auto row = [&g, &column](const juce::String& name, const juce::String& value, bool strong)
        {
            auto entry = column.removeFromTop(15.0f);
            g.setColour(colours::lcdInk.withAlpha(0.75f));
            g.setFont(labelFont(8.5f));
            g.drawText(name, entry.removeFromLeft(34.0f), juce::Justification::centredLeft);
            g.setColour(colours::lcdInk);
            g.setFont(font(strong ? 12.0f : 11.0f, strong));
            g.drawText(value, entry, juce::Justification::centredLeft, true);
        };
        row("max", top.text, false);
        row("now", now.text, true);
        row("min", bottom.text, false);
        row("knob", base.text, false);
    }
}

} // namespace elementary::ui
