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
    keysButton.setClickingTogglesState(true);
    keysButton.setToggleState(true, juce::dontSendNotification);
    keysButton.setColour(juce::TextButton::buttonOnColourId, colours::paper);
    keysButton.setColour(juce::TextButton::textColourOnId, colours::ink);
    giveLed(keysButton);
    keysButton.setTooltip(
        "Keys: play a key to write its note on the step under the mouse (or the one you "
        "clicked); the next key goes on the next step. While on, the keys do not play the synth");
    keysButton.onClick = [this] { repaint(); };
    addAndMakeVisible(keysButton);
    // v1.8.0-rc.2 (Saar): one bar or two; to two, the bar plays twice until you change it.
    const char* barNames[] = {"1 BAR", "2 BARS"};
    for (size_t i = 0; i < barButtons.size(); ++i)
    {
        auto& button = barButtons[i];
        button.setButtonText(barNames[i]);
        button.setClickingTogglesState(false);
        button.setTooltip(i == 0 ? "One bar: from two, the first bar stays"
                                 : "Two bars: the bar plays twice until you change the second");
        button.onClick = [this, i]
        {
            bank.setBars(element, genre, slot, static_cast<int>(i) + 1);
            cursor = juce::jlimit(0, steps() - 1, cursor);
            changed();
        };
        addAndMakeVisible(button);
    }
    const char* resolutions[] = {"1/16", "1/32"};
    for (size_t i = 0; i < resolutionButtons.size(); ++i)
    {
        auto& button = resolutionButtons[i];
        button.setButtonText(resolutions[i]);
        button.setClickingTogglesState(false);
        button.setTooltip(i == 0 ? "16 steps of a 16th. From 1/32: the notes on 16ths stay, those between go"
                                 : "32 steps of a 32nd: notes can start on any 32nd. Your 16ths keep their "
                                   "start and length (tied over the second 32nd)");
        button.onClick = [this, i]
        {
            bank.setFine(element, genre, slot, i == 1);
            changed();
        };
        addAndMakeVisible(button);
    }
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
    for (size_t i = 0; i < barButtons.size(); ++i)
        barButtons[i].setToggleState(bank.bars(element, genre, slot) == static_cast<int>(i) + 1,
                                     juce::dontSendNotification);
    for (size_t i = 0; i < resolutionButtons.size(); ++i)
        resolutionButtons[i].setToggleState(bank.isFine(element, genre, slot) == (i == 1),
                                            juce::dontSendNotification);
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
    top.removeFromRight(16);
    keysButton.setBounds(top.removeFromRight(84).withSizeKeepingCentre(84, 30));
    top.removeFromRight(16);
    auto barsArea = top.removeFromRight(2 * 70).withSizeKeepingCentre(2 * 70, 30);
    for (auto& button : barButtons)
    {
        button.setBounds(barsArea.removeFromLeft(70));
        barsArea.translate(-sizes::rule, 0);
    }
    top.removeFromRight(12);
    auto resolution = top.removeFromRight(2 * 56).withSizeKeepingCentre(2 * 56, 30);
    for (auto& button : resolutionButtons)
    {
        button.setBounds(resolution.removeFromLeft(56));
        resolution.translate(-sizes::rule, 0);
    }
}

juce::Rectangle<float> SeqEditor::cell(int step, int semitones) const
{
    const float width = static_cast<float>(grid.getWidth()) / static_cast<float>(steps());
    const float height = static_cast<float>(grid.getHeight()) / rows;
    return {grid.getX() + step * width, grid.getY() + (highest - semitones) * height, width, height};
}

juce::Rectangle<float> SeqEditor::toggle(Lane lane, int step) const
{
    const auto& row = lane == Lane::accent ? accentLane : slideLane;
    const float width = static_cast<float>(row.getWidth()) / static_cast<float>(steps());
    return juce::Rectangle<float>(row.getX() + step * width, static_cast<float>(row.getY()), width,
                                  static_cast<float>(row.getHeight()))
        .withSizeKeepingCentre(juce::jmin(width - 8.0f, 18.0f), 16.0f);
}

