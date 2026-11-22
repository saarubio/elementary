#include "ui/PlayStrip.h"

#include "core/ParameterIds.h"
#include "core/Patterns.h"

namespace elementary::ui
{
namespace
{

constexpr int switchWidth = 44;
constexpr int switchHeight = 46;

bool isSeq(choices::PlayPattern p) noexcept
{
    return p == choices::PlayPattern::seqA || p == choices::PlayPattern::seqB ||
           p == choices::PlayPattern::seqC;
}

bool isArp(choices::PlayPattern p) noexcept
{
    return p == choices::PlayPattern::arpA || p == choices::PlayPattern::arpB ||
           p == choices::PlayPattern::arpC;
}

int indexOf(choices::PlayPattern p) noexcept
{
    const int value = static_cast<int>(p);
    return value == 0 ? 0 : (value - 1) % 3;
}

juce::Rectangle<int> switchBounds(juce::Rectangle<int> group, int index)
{
    return {group.getX() + index * (switchWidth - sizes::rule), group.getCentreY() - switchHeight / 2,
            switchWidth, switchHeight};
}

} // namespace

PlayStrip::PlayStrip(juce::AudioProcessorValueTreeState& parameters)
    : pattern(*parameters.getParameter(ids::playPattern))
    , latchAttachment(parameters, ids::playLatch, latch)
{
    neverTakeFocus(*this);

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

void PlayStrip::paintSwitches(juce::Graphics& g, juce::Rectangle<int> area, int firstPattern) const
{
    const char* letters[] = {"A", "B", "C"};
    for (int i = 0; i < 3; ++i)
    {
        const auto bounds = switchBounds(area, i).toFloat();
        const bool on = static_cast<int>(current) == firstPattern + i;
        g.setColour(on ? colours::ink : colours::paper);
        g.fillRect(bounds);
        drawFrame(g, bounds);
        drawLed(g,
                juce::Rectangle<float>(8.0f, 8.0f).withCentre({bounds.getCentreX(), bounds.getY() + 11.0f}),
                on);
        g.setColour(on ? colours::panel : colours::ink);
        g.setFont(font(14.0f, true));
        g.drawText(letters[i], bounds.withTrimmedTop(16.0f), juce::Justification::centred);
    }
}

void PlayStrip::paintPreview(juce::Graphics& g, juce::Rectangle<int> area) const
{
    drawLcd(g, area.toFloat());
    const auto inner = area.toFloat().reduced(10.0f, 8.0f);

    // The pattern in use, or SEQ A faintly when none is.
    const bool showArp = isArp(current);
    const bool live = current != choices::PlayPattern::off;
    const int index = live ? indexOf(current) : 0;
    const float slot = inner.getWidth() / patterns::numSteps;

    for (int step = 0; step < patterns::numSteps; ++step)
    {
        bool on = false;
        bool accent = false;
        if (showArp)
        {
            const auto& s = patterns::arpPattern(element, genre, index).steps[static_cast<size_t>(step)];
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
    paintSwitches(g, seqSwitches, static_cast<int>(choices::PlayPattern::seqA));
    paintSwitches(g, arpSwitches, static_cast<int>(choices::PlayPattern::arpA));
    paintPreview(g, previewArea);

    juce::String description = "pick a pattern,\nthen hold a key";
    if (isSeq(current))
        description = patterns::seqPattern(element, genre, indexOf(current)).name;
    else if (isArp(current))
        description = patterns::arpPattern(element, genre, indexOf(current)).name;
    g.setColour(colours::ink);
    g.setFont(font(12.0f));
    g.drawFittedText(description.toLowerCase(), descriptionArea, juce::Justification::centredLeft, 2, 1.0f);

    auto label = grooveBay.reduced(20, 0).withWidth(52);
    drawPanelLabel(g, "Gate", label.withTrimmedBottom(label.getHeight() / 2), juce::Justification::bottomLeft,
                   11.0f);
    drawPanelLabel(g, "Duck", label.withTrimmedTop(label.getHeight() / 2), juce::Justification::topLeft,
                   11.0f);
}

void PlayStrip::resized()
{
    auto area = getLocalBounds();
    seqBay = area.removeFromLeft(area.getWidth() * 35 / 100);
    area.removeFromLeft(sizes::rule);
    arpBay = area.removeFromLeft(area.getWidth() * 55 / 100);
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
    arpSwitches = arp.removeFromLeft(groupWidth);
    arp.removeFromLeft(14);
    latch.setBounds(arp.removeFromLeft(96).withSizeKeepingCentre(96, switchHeight));
    arp.removeFromLeft(14);
    descriptionArea = arp;

    auto groove = grooveBay.reduced(20, 0);
    groove.removeFromLeft(56);
    const int each = groove.getWidth() / static_cast<int>(sliders.size());
    for (auto& slider : sliders)
        slider->setBounds(groove.removeFromLeft(each).withSizeKeepingCentre(each - 16, 40));
}

void PlayStrip::mouseUp(const juce::MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
    {
        for (const auto& [group, first] : {std::pair{seqSwitches, choices::PlayPattern::seqA},
                                           std::pair{arpSwitches, choices::PlayPattern::arpA}})
        {
            if (!switchBounds(group, i).contains(e.getPosition()))
                continue;
            const int chosen = static_cast<int>(first) + i;
            // The lit switch again turns the pattern off.
            setAsGesture(pattern, chosen == static_cast<int>(current) ? 0.0f : static_cast<float>(chosen));
            return;
        }
    }
}

} // namespace elementary::ui
