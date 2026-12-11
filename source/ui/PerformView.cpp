#include "ui/PerformView.h"

#include "core/ParameterIds.h"
#include "dsp/Filters.h"

#include <complex>

namespace elementary::ui
{
namespace
{

constexpr int shapeRowHeight = 176;
constexpr int factorShare = 55; // percent of the width for the Factor bays

// The seven Shape knobs, always in view: the first fine-tune anyone does.
struct ShapeSpec
{
    const char* id;
    const char* name;
    const char* category;
};
constexpr ShapeSpec shapeSpecs[] = {
    {ids::shapeCutoff, "Cutoff", "VCF"},     {ids::shapeResonance, "Reso", "VCF"},
    {ids::shapeEnvAmount, "Env amt", "VCF"}, {ids::shapeAttack, "Attack", "VCA"},
    {ids::shapeDecay, "Decay", "VCA"},       {ids::shapeSustain, "Sustain", "VCA"},
    {ids::shapeRelease, "Release", "VCA"}};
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
        // (Past the point where it sings the linear model breaks down: draw it at the edge.)
        const float k = juce::jmin(3.97f, dsp::resonance::ladderFeedback(resonance));
        h = (1.0f + 0.3f * k) / (std::pow(1.0f + s, 4.0f) + k);
        break;
    }
    case choices::FilterType::diode18:
    {
        const float k = juce::jmin(7.94f, dsp::resonance::diodeFeedback(resonance));
        const Complex sd = s / dsp::resonance::diodeCutoffScale; // its poles sit below the cutoff
        h = (1.0f + 0.15f * k) / (std::pow(1.0f + sd, 3.0f) + k);
        break;
    }
    case choices::FilterType::svfLowPass:
    case choices::FilterType::svfBandPass:
    case choices::FilterType::svfHighPass:
    {
        const float q = dsp::resonance::svfQ(resonance);
        const Complex denominator = s * s + s / q + 1.0f;
        if (type == choices::FilterType::svfLowPass)
            h = 1.0f / denominator;
        else if (type == choices::FilterType::svfBandPass)
            h = (s / q) / denominator;
        else
            h = (s * s) / denominator;
        h *= dsp::resonance::svfLevel(q);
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

void FactorFader::mouseDown(const juce::MouseEvent& e)
{
    if (!showsCycle || !footerArea.contains(e.getPosition()))
        return;
    juce::PopupMenu menu;
    const int current = juce::roundToInt(cycleParameter->convertFrom0to1(cycleParameter->getValue()));
    for (int i = 0; i < choices::sweepLengthNames.size(); ++i)
        menu.addItem(i + 1, choices::sweepLengthNames[i], true, i == current);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMaximumNumColumns(1),
                       [this](int result)
                       {
                           if (result > 0)
                               setAsGesture(*cycleParameter, static_cast<float>(result - 1));
                       });
}

FactorFader::FactorFader(juce::AudioProcessorValueTreeState& parameters, int factorIndex)
    : index(factorIndex)
    , attachment(parameters, ids::factor[factorIndex], fader)
{
    neverTakeFocus(*this);
    fader.setScrollWheelEnabled(false);
    fader.setDoubleClickReturnValue(true, 50.0);
    neverTakeFocus(fader);
    addAndMakeVisible(fader);
    if (index == 2)
        cycleParameter = parameters.getParameter(ids::padSweepLength);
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

    // v1.4: a Factor that drives no Shape knob (Lead's Saws, Expression, Space) says how many
    // Synth-section knobs it moves instead.
    int elsewhere = 0;
    for (int i = 0; i < factors::numLinkables; ++i)
        if ((factors::driversOf(frame.inputs.element, factors::linkableAt(i)) & (1u << index)) != 0)
            ++elsewhere;
    showsCycle = cycleParameter != nullptr && frame.inputs.element == choices::Element::pad;
    const auto newFooter =
        showsCycle
            ? juce::String(juce::roundToInt(choices::sweepLengthBars[static_cast<size_t>(juce::jlimit(
                  0, 3, juce::roundToInt(cycleParameter->convertFrom0to1(cycleParameter->getValue()))))])) +
                  "-bar cycle" + separator() + "change"
        : moves > 0     ? juce::String(moves) + " Shape" + separator() + juce::String(linked) + " linked"
        : elsewhere > 0 ? juce::String(elsewhere) + (elsewhere == 1 ? " synth knob" : " synth knobs")
                        : juce::String("no Shape links");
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
    g.fillAll(colours::factors[index]);

    auto area = getLocalBounds().reduced(12, 14);
    auto top = area.removeFromTop(30);
    const auto tag = top.removeFromRight(46).toFloat();
    g.setColour(colours::ink);
    g.fillRect(tag);
    g.setColour(colours::panel);
    g.setFont(font(17.0f, true));
    g.drawText(valueText, tag, juce::Justification::centred);
    drawPanelLabel(g, name, top, juce::Justification::centredLeft, 11.0f);

    auto bottom = area.removeFromBottom(46);
    g.setColour(colours::ink);
    g.setFont(font(13.0f, true));
    g.drawText(caption, bottom.removeFromTop(24), juce::Justification::centred);
    footerArea = bottom;
    drawPanelLabel(g, footer, bottom, juce::Justification::centred, 9.5f);
}

void FactorFader::resized()
{
    auto area = getLocalBounds().reduced(12, 14);
    area.removeFromTop(30 + 30);
    area.removeFromBottom(46 + 30);
    fader.setBounds(area);
}

// ---------------------------------------------------------------------------------------------
// ShapeGraphs

namespace
{
constexpr float graphMinHz = 20.0f, graphMaxHz = 20000.0f, graphTopDb = 24.0f, graphBottomDb = -48.0f;
} // namespace

ShapeGraphs::ShapeGraphs(juce::AudioProcessorValueTreeState& parameters)
    : cutoff(parameters, ids::shapeCutoff)
    , resonanceBinding(parameters, ids::shapeResonance)
    , envelope(parameters, {ids::shapeAttack, ids::shapeDecay, ids::shapeSustain, ids::shapeRelease},
               colours::envelopes.darker(0.25f))
{
    neverTakeFocus(*this);
    setTooltip("Drag the filter graph: left and right for cutoff, up and down for resonance");
    addAndMakeVisible(envelope);
}

void ShapeGraphs::refresh(const Frame& frame)
{
    lastFrame = &frame;
    envelope.refresh(frame);
    if (dragging)
        return;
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

void ShapeGraphs::resized()
{
    auto area = getLocalBounds().reduced(28, 22);
    const int filterHeight = (area.getHeight() - 24) * 60 / 100;
    filterArea = area.removeFromTop(filterHeight);
    area.removeFromTop(24);
    envelopeArea = area;
    envelope.setBounds(envelopeArea.withTrimmedTop(30));
}

void ShapeGraphs::paint(juce::Graphics& g)
{
    paintFilter(g, filterArea);
    paintEnvelopeHeader(g, envelopeArea);
}

juce::Rectangle<float> ShapeGraphs::filterPlot() const
{
    return filterArea.withTrimmedTop(30).toFloat().reduced(8.0f, 10.0f);
}

juce::Point<float> ShapeGraphs::peakPoint() const
{
    const auto plot = filterPlot();
    const float x = plot.getX() + plot.getWidth() *
                                      std::log(juce::jlimit(graphMinHz, graphMaxHz, cutoffHz) / graphMinHz) /
                                      std::log(graphMaxHz / graphMinHz);
    const float db = responseDb(filterType, 1.0f, resonance);
    const float y = plot.getY() + plot.getHeight() *
                                      (graphTopDb - juce::jlimit(graphBottomDb, graphTopDb, db)) /
                                      (graphTopDb - graphBottomDb);
    return {x, y};
}

void ShapeGraphs::paintFilter(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto header = area.removeFromTop(30);
    drawPanelLabel(g, "VCF" + separator() + shortFilterName(filterType), header,
                   juce::Justification::centredLeft, 11.5f);
    drawPanelLabel(g,
                   formatHz(cutoffHz) + separator() + "Res " +
                       juce::String(juce::roundToInt(resonance * 100.0f)) + "%",
                   header, juce::Justification::centredRight, 11.5f);

    const auto frame = area.toFloat();
    drawLcd(g, frame);
    const auto plot = frame.reduced(8.0f, 10.0f);

    constexpr float minHz = graphMinHz, maxHz = graphMaxHz, topDb = graphTopDb, bottomDb = graphBottomDb;
    auto xFor = [&](float hz)
    { return plot.getX() + plot.getWidth() * std::log(hz / minHz) / std::log(maxHz / minHz); };
    auto yFor = [&](float db) {
        return plot.getY() +
               plot.getHeight() * (topDb - juce::jlimit(bottomDb, topDb, db)) / (topDb - bottomDb);
    };

    g.setColour(colours::lcdInk.withAlpha(0.12f));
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
    g.setColour(colours::lcdShade);
    g.fillPath(fill);
    g.setColour(colours::lcdInk);
    g.strokePath(curve, juce::PathStrokeType(2.5f));

    const float cutoffX = xFor(juce::jlimit(minHz, maxHz, cutoffHz));
    juce::Path marker;
    marker.startNewSubPath(cutoffX, plot.getY());
    marker.lineTo(cutoffX, plot.getBottom());
    const float dashes[] = {3.0f, 3.0f};
    juce::PathStrokeType(1.2f).createDashedStroke(marker, marker, dashes, 2);
    g.fillPath(marker);
    g.restoreState();

    // The handle at the peak: grab anywhere on the graph, it follows.
    const auto handle = juce::Rectangle<float>(10.0f, 10.0f).withCentre(peakPoint());
    g.setColour(dragging || hovering ? colours::filter.darker(0.4f) : colours::lcd);
    g.fillRect(handle);
    g.setColour(colours::lcdInk);
    g.drawRect(handle, 1.4f);

    g.setColour(colours::lcdInk.withAlpha(0.7f));
    g.setFont(font(9.5f));
    const auto labels = plot.toNearestInt().reduced(4, 2).removeFromBottom(12);
    g.drawText("20 Hz", labels, juce::Justification::centredLeft);
    g.drawText("20 kHz", labels, juce::Justification::centredRight);
}

void ShapeGraphs::paintEnvelopeHeader(juce::Graphics& g, juce::Rectangle<int> area) const
{
    auto header = area.removeFromTop(30);
    drawPanelLabel(g, "VCA" + separator() + "Envelope", header, juce::Justification::centredLeft, 11.5f);
    g.setColour(colours::ink);
    g.setFont(font(11.0f));
    g.drawText("A " + formatMs(attackMs) + separator() + "D " + formatMs(decayMs) + separator() + "S " +
                   juce::String(juce::roundToInt(sustain * 100.0f)) + "%" + separator() + "R " +
                   formatMs(releaseMs),
               header, juce::Justification::centredRight);
}

void ShapeGraphs::mouseMove(const juce::MouseEvent& e)
{
    const bool over = filterPlot().contains(e.position);
    if (over != hovering)
    {
        hovering = over;
        setMouseCursor(over ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
        repaint(filterArea);
    }
}

void ShapeGraphs::mouseExit(const juce::MouseEvent&)
{
    if (hovering)
    {
        hovering = false;
        repaint(filterArea);
    }
}

void ShapeGraphs::mouseDown(const juce::MouseEvent& e)
{
    if (lastFrame == nullptr || !filterPlot().contains(e.position))
        return;
    dragging = true;
    dragStartResonance = resonance;
    cutoff.beginEdit(*lastFrame);
    resonanceBinding.beginEdit(*lastFrame);
    mouseDrag(e);
}

void ShapeGraphs::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging)
        return;
    // Left and right: the cutoff sits under the mouse. Up and down: resonance, relative to where
    // the drag started, the whole range over the graph's height.
    const auto plot = filterPlot();
    const float along = juce::jlimit(0.0f, 1.0f, (e.position.x - plot.getX()) / plot.getWidth());
    cutoffHz = graphMinHz * std::pow(graphMaxHz / graphMinHz, along);
    resonance = juce::jlimit(0.0f, 1.0f,
                             dragStartResonance -
                                 static_cast<float>(e.getDistanceFromDragStartY()) / plot.getHeight());
    cutoff.setNormalised(cutoff.parameter().convertTo0to1(cutoffHz));
    resonanceBinding.setNormalised(resonanceBinding.parameter().convertTo0to1(resonance));
    repaint(filterArea);
}

void ShapeGraphs::mouseUp(const juce::MouseEvent&)
{
    if (!dragging)
        return;
    dragging = false;
    cutoff.endEdit();
    resonanceBinding.endEdit();
    repaint(filterArea);
}

// ---------------------------------------------------------------------------------------------
// PerformView

PerformView::PerformView(juce::AudioProcessorValueTreeState& parametersToUse)
    : graphs(parametersToUse)
    , parameters(parametersToUse)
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

