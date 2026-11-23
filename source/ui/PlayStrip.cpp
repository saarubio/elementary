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

PlayStrip::PlayStrip(juce::AudioProcessorValueTreeState& parameters)
    : pattern(*parameters.getParameter(ids::playPattern))
    , octavesParameter(*parameters.getParameter(ids::arpOctaves))
    , latchAttachment(parameters, ids::playLatch, latch)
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

    latch.setClickingTogglesState(true);
    latch.setColour(juce::TextButton::buttonOnColourId, colours::paper);
    latch.setColour(juce::TextButton::textColourOnId, colours::ink);
    giveLed(latch);
    latch.setTooltip(
        "Keep playing after you let go of the keys. The next key you press starts a new pattern");
    addAndMakeVisible(latch);

    const char* sliderIds[] = {ids::playLength, ids::playSwing, ids::duckAmount};
    const char* sliderNames[] = {"Length", "Swing", "Duck"};
    for (size_t i = 0; i < sliders.size(); ++i)
    {
        sliders[i] = std::make_unique<LabelledSlider>(parameters, sliderIds[i], sliderNames[i]);
        addAndMakeVisible(*sliders[i]);
    }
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
        frame.effective.element != element)
    {
        current = newPattern;
        playStep = newStep;
        genre = frame.effective.genre;
        element = frame.effective.element;
        repaint();
    }
    for (auto& slider : sliders)
        slider->refresh();
}

juce::String PlayStrip::patternName(choices::PlayPattern p, bool withDescription) const
{
    if (p == choices::PlayPattern::off)
        return {};
    const bool plain = p == choices::PlayPattern::arpPlain;
    const char* name = isSeq(p) ? patterns::seqPattern(element, genre, indexOf(p)).name
                       : plain  ? patterns::plainArp.name
                                : patterns::arpPattern(element, genre, indexOf(p)).name;
    const char* description = isSeq(p) ? patterns::seqPattern(element, genre, indexOf(p)).description
                              : plain  ? patterns::plainArp.description
                                       : patterns::arpPattern(element, genre, indexOf(p)).description;
    return withDescription ? juce::String(name) + ": " + description : juce::String(name);
}

juce::String PlayStrip::getTooltip()
{
    const auto mouse = getMouseXYRelative();
    if (previewArea.contains(mouse))
        return current == choices::PlayPattern::off ? "Pick a pattern, then hold a key"
                                                    : patternName(current, true);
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
    const float slot = inner.getWidth() / patterns::numSteps;

    for (int step = 0; step < patterns::numSteps; ++step)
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
            const auto& s = patterns::seqPattern(element, genre, index).steps[static_cast<size_t>(step)];
            on = s.on;
            accent = s.accent;
        }

        auto bar = juce::Rectangle<float>(inner.getX() + step * slot + 1.5f, inner.getY(), slot - 3.0f,
                                          inner.getHeight());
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
    paintSwitches(g, arpSwitches, static_cast<int>(choices::PlayPattern::arpA), 4);
    paintPreview(g, previewArea);
    drawPanelLabel(g, "Oct", octaveLabel, juce::Justification::centredLeft, 11.0f);

    auto label = grooveBay.reduced(20, 0).withWidth(52);
    drawPanelLabel(g, "Gate", label.withTrimmedBottom(label.getHeight() / 2), juce::Justification::bottomLeft,
                   11.0f);
    drawPanelLabel(g, "Duck", label.withTrimmedTop(label.getHeight() / 2), juce::Justification::topLeft,
                   11.0f);
}

void PlayStrip::resized()
{
    auto area = getLocalBounds();
    seqBay = area.removeFromLeft(area.getWidth() * 30 / 100);
    area.removeFromLeft(sizes::rule);
    arpBay = area.removeFromLeft(area.getWidth() * 63 / 100);
    area.removeFromLeft(sizes::rule);
    grooveBay = area;

    const int groupWidth = 3 * switchWidth - 2 * sizes::rule;
    auto seq = seqBay.reduced(24, 0);
    seq.removeFromLeft(48);
    seqSwitches = seq.removeFromLeft(groupWidth);
    seq.removeFromLeft(18);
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

    auto groove = grooveBay.reduced(20, 0);
    groove.removeFromLeft(56);
    const int each = groove.getWidth() / static_cast<int>(sliders.size());
    for (auto& slider : sliders)
        slider->setBounds(groove.removeFromLeft(each).withSizeKeepingCentre(each - 16, 40));
}

void PlayStrip::mouseUp(const juce::MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
    {
        for (const auto& [group, first] : {std::pair{seqSwitches, choices::PlayPattern::seqA},
                                           std::pair{arpSwitches, choices::PlayPattern::arpA}})
        {
            if ((i == 3 && first == choices::PlayPattern::seqA) ||
                !switchBounds(group, i).contains(e.getPosition()))
                continue;
            const int chosen =
                i == 3 ? static_cast<int>(choices::PlayPattern::arpPlain) : static_cast<int>(first) + i;
            // The lit switch again turns the pattern off.
            setAsGesture(pattern, chosen == static_cast<int>(current) ? 0.0f : static_cast<float>(chosen));
            return;
        }
    }
}

} // namespace elementary::ui
