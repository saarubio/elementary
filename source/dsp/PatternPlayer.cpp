#include "dsp/PatternPlayer.h"

#include <algorithm>

namespace elementary::dsp
{
namespace
{

constexpr int channel = 1;
constexpr double lateStartWindow = 0.33; // a key pressed this early into a step still plays that step
constexpr double slideOverlap = 0.03;    // a slide holds into the next step for legato

bool isSeq(choices::PlayPattern pattern) noexcept
{
    return pattern == choices::PlayPattern::seqA || pattern == choices::PlayPattern::seqB ||
           pattern == choices::PlayPattern::seqC;
}

int patternIndex(choices::PlayPattern pattern) noexcept
{
    switch (pattern)
    {
    case choices::PlayPattern::seqA:
    case choices::PlayPattern::arpA:
        return 0;
    case choices::PlayPattern::seqB:
    case choices::PlayPattern::arpB:
        return 1;
    case choices::PlayPattern::seqC:
    case choices::PlayPattern::arpC:
        return 2;
    case choices::PlayPattern::off:
    case choices::PlayPattern::arpPlain:
        break;
    }
    return 0;
}

// Which slides a pattern keeps when Acid's Slide asks for fewer (v1.2): each step has a fixed
// rank in (0, 1], so the same slides drop out first every time. use = 1 keeps them all.
bool keepsSlide(int step, float use) noexcept
{
    auto x = static_cast<juce::uint32>(step) * 2654435761u + 0x9e3779b9u;
    x ^= x >> 15;
    x *= 0x2c1b3c6dU;
    x ^= x >> 12;
    const float rank = 0.05f + 0.95f * static_cast<float>(x & 0xffff) / 65535.0f;
    return rank <= use;
}

juce::uint8 velocityFor(int base, bool accent, choices::Element element) noexcept
{
    // A 303 has no key velocity: Acid's steps are accented or not, whatever the key (v1.2).
    if (element == choices::Element::acid)
        return static_cast<juce::uint8>(accent ? 127 : 64);
    return static_cast<juce::uint8>(juce::jlimit(1, 127, accent ? base + 30 : base - 12));
}

} // namespace

void PatternPlayer::prepare(double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    reset();
}

void PatternPlayer::reset() noexcept
{
    numHeld = 0;
    numShown.store(0);
    tieEnd = -1.0;
    for (auto& s : sounding)
        s.note = -1;
    directNotes.fill(false);
    running = false;
    lastStep = -1;
    lastPlayedStep = -1;
    arpCounter = 0;
    hasHistory = false;
}

void PatternPlayer::process(const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples,
                            const Transport& transport, const EngineSettings& settings) noexcept
{
    out.clear();
    kicks.count = 0;
    Block block;
    block.out = &out;
    block.settings = &settings;
    block.ppqStart = transport.ppqAtStart;
    block.ppqPerSample = transport.bpm / 60.0 / sampleRate;
    block.hostPlaying = transport.playing;
    block.lastSample = juce::jmax(0, numSamples - 1);
    if (block.ppqPerSample <= 0.0)
        return;

    const auto pattern = settings.play.pattern;
    const bool active = pattern != choices::PlayPattern::off;

    // Pattern switched on or off, or to another pattern.
    if (pattern != lastPattern)
    {
        if (lastPattern != choices::PlayPattern::off)
            releaseAll(block, 0);
        if (active && lastPattern == choices::PlayPattern::off)
        {
            // Keys already down were sounding directly: hand them over to the pattern.
            for (int note = 0; note < 128; ++note)
                if (directNotes[static_cast<size_t>(note)])
                    out.addEvent(juce::MidiMessage::noteOff(channel, note), 0);
            directNotes.fill(false);
        }
        if (!active)
        {
            running = false;
            numHeld = 0;
        }
        else if (numHeld > 0)
        {
            running = false;
            start(block, 0);
        }
        arpCounter = 0;
        lastPattern = pattern;
    }

    // Latch switched off, the host stopped, or the standalone's space bar: only the keys
    // still down remain.
    const bool hostStopped = hasHistory && wasHostPlaying && !transport.playing;
    if ((lastLatch && !settings.play.latch) || hostStopped || latchReleaseRequested.exchange(false))
    {
        int kept = 0;
        for (int i = 0; i < numHeld; ++i)
            if (held[static_cast<size_t>(i)].physical)
                held[static_cast<size_t>(kept++)] = held[static_cast<size_t>(i)];
        numHeld = kept;
        if (numHeld == 0 && running)
            stop(block, 0);
    }
    lastLatch = settings.play.latch;

    // rc.11: PLAY / STOP.
    const auto elementIndex = static_cast<size_t>(juce::jlimit(0, 3, static_cast<int>(settings.element)));
    if (stopRequested.exchange(false))
    {
        numHeld = 0;
        if (running)
            stop(block, 0);
    }
    if (playRequested.exchange(false) && active && numHeld == 0 && remembered[elementIndex].count > 0)
    {
        const auto& memory = remembered[elementIndex];
        for (int i = 0; i < memory.count; ++i)
        {
            held[static_cast<size_t>(i)] = memory.keys[static_cast<size_t>(i)];
            held[static_cast<size_t>(i)].physical = false; // kept, as Latch keeps them
            held[static_cast<size_t>(i)].order = ++pressCounter;
        }
        numHeld = memory.count;
        running = false;
        start(block, 0);
    }

    // rc.15: a loaded jam's keys, played from as if latched (none: the element stops).
    if (keysRequested.load(std::memory_order_acquire))
    {
        if (active)
            releaseAll(block, 0);
        numHeld = active && settings.play.latch ? juce::jlimit(0, maxHeld, numWanted.load()) : 0;
        for (int i = 0; i < numHeld; ++i)
        {
            const int key = wantedKeys[static_cast<size_t>(i)].load();
            held[static_cast<size_t>(i)] = {key & 0x7f, key >> 8, ++pressCounter, false};
        }
        keysRequested.store(false, std::memory_order_release);
        running = false;
        if (numHeld > 0)
            start(block, 0);
    }

    // A jump in time (loop, locate, start or stop): end what sounds and re-lock to the grid.
    if (running && hasHistory &&
        (transport.playing != wasHostPlaying ||
         std::abs(transport.ppqAtStart - expectedPpq) > block.ppqPerSample * 4.0 + 1.0e-9))
    {
        releaseAll(block, 0);
        const auto g = grid(settings);
        if (transport.playing || gridLocked)
        {
            anchor = 0.0;
            const auto index = fineIndexAt(g, transport.ppqAtStart);
            // Starting exactly on a step (Cubase start from a bar) plays that step.
            lastStep = fineStart(g, index) >= transport.ppqAtStart - 1.0e-9 ? index - 1 : index;
            joining = !(transport.playing && lastStep == index && joinHeldStep(block, index, 0));
        }
        else
        {
            anchor = transport.ppqAtStart;
            lastStep = -1;
        }
    }

    for (const auto metadata : in)
    {
        const auto message = metadata.getMessage();
        const int sample = juce::jlimit(0, juce::jmax(0, numSamples - 1), metadata.samplePosition);
        advanceTo(block, sample);

        if (message.isNoteOn())
        {
            if (active)
                handleNoteOn(block, message.getNoteNumber(), message.getVelocity(), sample);
            else
            {
                directNotes[static_cast<size_t>(message.getNoteNumber())] = true;
                out.addEvent(message, sample);
            }
        }
        else if (message.isNoteOff())
        {
            if (active)
                handleNoteOff(block, message.getNoteNumber(), sample);
            else
            {
                directNotes[static_cast<size_t>(message.getNoteNumber())] = false;
                out.addEvent(message, sample);
            }
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            numHeld = 0;
            directNotes.fill(false);
            if (running)
                stop(block, sample);
            out.addEvent(message, sample);
        }
        else
        {
            out.addEvent(message, sample); // pitch bend, sustain, other controllers
        }
    }
    advanceTo(block, numSamples);

    // rc.11: what PLAY comes back to.
    if (numHeld > 0 && active)
    {
        auto& memory = remembered[elementIndex];
        memory.count = numHeld;
        for (int i = 0; i < numHeld; ++i)
            memory.keys[static_cast<size_t>(i)] = held[static_cast<size_t>(i)];
    }

    for (int i = 0; i < numHeld; ++i)
        shownKeys[static_cast<size_t>(i)].store(held[static_cast<size_t>(i)].note |
                                                held[static_cast<size_t>(i)].velocity << 8);
    numShown.store(active ? numHeld : 0);

    hasHistory = true;
    expectedPpq = transport.ppqAtStart + numSamples * block.ppqPerSample;
    wasHostPlaying = transport.playing;
}

void PatternPlayer::advanceTo(Block& block, int endSample) noexcept
{
    const auto g = grid(*block.settings);
    // The sample a moment falls on. Host positions carry tiny rounding errors: a step due at
    // 30000.0000001 samples plays at 30000.
    const auto due = [&block](double beats)
    { return static_cast<int>(std::ceil((beats - block.ppqStart) / block.ppqPerSample - 1.0e-4)); };

    while (true)
    {
        // The earliest of: a pending note-off, the next step, among those that fall on a sample
        // before endSample. v1.6: one that falls on the block's end waits for the next block (it
        // used to play on the last sample, a sample early, so where blocks ended changed the timing).
        double nextOff = 0.0;
        int offSlot = -1;
        for (int i = 0; i < maxSounding; ++i)
        {
            const auto& s = sounding[static_cast<size_t>(i)];
            if (s.note >= 0 && due(s.offBeats) < endSample && (offSlot < 0 || s.offBeats < nextOff))
            {
                nextOff = s.offBeats;
                offSlot = i;
            }
        }
        const double nextStep = running ? anchor + fineStart(g, lastStep + 1) : 0.0;
        const bool stepFirst = running && due(nextStep) < endSample && (offSlot < 0 || nextStep < nextOff);
        if (!stepFirst && offSlot < 0)
            break;

        const double when = stepFirst ? nextStep : nextOff;
        const int sample =
            juce::jlimit(block.position, juce::jmax(block.position, block.lastSample), due(when));
        if (stepFirst)
        {
            ++lastStep;
            triggerStep(block, lastStep, sample);
        }
        else
        {
            auto& s = sounding[static_cast<size_t>(offSlot)];
            block.out->addEvent(juce::MidiMessage::noteOff(channel, s.note), sample);
            s.note = -1;
        }
        block.position = sample;
    }
    block.position = juce::jmax(block.position, endSample);
}

// v1.6: the note length for a step starting at beats: the Length knob, moved by the routes on
// Length. An LFO is read where the song is (a retriggered one restarts on this very step, so it
// gives its start value); Velocity is the step's own. Route smoothing does not apply: one value
// per step. Like a knob route, a depth is a share of the knob's travel.
double PatternPlayer::lengthAt(const EngineSettings& s, double beats, float velocity) noexcept
{
    constexpr float low = 0.05f, high = 1.0f; // the Length knob's travel
    float moved = (juce::jlimit(low, high, s.play.length) - low) / (high - low);
    for (const auto& route : s.routes)
    {
        if (!route.isActive() || route.destination != modulation::destination::playLength)
            continue;
        const auto& modulator = s.modulators[static_cast<size_t>(route.source - 1)];
        float swing = 0.0f;
        if (modulator.type == modulation::Type::lfo)
        {
            const auto& lfo = modulator.lfo;
            const float raw = Lfo::rawAt(lfo.retrigger ? 0.0 : beats, lfo.beats, lfo.shape, lfo.phase,
                                         lfo.flow, static_cast<size_t>(route.source - 1));
            swing = lfo.unipolar ? 0.5f + 0.5f * raw : raw;
        }
        else if (modulator.type == modulation::Type::velocity)
            swing = velocity;
        else
            continue; // an envelope restarts with the step: nothing to read
        moved += swing * route.depth;
    }
    return static_cast<double>(low + (high - low) * juce::jlimit(0.0f, 1.0f, moved));
}

void PatternPlayer::triggerStep(Block& block, std::int64_t index, int sample) noexcept
{
    const auto& s = *block.settings;
    const auto g = grid(s);
    // index counts 32nds (rc.8). v1.7: the kick on every beat, whatever the step plays.
    if (s.dip.on && index - StepGrid::floorDiv(index, 8) * 8 == 0) // v1.8: the beats the bass dips on
        kicks.add(sample);
    const bool seq = isSeq(s.play.pattern);
    const int slot = seq ? patternIndex(s.play.pattern) : 0;
    const int length = seq && bank != nullptr
                           ? bank->length(static_cast<int>(s.element), static_cast<int>(s.genre), slot)
                           : patterns::numSteps;
    const bool fine =
        seq && bank != nullptr && bank->isFine(static_cast<int>(s.element), static_cast<int>(s.genre), slot);
    const int unit = fine ? 1 : 2; // 32nds per step
    if (index - StepGrid::floorDiv(index, unit) * unit != 0)
        return;
    const auto stepCount = StepGrid::floorDiv(index, unit);
    const auto step = static_cast<int>(stepCount - StepGrid::floorDiv(stepCount, length) * length);
    const double start = anchor + fineStart(g, index);
    double stepLength = fineStart(g, index + unit) - fineStart(g, index);
    lastPlayedStep = step;

    int note = -1;
    bool accent = false;
    bool slide = false;
    int velocity = 100;
    const int root = rootNote(velocity);
    if (root < 0)
        return;
    lastRoot = root;

    // v1.8.0-rc.3, Kick: a step that plays is a hit ("!" full, else softer); Beat: every beat. Held
    // or latched keys run it, as for the others; no notes.
    if (s.element == choices::Element::kick)
    {
        if (s.kickBeat)
        {
            if (index - StepGrid::floorDiv(index, 8) * 8 == 0)
                kicks.add(sample);
            return;
        }
        const auto hit =
            bank != nullptr
                ? bank->step(static_cast<int>(s.element), static_cast<int>(s.genre), slot, step)
                : patterns::seqPattern(s.element, s.genre, slot).steps[static_cast<size_t>(step % 16)];
        if (hit.on)
            kicks.add(sample, hit.accent ? 1.0f : 0.7f);
        return;
    }

    double heldBefore = 0.0; // rc.8: the tied steps before the last one, held in full
    if (seq)
    {
        const auto stepAt = [&](int at)
        {
            return bank != nullptr
                       ? bank->step(static_cast<int>(s.element), static_cast<int>(s.genre), slot, at)
                       : patterns::seqPattern(s.element, s.genre, slot)
                             .steps[static_cast<size_t>(at % patterns::numSteps)];
        };
        const auto seqStep = stepAt(step);
        if (!seqStep.on)
        {
            // A rest, or a step a tie holds through: nothing new starts. Except for a key that
            // came in the middle of the held note: it joins here.
            if (joining)
                joinHeldStep(block, index, sample);
            return;
        }
        joining = false;
        if (s.element == choices::Element::pad)
        {
            triggerChord(block, index, sample, seqStep, velocity, unit, length);
            return;
        }
        // A tie holds the note on through the steps after it that play nothing (to the pattern's end).
        int last = step;
        for (auto tied = seqStep; tied.tie && last + 1 < length && !stepAt(last + 1).on;)
            tied = stepAt(++last);
        if (last > step)
        {
            const auto lastIndex = index + static_cast<std::int64_t>(last - step) * unit;
            heldBefore = fineStart(g, lastIndex) - fineStart(g, index);
            stepLength = fineStart(g, lastIndex + unit) - fineStart(g, lastIndex);
        }
        note = root + seqStep.semitones;
        accent = seqStep.accent;
        slide = seqStep.slide && keepsSlide(step, s.play.slideUse); // a tied note slides from its end
    }
    else
    {
        const bool plain = s.play.pattern == choices::PlayPattern::arpPlain;
        const auto& arp = plain ? patterns::plainArp
                                : patterns::arpPattern(s.element, s.genre, patternIndex(s.play.pattern));
        const auto& arpStep = arp.steps[static_cast<size_t>(step)];
        if (!arpStep.on)
            return;
        std::array<int, maxHeld + 2> tones{};
        std::array<int, maxHeld + 2> played{};
        const int count = collectTones(tones.data(), played.data(), !plain);
        note =
            patterns::arpNote(arp.order, tones.data(), played.data(), count, arpCounter++, s.play.arpOctaves);
        accent = arpStep.accent;
    }

    while (note > 127)
        note -= 12;
    while (note < 0)
        note += 12;

    // Retrigger: the same note still sounding ends first (a slide's tail is cut here).
    for (auto& sound : sounding)
        if (sound.note == note)
        {
            block.out->addEvent(juce::MidiMessage::noteOff(channel, note), sample);
            sound.note = -1;
        }

    const auto noteVelocity = velocityFor(velocity, accent, s.element);
    block.out->addEvent(juce::MidiMessage::noteOn(channel, note, noteVelocity), sample);

    const double noteLength =
        slide ? stepLength * (1.0 + slideOverlap)
              : stepLength * lengthAt(s, start, static_cast<float>(noteVelocity) / 127.0f);
    auto* free = std::find_if(sounding.begin(), sounding.end(), [](const Sounding& x) { return x.note < 0; });
    if (free == sounding.end()) // all busy: end the oldest-ending note now
    {
        free = std::min_element(sounding.begin(), sounding.end(),
                                [](const Sounding& a, const Sounding& b) { return a.offBeats < b.offBeats; });
        block.out->addEvent(juce::MidiMessage::noteOff(channel, free->note), sample);
    }
    free->note = note;
    // Ends just before the next step at 100% so the next note always retriggers. A tied note: the
    // Length knob shortens only its last step.
    free->offBeats = start + heldBefore + juce::jmin(noteLength, stepLength * (slide ? 2.0 : 0.995));
}

// v1.5, Pad: the step plays every held note (moved by the step's semitones). A tie ("~") holds the
// chord until the next step that plays; otherwise the Length knob sets how long it sounds.
void PatternPlayer::triggerChord(Block& block, std::int64_t index, int sample, const patterns::SeqStep& step,
                                 int velocity, int unit, int length) noexcept
{
    const auto& s = *block.settings;
    const auto g = grid(s);
    const double start = anchor + fineStart(g, index);
    const auto v = static_cast<int>(velocityFor(velocity, step.accent, s.element));
    const int slot = patternIndex(s.play.pattern);
    const auto stepCount = StepGrid::floorDiv(index, unit);
    const auto here = static_cast<int>(stepCount - StepGrid::floorDiv(stepCount, length) * length);
    const auto stepAt = [&](int at)
    {
        at = ((at % length) + length) % length;
        return bank != nullptr ? bank->step(static_cast<int>(s.element), static_cast<int>(s.genre), slot, at)
                               : patterns::seqPattern(s.element, s.genre, slot)
                                     .steps[static_cast<size_t>(at % patterns::numSteps)];
    };
    // rc.8: a tie ("_") holds the chord through the steps after it that play nothing; the Length
    // knob shortens only the last.
    int last = here;
    for (auto tied = step; tied.tie && last + 1 < length && !stepAt(last + 1).on;)
        tied = stepAt(++last);
    const auto lastIndex = index + static_cast<std::int64_t>(last - here) * unit;
    double end = anchor + fineStart(g, lastIndex) +
                 (fineStart(g, lastIndex + unit) - fineStart(g, lastIndex)) *
                     lengthAt(s, start, static_cast<float>(v) / 127.0f);
    if (step.slide)
    {
        int gap = 1;
        for (; gap < length; ++gap)
            if (stepAt(here + gap).on)
                break;
        // Just past the next step, so that step comes first: another tie carries the chord on.
        end = anchor + fineStart(g, index + static_cast<std::int64_t>(gap) * unit) + 1.0e-6;
    }
    // rc.2 (Saar: a re-trigger effect): a tie that follows a tie holds the chord through, as one
    // long note. Before, "Held" struck the chord again each bar, restarting its envelopes.
    const bool carry = step.slide && tieEnd >= start - 1.0e-6;
    tieEnd = step.slide ? end : -1.0;
    tieSemitones = step.semitones;
    tieVelocity = v;
    for (int i = 0; i < numHeld; ++i)
    {
        int note = held[static_cast<size_t>(i)].note + step.semitones;
        while (note > 127)
            note -= 12;
        while (note < 0)
            note += 12;
        auto sound = std::find_if(sounding.begin(), sounding.end(),
                                  [note](const Sounding& x) { return x.note == note; });
        if (carry && sound != sounding.end())
            sound->offBeats = end;
        else
            startSounding(block, note, v, sample, end);
    }
}

// v1.5, Pad: while a tied chord holds, a chord change is heard at once (not a bar later): keys let go
// stop, new keys start, the notes kept go on untouched. Without a tie the next step plays it.
void PatternPlayer::followChord(Block& block, int sample) noexcept
{
    if (block.settings->element != choices::Element::pad || !isSeq(block.settings->play.pattern) ||
        !running || tieEnd <= beatsAt(block, sample))
        return;
    auto wanted = [this](int note)
    {
        for (int i = 0; i < numHeld; ++i)
        {
            int n = held[static_cast<size_t>(i)].note + tieSemitones;
            while (n > 127)
                n -= 12;
            while (n < 0)
                n += 12;
            if (n == note)
                return true;
        }
        return false;
    };
    for (auto& sound : sounding)
        if (sound.note >= 0 && !wanted(sound.note))
        {
            block.out->addEvent(juce::MidiMessage::noteOff(channel, sound.note), sample);
            sound.note = -1;
        }
    for (int i = 0; i < numHeld; ++i)
    {
        int note = held[static_cast<size_t>(i)].note + tieSemitones;
        while (note > 127)
            note -= 12;
        while (note < 0)
            note += 12;
        if (std::none_of(sounding.begin(), sounding.end(),
                         [note](const Sounding& x) { return x.note == note; }))
            startSounding(block, note, tieVelocity, sample, tieEnd);
    }
}

void PatternPlayer::startSounding(Block& block, int note, int velocity, int sample, double offBeats) noexcept
{
    for (auto& sound : sounding)
        if (sound.note == note)
        {
            block.out->addEvent(juce::MidiMessage::noteOff(channel, note), sample);
            sound.note = -1;
        }
    block.out->addEvent(juce::MidiMessage::noteOn(channel, note, static_cast<juce::uint8>(velocity)), sample);
    auto* slot = std::find_if(sounding.begin(), sounding.end(), [](const Sounding& x) { return x.note < 0; });
    if (slot == sounding.end())
    {
        slot = std::min_element(sounding.begin(), sounding.end(),
                                [](const Sounding& a, const Sounding& b) { return a.offBeats < b.offBeats; });
        block.out->addEvent(juce::MidiMessage::noteOff(channel, slot->note), sample);
    }
    slot->note = note;
    slot->offBeats = offBeats;
}

void PatternPlayer::handleNoteOn(Block& block, int note, int velocity, int sample) noexcept
{
    bool anyPhysical = false;
    for (int i = 0; i < numHeld; ++i)
        anyPhysical = anyPhysical || held[static_cast<size_t>(i)].physical;

    // Latched notes are replaced by the next chord played after letting go of everything.
    if (!anyPhysical && block.settings->play.latch)
        numHeld = 0;

    for (int i = 0; i < numHeld; ++i)
        if (held[static_cast<size_t>(i)].note == note)
        {
            auto& h = held[static_cast<size_t>(i)];
            h.physical = true;
            h.velocity = velocity;
            h.order = ++pressCounter;
            return;
        }

    if (numHeld == maxHeld) // full: forget the oldest
    {
        std::rotate(held.begin(), held.begin() + 1, held.begin() + maxHeld);
        --numHeld;
    }
    held[static_cast<size_t>(numHeld++)] = {note, velocity, ++pressCounter, true};

    if (!running)
        start(block, sample);
    else
        followChord(block, sample);
}

void PatternPlayer::handleNoteOff(Block& block, int note, int sample) noexcept
{
    for (int i = 0; i < numHeld; ++i)
    {
        auto& h = held[static_cast<size_t>(i)];
        if (h.note != note)
            continue;
        if (block.settings->play.latch)
        {
            h.physical = false;
        }
        else
        {
            std::copy(held.begin() + i + 1, held.begin() + numHeld, held.begin() + i);
            --numHeld;
        }
        break;
    }
    if (numHeld == 0 && running)
        stop(block, sample);
    else
        followChord(block, sample);
}

void PatternPlayer::start(Block& block, int sample) noexcept
{
    running = true;
    arpCounter = 0;
    const auto g = grid(*block.settings);
    const double now = beatsAt(block, sample);

    if (!block.hostPlaying && !gridLocked)
    {
        anchor = now; // free-running: the pattern starts on this key
        lastStep = -1;
        joining = false;
        return;
    }

    anchor = 0.0;
    // (the late-start window is a share of a 16th, as before; a 32nd's share of it)
    const auto index = fineIndexAt(g, now);
    const double into = (now - fineStart(g, index)) / (2.0 * (fineStart(g, index + 1) - fineStart(g, index)));
    if (!block.hostPlaying && block.settings->play.latch) // rc.4, Jam latched: from the next step
    {
        lastStep = fineStart(g, index) >= now - 1.0e-9 ? index - 1 : index;
        joining = true; // a held chord is joined on that step
        return;
    }
    lastStep = into < lateStartWindow ? index - 1 : index; // a little late still plays this step, now
    joining = lastStep != index || !joinHeldStep(block, index, sample);
}

// rc.15 (Saar: silence for a bar or two in Cubase when I play the Pad): a pattern can hold one
// note for a whole bar ("0~", or a tie). A key pressed after that note's own step waited for the
// next one. Now it joins the note the pattern is holding, for what is left of it.
bool PatternPlayer::joinHeldStep(Block& block, std::int64_t index, int sample) noexcept
{
    const auto& s = *block.settings;
    if (!isSeq(s.play.pattern) || s.element == choices::Element::kick || bank == nullptr)
        return true; // nothing is ever held
    const int element = static_cast<int>(s.element), genre = static_cast<int>(s.genre);
    const int slot = patternIndex(s.play.pattern);
    const int length = bank->length(element, genre, slot);
    const int unit = bank->isFine(element, genre, slot) ? 1 : 2;
    const auto now = StepGrid::floorDiv(index, unit);
    const auto wrap = [length](std::int64_t count)
    { return static_cast<int>(count - StepGrid::floorDiv(count, length) * length); };
    // Back to the last step that plays, as long as what lies between is held.
    const bool pad = s.element == choices::Element::pad;
    auto from = now;
    while (now - from < length && !bank->step(element, genre, slot, wrap(from)).on)
        --from;
    const auto onset = bank->step(element, genre, slot, wrap(from));
    if (!onset.on)
        return false;
    bool holds = pad && onset.slide;
    if (!holds && wrap(from) <= wrap(now)) // a tie chain never wraps past the pattern's end
    {
        holds = true;
        for (auto k = from; k < now; ++k)
            holds = holds && bank->step(element, genre, slot, wrap(k)).tie;
        holds = holds && from < now; // a short step already under way is not struck late
    }
    if (!holds)
        return false;
    joining = false;
    triggerStep(block, from * unit, sample);
    lastPlayedStep = wrap(now);
    return true;
}

void PatternPlayer::stop(Block& block, int sample) noexcept
{
    running = false;
    releaseAll(block, sample);
}

void PatternPlayer::releaseAll(Block& block, int sample) noexcept
{
    tieEnd = -1.0;
    for (auto& s : sounding)
        if (s.note >= 0)
        {
            block.out->addEvent(juce::MidiMessage::noteOff(channel, s.note), sample);
            s.note = -1;
        }
}

juce::String PatternPlayer::heldKeys() const
{
    // Keys asked for and not taken yet (an unticked element) count as held.
    const bool waiting = hasKeysWaiting();
    const auto& from = waiting ? wantedKeys : shownKeys;
    juce::StringArray keys;
    for (int i = 0; i < juce::jlimit(0, maxHeld, (waiting ? numWanted : numShown).load()); ++i)
    {
        const int key = from[static_cast<size_t>(i)].load();
        keys.add(juce::String(key & 0x7f) + ":" + juce::String(key >> 8));
    }
    return keys.joinIntoString(" ");
}

void PatternPlayer::requestKeys(const juce::String& text)
{
    const auto keys = juce::StringArray::fromTokens(text, " ", "");
    int count = 0;
    for (const auto& key : keys)
        if (key.containsChar(':') && count < maxHeld)
        {
            const int note = juce::jlimit(0, 127, key.upToFirstOccurrenceOf(":", false, false).getIntValue());
            const int velocity =
                juce::jlimit(1, 127, key.fromFirstOccurrenceOf(":", false, false).getIntValue());
            wantedKeys[static_cast<size_t>(count++)].store(note | velocity << 8);
        }
    numWanted.store(count);
    keysRequested.store(true, std::memory_order_release);
}

int PatternPlayer::collectTones(int* tones, int* played, bool impliedChord) const noexcept
{
    if (numHeld == 0)
        return 0;
    if (numHeld == 1 && impliedChord)
    {
        // One key: its fifth and octave make the chord.
        const int root = held[0].note;
        tones[0] = played[0] = root;
        tones[1] = played[1] = root + 7;
        tones[2] = played[2] = root + 12;
        return 3;
    }
    std::array<Held, maxHeld> byOrder{};
    std::copy(held.begin(), held.begin() + numHeld, byOrder.begin());
    std::sort(byOrder.begin(), byOrder.begin() + numHeld,
              [](const Held& a, const Held& b) { return a.order < b.order; });
    for (int i = 0; i < numHeld; ++i)
    {
        played[i] = byOrder[static_cast<size_t>(i)].note;
        tones[i] = held[static_cast<size_t>(i)].note;
    }
    std::sort(tones, tones + numHeld);
    return numHeld;
}

int PatternPlayer::rootNote(int& velocity) const noexcept
{
    // The most recently pressed note leads the SEQ, so you can play bass lines by
    // changing the held key.
    int best = -1;
    std::uint32_t bestOrder = 0;
    for (int i = 0; i < numHeld; ++i)
    {
        const auto& h = held[static_cast<size_t>(i)];
        if (best < 0 || h.order > bestOrder)
        {
            best = h.note;
            bestOrder = h.order;
            velocity = h.velocity;
        }
    }
    return best;
}

} // namespace elementary::dsp
