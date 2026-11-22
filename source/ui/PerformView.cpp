#include "ui/PerformView.h"

#include "core/ParameterIds.h"

#include <complex>

namespace elementary::ui
{
namespace
{

constexpr int gap = 12;
constexpr int factorRowHeight = 300;
constexpr int shapeRowHeight = 134;
constexpr int advancedRowHeight = 44;

// The seven Shape knobs, always in view: the first fine-tune anyone does.
struct ShapeSpec
{
    const char* id;
    const char* name;
    const char* category;
};
constexpr ShapeSpec shapeSpecs[] = {
    {ids::shapeCutoff, "Cutoff", "Filter"},     {ids::shapeResonance, "Resonance", "Filter"},
    {ids::shapeEnvAmount, "Env amt", "Filter"}, {ids::shapeAttack, "Attack", "Envelope"},
    {ids::shapeDecay, "Decay", "Envelope"},     {ids::shapeSustain, "Sustain", "Envelope"},
    {ids::shapeRelease, "Release", "Envelope"}};
constexpr factors::Linkable shapeLinkables[] = {factors::Linkable::cutoff,    factors::Linkable::resonance,
                                                factors::Linkable::envAmount, factors::Linkable::attack,
                                                factors::Linkable::decay,     factors::Linkable::sustain,
                                                factors::Linkable::release};

juce::String formatMs(float ms)
{
    if (ms >= 1000.0f)
        return juce::String(ms / 1000.0f, 2) + " s";
    return ms < 10.0f ? juce::String(ms, 1) + " ms" : juce::String(juce::roundToInt(ms)) + " ms";
}

juce::String formatHz(float hz)
{
    if (hz >= 1000.0f)
        return juce::String(hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz";
    return juce::String(juce::roundToInt(hz)) + " Hz";
}

void paintCard(juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour = colours::card)
{
    g.setColour(colour);
    g.fillRoundedRectangle(area.toFloat(), 14.0f);
    g.setColour(colours::text.withAlpha(0.06f));
    g.drawRoundedRectangle(area.toFloat().reduced(0.5f), 14.0f, 1.0f);
}

void paintSectionTitle(juce::Graphics& g, const juce::String& title, juce::Rectangle<int> area)
{
    g.setColour(colours::title);
    g.setFont(uiFont(10.5f, true).withExtraKerningFactor(0.12f));
    g.drawText(title, area, juce::Justification::centredLeft);
}

// Magnitude of the analog prototype of each filter type at frequency / cutoff,
// using the same resonance mapping as the engine (dsp/Filters.h).
float responseDb(choices::FilterType type, float ratio, float resonance)
{
    using Complex = std::complex<float>;
    const Complex s(0.0f, ratio);
    Complex h;
    switch (type)
    {
    case choices::FilterType::ladder24:
    {
        const float k = resonance * 3.95f;
        h = (1.0f + 0.3f * k) / (std::pow(1.0f + s, 4.0f) + k);
        break;
    }
    case choices::FilterType::diode18:
    {
        const float k = resonance * 7.2f;
        h = (1.0f + 0.15f * k) / (std::pow(1.0f + s, 3.0f) + k);
        break;
    }
    case choices::FilterType::svfLowPass:
    case choices::FilterType::svfBandPass:
    case choices::FilterType::svfHighPass:
    {
        const float q = 0.707f + resonance * resonance * 12.0f;
        const Complex denominator = s * s + s / q + 1.0f;
        if (type == choices::FilterType::svfLowPass)
            h = 1.0f / denominator;
        else if (type == choices::FilterType::svfBandPass)
            h = (s / q) / denominator;
        else
            h = (s * s) / denominator;
        break;
    }
    }
    return juce::Decibels::gainToDecibels(std::abs(h), -96.0f);
}

const char* shortFilterName(choices::FilterType type)
{
    switch (type)
    {
    case choices::FilterType::ladder24:
        return "LP 24";
    case choices::FilterType::diode18:
        return "LP 18";
    case choices::FilterType::svfLowPass:
        return "SVF LP";
    case choices::FilterType::svfBandPass:
        return "SVF BP";
    case choices::FilterType::svfHighPass:
        return "SVF HP";
    }
    return "";
}

} // namespace

// ---------------------------------------------------------------------------------------------
// FactorFader

FactorFader::FactorFader(juce::AudioProcessorValueTreeState& parameters, int factorIndex)
    : index(factorIndex)
    , attachment(parameters, ids::factor[factorIndex], fader)
{
    neverTakeFocus(*this);
    fader.setScrollWheelEnabled(false);
    fader.setDoubleClickReturnValue(true, 50.0);
    neverTakeFocus(fader);
    addAndMakeVisible(fader);
}

void FactorFader::refresh(const Frame& frame)
{
    const auto& info = factors::infoFor(frame.inputs.element)[static_cast<size_t>(index)];

    int moves = 0;
    int linked = 0;
    for (const auto linkable : shapeLinkables)
        if ((factors::driversOf(frame.inputs.element, linkable) & (1u << index)) != 0)
        {
            ++moves;
            linked += frame.linked[static_cast<size_t>(linkable)] ? 1 : 0;
        }

    const auto newFooter =
        moves == 0 ? juce::String("no Shape\ncontrols")
                   : "moves " + juce::String(moves) + " Shape\n" + juce::String(linked) + " linked";
    const auto newValue = juce::String(juce::roundToInt(fader.getValue()));
    if (newFooter != footer || newValue != valueText || name != info.name)
    {
        name = info.name;
        caption = info.caption;
        footer = newFooter;
        valueText = newValue;
        repaint();
    }
}

void FactorFader::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    g.setColour(colours::factorCards[index]);
    g.fillRoundedRectangle(bounds.toFloat(), 14.0f);