SeqEditor::Hit SeqEditor::hitAt(juce::Point<int> position) const
{
    Hit hit;
    const int count = steps();
    auto stepAt = [count](const juce::Rectangle<int>& row, int x)
    { return juce::jlimit(0, count - 1, (x - row.getX()) * count / row.getWidth()); };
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
    // rc.9: on a note's right edge, the drag sets its length.
    if (const int edge = edgeAt(e.getPosition()); edge >= 0)
    {
        resizing = edge;
        return;
    }
    const auto hit = hitAt(e.getPosition());
    if (hit.lane == Lane::none)
        return;
    auto step = bank.step(element, genre, slot, hit.step);
    if (hit.lane == Lane::notes)
    {
        cursor = hit.step;
        // The lit cell again: a rest. Anywhere else: the note goes there.
        paintingRests = step.on && step.semitones == hit.semitones;
        painting = true;
        if (paintingRests)
            setNoteEnd(hit.step, hit.step); // its length goes with it
        else if (!step.on)
            step.tie = false; // a new note is one step long
        step = bank.step(element, genre, slot, hit.step);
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

int SeqEditor::noteStart(int step) const
{
    while (step > 0 && !bank.step(element, genre, slot, step).on)
        --step;
    return step;
}

int SeqEditor::noteEnd(int start) const
{
    int end = start;
    while (bank.step(element, genre, slot, end).tie && end + 1 < steps() &&
           !bank.step(element, genre, slot, end + 1).on)
        ++end;
    return end;
}

int SeqEditor::edgeAt(juce::Point<int> position) const
{
    if (!grid.expanded(0, 2).contains(position))
        return -1;
    const int count = steps();
    const int step = juce::jlimit(0, count - 1, (position.x - grid.getX()) * count / grid.getWidth());
    // The edge of the step's own block, or (just past it) of the step before.
    for (const int at : {step, step - 1})
    {
        if (at < 0 || !sounding(at))
            continue;
        const int start = noteStart(at);
        if (noteEnd(start) != at)
            continue;
        const auto note = bank.step(element, genre, slot, start);
        const auto box = cell(at, juce::jlimit(lowest, highest, static_cast<int>(note.semitones)));
        const float right = box.getRight();
        if (std::abs(static_cast<float>(position.y) - box.getCentreY()) <= box.getHeight() * 0.5f + 2.0f &&
            static_cast<float>(position.x) >= right - juce::jmin(9.0f, box.getWidth() * 0.35f) &&
            static_cast<float>(position.x) <= right + 4.0f)
            return start;
    }
    return -1;
}

void SeqEditor::setNoteEnd(int start, int end)
{
    const int oldEnd = noteEnd(start);
    end = juce::jlimit(start, steps() - 1, end);
    for (int k = start; k <= juce::jmax(end, oldEnd); ++k)
    {
        auto s = bank.step(element, genre, slot, k);
        if (k > start && k <= end && s.on) // pulled over a note: it is replaced
            s = {};
        s.tie = k < end;
        bank.setStep(element, genre, slot, k, s);
    }
}

void SeqEditor::keyPlayed(int note, int playedRoot)
{
    const int root = playedRoot >= 0 ? playedRoot : (keysRoot >= 0 ? keysRoot : (keysRoot = note));
    int semitones = note - root;
    while (semitones > highest) // folded by octaves into the editor's two octaves
        semitones -= 12;
    while (semitones < lowest)
        semitones += 12;
    const int count = steps();
    cursor = juce::jlimit(0, count - 1, cursor);
    if (bank.step(element, genre, slot, cursor).on)
        setNoteEnd(cursor, cursor); // replaced: the new note is one step long
    auto step = bank.step(element, genre, slot, cursor);
    step.on = true;
    step.tie = false;
    step.semitones = static_cast<std::int8_t>(semitones);
    bank.setStep(element, genre, slot, cursor, step);
    cursor = (cursor + 1) % count; // and on to the next step
    changed();
}

void SeqEditor::takeKeys()
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(true);
    grabKeyboardFocus();
}

bool SeqEditor::keyPressed(const juce::KeyPress& key)
{
    if (key.isKeyCode(juce::KeyPress::leftKey) || key.isKeyCode(juce::KeyPress::rightKey))
        moveCursor(key.isKeyCode(juce::KeyPress::leftKey) ? -1 : 1);
    else if (key.isKeyCode(juce::KeyPress::backspaceKey))
        eraseBeforeCursor();
    else if (key.isKeyCode(juce::KeyPress::deleteKey))
        eraseAtCursor();
    else if (key.isKeyCode(juce::KeyPress::escapeKey) && onClose)
        onClose();
    else
    {
        // rc.12 (Saar, in Cubase: space stopped, but would not start again): any other key gives
        // the keyboard back to Cubase at once, so the next one goes straight there. Click in the
        // editor to use the arrows again.
        giveAwayKeyboardFocus();
        return false;
    }
    return true;
}

void SeqEditor::moveCursor(int by)
{
    const int count = steps();
    cursor = ((cursor + by) % count + count) % count;
    repaint();
}

void SeqEditor::eraseAtCursor()
{
    const int count = steps();
    cursor = juce::jlimit(0, count - 1, cursor);
    if (sounding(cursor))
    {
        const int start = noteStart(cursor);
        setNoteEnd(start, start); // the whole note, with its length
        auto step = bank.step(element, genre, slot, start);
        step.on = false;
        step.tie = false;
        bank.setStep(element, genre, slot, start, step);
    }
    changed();
}

void SeqEditor::eraseBeforeCursor()
{
    moveCursor(-1);
    eraseAtCursor();
}

void SeqEditor::mouseMove(const juce::MouseEvent& e)
{
    // The step under the mouse is where the next key goes.
    if (grid.contains(e.getPosition()))
    {
        const int at =
            juce::jlimit(0, steps() - 1, (e.getPosition().x - grid.getX()) * steps() / grid.getWidth());
        if (at != cursor)
        {
            cursor = at;
            repaint();
        }
    }
    setMouseCursor(edgeAt(e.getPosition()) >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                                                : juce::MouseCursor::NormalCursor);
}

bool SeqEditor::sounding(int step) const
{
    // On, or held: the step before sounds and ties on (the pattern's start never continues one).
    for (int at = step;; --at)
    {
        if (bank.step(element, genre, slot, at).on)
            return true;
        if (at == 0 || !bank.step(element, genre, slot, at - 1).tie)
            return false;
    }
}

void SeqEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (resizing >= 0)
    {
        // The step under the mouse becomes the note's last (never before its start).
        const int count = steps();
        const int under = juce::jlimit(
            0, count - 1, (e.getPosition().x - grid.getX()) * count / juce::jmax(1, grid.getWidth()));
        if (const int end = juce::jmax(resizing, under); end != noteEnd(resizing))
        {
            setNoteEnd(resizing, end);
            changed();
        }
        return;
    }
    if (!painting)
        return;
    const auto hit = hitAt(e.getPosition());
    if (hit.lane != Lane::notes)
        return;
    auto step = bank.step(element, genre, slot, hit.step);
    const bool on = !paintingRests;
    if (step.on == on && (!on || step.semitones == hit.semitones))
        return;
    if (!on && step.on)
    {
        setNoteEnd(hit.step, hit.step); // an erased note takes its length with it
        step = bank.step(element, genre, slot, hit.step);
    }
    else if (on && !step.on)
        step.tie = false; // a new note is one step long
    step.on = on;
    if (on)
        step.semitones = static_cast<std::int8_t>(hit.semitones);
    bank.setStep(element, genre, slot, hit.step, step);
    changed();
}