    reattachAll.setButtonText("REATTACH ALL");
    reattachAll.setTooltip("Hand every Shape knob back to the Factors");
    reattachAll.onClick = [this]
    {
        for (auto& knob : shapeKnobs)
            knob->binding().relink();
    };
    addAndMakeVisible(reattachAll);

    for (auto* button : {&polyButton, &monoButton})
    {
        giveLed(*button);
        addAndMakeVisible(*button);
    }
    polyButton.setTooltip("Poly: chords and overlapping notes ring together");
    monoButton.setTooltip("Mono: one voice; the SEQ's slides connect and glide, like a 303");
    polyButton.onClick = [this] { setVoiceMode(choices::VoiceMode::poly); };
    monoButton.onClick = [this] { setVoiceMode(choices::VoiceMode::legato); };
    neverTakeFocusDeep(*this);
}

void PerformView::setVoiceMode(choices::VoiceMode mode)
{
    // Where a Factor sets the mode (Bassline's and Acid's Slide), choosing takes it over, as
    // grabbing a linked knob does: the link goes off and the choice stays.
    if (auto* link = parameters.getParameter(factors::linkIdFor(factors::Linkable::voiceMode));
        link != nullptr && link->getValue() >= 0.5f)
        setAsGesture(*link, 0.0f);
    setAsGesture(*parameters.getParameter(ids::voiceMode), static_cast<float>(mode));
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
    const bool poly = frame.effective.voiceMode == choices::VoiceMode::poly;
    polyButton.setToggleState(poly, juce::dontSendNotification);
    monoButton.setToggleState(!poly, juce::dontSendNotification);
}

