#include "ui/EnvelopeEditor.h"

#include "dsp/Envelope.h"

#include <cmath>

namespace elementary::ui
{
namespace
{

constexpr float attackRatio = 0.3f; // as dsp::Envelope's attack
constexpr float grabRadius = 12.0f;

// Level along an exponential stage that runs from `from` to `to` over u = 0..1, aiming past
// `to` by `ratio` of the distance, exactly as the engine's envelope does.
float stageLevel(float from, float to, float ratio, float u) noexcept
{
    const float aim = to + ratio * (to - from);
    return aim + (from - aim) * std::pow(ratio / (1.0f + ratio), u);
}

} // namespace

EnvelopeEditor::EnvelopeEditor(juce::AudioProcessorValueTreeState& parameters, const Ids& ids,
                               juce::Colour accentColour)
    : attack(parameters, ids.attack)
    , decay(parameters, ids.decay)
    , sustain(parameters, ids.sustain)
    , release(parameters, ids.release)
    , accent(accentColour)
{
    if (ids.curve != nullptr)
        curve = std::make_unique<ParameterBinding>(parameters, ids.curve);
    setRepaintsOnMouseActivity(true);
    setTooltip("Drag the corners: top = attack, the knee = decay and sustain, the end = release. "
               "Shift-drag for fine steps, double-click a corner to reset it");
}

void EnvelopeEditor::refresh(const Frame& frame)
{
    lastFrame = &frame;
    if (dragging != none)
        return;
    const float a = attack.shownNormalised(frame), d = decay.shownNormalised(frame);
    const float s = sustain.parameter().convertFrom0to1(sustain.shownNormalised(frame));
    const float r = release.shownNormalised(frame);
    const float c =
        curve != nullptr ? curve->parameter().convertFrom0to1(curve->shownNormalised(frame)) : 0.0f;
    if (std::abs(a - attackPosition) + std::abs(d - decayPosition) + std::abs(s - sustainLevel) +
            std::abs(r - releasePosition) + std::abs(c - curveAmount) >
        1.0e-4f)
    {
        attackPosition = a;
        decayPosition = d;
        sustainLevel = s;
        releasePosition = r;
        curveAmount = c;
        repaint();
    }
}

EnvelopeEditor::Geometry EnvelopeEditor::geometry() const
{
    Geometry geo;
    geo.screen = getLocalBounds().toFloat().reduced(10.0f, 8.0f);
    geo.holdWidth = geo.screen.getWidth() * 0.14f;
    geo.stageWidth = (geo.screen.getWidth() - geo.holdWidth) / 3.0f;
    geo.xAttack = geo.screen.getX() + geo.stageWidth * attackPosition;
    geo.xDecay = geo.xAttack + geo.stageWidth * decayPosition;
    geo.xHoldEnd = geo.xDecay + geo.holdWidth;
    geo.xRelease = geo.xHoldEnd + geo.stageWidth * releasePosition;
    geo.yTop = geo.screen.getY() + 4.0f;
    geo.yBottom = geo.screen.getBottom();
    geo.ySustain = geo.yBottom - (geo.yBottom - geo.yTop) * sustainLevel;
    return geo;
}

std::array<juce::Point<float>, 3> EnvelopeEditor::handles(const Geometry& geo) const
{
    return {juce::Point<float>(geo.xAttack, geo.yTop), juce::Point<float>(geo.xDecay, geo.ySustain),
            juce::Point<float>(geo.xRelease, geo.yBottom)};
}

EnvelopeEditor::Handle EnvelopeEditor::handleAt(juce::Point<float> position) const
{
    const auto points = handles(geometry());
    Handle best = none;
    float bestDistance = grabRadius;
    for (int i = 0; i < 3; ++i)
    {
        const float distance = points.at(static_cast<size_t>(i)).getDistanceFrom(position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = static_cast<Handle>(i);
        }
    }
    return best;
}

void EnvelopeEditor::paint(juce::Graphics& g)
{
    drawLcd(g, getLocalBounds().toFloat());
    const auto geo = geometry();
    const float fall = dsp::Envelope::fallRatioFor(curveAmount);
    auto yFor = [&geo](float level) { return geo.yBottom - (geo.yBottom - geo.yTop) * level; };

    // The curve the engine plays: attack, decay, a held sustain, release.
    juce::Path path;
    path.startNewSubPath(geo.screen.getX(), geo.yBottom);
    auto stage = [&](float x0, float x1, float from, float to, float ratio)
    {
        const int steps = juce::jmax(1, static_cast<int>(x1 - x0));
        for (int i = 1; i <= steps; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(steps);
            path.lineTo(x0 + (x1 - x0) * u, yFor(stageLevel(from, to, ratio, u)));
        }
    };
    if (geo.xAttack > geo.screen.getX() + 0.5f)
        stage(geo.screen.getX(), geo.xAttack, 0.0f, 1.0f, attackRatio);
    else
        path.lineTo(geo.xAttack, geo.yTop);
    stage(geo.xAttack, geo.xDecay, 1.0f, sustainLevel, fall);
    path.lineTo(geo.xHoldEnd, geo.ySustain);
    stage(geo.xHoldEnd, geo.xRelease, sustainLevel, 0.0f, fall);

    auto fill = path;
    fill.lineTo(geo.xRelease, geo.yBottom);
    fill.closeSubPath();
    g.setColour(colours::lcdShade);
    g.fillPath(fill);
    g.setColour(colours::lcdInk);
    g.strokePath(path, juce::PathStrokeType(1.6f));

    // The handles: small squares, filled in the accent while hovered or dragged.
    const auto points = handles(geo);
    for (int i = 0; i < 3; ++i)
    {
        const auto square = juce::Rectangle<float>(8.0f, 8.0f).withCentre(points.at(static_cast<size_t>(i)));
        const bool active =
            i == static_cast<int>(dragging) || (dragging == none && i == static_cast<int>(hovered));
        g.setColour(active ? accent : colours::lcd);
        g.fillRect(square);
        g.setColour(colours::lcdInk);
        g.drawRect(square, 1.2f);
    }

    // What is being touched, in the knobs' own words.
    const Handle shownHandle = dragging != none ? dragging : hovered;
    if (shownHandle != none && lastFrame != nullptr)
    {
        juce::String text;
        if (shownHandle == attackHandle)
            text = "A " + attack.textFor(attackPosition);
        else if (shownHandle == decayHandle)
            text = "D " + decay.textFor(decayPosition) + separator() + "S " +
                   sustain.textFor(sustain.parameter().convertTo0to1(sustainLevel));
        else
            text = "R " + release.textFor(releasePosition);
        g.setColour(colours::lcdInk);
        g.setFont(font(9.5f, true));
        g.drawText(text, geo.screen.withTrimmedLeft(geo.screen.getWidth() * 0.35f).withHeight(12.0f),
                   juce::Justification::topRight);
    }
}

void EnvelopeEditor::mouseMove(const juce::MouseEvent& e)
{
    const auto handle = handleAt(e.position);
    if (handle != hovered)
    {
        hovered = handle;
        setMouseCursor(handle == none ? juce::MouseCursor::NormalCursor
                                      : juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
}

void EnvelopeEditor::mouseExit(const juce::MouseEvent&)
{
    if (hovered != none)
    {
        hovered = none;
        repaint();
    }
}

void EnvelopeEditor::mouseDown(const juce::MouseEvent& e)
{
    if (lastFrame == nullptr)
        return;
    dragging = handleAt(e.position);
    lastDrag = e.position;
    switch (dragging)
    {
    case attackHandle:
        attack.beginEdit(*lastFrame);
        break;
    case decayHandle:
        decay.beginEdit(*lastFrame);
        sustain.beginEdit(*lastFrame);
        break;
    case releaseHandle:
        release.beginEdit(*lastFrame);
        break;
    case none:
        break;
    }
}

void EnvelopeEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging == none)
        return;
    const auto geo = geometry();
    // v1.6: the corner follows the mouse's movement, at a tenth of the speed with Shift held (fine
    // adjust; the small graphs were touchy).
    const float speed = e.mods.isShiftDown() ? 0.1f : 1.0f;
    const auto delta = (e.position - lastDrag) * speed;
    lastDrag = e.position;
    const float dx = delta.x / juce::jmax(1.0f, geo.stageWidth);
    switch (dragging)
    {
    case attackHandle:
        attackPosition = juce::jlimit(0.0f, 1.0f, attackPosition + dx);
        attack.setNormalised(attackPosition);
        break;
    case decayHandle:
        decayPosition = juce::jlimit(0.0f, 1.0f, decayPosition + dx);
        sustainLevel =
            juce::jlimit(0.0f, 1.0f, sustainLevel - delta.y / juce::jmax(1.0f, geo.yBottom - geo.yTop));
        decay.setNormalised(decayPosition);
        sustain.setNormalised(sustain.parameter().convertTo0to1(sustainLevel));
        break;
    case releaseHandle:
        releasePosition = juce::jlimit(0.0f, 1.0f, releasePosition + dx);
        release.setNormalised(releasePosition);
        break;
    case none:
        break;
    }
    repaint();
}

// v1.6: a double-click on a corner puts its stage back to the default (the decay corner: decay and
// sustain).
void EnvelopeEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (lastFrame == nullptr)
        return;
    auto toDefault = [this](ParameterBinding& binding)
    {
        binding.beginEdit(*lastFrame);
        binding.setNormalised(binding.parameter().getDefaultValue());
        binding.endEdit();
    };
    switch (handleAt(e.position))
    {
    case attackHandle:
        toDefault(attack);
        break;
    case decayHandle:
        toDefault(decay);
        toDefault(sustain);
        break;
    case releaseHandle:
        toDefault(release);
        break;
    case none:
        break;
    }
    repaint();
}

void EnvelopeEditor::mouseUp(const juce::MouseEvent&)
{
    switch (dragging)
    {
    case attackHandle:
        attack.endEdit();
        break;
    case decayHandle:
        decay.endEdit();
        sustain.endEdit();
        break;
    case releaseHandle:
        release.endEdit();
        break;
    case none:
        break;
    }
    dragging = none;
    repaint();
}

} // namespace elementary::ui
