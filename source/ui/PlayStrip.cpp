#include "ui/PlayStrip.h"

#include "core/ParameterIds.h"
#include "core/Patterns.h"

namespace elementary::ui
{
namespace
{

constexpr int switchWidth = 44;
constexpr int plainWidth = 66; // the fourth ARP switch says PLAIN
constexpr int switchHeight = 46;

bool isSeq(choices::PlayPattern p) noexcept
{
    return p == choices::PlayPattern::seqA || p == choices::PlayPattern::seqB ||
           p == choices::PlayPattern::seqC;
}

bool isArp(choices::PlayPattern p) noexcept
{
    return p == choices::PlayPattern::arpA || p == choices::PlayPattern::arpB ||
           p == choices::PlayPattern::arpC || p == choices::PlayPattern::arpPlain;
}

int indexOf(choices::PlayPattern p) noexcept
{
    const int value = static_cast<int>(p);
    return value == 0 ? 0 : (value - 1) % 3;
}

juce::Rectangle<int> switchBounds(juce::Rectangle<int> group, int index)
{
    return {group.getX() + index * (switchWidth - sizes::rule), group.getCentreY() - switchHeight / 2,
            index == 3 ? plainWidth : switchWidth, switchHeight};
}

} // namespace

PlayStrip::PlayStrip(juce::AudioProcessorValueTreeState& parameters, const patterns::PatternBank& patternBank)
    : pattern(*parameters.getParameter(ids::playPattern))
    , bank(patternBank)
    , octavesParameter(*parameters.getParameter(ids::arpOctaves))
    , latchAttachment(parameters, ids::playLatch, latch)
    , rollAttachment(parameters, ids::playRoll, rollSwitch)
{
    neverTakeFocus(*this);

    for (size_t i = 0; i < octaves.size(); ++i)
    {
        auto& button = octaves[i];
        button.setButtonText(juce::String(static_cast<int>(i) + 1));
        button.setTooltip("ARP octave range: after each pass the ARP climbs an octave, up to " +
                          juce::String(static_cast<int>(i) + 1));
        button.onClick = [this, i] { setAsGesture(octavesParameter, static_cast<float>(i)); };
        addAndMakeVisible(button);
    }

    latch.setTooltip(
        "Keep playing after you let go of the keys. The next key you press starts a new pattern");
    addAndMakeVisible(latch);
    transport.setTooltip(
        "Play / Stop the pattern. Play after a stop starts it again from the keys it played from "
        "(each element remembers its own)");
    transport.onClick = [this]
    {
        if (onPlayStop)
            onPlayStop(!transport.playing);
    };
    addAndMakeVisible(transport);
    rollSwitch.setTooltip(
        "Roll: the three bass notes after each beat rise (95 / 108 / 120), the rolling push");
    addChildComponent(rollSwitch);

    const char* sliderIds[] = {ids::playLength, ids::playSwing, ids::duckAmount, ids::duckOffset};
    const char* sliderNames[] = {"Length", "Swing", "Duck", "Nudge"};
    for (size_t i = 0; i < sliders.size(); ++i)
    {
        sliders[i] = std::make_unique<LabelledSlider>(parameters, sliderIds[i], sliderNames[i],
                                                      sliderIds[i] == ids::duckOffset);
        addAndMakeVisible(*sliders[i]);
    }
    sliders[3]->setTooltip("Nudges the duck later (+) or earlier (-) than the beat, to sit with your kick");
    neverTakeFocusDeep(*this);
}

void PlayStrip::refresh(const Frame& frame)
{
    const auto newPattern = frame.effective.play.pattern;
    const int newStep = isSeq(newPattern) || isArp(newPattern) ? frame.playStep : -1;
    if (frame.effective.play.arpOctaves != octaveRange)
    {
        octaveRange = frame.effective.play.arpOctaves;
        for (size_t i = 0; i < octaves.size(); ++i)
            octaves[i].setToggleState(static_cast<int>(i) + 1 == octaveRange, juce::dontSendNotification);
    }
    if (newPattern != current || newStep != playStep || frame.effective.genre != genre ||
        frame.effective.element != element || bank.revision() != bankRevision)
    {
        bankRevision = bank.revision();
        current = newPattern;
        playStep = newStep;
        genre = frame.effective.genre;
        element = frame.effective.element;
        repaint();
    }
    for (auto& slider : sliders)
        slider->refresh();
    if (transport.playing != frame.patternRunning)
    {
        transport.playing = frame.patternRunning;
        transport.setTooltip(transport.playing ? "Stop the pattern (Play starts it again from the same keys)"
                                               : "Play the pattern again, from the keys it last played from");
        transport.repaint();
    }
    const bool kickNow = element == choices::Element::bassline || element == choices::Element::acid;
    if (kickNow != kickShown)
    {
        kickShown = kickNow;
        rollSwitch.setVisible(kickShown);
        resized();
    }

    // v1.6: the routes on Length, as a range under its slider (read at each step).
    const auto& s = frame.effective;
    const float base = (juce::jlimit(0.05f, 1.0f, s.play.length) - 0.05f) / 0.95f;
    float low = 0.0f, high = 0.0f;
    bool modulated = false;
    for (const auto& route : s.routes)
    {
        if (!route.isActive() || route.destination != modulation::destination::playLength)
            continue;
        const auto& modulator = s.modulators[static_cast<size_t>(route.source - 1)];
        if (modulator.type == modulation::Type::envelope)
            continue;
        const bool oneWay = modulator.type != modulation::Type::lfo || modulator.lfo.unipolar;
        low += juce::jmin(0.0f, route.depth, oneWay ? 0.0f : -route.depth);
        high += juce::jmax(0.0f, route.depth, oneWay ? 0.0f : -route.depth);
        modulated = true;
    }
    if (modulated)
        sliders[0]->setModulation(juce::jlimit(0.0f, 1.0f, base + low),
                                  juce::jlimit(0.0f, 1.0f, base + high));
    else
        sliders[0]->setModulation(1.0f, 0.0f);
}

juce::String PlayStrip::patternName(choices::PlayPattern p, bool withDescription) const
{
    if (p == choices::PlayPattern::off)
        return {};
    const bool plain = p == choices::PlayPattern::arpPlain;
    juce::String name = isSeq(p) ? patterns::seqPattern(element, genre, indexOf(p)).name
                        : plain  ? patterns::plainArp.name
                                 : patterns::arpPattern(element, genre, indexOf(p)).name;
    if (isSeq(p) && bank.isEdited(static_cast<int>(element), static_cast<int>(genre), indexOf(p)))
        name << " (edited)";
    const char* description = isSeq(p) ? patterns::seqPattern(element, genre, indexOf(p)).description
                              : plain  ? patterns::plainArp.description
                                       : patterns::arpPattern(element, genre, indexOf(p)).description;
    return withDescription ? name + ": " + description : name;
}

juce::String PlayStrip::getTooltip()
{
    const auto mouse = getMouseXYRelative();
    if (previewArea.contains(mouse))
        return (current == choices::PlayPattern::off ? juce::String("Pick a pattern, then hold a key")
                                                     : patternName(current, true)) +
               ". Click to edit the SEQ patterns";
    for (int i = 0; i < 4; ++i)
    {
        if (i < 3 && switchBounds(seqSwitches, i).contains(mouse))
            return patternName(
                static_cast<choices::PlayPattern>(static_cast<int>(choices::PlayPattern::seqA) + i), true);
        if (switchBounds(arpSwitches, i).contains(mouse))
            return patternName(
                i == 3 ? choices::PlayPattern::arpPlain
                       : static_cast<choices::PlayPattern>(static_cast<int>(choices::PlayPattern::arpA) + i),
                true);
    }
    return {};
}

void PlayStrip::paintSwitches(juce::Graphics& g, juce::Rectangle<int> area, int firstPattern, int count) const
{
    const char* letters[] = {"A", "B", "C", "PLAIN"};
    for (int i = 0; i < count; ++i)
    {
        const auto bounds = switchBounds(area, i).toFloat();
        const auto target = i == 3 ? static_cast<int>(choices::PlayPattern::arpPlain) : firstPattern + i;
        const bool on = static_cast<int>(current) == target;
        g.setColour(on ? colours::ink : colours::paper);
        g.fillRect(bounds);
        drawFrame(g, bounds);
        drawLed(g,
                juce::Rectangle<float>(8.0f, 8.0f).withCentre({bounds.getCentreX(), bounds.getY() + 11.0f}),
                on);
        if (firstPattern == static_cast<int>(choices::PlayPattern::seqA) &&
            bank.isEdited(static_cast<int>(element), static_cast<int>(genre), i))
        {
            // Edited: an orange corner, top right.
            juce::Path corner;
            corner.addTriangle(bounds.getRight() - 12.0f, bounds.getY() + 2.0f, bounds.getRight() - 2.0f,
                               bounds.getY() + 2.0f, bounds.getRight() - 2.0f, bounds.getY() + 12.0f);
            g.setColour(colours::ledOn);
            g.fillPath(corner);
        }
        g.setColour(on ? colours::panel : colours::ink);
        g.setFont(i == 3 ? labelFont(11.0f) : font(14.0f, true));
        g.drawText(letters[i], bounds.withTrimmedTop(16.0f), juce::Justification::centred);
    }
}

void PlayStrip::paintPreview(juce::Graphics& g, juce::Rectangle<int> area) const
{
    drawLcd(g, area.toFloat());
    const auto inner = area.toFloat().reduced(10.0f, 8.0f);

    // The pattern in use, or SEQ A faintly when none is.
    const bool showArp = isArp(current);
    const auto& arp = current == choices::PlayPattern::arpPlain
                          ? patterns::plainArp
                          : patterns::arpPattern(element, genre, indexOf(current));
    const bool live = current != choices::PlayPattern::off;
    const int index = live ? indexOf(current) : 0;
    // rc.8: a SEQ pattern can have 32 steps.
    const int count =
        showArp ? patterns::numSteps : bank.length(static_cast<int>(element), static_cast<int>(genre), index);
    const float slot = inner.getWidth() / static_cast<float>(count);

    for (int step = 0; step < count; ++step)
    {
        bool on = false;
        bool accent = false;
        if (showArp)
        {
            const auto& s = arp.steps[static_cast<size_t>(step)];
            on = s.on;
            accent = s.accent;
        }
        else
        {
            const auto s = bank.step(static_cast<int>(element), static_cast<int>(genre), index, step);
            on = s.on;
            accent = s.accent;
        }

        const float gap = count > patterns::numSteps ? 0.75f : 1.5f;
        auto bar = juce::Rectangle<float>(inner.getX() + static_cast<float>(step) * slot + gap, inner.getY(),
                                          slot - 2.0f * gap, inner.getHeight());
        const bool playing = step == playStep;
        g.setColour((playing ? colours::ledOn.darker(0.3f) : colours::lcdInk).withAlpha(live ? 1.0f : 0.3f));
        if (!on)
            g.fillRect(bar.withSizeKeepingCentre(bar.getWidth(), 3.0f));
        else if (accent)
            g.fillRect(bar);
        else
            g.fillRect(bar.withSizeKeepingCentre(bar.getWidth(), bar.getHeight() * 0.72f));
    }
}

void PlayStrip::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    g.setColour(colours::ink);
    g.fillRect(seqBay.getRight(), 0, sizes::rule, getHeight());
    g.fillRect(arpBay.getRight(), 0, sizes::rule, getHeight());

