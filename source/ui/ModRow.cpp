#include "ui/ModRow.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{

constexpr int padding = 22;
constexpr int headerHeight = 50;

// Presets as 16 steps (repeated for 32): 2 full, 1 half, 0 off.
constexpr const char* presetNames[] = {"CLASSIC", "OFFBEAT", "STUTTER", "DOTTED", "RANDOM"};
constexpr std::uint8_t presetSteps[4][16] = {
    {2, 0, 2, 0, 2, 0, 2, 0, 2, 0, 2, 0, 2, 0, 2, 0}, // Classic: every other 16th
    {0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2}, // Offbeat: the second 8th of each beat
    {2, 2, 2, 0, 2, 1, 0, 2, 2, 2, 2, 0, 2, 1, 2, 0}, // Stutter: bursts with a softer echo
    {2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 1, 0}, // Dotted: dotted 8ths
};

void styleSegment(juce::TextButton& button, juce::Colour onFill, juce::Colour onText)
{
    button.setColour(juce::TextButton::buttonColourId, colours::paper);
    button.setColour(juce::TextButton::buttonOnColourId, onFill);
    button.setColour(juce::TextButton::textColourOffId, colours::ink);
    button.setColour(juce::TextButton::textColourOnId, onText);
}

} // namespace

// ---------------------------------------------------------------------------------------------
// TranceGatePanel