    auto area = bounds.reduced(12, 10);
    auto top = area.removeFromTop(24);
    g.setColour(colours::text);
    g.setFont(uiFont(14.0f, true));
    g.drawText(name, top, juce::Justification::centredLeft);
    g.setFont(numberFont(18.0f, true));
    g.drawText(valueText, top, juce::Justification::centredRight);

    auto bottom = area.removeFromBottom(64);
    g.setFont(uiFont(12.5f, true));
    g.drawFittedText(caption, bottom.removeFromTop(32), juce::Justification::centred, 2, 1.0f);
    g.setColour(colours::text.withAlpha(0.7f));
    g.setFont(numberFont(9.5f));
    g.drawFittedText(footer, bottom, juce::Justification::centredTop, 2, 1.0f);
}

void FactorFader::resized()
{
    auto area = getLocalBounds().reduced(10, 10);
    area.removeFromTop(30);
    area.removeFromBottom(68);
    fader.setBounds(area);
}

// ---------------------------------------------------------------------------------------------
// ShapeGraphs

void ShapeGraphs::refresh(const Frame& frame)
{
    const auto& s = frame.effective;
    if (s.filterType == filterType && std::abs(s.cutoffHz - cutoffHz) < 0.5f &&
        std::abs(s.resonance - resonance) < 1.0e-3f && std::abs(s.ampAttackMs - attackMs) < 0.05f &&
        std::abs(s.ampDecayMs - decayMs) < 0.5f && std::abs(s.ampSustain - sustain) < 1.0e-3f &&
        std::abs(s.ampReleaseMs - releaseMs) < 0.5f)
        return;

    filterType = s.filterType;
    cutoffHz = s.cutoffHz;
    resonance = s.resonance;
    attackMs = s.ampAttackMs;
    decayMs = s.ampDecayMs;
    sustain = s.ampSustain;
    releaseMs = s.ampReleaseMs;
    repaint();
}

void ShapeGraphs::paint(juce::Graphics& g)
{
    paintCard(g, getLocalBounds());
    auto area = getLocalBounds().reduced(14, 10);
    const int half = (area.getHeight() - 8) / 2;
    paintFilter(g, area.removeFromTop(half + 18));
    area.removeFromTop(8);
    paintEnvelope(g, area);
}

void ShapeGraphs::paintFilter(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto header = area.removeFromTop(22);
    paintSectionTitle(g, "FILTER", header);
    g.setColour(colours::quiet);
    g.setFont(numberFont(10.5f));
    g.drawText(juce::String(shortFilterName(filterType)) + separator() + formatHz(cutoffHz) + separator() +
                   "Res " + juce::String(juce::roundToInt(resonance * 100.0f)) + "%",
               header, juce::Justification::centredRight);

    const auto plot = area.toFloat();
    g.setColour(colours::cardInset);
    g.fillRoundedRectangle(plot, 8.0f);

    constexpr float minHz = 20.0f, maxHz = 20000.0f, topDb = 24.0f, bottomDb = -48.0f;
    auto xFor = [&](float hz)
    { return plot.getX() + plot.getWidth() * std::log(hz / minHz) / std::log(maxHz / minHz); };
    auto yFor = [&](float db) {
        return plot.getY() +
               plot.getHeight() * (topDb - juce::jlimit(bottomDb, topDb, db)) / (topDb - bottomDb);
    };

    // Grid: 0 dB and every decade.
    g.setColour(colours::text.withAlpha(0.07f));
    g.drawHorizontalLine(juce::roundToInt(yFor(0.0f)), plot.getX(), plot.getRight());
    for (float hz : {100.0f, 1000.0f, 10000.0f})
        g.drawVerticalLine(juce::roundToInt(xFor(hz)), plot.getY(), plot.getBottom());

    juce::Path curve;
    constexpr int points = 160;
    for (int i = 0; i <= points; ++i)
    {
        const float hz = minHz * std::pow(maxHz / minHz, static_cast<float>(i) / points);
        const auto point =
            juce::Point<float>(xFor(hz), yFor(responseDb(filterType, hz / cutoffHz, resonance)));
        if (i == 0)
            curve.startNewSubPath(point);
        else
            curve.lineTo(point);
    }
    auto fill = curve;
    fill.lineTo(plot.getRight(), plot.getBottom());
    fill.lineTo(plot.getX(), plot.getBottom());
    fill.closeSubPath();

    g.saveState();
    g.reduceClipRegion(plot.toNearestInt());
    g.setColour(colours::filter.withAlpha(0.45f));
    g.fillPath(fill);
    g.setColour(colours::title);
    g.strokePath(curve, juce::PathStrokeType(2.0f));

    const float cutoffX = xFor(juce::jlimit(minHz, maxHz, cutoffHz));
    juce::Path marker;
    marker.startNewSubPath(cutoffX, plot.getY());
    marker.lineTo(cutoffX, plot.getBottom());
    const float dashes[] = {3.0f, 3.0f};
    juce::PathStrokeType(1.0f).createDashedStroke(marker, marker, dashes, 2);
    g.setColour(colours::text.withAlpha(0.6f));
    g.fillPath(marker);
    g.restoreState();

    g.setColour(colours::quiet);
    g.setFont(numberFont(9.0f));
    const auto labels = plot.toNearestInt().reduced(6, 3).removeFromBottom(12);
    g.drawText("20 Hz", labels, juce::Justification::centredLeft);
    g.drawText("20 kHz", labels, juce::Justification::centredRight);
}

void ShapeGraphs::paintEnvelope(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto header = area.removeFromTop(22);
    paintSectionTitle(g, "AMP ENVELOPE", header);
    g.setColour(colours::quiet);
    g.setFont(numberFont(10.5f));
    g.drawText("A " + formatMs(attackMs) + separator() + "D " + formatMs(decayMs) + separator() + "S " +
                   juce::String(juce::roundToInt(sustain * 100.0f)) + "%" + separator() + "R " +
                   formatMs(releaseMs),
               header, juce::Justification::centredRight);

    const auto plot = area.toFloat();
    g.setColour(colours::cardInset);
    g.fillRoundedRectangle(plot, 8.0f);

    // Time is square-root scaled so a 2 ms click and a 2 s tail both read well;
    // the sustain hold takes a fixed share.
    const auto inner = plot.reduced(8.0f, 10.0f);
    const float a = std::sqrt(juce::jmax(0.1f, attackMs));
    const float d = std::sqrt(juce::jmax(0.1f, decayMs));
    const float r = std::sqrt(juce::jmax(0.1f, releaseMs));
    const float scale = inner.getWidth() * 0.72f / (a + d + r);
    const float hold = inner.getWidth() * 0.28f;
    auto yFor = [&](float level) { return inner.getBottom() - level * inner.getHeight(); };

    juce::Path curve;
    curve.startNewSubPath(inner.getX(), inner.getBottom());
    float x = inner.getX();
    constexpr int steps = 32;
    for (int i = 1; i <= steps; ++i) // attack: fast rise that eases into the peak
    {
        const float t = static_cast<float>(i) / steps;
        curve.lineTo(x + a * scale * t, yFor(1.0f - std::pow(1.0f - t, 2.0f)));
    }
    x += a * scale;
    for (int i = 1; i <= steps; ++i) // decay: exponential towards sustain
    {
        const float t = static_cast<float>(i) / steps;
        const float level = sustain + (1.0f - sustain) * (std::exp(-4.0f * t) - std::exp(-4.0f) * t);
        curve.lineTo(x + d * scale * t, yFor(level));
    }
    x += d * scale;
    curve.lineTo(x + hold, yFor(sustain));
    x += hold;
    for (int i = 1; i <= steps; ++i) // release: exponential to silence
    {
        const float t = static_cast<float>(i) / steps;
        curve.lineTo(x + r * scale * t, yFor(sustain * (std::exp(-4.0f * t) - std::exp(-4.0f) * t)));
    }

    auto fill = curve;
    fill.lineTo(inner.getRight(), inner.getBottom());
    fill.closeSubPath();
    g.setColour(colours::oscillators.withAlpha(0.55f));
    g.fillPath(fill);
    g.setColour(colours::text);
    g.strokePath(curve, juce::PathStrokeType(1.8f));
}

// ---------------------------------------------------------------------------------------------
// PerformView

PerformView::PerformView(juce::AudioProcessorValueTreeState& parameters)
{
    neverTakeFocus(*this);
    for (int i = 0; i < factors::numFactors; ++i)
    {
        faders.push_back(std::make_unique<FactorFader>(parameters, i));
        addAndMakeVisible(*faders.back());
    }
    addAndMakeVisible(graphs);
    for (const auto& spec : shapeSpecs)
    {
        shapeKnobs.push_back(
            std::make_unique<Knob>(parameters, spec.id, spec.name, Knob::Style::shape, spec.category));
        addAndMakeVisible(*shapeKnobs.back());
    }

    reattachAll.setTooltip("Hand every Shape knob back to the Factors");
    reattachAll.onClick = [this]
    {
        for (auto& knob : shapeKnobs)
            knob->binding().relink();
    };
    reattachAll.setColour(juce::TextButton::buttonColourId, colours::card);
    reattachAll.setColour(juce::TextButton::textColourOffId, colours::title);
    addAndMakeVisible(reattachAll);
    setMouseCursor(juce::MouseCursor::NormalCursor);
    neverTakeFocusDeep(*this);
}

void PerformView::refresh(const Frame& frame, bool animate)
{
    for (auto& fader : faders)
        fader->refresh(frame);
    graphs.refresh(frame);
    bool anyTakenOver = false;
    for (auto& knob : shapeKnobs)
    {
        knob->refresh(frame, animate);
        anyTakenOver = anyTakenOver || !knob->binding().isLinked();
    }
    reattachAll.setEnabled(anyTakenOver);
}

void PerformView::paint(juce::Graphics& g)
{
    paintCard(g, shapeArea);
    auto header = shapeArea.reduced(16, 0).removeFromTop(40);
    paintSectionTitle(g, "SHAPE", header.removeFromLeft(56));
    g.setColour(colours::quiet);
    g.setFont(uiFont(11.5f));
    g.drawText("Ring colour shows which Factor drives each knob. Turn one to take it over; tap its link to "
               "hand it back.",
               header.withTrimmedRight(110), juce::Justification::centredLeft);

    paintCard(g, advancedArea);
    auto advanced = advancedArea.reduced(16, 0);
    g.setColour(colours::title);
    g.setFont(uiFont(10.0f));
    g.drawText(juce::String::fromUTF8("\xe2\x96\xb8"), advanced.removeFromLeft(16),
               juce::Justification::centredLeft);
    paintSectionTitle(g, "ADVANCED", advanced.removeFromLeft(86));
    g.setColour(colours::quiet);
    g.setFont(uiFont(11.5f));
    g.drawText("the full synth: oscillators, filter, envelopes, LFOs, effects", advanced,
               juce::Justification::centredLeft);

    auto link = advanced.removeFromRight(124);
    g.setColour(colours::title);
    g.setFont(uiFont(12.0f, true));
    g.drawText(juce::String::fromUTF8("Open full synth \xe2\x86\x92"), link,
               juce::Justification::centredRight);
    const juce::Colour swatches[] = {colours::lfos, colours::oscillators, colours::filter, colours::envelopes,
                                     colours::effects};
    auto swatchArea = advanced.removeFromRight(80).withSizeKeepingCentre(70, 10);
    for (const auto& swatch : swatches)
    {
        g.setColour(swatch);
        g.fillRoundedRectangle(swatchArea.removeFromLeft(10).toFloat(), 2.0f);
        swatchArea.removeFromLeft(5);
    }
}

void PerformView::resized()
{
    auto area = getLocalBounds();
    const int spare = area.getHeight() - (shapeRowHeight + advancedRowHeight + gap * 2);
    auto top = area.removeFromTop(juce::jmax(factorRowHeight, spare));
    area.removeFromTop(gap);
    shapeArea = area.removeFromTop(shapeRowHeight);
    area.removeFromTop(gap);
    advancedArea = area.removeFromTop(advancedRowHeight);

    const int faderWidth = 122;
    factorArea = top.removeFromLeft(faderWidth * factors::numFactors + gap * (factors::numFactors - 1));
    top.removeFromLeft(gap);
    graphArea = top;
    graphs.setBounds(graphArea);

    auto faderArea = factorArea;
    for (auto& fader : faders)
    {
        fader->setBounds(faderArea.removeFromLeft(faderWidth));
        faderArea.removeFromLeft(gap);
    }

    auto shape = shapeArea.reduced(12, 0);
    reattachAll.setBounds(shape.removeFromTop(40).removeFromRight(100).withSizeKeepingCentre(100, 26));
    shape.removeFromBottom(12);
    constexpr int knobGap = 8;
    const int count = static_cast<int>(shapeKnobs.size());
    const int knobWidth = (shape.getWidth() - knobGap * (count - 1)) / count;
    for (auto& knob : shapeKnobs)
    {
        knob->setBounds(shape.removeFromLeft(knobWidth));
        shape.removeFromLeft(knobGap);
    }
}

void PerformView::mouseUp(const juce::MouseEvent& e)
{
    if (advancedArea.contains(e.getPosition()) && onOpenSynth)
        onOpenSynth();
}

} // namespace elementary::ui