void PerformView::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    g.setColour(colours::ink);
    g.fillRect(factorArea.getRight(), factorArea.getY(), sizes::rule * 2,
               factorArea.getHeight()); // bays | graphs
    g.fillRect(0, shapeArea.getY() - sizes::rule, getWidth(), sizes::rule);
    g.fillRect(0, advancedArea.getY() - sizes::rule, getWidth(), sizes::rule);

    // Shape header and the rule between the VCF and VCA knobs.
    auto header = shapeArea.reduced(28, 0).withTrimmedTop(16).removeFromTop(26);
    drawTag(g, header.removeFromLeft(78).toFloat(), "SHAPE", 11.5f);
    header.removeFromLeft(16);
    g.setColour(colours::ink);
    g.setFont(font(11.5f));
    g.drawText("Cap colour = the Factor driving it" + separator() + "black = manual" + separator() +
                   "press the square to relink",
               header.withTrimmedRight(160), juce::Justification::centredLeft);
    if (shapeKnobs.size() > 3)
    {
        const int x = (shapeKnobs[2]->getRight() + shapeKnobs[3]->getX()) / 2;
        g.fillRect(x - 1, shapeKnobs[2]->getY() - 4, sizes::rule, shapeKnobs[2]->getHeight());
    }

    auto advanced = advancedArea.reduced(28, 0);
    drawPanelLabel(g, "Advanced", advanced.removeFromLeft(110), juce::Justification::centredLeft, 11.5f);
    g.setColour(colours::ink);
    g.setFont(font(11.5f));
    g.drawText("trance gate" + separator() + "oscillators" + separator() + "filter" + separator() +
                   "envelopes" + separator() + "LFOs" + separator() + "effects",
               advanced.withTrimmedRight(320), juce::Justification::centredLeft);
    drawPanelLabel(g, advancedOpen ? "Close synth " + triangleDown() : "Open synth " + triangleRight(),
                   advanced.removeFromRight(130), juce::Justification::centredRight, 11.5f);
    auto strip = advanced.removeFromRight(140).withSizeKeepingCentre(120, 14);
    for (const auto colour :
         {colours::lfos, colours::oscillators, colours::filter, colours::envelopes, colours::effects})
    {
        g.setColour(colour);
        g.fillRect(strip.removeFromLeft(24));
    }
}