    drawPanelLabel(g, "Seq", seqBay.reduced(24, 0).withWidth(46), juce::Justification::centredLeft, 12.0f);
    drawPanelLabel(g, "Arp", arpBay.reduced(24, 0).withWidth(46), juce::Justification::centredLeft, 12.0f);
    paintSwitches(g, seqSwitches, static_cast<int>(choices::PlayPattern::seqA), 3);
    if (element == choices::Element::kick) // rc.3: no ARP on the Kick
        g.beginTransparencyLayer(0.3f);
    paintSwitches(g, arpSwitches, static_cast<int>(choices::PlayPattern::arpA), 4);
    if (element == choices::Element::kick)
        g.endTransparencyLayer();
    paintPreview(g, previewArea);
    drawPanelLabel(g, "Oct", octaveLabel, juce::Justification::centredLeft, 11.0f);
}

void PlayStrip::resized()
{
    auto area = getLocalBounds();
    seqBay = area.removeFromLeft(area.getWidth() * 27 / 100); // rc.11: room for PLAY / STOP
    area.removeFromLeft(sizes::rule);
    arpBay = area.removeFromLeft(530); // what the switches, Latch and Oct need
    area.removeFromLeft(sizes::rule);
    grooveBay = area;

    const int groupWidth = 3 * switchWidth - 2 * sizes::rule;
    auto seq = seqBay.reduced(24, 0);
    seq.removeFromLeft(48);
    seqSwitches = seq.removeFromLeft(groupWidth);
    seq.removeFromLeft(8);
    transport.setBounds(seq.removeFromLeft(40).withSizeKeepingCentre(40, switchHeight));
    seq.removeFromLeft(8);
    previewArea = seq.withSizeKeepingCentre(seq.getWidth(), 46);

    auto arp = arpBay.reduced(24, 0);
    arp.removeFromLeft(48);
    arpSwitches = arp.removeFromLeft(groupWidth + plainWidth - sizes::rule);
    arp.removeFromLeft(12);
    latch.setBounds(arp.removeFromLeft(84).withSizeKeepingCentre(84, switchHeight));
    arp.removeFromLeft(14);
    octaveLabel = arp.removeFromLeft(34);
    auto octaveArea = arp.withSizeKeepingCentre(arp.getWidth(), 34);
    for (auto& button : octaves) // segments share their borders
    {
        button.setBounds(octaveArea.removeFromLeft(32));
        octaveArea.translate(-sizes::rule, 0);
    }

    auto groove = grooveBay.reduced(14, 0);
    if (kickShown)
    {
        rollSwitch.setBounds(groove.removeFromLeft(50).withSizeKeepingCentre(50, 46));
        groove.removeFromLeft(4);
    }
    const int each = groove.getWidth() / static_cast<int>(sliders.size());
    for (auto& slider : sliders)
        slider->setBounds(groove.removeFromLeft(each).withSizeKeepingCentre(each - 12, 40));
}