TranceGatePanel::TranceGatePanel(juce::AudioProcessorValueTreeState& parameters)
    : stepsParameter(*parameters.getParameter(ids::gateSteps))
    , onAttachment(parameters, ids::gateOn, onButton)
{
    neverTakeFocus(*this);
    for (size_t i = 0; i < stepParameters.size(); ++i)
        stepParameters[i] = parameters.getParameter(ids::gateStep[i]);

    onButton.setClickingTogglesState(true);
    styleSegment(onButton, colours::paper, colours::ink);
    giveLed(onButton);
    addAndMakeVisible(onButton);

    for (size_t i = 0; i < presets.size(); ++i)
    {
        auto& button = presets[i];
        button.setButtonText(presetNames[i]);
        styleSegment(button, colours::oscillators, colours::ink);
        button.onClick = [this, i] { applyPreset(static_cast<int>(i)); };
        addAndMakeVisible(button);
    }

    const char* choices[] = {"16", "32", "64"};
    for (size_t i = 0; i < stepChoice.size(); ++i)
    {
        auto& button = stepChoice[i];
        button.setButtonText(choices[i]);
        styleSegment(button, colours::ink, colours::panel);
        button.onClick = [this, i] { setAsGesture(stepsParameter, static_cast<float>(i)); };
        addAndMakeVisible(button);
    }

    rate = std::make_unique<Menu>(parameters, ids::gateRate, "Rate", false);
    addAndMakeVisible(*rate);

    const std::pair<const char*, const char*> sliderSpecs[] = {{ids::gateDepth, "Depth"},
                                                               {ids::gateAttack, "Attack"},
                                                               {ids::gateRelease, "Release"},
                                                               {ids::gateSwing, "Swing"},
                                                               {ids::gateMix, "Mix"}};
    for (const auto& [id, name] : sliderSpecs)
    {
        sliders.push_back(std::make_unique<LabelledSlider>(parameters, id, name));
        addAndMakeVisible(*sliders.back());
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

int TranceGatePanel::matchingPreset() const
{
    for (int preset = 0; preset < 4; ++preset)
    {
        bool same = true;
        for (int i = 0; i < stepCount && same; ++i)
            same = levels[static_cast<size_t>(i)] == presetSteps[preset][i % 16];
        if (same)
            return preset;
    }
    return -1;
}

void TranceGatePanel::refresh(const Frame& frame, bool animate)
{
    juce::ignoreUnused(animate);
    const auto& gate = frame.effective.gate;
    if (gate.levels != levels || gate.steps != stepCount || frame.gateStep != playing || gate.on != on)
    {
        levels = gate.levels;
        stepCount = gate.steps;
        playing = frame.gateStep;
        on = gate.on;
        const int preset = matchingPreset();
        for (size_t i = 0; i < presets.size(); ++i)
            presets[i].setToggleState(static_cast<int>(i) == preset, juce::dontSendNotification);
        for (size_t i = 0; i < stepChoice.size(); ++i)
            stepChoice[i].setToggleState(stepCount == (16 << i), juce::dontSendNotification);
        repaint();
    }
    rate->refresh(frame);
    for (auto& slider : sliders)
        slider->refresh();
}

juce::Rectangle<int> TranceGatePanel::stepBounds(int step) const
{
    const int gap = stepCount == 64 ? 2 : (stepCount == 32 ? 4 : 8);
    const int width = (stepArea.getWidth() + gap) / stepCount;
    return {stepArea.getX() + step * width, stepArea.getY(), width - gap, stepArea.getHeight()};
}

void TranceGatePanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    auto header = getLocalBounds().reduced(padding, 0).removeFromTop(headerHeight);
    drawTag(g, header.removeFromLeft(140).withSizeKeepingCentre(140, 28).toFloat(), "TRANCE GATE", 11.5f);

    for (int step = 0; step < stepCount; ++step)
    {
        const auto cell = stepBounds(step);

        // Playhead lane above the steps.
        g.setColour(step == playing ? colours::ledOn : colours::ledOff);
        g.fillRect(cell.withHeight(5).translated(0, -12));

        g.setColour(colours::paper);
        g.fillRect(cell);
        const auto level = levels[static_cast<size_t>(step)];
        if (level > 0)
        {
            const auto fill = level == 2 ? cell : cell.withTrimmedTop(cell.getHeight() / 2);
            g.setColour(colours::accent.withMultipliedAlpha(on ? 1.0f : 0.35f));
            g.fillRect(fill);
        }
        drawFrame(g, cell.toFloat());

        if (step % (stepCount == 64 ? 8 : 4) == 0)
        {
            g.setColour(colours::ink);
            g.setFont(font(10.0f));
            g.drawText(juce::String(step + 1), cell.withY(cell.getBottom() + 4).withHeight(14).withWidth(32),
                       juce::Justification::centredLeft);
        }
    }

    drawPanelLabel(g, "Rate", rateLabel, juce::Justification::bottomLeft, 10.5f);
    drawPanelLabel(g, "Steps", stepsLabel, juce::Justification::bottomLeft, 10.5f);
}

void TranceGatePanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    auto header = area.removeFromTop(headerHeight);
    header.removeFromLeft(140 + 12);
    onButton.setBounds(header.removeFromLeft(62).withSizeKeepingCentre(62, 30));
    header.removeFromLeft(18);
    for (auto& button : presets)
        button.setBounds(header.removeFromLeft(74).withSizeKeepingCentre(76, 30));

    area.removeFromTop(14); // playhead lane
    stepArea = area.removeFromTop(juce::jmax(36, area.getHeight() - 84));
    area.removeFromTop(20); // step numbers

    auto controls = area.removeFromTop(50);
    auto rateArea = controls.removeFromLeft(96);
    rateLabel = rateArea.removeFromTop(18);
    rate->setBounds(rateArea.withHeight(32));
    controls.removeFromLeft(14);
    auto stepsArea = controls.removeFromLeft(132);
    stepsLabel = stepsArea.removeFromTop(18);
    auto segment = stepsArea.withHeight(32);
    for (auto& button : stepChoice) // segments share their borders
    {
        button.setBounds(segment.removeFromLeft(46));
        segment.translate(-sizes::rule, 0);
    }
    controls.removeFromLeft(10);
    const int each = controls.getWidth() / static_cast<int>(sliders.size());
    for (auto& slider : sliders)
        slider->setBounds(controls.removeFromLeft(each).reduced(8, 0).withTrimmedTop(6));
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
        row.phase = std::make_unique<Knob>(parameters, ids::lfoPhase[i], "Phase", Knob::Style::compact);
        row.phase->setTooltip("Where in its cycle the LFO is on the beat (or at each note with RTRG)");
        auto ledButton =
            [&parameters](const char* text, const char* id, const char* tip,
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
        };
        ledButton("RTRG", ids::lfoRetrigger[i],
                  "Retrigger: the cycle restarts on every note. Off: it follows the bar", row.retrigger,
                  row.retriggerAttachment);
        ledButton(
            "UNI", ids::lfoUnipolar[i],
            "Unipolar: swings one way, up from the knob. Off: both ways around it. The range shows on the "
            "Cutoff knob",
            row.unipolar, row.unipolarAttachment);
        for (juce::Component* c :
             {static_cast<juce::Component*>(row.shape.get()), static_cast<juce::Component*>(row.rate.get()),
              static_cast<juce::Component*>(row.depth.get()),
              static_cast<juce::Component*>(row.unipolar.get()),
              static_cast<juce::Component*>(row.retrigger.get()),
              static_cast<juce::Component*>(row.phase.get()),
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
        row.phase->refresh(frame, animate);
        row.target->refresh(frame);
    }
}

void LfoPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::lfos);
    auto header = getLocalBounds().reduced(padding, 0).removeFromTop(headerHeight);
    const auto tag = header.removeFromLeft(56).withSizeKeepingCentre(56, 28).toFloat();
    g.setColour(colours::ink);
    g.fillRect(tag);
    g.setColour(colours::lfos);
    g.setFont(labelFont(11.5f));
    g.drawText("LFO", tag, juce::Justification::centred);
    drawPanelLabel(g,
                   "Shape" + separator() + "rate" + separator() + "depth" + separator() + "phase " +
                       arrowRight() + " dest",
                   header, juce::Justification::centredRight, 10.0f);

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        g.setColour(colours::ink);
        g.fillRect(row.bounds.getX(), row.bounds.getY() - 4, row.bounds.getWidth(), sizes::rule);

        const auto number =
            row.bounds.withWidth(30).withSizeKeepingCentre(30, 30).withX(row.bounds.getX()).toFloat();
        g.fillRect(number);
        g.setColour(colours::lfos);
        g.setFont(font(14.0f, true));
        g.drawText(juce::String(static_cast<int>(i) + 1), number, juce::Justification::centred);

        const auto arrow = row.target->getBounds().withX(row.target->getX() - 22).withWidth(18);
        g.setColour(colours::ink);
        g.setFont(font(13.0f, true));
        g.drawText(arrowRight(), arrow, juce::Justification::centred);
    }
}

