#include "ui/PlayStrip.h"

#include "core/ParameterIds.h"
#include "core/Patterns.h"

namespace elementary::ui
{
namespace
{

constexpr int buttonSize = 26;
constexpr int buttonGap = 3;
constexpr int labelWidth = 34;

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

juce::Rectangle<int> buttonBounds(juce::Rectangle<int> group, int index)
{
    return {group.getX() + index * (buttonSize + buttonGap), group.getCentreY() - buttonSize / 2, buttonSize,
            buttonSize};
}

} // namespace

PlayStrip::PlayStrip(juce::AudioProcessorValueTreeState& parameters)
    : pattern(*parameters.getParameter(ids::playPattern))
    , latchAttachment(parameters, ids::playLatch, latch)
{
    neverTakeFocus(*this);

    latch.setClickingTogglesState(true);
    latch.setColour(juce::TextButton::buttonColourId, colours::cardInset);
    latch.setColour(juce::TextButton::buttonOnColourId, colours::effects);
    latch.setColour(juce::TextButton::textColourOffId, colours::quiet);
    latch.setColour(juce::TextButton::textColourOnId, colours::text);
    latch.setTooltip(
        "Keep playing after you let go of the keys. The next key you press starts a new pattern");
    addAndMakeVisible(latch);

    const char* sliderIds[] = {ids::playLength, ids::playSwing, ids::duckAmount};
    const char* sliderNames[] = {"Length", "Swing", "Duck"};
    const char* tips[] = {"Note length for SEQ and ARP", "Delays every second 16th, for shuffle",
                          "Dips the volume on every beat, like sidechaining to the kick"};
    for (size_t i = 0; i < sliders.size(); ++i)
    {
        auto& s = sliders[i];
        s.name = sliderNames[i];
        s.slider.setColour(juce::Slider::trackColourId, colours::title);
        s.slider.setColour(juce::Slider::backgroundColourId, colours::line);
        s.slider.setColour(juce::Slider::thumbColourId, colours::title);
        s.slider.setScrollWheelEnabled(false);
        s.slider.setTooltip(tips[i]);
        s.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            parameters, sliderIds[i], s.slider);
        addAndMakeVisible(s.slider);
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
    for (auto& s : sliders)
        repaint(s.labelArea);
}

void PlayStrip::paintButtons(juce::Graphics& g, juce::Rectangle<int> area, int firstPattern) const
{
    const char* letters[] = {"A", "B", "C"};
    for (int i = 0; i < 3; ++i)
    {
        const auto bounds = buttonBounds(area, i).toFloat();
        const bool on = static_cast<int>(current) == firstPattern + i;
        g.setColour(on ? colours::title : colours::cardInset);
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(on ? juce::Colours::white : colours::text);
        g.setFont(uiFont(12.0f, true));
        g.drawText(letters[i], bounds, juce::Justification::centred);
    }
}

void PlayStrip::paintPreview(juce::Graphics& g, juce::Rectangle<int> area) const
{
    // The SEQ in use, or SEQ A faintly when none is.
    const bool showArp = isArp(current);
    const bool live = current != choices::PlayPattern::off;
    const int index = live ? indexOf(current) : 0;
    const float barWidth = static_cast<float>(area.getWidth()) / patterns::numSteps;
    const auto bounds = area.toFloat();

    for (int step = 0; step < patterns::numSteps; ++step)
    {
        bool on = false;
        bool accent = false;
        bool slide = false;
        float height = 0.45f;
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
            slide = s.slide;
            height = juce::jlimit(0.25f, 1.0f, 0.45f + static_cast<float>(s.semitones) / 24.0f);
        }

        auto bar = juce::Rectangle<float>(bounds.getX() + step * barWidth + 1.0f, bounds.getY(),
                                          barWidth - 2.0f, bounds.getHeight());
        if (!on)
        {
            g.setColour(colours::text.withAlpha(0.12f));
            g.fillRoundedRectangle(bar.removeFromBottom(3.0f), 1.5f);
            continue;
        }
        auto filled = bar.removeFromBottom(bar.getHeight() * height);
        const bool playing = step == playStep;
        auto colour = playing ? colours::effects.darker(0.2f) : (accent ? colours::title : colours::text);
        g.setColour(colour.withAlpha(live ? 1.0f : 0.25f));
        g.fillRoundedRectangle(filled, 2.0f);
        if (slide) // a tie into the next step
            g.fillRect(filled.getRight() - 1.0f, filled.getY(), barWidth, 3.0f);
    }
}

