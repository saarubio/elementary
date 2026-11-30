#include "ui/SeqEditor.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{

constexpr int padding = 22;
constexpr int headerHeight = 52;
constexpr int labelWidth = 58; // the semitone labels, left of the grid
constexpr int laneHeight = 24;
constexpr int numberHeight = 18;
constexpr int rows = SeqEditor::highest - SeqEditor::lowest + 1;

juce::String semitoneLabel(int semitones)
{
    if (semitones == 0)
        return "ROOT";
    return (semitones > 0 ? "+" : "") + juce::String(semitones);
}

} // namespace

SeqEditor::SeqEditor(juce::AudioProcessorValueTreeState& parameters, patterns::PatternBank& patternBank)
    : pattern(*parameters.getParameter(ids::playPattern))
    , bank(patternBank)
{
    neverTakeFocus(*this);
    const char* letters[] = {"A", "B", "C"};
    for (size_t i = 0; i < slotButtons.size(); ++i)
    {
        auto& button = slotButtons[i];
        button.setButtonText(letters[i]);
        button.setClickingTogglesState(false);
        button.onClick = [this, i] { selectSlot(static_cast<int>(i)); };
        addAndMakeVisible(button);
    }
    resetButton.setTooltip("Bring back this genre's factory pattern for this slot");
    resetButton.onClick = [this]
    {
        bank.reset(element, genre, slot);
        changed();
    };
    closeButton.onClick = [this]
    {
        if (onClose)
            onClose();
    };
    addAndMakeVisible(resetButton);
    addAndMakeVisible(closeButton);
    neverTakeFocusDeep(*this);
}

void SeqEditor::open(int newSlot)
{
    slot = juce::jlimit(0, patterns::PatternBank::numSlots - 1, newSlot);
    for (size_t i = 0; i < slotButtons.size(); ++i)
        slotButtons[i].setToggleState(static_cast<int>(i) == slot, juce::dontSendNotification);
    repaint();
}

void SeqEditor::selectSlot(int newSlot)
{
    open(newSlot);
    // Editing a slot plays it, so you hear what you draw.
    setAsGesture(pattern, static_cast<float>(static_cast<int>(choices::PlayPattern::seqA) + slot));
}

void SeqEditor::changed()
{
    repaint();
    if (onEdited)
        onEdited();
}

void SeqEditor::refresh(const Frame& frame)
{
    const int newGenre = static_cast<int>(frame.effective.genre);
    const int newElement = static_cast<int>(frame.effective.element);
    const bool thisSlotPlays =
        static_cast<int>(frame.effective.play.pattern) == static_cast<int>(choices::PlayPattern::seqA) + slot;
    const int newStep = thisSlotPlays ? frame.playStep : -1;
    if (newGenre != genre || newElement != element || newStep != playStep)
    {
        genre = newGenre;
        element = newElement;
        playStep = newStep;
        repaint();
    }
}

void SeqEditor::resized()
{
    auto area = getLocalBounds().reduced(padding, 0);
    header = area.removeFromTop(headerHeight);
    area.removeFromBottom(14);
    numbers = area.removeFromBottom(numberHeight);
    slideLane = area.removeFromBottom(laneHeight);
    accentLane = area.removeFromBottom(laneHeight);
    area.removeFromBottom(6);
    labels = area.removeFromLeft(labelWidth).withTrimmedRight(12); // clear of the LCD's edge
    grid = area;
    for (auto* lane : {&numbers, &slideLane, &accentLane})
        lane->removeFromLeft(labelWidth);

    auto top = header;
    top.removeFromLeft(190); // the title tag
    auto segment = top.removeFromLeft(3 * 44).withSizeKeepingCentre(3 * 44, 30);
    for (auto& button : slotButtons) // segments share their borders
    {
        button.setBounds(segment.removeFromLeft(44));
        segment.translate(-sizes::rule, 0);
    }
    closeButton.setBounds(top.removeFromRight(84).withSizeKeepingCentre(84, 30));
    top.removeFromRight(8);
    resetButton.setBounds(top.removeFromRight(84).withSizeKeepingCentre(84, 30));
}

juce::Rectangle<float> SeqEditor::cell(int step, int semitones) const
{
    const float width = static_cast<float>(grid.getWidth()) / patterns::numSteps;
    const float height = static_cast<float>(grid.getHeight()) / rows;
    return {grid.getX() + step * width, grid.getY() + (highest - semitones) * height, width, height};
}