void PlayStrip::setJamMode(bool on)
{
    if (transport.isEnabled() == !on)
        return;
    transport.setEnabled(!on);
    transport.setTooltip(on ? "In Jam, untick an element in the mixer to stop it"
                            : "Play / Stop the pattern. Play after a stop starts it again from the keys it "
                              "played from (each element remembers its own)");
    transport.repaint();
}

void TransportButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    auto box = getLocalBounds().toFloat().reduced(0.5f);
    g.setOpacity(isEnabled() ? 1.0f : 0.35f);
    g.setColour(down ? colours::lcdShade : (playing ? colours::ink : colours::paper));
    g.fillRect(box);
    g.setColour(colours::ink);
    g.drawRect(box, static_cast<float>(sizes::rule));
    const auto icon = box.withSizeKeepingCentre(box.getHeight() * 0.36f, box.getHeight() * 0.36f);
    g.setColour(playing ? colours::ledOn : colours::ink.withAlpha(over ? 1.0f : 0.85f));
    if (playing && pauses)
    {
        auto bars = icon;
        g.fillRect(bars.removeFromLeft(icon.getWidth() * 0.34f));
        g.fillRect(bars.removeFromRight(icon.getWidth() * 0.34f));
    }
    else if (playing)
        g.fillRect(icon); // stop
    else
    {
        juce::Path triangle;
        triangle.addTriangle(icon.getX(), icon.getY(), icon.getX(), icon.getBottom(), icon.getRight() + 2.0f,
                             icon.getCentreY());
        g.fillPath(triangle);
    }
}

void PlayStrip::mouseUp(const juce::MouseEvent& e)
{
    if (previewArea.contains(e.getPosition()))
    {
        if (onEditPattern)
            onEditPattern(isSeq(current) ? indexOf(current) : 0);
        return;
    }
    for (int i = 0; i < 4; ++i)
    {
        for (const auto& [group, first] : {std::pair{seqSwitches, choices::PlayPattern::seqA},
                                           std::pair{arpSwitches, choices::PlayPattern::arpA}})
        {
            if ((i == 3 && first == choices::PlayPattern::seqA) ||
                !switchBounds(group, i).contains(e.getPosition()))
                continue;
            // rc.3: the Kick has SEQ patterns only (a hit per step).
            if (element == choices::Element::kick && first == choices::PlayPattern::arpA)
                return;
            const int chosen =
                i == 3 ? static_cast<int>(choices::PlayPattern::arpPlain) : static_cast<int>(first) + i;
            // The lit switch again turns the pattern off.
            setAsGesture(pattern, chosen == static_cast<int>(current) ? 0.0f : static_cast<float>(chosen));
            return;
        }
    }
}

} // namespace elementary::ui
