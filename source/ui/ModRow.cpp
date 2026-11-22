#include "ui/ModRow.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{

constexpr int headerHeight = 30;
constexpr int padding = 10;

void paintModHeader(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto badge = area.removeFromLeft(34).withSizeKeepingCentre(34, 16).toFloat();
    g.setColour(colours::text);
    g.fillRoundedRectangle(badge, 4.0f);
    g.setColour(juce::Colours::white);
    g.setFont(numberFont(9.0f, true));
    g.drawText("MOD", badge, juce::Justification::centred);
    area.removeFromLeft(8);
    g.setColour(colours::text);
    g.setFont(uiFont(11.0f, true).withExtraKerningFactor(0.1f));
    g.drawText(title, area, juce::Justification::centredLeft);
}

void styleSmallButton(juce::TextButton& button, juce::Colour on)
{
    button.setColour(juce::TextButton::buttonColourId, colours::card);
    button.setColour(juce::TextButton::buttonOnColourId, on);
    button.setColour(juce::TextButton::textColourOffId, colours::text);
    button.setColour(juce::TextButton::textColourOnId,
                     on == colours::title ? juce::Colours::white : colours::text);
}

// Presets as 16 steps (repeated for 32): 2 full, 1 half, 0 off.
constexpr const char* presetNames[] = {"Classic", "Offbeat", "Stutter", "Dotted", "Random"};
constexpr std::uint8_t presetSteps[4][16] = {
    {2, 0, 2, 0, 2, 0, 2, 0, 2, 0, 2, 0, 2, 0, 2, 0}, // Classic: every other 16th
    {0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2}, // Offbeat: the second 8th of each beat
    {2, 2, 2, 0, 2, 1, 0, 2, 2, 2, 2, 0, 2, 1, 2, 0}, // Stutter: bursts with a softer echo
    {2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 1, 0}, // Dotted: dotted 8ths
};

} // namespace

// ---------------------------------------------------------------------------------------------
// TranceGatePanel

TranceGatePanel::TranceGatePanel(juce::AudioProcessorValueTreeState& parameters)
    : onAttachment(parameters, ids::gateOn, onButton)
{
    neverTakeFocus(*this);
    for (size_t i = 0; i < stepParameters.size(); ++i)
        stepParameters[i] = parameters.getParameter(ids::gateStep[i]);

    onButton.setClickingTogglesState(true);
    styleSmallButton(onButton, colours::title);
    addAndMakeVisible(onButton);

    for (size_t i = 0; i < presets.size(); ++i)
    {
        auto& button = presets[i];
        button.setButtonText(presetNames[i]);
        styleSmallButton(button, colours::oscillators);
        button.onClick = [this, i] { applyPreset(static_cast<int>(i)); };
        addAndMakeVisible(button);
    }

    rate = std::make_unique<Menu>(parameters, ids::gateRate, "Rate");
    steps = std::make_unique<Menu>(parameters, ids::gateSteps, "Steps");
    addAndMakeVisible(*rate);
    addAndMakeVisible(*steps);

    const std::pair<const char*, const char*> knobSpecs[] = {{ids::gateDepth, "Depth"},
                                                             {ids::gateAttack, "Attack"},
                                                             {ids::gateRelease, "Release"},
                                                             {ids::gateSwing, "Swing"},
                                                             {ids::gateMix, "Mix"}};
    for (const auto& [id, name] : knobSpecs)
    {
        knobs.push_back(std::make_unique<Knob>(parameters, id, name));
        addAndMakeVisible(*knobs.back());
    }
    neverTakeFocusDeep(*this);
}

void TranceGatePanel::applyPreset(int preset)
{
    juce::Random random;
    for (size_t i = 0; i < stepParameters.size(); ++i)
    {
        std::uint8_t level = 0;
        if (preset < 4)
        {
            level = presetSteps[preset][i % 16];
        }
        else // Random, leaning towards full steps so it still drives
        {
            const float roll = random.nextFloat();
            level = roll < 0.55f ? 2 : (roll < 0.75f ? 1 : 0);
        }
        setAsGesture(*stepParameters[i], static_cast<float>(level));
    }
}

void TranceGatePanel::refresh(const Frame& frame, bool animate)
{
    const auto& gate = frame.effective.gate;
    if (gate.levels != levels || gate.steps != stepCount || frame.gateStep != playing || gate.on != on)
    {
        levels = gate.levels;
        stepCount = gate.steps;
        playing = frame.gateStep;
        on = gate.on;
        repaint(stepArea);
    }
    rate->refresh(frame);
    steps->refresh(frame);
    for (auto& knob : knobs)
        knob->refresh(frame, animate);
}

juce::Rectangle<int> TranceGatePanel::stepBounds(int step) const
{
    const int gap = stepCount == 32 ? 2 : 4;
    const int width = (stepArea.getWidth() + gap) / stepCount;
    return {stepArea.getX() + step * width, stepArea.getY(), width - gap, stepArea.getHeight()};
}