void PerformView::resized()
{
    auto area = getLocalBounds();
    advancedArea = area.removeFromBottom(advancedRowHeight);
    area.removeFromBottom(sizes::rule);
    shapeArea = area.removeFromBottom(shapeRowHeight);
    area.removeFromBottom(sizes::rule);

    factorArea = area.removeFromLeft(area.getWidth() * factorShare / 100);
    area.removeFromLeft(sizes::rule * 2);
    graphs.setBounds(area);

    auto bays = factorArea;
    const int bayWidth = bays.getWidth() / factors::numFactors;
    for (size_t i = 0; i < faders.size(); ++i)
        faders[i]->setBounds(i + 1 == faders.size() ? bays : bays.removeFromLeft(bayWidth));

    auto shape = shapeArea.reduced(28, 0);
    auto headerRow = shape.withTrimmedTop(14).removeFromTop(30);
    reattachAll.setBounds(headerRow.removeFromRight(150));
    headerRow.removeFromRight(16);
    monoButton.setBounds(headerRow.removeFromRight(76));
    polyButton.setBounds(
        headerRow.removeFromRight(76).translated(sizes::rule, 0).withWidth(76 + sizes::rule));
    shape.removeFromTop(48);
    shape.removeFromBottom(10);
    const int count = static_cast<int>(shapeKnobs.size());
    const int knobWidth = shape.getWidth() / count;
    for (auto& knob : shapeKnobs)
        knob->setBounds(shape.removeFromLeft(knobWidth));
}

void PerformView::setAdvancedOpen(bool open)
{
    if (open != advancedOpen)
    {
        advancedOpen = open;
        repaint(advancedArea);
    }
}

void PerformView::mouseUp(const juce::MouseEvent& e)
{
    if (advancedArea.contains(e.getPosition()) && onOpenSynth)
        onOpenSynth();
}

} // namespace elementary::ui