void SeqEditor::mouseUp(const juce::MouseEvent&)
{
    painting = false;
    resizing = -1;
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
    // Beat lines: every 4 steps at 1/16, every 8 at 1/32 (and the 16ths fainter).
    const int count = steps();
    const int perBeat = count / (4 * bank.bars(element, genre, slot)); // steps in a beat
    for (int step = 0; step <= count; ++step)
    {
        const float x = cell(step, 0).getX();
        const bool beat = step % perBeat == 0;
        const bool sixteenth = step % (perBeat / 4) == 0;
        g.setColour(colours::lcdInk.withAlpha(beat ? 0.35f : (sixteenth ? 0.12f : 0.06f)));
        g.fillRect(x - 0.5f, static_cast<float>(grid.getY()), beat ? 1.5f : 1.0f,
                   static_cast<float>(grid.getHeight()));
    }
    // rc.9: where the next key goes (rc.10: and what the arrows move, Backspace and Delete erase)
    {
        const auto column = cell(juce::jlimit(0, count - 1, cursor), highest)
                                .withHeight(static_cast<float>(grid.getHeight()));
        g.setColour(colours::accent.withAlpha(0.18f));
        g.fillRect(column);
        g.setColour(colours::accent.withAlpha(0.8f));
        g.drawRect(column, 1.5f);
    }
    if (playStep >= 0 && playStep < count)
    {
        g.setColour(colours::ledOn.withAlpha(0.25f));
        g.fillRect(cell(playStep, highest).withHeight(static_cast<float>(grid.getHeight())));
    }

    // The steps: a note block (one long block over the steps its ties hold), its slide into the
    // next, rests as a dash on the root line.
    int heldSemitones = 0;
    bool held = false; // the step before sounds and ties on
    bool heldSlide = false;
    for (int step = 0; step < count; ++step)
    {
        const auto s = bank.step(element, genre, slot, step);
        // The slide of a tied note, from where it ends into the next step.
        const auto drawSlide = [&](juce::Rectangle<float> block)
        {
            if (step + 1 >= count)
                return;
            const auto next = bank.step(element, genre, slot, step + 1);
            const float y2 =
                next.on ? cell(step + 1, juce::jlimit(lowest, highest, static_cast<int>(next.semitones)))
                              .getCentreY()
                        : block.getCentreY();
            g.setColour(colours::lcdInk.withAlpha(0.65f));
            g.drawLine(block.getRight(), block.getCentreY(), cell(step + 1, 0).getX() + 4.0f, y2, 2.0f);
        };
        // rc.9: a grip on each note's right edge, to drag its length.
        const auto grip = [&](juce::Rectangle<float> block)
        {
            g.setColour(colours::panel.withAlpha(0.85f));
            g.fillRect(block.getRight() - 4.0f, block.getY() + 2.0f, 1.5f, block.getHeight() - 4.0f);
        };
        if (!s.on && held)
        {
            const auto block = cell(step, juce::jlimit(lowest, highest, heldSemitones)).reduced(0.0f, 1.0f);
            g.setColour(colours::lcdInk.withAlpha(0.45f));
            g.fillRect(block.withTrimmedRight(2.0f));
            held = s.tie && step + 1 < count && !bank.step(element, genre, slot, step + 1).on;
            if (!held)
                grip(block.withTrimmedRight(2.0f));
            if (!held && heldSlide)
                drawSlide(block.withTrimmedRight(2.0f));
            continue;
        }
        if (!s.on)
        {
            g.setColour(colours::lcdInk.withAlpha(0.35f));
            g.fillRect(
                cell(step, 0).reduced(cell(step, 0).getWidth() * 0.3f, cell(step, 0).getHeight() * 0.42f));
            held = false;
            continue;
        }
        heldSemitones = s.semitones;
        heldSlide = s.slide;
        held = s.tie && step + 1 < count && !bank.step(element, genre, slot, step + 1).on;
        const auto block = cell(step, juce::jlimit(lowest, highest, static_cast<int>(s.semitones)))
                               .reduced(2.0f, 1.0f)
                               .withTrimmedRight(s.tie ? -2.0f : 0.0f);
        g.setColour(s.accent ? colours::lcdInk : colours::lcdInk.withAlpha(0.65f));
        g.fillRect(block);
        if (!held)
            grip(block);
        if (s.slide && !held)
            drawSlide(block);
    }

    // ACC and SLIDE lanes, and the step numbers.
    drawPanelLabel(g, "Acc", accentLane.withX(labels.getX()).withWidth(labels.getWidth()),
                   juce::Justification::centredRight, 9.5f);
    drawPanelLabel(g, "Slide", slideLane.withX(labels.getX()).withWidth(labels.getWidth()),
                   juce::Justification::centredRight, 9.5f);
    for (int step = 0; step < count; ++step)
    {
        const auto s = bank.step(element, genre, slot, step);
        for (const auto lane : {Lane::accent, Lane::slide})
        {
            const auto box = toggle(lane, step);
            const bool usable = s.on;
            const bool lit = usable && (lane == Lane::accent ? s.accent : s.slide);
            g.setColour(lit ? colours::ledOn : (usable ? colours::paper : colours::panel));
            g.fillRect(box);
            g.setColour(colours::ink.withAlpha(usable ? 1.0f : 0.25f));
            g.drawRect(box, 1.2f);
        }
        // At 1/32 the numbers count 16ths ("1", then "." for the 32nd between).
        const bool fineGrid = bank.isFine(element, genre, slot);
        const bool onSixteenth = !fineGrid || step % 2 == 0;
        const int number = (fineGrid ? step / 2 : step) % patterns::numSteps + 1; // 1..16 in each bar
        const bool beat = step % perBeat == 0;
        g.setColour(colours::ink.withAlpha(beat ? 1.0f : 0.5f));
        g.setFont(font(9.5f, beat));
        const float width = static_cast<float>(numbers.getWidth()) / static_cast<float>(count);
        g.drawText(onSixteenth ? juce::String(number) : juce::String("."),
                   juce::Rectangle<float>(numbers.getX() + step * width, static_cast<float>(numbers.getY()),
                                          width, static_cast<float>(numbers.getHeight())),
                   juce::Justification::centred);
    }
}

} // namespace elementary::ui