void TranceGatePanel::paint(juce::Graphics& g)
{
    g.setColour(colours::card);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 14.0f);

    auto header = getLocalBounds().reduced(padding, 0).removeFromTop(headerHeight);
    paintModHeader(g, header, "TRANCE GATE");
    g.setColour(colours::quiet);
    g.setFont(uiFont(10.5f));
    g.drawText(juce::String::fromUTF8("Click a step: full \xe2\x86\x92 half \xe2\x86\x92 off"), header,
               juce::Justification::centredRight);

    for (int step = 0; step < stepCount; ++step)
    {
        auto cell = stepBounds(step).toFloat();
        g.setColour(colours::cardInset);
        g.fillRoundedRectangle(cell, 4.0f);
        const auto level = levels[static_cast<size_t>(step)];
        if (level > 0)
        {
            const auto fill = level == 2 ? cell : cell.withTrimmedTop(cell.getHeight() * 0.5f);
            g.setColour((level == 2 ? colours::title : colours::title.withAlpha(0.45f))
                            .withMultipliedAlpha(on ? 1.0f : 0.35f));
            g.fillRoundedRectangle(fill, 4.0f);
        }
        if (step == playing)
        {
            g.setColour(colours::effects.darker(0.1f));
            g.drawRoundedRectangle(cell.reduced(0.75f), 4.0f, 1.5f);
        }
        if (step % 4 == 0) // beat marks
        {
            g.setColour(colours::quiet.withAlpha(0.5f));
            g.fillRect(cell.getX(), cell.getBottom() + 2.0f, cell.getWidth(), 1.5f);
        }
    }
}

void TranceGatePanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    auto header = area.removeFromTop(headerHeight);
    header.removeFromLeft(34 + 8 + 96);
    onButton.setBounds(header.removeFromLeft(40).withSizeKeepingCentre(40, 22));
    header.removeFromLeft(10);
    for (auto& button : presets)
    {
        button.setBounds(header.removeFromLeft(62).withSizeKeepingCentre(60, 22));
    }

    stepArea = area.removeFromTop(44);
    area.removeFromTop(8);
    auto controls = area.removeFromTop(Knob::synthHeight);
    rate->setBounds(controls.removeFromLeft(74));
    controls.removeFromLeft(4);
    steps->setBounds(controls.removeFromLeft(64));
    controls.removeFromLeft(10);
    for (auto& knob : knobs)
    {
        knob->setBounds(controls.removeFromLeft(48));
        controls.removeFromLeft(4);
    }
}

void TranceGatePanel::mouseDown(const juce::MouseEvent& e)
{
    for (int step = 0; step < stepCount; ++step)
    {
        if (!stepBounds(step).contains(e.getPosition()))
            continue;
        // full -> half -> off -> full
        const auto level = levels[static_cast<size_t>(step)];
        const std::uint8_t next = level == 2 ? 1 : (level == 1 ? 0 : 2);
        setAsGesture(*stepParameters[static_cast<size_t>(step)], static_cast<float>(next));
        levels[static_cast<size_t>(step)] = next;
        repaint(stepArea);
        return;
    }
}

// ---------------------------------------------------------------------------------------------
// LfoPanel

LfoPanel::LfoPanel(juce::AudioProcessorValueTreeState& parameters)
{
    neverTakeFocus(*this);
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& row = rows[i];
        row.shape = std::make_unique<Menu>(parameters, ids::lfoShape[i], "Shape", false);
        row.rate = std::make_unique<Menu>(parameters, ids::lfoRate[i], "Rate", false);
        row.depth = std::make_unique<Knob>(parameters, ids::lfoDepth[i], "Depth", Knob::Style::compact);
        row.target = std::make_unique<Menu>(parameters, ids::lfoTarget[i], "Target", false);
        for (juce::Component* c :
             {static_cast<juce::Component*>(row.shape.get()), static_cast<juce::Component*>(row.rate.get()),
              static_cast<juce::Component*>(row.depth.get()),
              static_cast<juce::Component*>(row.target.get())})
            addAndMakeVisible(*c);
    }
    neverTakeFocusDeep(*this);
}

void LfoPanel::refresh(const Frame& frame, bool animate)
{
    for (auto& row : rows)
    {
        row.shape->refresh(frame);
        row.rate->refresh(frame);
        row.depth->refresh(frame, animate);
        row.target->refresh(frame);
    }
}

void LfoPanel::paint(juce::Graphics& g)
{
    g.setColour(colours::lfos);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 14.0f);
    auto header = getLocalBounds().reduced(padding, 0).removeFromTop(headerHeight);
    paintModHeader(g, header, "LFOs");
    g.setColour(colours::text.withAlpha(0.7f));
    g.setFont(uiFont(10.5f));
    g.drawText("tempo-synced", header, juce::Justification::centredRight);

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        g.setColour(juce::Colours::white.withAlpha(0.55f));
        g.fillRoundedRectangle(row.bounds.toFloat(), 8.0f);
        g.setColour(colours::title);
        g.setFont(uiFont(11.0f, true));
        g.drawText("LFO " + juce::String(static_cast<int>(i) + 1),
                   row.bounds.reduced(8, 0).removeFromLeft(44), juce::Justification::centredLeft);
        const auto arrow = row.target->getBounds().withX(row.target->getX() - 18).withWidth(14);
        g.setColour(colours::text.withAlpha(0.6f));
        g.drawText(juce::String::fromUTF8("\xe2\x86\x92"), arrow, juce::Justification::centred);
    }
}

void LfoPanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    area.removeFromTop(headerHeight);
    const int rowHeight = (area.getHeight() - padding - 2 * 6) / 3;
    for (auto& row : rows)
    {
        row.bounds = area.removeFromTop(rowHeight);
        area.removeFromTop(6);
        auto line = row.bounds.reduced(8, 4);
        line.removeFromLeft(48);
        const int menuWidth = juce::jmin(88, (line.getWidth() - 70 - 18 - 12) / 3);
        row.shape->setBounds(line.removeFromLeft(menuWidth));
        line.removeFromLeft(4);
        row.rate->setBounds(line.removeFromLeft(menuWidth));
        line.removeFromLeft(6);
        row.depth->setBounds(line.removeFromLeft(70));
        line.removeFromLeft(18);
        row.target->setBounds(line.removeFromLeft(menuWidth));
    }
}

} // namespace elementary::ui
