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
    : modeParameter(*parameters.getParameter(ids::gateMode))
    , stepsParameter(*parameters.getParameter(ids::gateSteps))
    , onAttachment(parameters, ids::gateOn, onButton)
{
    neverTakeFocus(*this);
    for (size_t i = 0; i < stepParameters.size(); ++i)
    {
        stepParameters[i] = parameters.getParameter(ids::gateStep[i]);
        tieParameters[i] = parameters.getParameter(ids::gateTie[i]);
    }

    // v1.5.0-rc.2: ADSR (an envelope per step, ties) or Classic (the gate before v1.5).
    const char* modes[] = {"ADSR", "CLASSIC"};
    for (size_t i = 0; i < modeChoice.size(); ++i)
    {
        auto& button = modeChoice[i];
        button.setButtonText(modes[i]);
        styleSegment(button, colours::ink, colours::panel);
        const auto mode = i == 0 ? choices::GateMode::adsr : choices::GateMode::classic;
        button.onClick = [this, mode] { setAsGesture(modeParameter, static_cast<float>(mode)); };
        addAndMakeVisible(button);
    }
    modeChoice[0].setTooltip("ADSR: every step that plays is an envelope in milliseconds; drag across "
                             "steps to tie them into one long step");
    modeChoice[1].setTooltip("Classic: the gate of older projects, each step shaped by Attack and "
                             "Release as a share of the step");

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
    envelope = std::make_unique<EnvelopeEditor>(
        parameters,
        EnvelopeEditor::Ids{ids::gateEnvAttack, ids::gateEnvDecay, ids::gateEnvSustain, ids::gateEnvRelease},
        colours::accent);
    envelope->setTooltip("The gate's envelope on every step that plays: drag the corners, as on the "
                         "Synth page");
    addChildComponent(*envelope);
    const std::pair<const char*, const char*> adsrSpecs[] = {
        {ids::gateEnvAttack, "Attack"},   {ids::gateEnvDecay, "Decay"}, {ids::gateEnvSustain, "Sustain"},
        {ids::gateEnvRelease, "Release"}, {ids::gateSwing, "Swing"},    {ids::gateMix, "Mix"}};
    for (const auto& [id, name] : adsrSpecs)
    {
        adsrKnobs.push_back(std::make_unique<Knob>(parameters, id, name));
        addChildComponent(*adsrKnobs.back());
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
        if (tieParameters[i]->getValue() >= 0.5f)
            setAsGesture(*tieParameters[i], 0.0f);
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
    const auto& gate = frame.effective.gate;
    const bool adsrNow = gate.mode == choices::GateMode::adsr;
    if (gate.levels != levels || gate.steps != stepCount || frame.gateStep != playing || gate.on != on ||
        adsrNow != adsr || gate.ties != ties)
    {
        levels = gate.levels;
        stepCount = gate.steps;
        playing = frame.gateStep;
        on = gate.on;
        ties = gate.ties;
        if (adsrNow != adsr)
        {
            adsr = adsrNow;
            for (auto& slider : sliders)
                slider->setVisible(!adsr);
            for (auto& knob : adsrKnobs)
                knob->setVisible(adsr);
            envelope->setVisible(adsr);
            resized(); // the two modes lay out differently
        }
        modeChoice[0].setToggleState(adsr, juce::dontSendNotification);
        modeChoice[1].setToggleState(!adsr, juce::dontSendNotification);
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
    envelope->refresh(frame);
    for (auto& knob : adsrKnobs)
        knob->refresh(frame, animate);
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
        const auto colour = colours::accent.withMultipliedAlpha(on ? 1.0f : 0.35f);
        if (level > 0)
        {
            const auto fill = level == 2 ? cell : cell.withTrimmedTop(cell.getHeight() / 2);
            g.setColour(colour);
            g.fillRect(fill);
        }
        drawFrame(g, cell.toFloat());
        // rc.2: a tied step is bridged to the one before it: one long step.
        if (adsr && step > 0 && level > 0 && ((ties >> step) & 1u) != 0)
        {
            const auto before = stepBounds(step - 1);
            const auto bridge =
                juce::Rectangle<int>(before.getRight() - 1, cell.getY() + cell.getHeight() / 2 - 4,
                                     cell.getX() - before.getRight() + 2, 8);
            g.setColour(colours::ink);
            g.fillRect(bridge);
        }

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
    drawPanelLabel(g, "Mode", modeLabel, juce::Justification::bottomLeft, 10.5f);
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

    // The steps keep their size (v1.1.1: the MOD section beside grew taller); the gate's
    // block sits in the middle of the room.
    constexpr int maxStepHeight = 96;
    // Under the steps: Rate, Steps and Mode, then the sliders (Classic) or, v1.5.1, the envelope
    // graph with its knobs under it (ADSR), as the Synth page draws its envelopes.
    constexpr int envelopeHeight = 64, knobsHeight = Knob::synthHeight;
    const int below = 84 + (adsr ? 8 + envelopeHeight + 4 + knobsHeight : 46);
    const int stepHeight = juce::jlimit(36, maxStepHeight, area.getHeight() - 14 - below);
    area.removeFromTop((area.getHeight() - (14 + stepHeight + below)) / 2);
    area.removeFromTop(14); // playhead lane
    stepArea = area.removeFromTop(stepHeight);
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
    controls.removeFromLeft(14);
    auto modeArea = controls.removeFromLeft(152);
    modeLabel = modeArea.removeFromTop(18);
    auto modes = modeArea.withHeight(32);
    for (auto& button : modeChoice) // segments share their borders
    {
        button.setBounds(modes.removeFromLeft(76));
        modes.translate(-sizes::rule, 0);
    }
    area.removeFromTop(8);
    sliderArea = area.removeFromTop(38).withTrimmedLeft(-8);
    layoutSliders();

    // ADSR: the graph over Attack, Decay, Sustain and Release, Swing and Mix beside them.
    auto block = getLocalBounds().reduced(padding, 0);
    block = block.withTop(sliderArea.getY()).withHeight(envelopeHeight + 4 + knobsHeight);
    constexpr int knobCell = 64;
    auto left = block.removeFromLeft(4 * knobCell);
    envelope->setBounds(left.removeFromTop(envelopeHeight));
    left.removeFromTop(4);
    for (size_t i = 0; i < adsrKnobs.size(); ++i)
    {
        if (i == 4)
        {
            block.removeFromLeft(24);
            left = block.withTrimmedTop(envelopeHeight + 4);
        }
        adsrKnobs[i]->setBounds(left.removeFromLeft(knobCell).withHeight(knobsHeight));
    }
}

void TranceGatePanel::layoutSliders()
{
    auto controls = sliderArea;
    const int each = controls.getWidth() / static_cast<int>(sliders.size());
    for (auto& slider : sliders)
        slider->setBounds(controls.removeFromLeft(each).reduced(8, 0).withTrimmedTop(6));
}

int TranceGatePanel::stepAt(juce::Point<int> position) const
{
    for (int step = 0; step < stepCount; ++step)
        if (stepBounds(step).expanded(2, 0).contains(position))
            return step;
    return -1;
}

void TranceGatePanel::mouseDown(const juce::MouseEvent& e)
{
    dragStart = stepArea.expanded(0, 4).contains(e.getPosition()) ? stepAt(e.getPosition()) : -1;
    dragged = false;
}

// rc.2, ADSR mode: drag from a step to the right to tie the steps you cross to it (one long step).
void TranceGatePanel::mouseDrag(const juce::MouseEvent& e)
{
    if (!adsr || dragStart < 0)
        return;
    const int to = stepAt({e.getPosition().x, stepArea.getCentreY()});
    if (to <= dragStart)
        return;
    auto head = levels[static_cast<size_t>(dragStart)];
    if (head == 0)
    {
        head = 2;
        setAsGesture(*stepParameters[static_cast<size_t>(dragStart)], 2.0f);
        levels[static_cast<size_t>(dragStart)] = 2;
    }
    for (int step = dragStart + 1; step <= to; ++step)
    {
        const auto k = static_cast<size_t>(step);
        if (levels[k] != head)
        {
            setAsGesture(*stepParameters[k], static_cast<float>(head));
            levels[k] = head;
        }
        if (((ties >> step) & 1u) == 0)
        {
            setAsGesture(*tieParameters[k], 1.0f);
            ties |= std::uint64_t{1} << step;
        }
    }
    dragged = true;
    repaint(stepArea.expanded(0, 4));
}

void TranceGatePanel::mouseUp(const juce::MouseEvent& e)
{
    juce::ignoreUnused(e);
    const int step = dragStart;
    dragStart = -1;
    if (step < 0 || dragged)
        return;
    const auto k = static_cast<size_t>(step);
    if (adsr && ((ties >> step) & 1u) != 0)
    {
        // A click on a tied step unties it: it plays its own attack again.
        setAsGesture(*tieParameters[k], 0.0f);
        ties &= ~(std::uint64_t{1} << step);
    }
    else
    {
        // full -> half -> off -> full
        const auto level = levels[k];
        const std::uint8_t next = level == 2 ? 1 : (level == 1 ? 0 : 2);
        setAsGesture(*stepParameters[k], static_cast<float>(next));
        levels[k] = next;
        if (next == 0 && ((ties >> step) & 1u) != 0)
        {
            setAsGesture(*tieParameters[k], 0.0f);
            ties &= ~(std::uint64_t{1} << step);
        }
    }
    repaint(stepArea.expanded(0, 4));
}

} // namespace elementary::ui