void PlayStrip::paint(juce::Graphics& g)
{
    g.setColour(colours::card);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 14.0f);

    auto title = [&g](const juce::String& text, juce::Rectangle<int> group)
    {
        g.setColour(colours::title);
        g.setFont(uiFont(10.5f, true).withExtraKerningFactor(0.12f));
        g.drawText(text, group.withWidth(labelWidth).withX(group.getX() - labelWidth - 4),
                   juce::Justification::centredLeft);
    };
    title("SEQ", seqButtons);
    title("ARP", arpButtons);
    paintButtons(g, seqButtons, static_cast<int>(choices::PlayPattern::seqA));
    paintButtons(g, arpButtons, static_cast<int>(choices::PlayPattern::arpA));
    paintPreview(g, previewArea);

    juce::String name = "Pick a pattern";
    juce::String description = "then hold a key";
    if (isSeq(current))
    {
        const auto& p = patterns::seqPattern(element, genre, indexOf(current));
        name = p.name;
        description = p.description;
    }
    else if (isArp(current))
    {
        const auto& p = patterns::arpPattern(element, genre, indexOf(current));
        name = p.name;
        description = p.description;
    }
    auto text = descriptionArea;
    g.setColour(colours::text);
    g.setFont(uiFont(12.0f, true));
    g.drawText(name, text.removeFromTop(text.getHeight() / 2), juce::Justification::bottomLeft);
    g.setColour(colours::quiet);
    g.setFont(uiFont(10.5f));
    g.drawText(description, text, juce::Justification::topLeft);

    for (const auto& s : sliders)
    {
        g.setColour(colours::text);
        g.setFont(uiFont(10.5f));
        g.drawText(s.name, s.labelArea, juce::Justification::centredLeft);
        g.setFont(numberFont(10.5f, true));
        g.drawText(juce::String(juce::roundToInt(s.slider.getValue() * 100.0)) + "%", s.labelArea,
                   juce::Justification::centredRight);
    }
}

void PlayStrip::resized()
{
    auto area = getLocalBounds().reduced(16, 0);
    const int groupWidth = 3 * buttonSize + 2 * buttonGap;

    area.removeFromLeft(labelWidth + 4);
    seqButtons = area.removeFromLeft(groupWidth);
    area.removeFromLeft(12);
    previewArea = area.removeFromLeft(176).withSizeKeepingCentre(176, 32);
    area.removeFromLeft(28);

    area.removeFromLeft(labelWidth + 4);
    arpButtons = area.removeFromLeft(groupWidth);
    area.removeFromLeft(10);
    latch.setBounds(area.removeFromLeft(64).withSizeKeepingCentre(64, buttonSize));
    area.removeFromLeft(14);
    descriptionArea = area.removeFromLeft(210).reduced(0, 10);

    auto sliderArea = area.withTrimmedLeft(12);
    const int each = sliderArea.getWidth() / 3;
    for (auto& s : sliders)
    {
        auto block = sliderArea.removeFromLeft(each).reduced(8, 10);
        s.labelArea = block.removeFromTop(14);
        s.slider.setBounds(block.withSizeKeepingCentre(block.getWidth(), 20));
    }
}

void PlayStrip::mouseUp(const juce::MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
    {
        for (const auto& [group, first] : {std::pair{seqButtons, choices::PlayPattern::seqA},
                                           std::pair{arpButtons, choices::PlayPattern::arpA}})
        {
            if (!buttonBounds(group, i).contains(e.getPosition()))
                continue;
            const int chosen = static_cast<int>(first) + i;
            // The lit button again switches the pattern off.
            setAsGesture(pattern, chosen == static_cast<int>(current) ? 0.0f : static_cast<float>(chosen));
            return;
        }
    }
}

} // namespace elementary::ui