void LfoPanel::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    area.removeFromTop(headerHeight);
    area.removeFromBottom(10);
    const int rowHeight = area.getHeight() / 3;
    for (auto& row : rows)
    {
        row.bounds = area.removeFromTop(rowHeight).withTrimmedTop(6);
        auto line = row.bounds.withSizeKeepingCentre(row.bounds.getWidth(), 32);
        line.removeFromLeft(42);
        constexpr int knobWidth = 64, buttonWidth = 56, uniWidth = 48;
        const int menuWidth =
            juce::jmin(104, (line.getWidth() - 2 * knobWidth - buttonWidth - uniWidth - 50) / 3);
        row.shape->setBounds(line.removeFromLeft(menuWidth));
        line.removeFromLeft(6);
        row.rate->setBounds(line.removeFromLeft(menuWidth));
        line.removeFromLeft(6);
        row.depth->setBounds(line.removeFromLeft(knobWidth));
        row.unipolar->setBounds(line.removeFromLeft(uniWidth).withSizeKeepingCentre(uniWidth, 26));
        line.removeFromLeft(4);
        row.retrigger->setBounds(line.removeFromLeft(buttonWidth).withSizeKeepingCentre(buttonWidth, 26));
        line.removeFromLeft(4);
        row.phase->setBounds(line.removeFromLeft(knobWidth));
        line.removeFromLeft(26);
        row.target->setBounds(line.removeFromLeft(juce::jmax(menuWidth, line.getWidth())));
    }
}

} // namespace elementary::ui