juce::Rectangle<float> SeqEditor::toggle(Lane lane, int step) const
{
    const auto& row = lane == Lane::accent ? accentLane : slideLane;
    const float width = static_cast<float>(row.getWidth()) / patterns::numSteps;
    return juce::Rectangle<float>(row.getX() + step * width, static_cast<float>(row.getY()), width,
                                  static_cast<float>(row.getHeight()))
        .withSizeKeepingCentre(juce::jmin(width - 8.0f, 18.0f), 16.0f);
}

SeqEditor::Hit SeqEditor::hitAt(juce::Point<int> position) const
{
    Hit hit;
    auto stepAt = [](const juce::Rectangle<int>& row, int x) {
        return juce::jlimit(0, patterns::numSteps - 1,
                            (x - row.getX()) * patterns::numSteps / row.getWidth());
    };
    if (grid.contains(position))
    {
        hit.lane = Lane::notes;
        hit.step = stepAt(grid, position.x);
        hit.semitones =
            juce::jlimit(lowest, highest, highest - (position.y - grid.getY()) * rows / grid.getHeight());
    }
    else if (accentLane.contains(position) || slideLane.contains(position))
    {
        hit.lane = accentLane.contains(position) ? Lane::accent : Lane::slide;
        hit.step = stepAt(accentLane, position.x);
    }
    return hit;
}

void SeqEditor::mouseDown(const juce::MouseEvent& e)
{
    const auto hit = hitAt(e.getPosition());
    if (hit.lane == Lane::none)
        return;
    auto step = bank.step(element, genre, slot, hit.step);
    if (hit.lane == Lane::notes)
    {
        // The lit cell again: a rest. Anywhere else: the note goes there.
        paintingRests = step.on && step.semitones == hit.semitones;
        painting = true;
        step.on = !paintingRests;
        step.semitones = static_cast<std::int8_t>(hit.semitones);
    }
    else if (step.on)
    {
        if (hit.lane == Lane::accent)
            step.accent = !step.accent;
        else
            step.slide = !step.slide;
    }
    else
    {
        return; // a rest has no accent or slide
    }
    bank.setStep(element, genre, slot, hit.step, step);
    changed();
}

void SeqEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (!painting)
        return;
    const auto hit = hitAt(e.getPosition());
    if (hit.lane != Lane::notes)
        return;
    auto step = bank.step(element, genre, slot, hit.step);
    const bool on = !paintingRests;
    if (step.on == on && (!on || step.semitones == hit.semitones))
        return;
    step.on = on;
    if (on)
        step.semitones = static_cast<std::int8_t>(hit.semitones);
    bank.setStep(element, genre, slot, hit.step, step);
    changed();
}

void SeqEditor::mouseUp(const juce::MouseEvent&)
{
    painting = false;
}

void SeqEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::panel);
    g.setColour(colours::ink);
    g.fillRect(getLocalBounds().removeFromTop(sizes::rule));

    // Header: the tag, A/B/C, which genre and pattern.
    auto tag = header.withWidth(176).withSizeKeepingCentre(176, 28).toFloat();
    g.fillRect(tag);
    g.setColour(colours::panel);
    g.setFont(labelFont(11.5f));
    g.drawText("PATTERN EDITOR", tag, juce::Justification::centred);
    const auto& factory = patterns::PatternBank::factoryPattern(element, genre, slot);
    const bool edited = bank.isEdited(element, genre, slot);
    auto info = header.withTrimmedLeft(190 + 3 * 44 + 18).withTrimmedRight(190);
    drawPanelLabel(g,
                   "SEQ " + juce::String::charToString(static_cast<juce::juce_wchar>('A' + slot)) +
                       separator() + choices::genreNames[genre],
                   info.removeFromTop(info.getHeight() / 2), juce::Justification::bottomLeft, 10.5f);
    g.setColour(colours::ink);
    g.setFont(font(12.0f, true));
    g.drawText(juce::String(factory.name) + (edited ? "  (edited)" : "  (factory)"), info,
               juce::Justification::topLeft);

    // The grid on an LCD: octave and root lines, beats every four steps.
    drawLcd(g, grid.toFloat().expanded(4.0f));
    for (int semitones = lowest; semitones <= highest; ++semitones)
    {
        const auto row = cell(0, semitones).withWidth(static_cast<float>(grid.getWidth()));
        if (semitones == 0 || std::abs(semitones) == 12)
        {
            g.setColour(colours::lcdShade.withAlpha(semitones == 0 ? 1.0f : 0.6f));
            g.fillRect(row);
        }
        if (semitones % 12 == 0 || semitones == 7 || semitones == -5 || semitones == 5 || semitones == -7)
        {
            g.setColour(colours::ink);
            g.setFont(font(9.5f, semitones == 0));
            g.drawText(
                semitoneLabel(semitones),
                labels.withY(juce::roundToInt(row.getY())).withHeight(juce::roundToInt(row.getHeight())),
                juce::Justification::centredRight);
        }
    }
    for (int step = 0; step <= patterns::numSteps; ++step)
    {
        const float x = cell(step, 0).getX();
        g.setColour(colours::lcdInk.withAlpha(step % 4 == 0 ? 0.35f : 0.12f));
        g.fillRect(x - 0.5f, static_cast<float>(grid.getY()), step % 4 == 0 ? 1.5f : 1.0f,
                   static_cast<float>(grid.getHeight()));
    }
    if (playStep >= 0)
    {
        g.setColour(colours::ledOn.withAlpha(0.25f));
        g.fillRect(cell(playStep, highest).withHeight(static_cast<float>(grid.getHeight())));
    }

    // The steps: a note block, its slide into the next, rests as a dash on the root line.
    for (int step = 0; step < patterns::numSteps; ++step)
    {
        const auto s = bank.step(element, genre, slot, step);
        if (!s.on)
        {
            g.setColour(colours::lcdInk.withAlpha(0.35f));
            g.fillRect(
                cell(step, 0).reduced(cell(step, 0).getWidth() * 0.3f, cell(step, 0).getHeight() * 0.42f));
            continue;
        }
        const auto block =
            cell(step, juce::jlimit(lowest, highest, static_cast<int>(s.semitones))).reduced(2.0f, 1.0f);
        g.setColour(s.accent ? colours::lcdInk : colours::lcdInk.withAlpha(0.65f));
        g.fillRect(block);
        if (s.slide && step + 1 < patterns::numSteps)
        {
            const auto next = bank.step(element, genre, slot, step + 1);
            const float y2 =
                next.on ? cell(step + 1, juce::jlimit(lowest, highest, static_cast<int>(next.semitones)))
                              .getCentreY()
                        : block.getCentreY();
            g.drawLine(block.getRight(), block.getCentreY(), cell(step + 1, 0).getX() + 4.0f, y2, 2.0f);
        }
    }

    // ACC and SLIDE lanes, and the step numbers.
    drawPanelLabel(g, "Acc", accentLane.withX(labels.getX()).withWidth(labels.getWidth()),
                   juce::Justification::centredRight, 9.5f);
    drawPanelLabel(g, "Slide", slideLane.withX(labels.getX()).withWidth(labels.getWidth()),
                   juce::Justification::centredRight, 9.5f);
    for (int step = 0; step < patterns::numSteps; ++step)
    {
        const auto s = bank.step(element, genre, slot, step);
        for (const auto lane : {Lane::accent, Lane::slide})
        {
            const auto box = toggle(lane, step);
            const bool lit = s.on && (lane == Lane::accent ? s.accent : s.slide);
            g.setColour(lit ? colours::ledOn : (s.on ? colours::paper : colours::panel));
            g.fillRect(box);
            g.setColour(colours::ink.withAlpha(s.on ? 1.0f : 0.25f));
            g.drawRect(box, 1.2f);
        }
        g.setColour(colours::ink.withAlpha(step % 4 == 0 ? 1.0f : 0.5f));
        g.setFont(font(9.5f, step % 4 == 0));
        const float width = static_cast<float>(numbers.getWidth()) / patterns::numSteps;
        g.drawText(juce::String(step + 1),
                   juce::Rectangle<float>(numbers.getX() + step * width, static_cast<float>(numbers.getY()),
                                          width, static_cast<float>(numbers.getHeight())),
                   juce::Justification::centred);
    }
}

} // namespace elementary::ui
