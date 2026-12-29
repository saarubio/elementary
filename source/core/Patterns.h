#pragma once

#include "core/Choices.h"

#include <array>
#include <cstdint>

// The play strip's hand-made patterns: three SEQ and three ARP patterns per genre
// (Bassline). Patterns follow the note you hold, so there is no key setting.
//
// Notation, one token per 16th note, separated by spaces:
//   SEQ:  "."  rest     "0" "7" "-2" "12"  semitones from the held note
//         suffix "!" accent (louder, brighter)   suffix "~" slide into the next note
//   ARP:  "."  rest     "x"  play the next arp note     "X"  accented
// Everything here is constexpr: tables are built at compile time, nothing allocates.

namespace elementary::patterns
{

inline constexpr int numSteps = 16;
inline constexpr int maxSteps = 64; // rc.8: steps of 1/32; v1.8.0-rc.2: two bars of them

struct SeqStep
{
    bool on = false;
    std::int8_t semitones = 0;
    bool accent = false;
    bool slide = false;
    // rc.8: the note sounding on this step holds on through the next step (no new attack there),
    // unless the next step plays a note of its own. Kept on a rest step too, so a tie can run on
    // through several steps ("0_ _ ." is a note three... two steps long, then a rest).
    bool tie = false;
};

enum class ArpOrder
{
    rootFifth,  // alternate between the first two notes
    rootOctave, // the lowest note and its octave
    up,
    upDown,
    asPlayed,
    plain // the held notes in the order played, nothing added (v0.7)
};

struct SeqPattern
{
    const char* name;
    const char* description;
    std::array<SeqStep, numSteps> steps;
};

struct ArpStep
{
    bool on = false;
    bool accent = false;
};

struct ArpPattern
{
    const char* name;
    const char* description;
    ArpOrder order;
    std::array<ArpStep, numSteps> steps;
};

namespace detail
{

constexpr std::array<SeqStep, numSteps> parseSeq(const char* text)
{
    std::array<SeqStep, numSteps> steps{};
    int index = 0;
    const char* c = text;
    while (*c != '\0' && index < numSteps)
    {
        while (*c == ' ')
            ++c;
        if (*c == '\0')
            break;
        SeqStep step;
        if (*c == '.')
        {
            ++c;
        }
        else
        {
            bool negative = false;
            if (*c == '-')
            {
                negative = true;
                ++c;
            }
            int value = 0;
            while (*c >= '0' && *c <= '9')
                value = value * 10 + (*c++ - '0');
            step.on = true;
            step.semitones = static_cast<std::int8_t>(negative ? -value : value);
            while (*c == '!' || *c == '~')
            {
                step.accent = step.accent || *c == '!';
                step.slide = step.slide || *c == '~';
                ++c;
            }
        }
        steps[static_cast<size_t>(index++)] = step;
    }
    return steps;
}

constexpr std::array<ArpStep, numSteps> parseArp(const char* text)
{
    std::array<ArpStep, numSteps> steps{};
    int index = 0;
    for (const char* c = text; *c != '\0' && index < numSteps; ++c)
    {
        if (*c == ' ')
            continue;
        steps[static_cast<size_t>(index++)] = {*c == 'x' || *c == 'X', *c == 'X'};
    }
    return steps;
}

constexpr SeqPattern seq(const char* name, const char* description, const char* text)
{
    return {name, description, parseSeq(text)};
}

constexpr ArpPattern arp(const char* name, const char* description, ArpOrder order, const char* text)
{
    return {name, description, order, parseArp(text)};
}

// [genre][A, B, C]
inline constexpr std::array<std::array<SeqPattern, 3>, 3> bassSeq{{
    // Goa / retro psy: rolling 16ths that leave the kick's 16th empty.
    {{seq("Rolling", "Three 16ths after every kick", ". 0! 0 0  . 0! 0 0  . 0! 0 0  . 0! 0 0"),
      seq("Rolling octave", "Octave pops and a turnaround", ". 0! 0 12  . 0! 0 0  . 0! 12 0  . 0! 0 -2"),
      seq("Rolling melody", "Walks up a minor third and fourth", ". 0! 0 0  . 0! 0 3  . 0! 0 0  . 5! 3 0")}},
    // Melodic techno: sparser, under the sidechain, with slides.
    {{seq("Driving", "Two 16ths after the kick", ". 0! 0 .  . 0! 0 .  . 0! 0 .  . 0! 0 ."),
      seq("Slide groove", "Off-grid groove, slides into the third",
          ". 0! . 0  . 0! . 12  . 0! . 0  . 0~ 3! 0"),
      seq("Sparse", "Long notes with slides and a fifth", ". . 0!~ 0  . . . 7  . . 0!~ 0  . 3 . 5")}},
    // Trance: the offbeat family.
    {{seq("Offbeat", "The classic offbeat 8th", ". . 0! .  . . 0! .  . . 0! .  . . 0! ."),
      seq("Offbeat roll", "Offbeat with a second 16th", ". . 0! 0  . . 0! 0  . . 0! 0  . . 0! 0"),
      seq("Offbeat octave", "Offbeat that pops an octave", ". . 0! 12  . . 0! 0  . . 0! 12  . . 0! 7")}},
}};

// Acid (v1.2), [genre][A, B, C]: 303 lines, kept simple as the originals were: rests, accents,
// a slide or two and the odd octave jump. The Slide Factor decides how many slides play.
inline constexpr std::array<std::array<SeqPattern, 3>, 3> acidSeq{{
    {{seq("Squelch roll", "Rolling 16ths with a slide into the octave",
          "0 0! 12~ 0  0 3 0! 0  0 0! 12 0~  3 0 7! 0"),
      seq("Octave jumper", "Rests, octave jumps and two slides",
          "0! . 12 0~  0 . 0! 12  0 0~ 12! 0  . 0 10~ 12"),
      seq("Phrygian", "The dark half-step of Goa acid", "0 1~ 0! 0  12 0 1! 0  0 0 13~ 12  0! 1 0 7")}},
    {{seq("Rolling minor", "A minor line with room to breathe", "0! . 0 3~  . 0 7! .  0 . 0 10~  12! . 7 ."),
      seq("Sparse", "Few notes, long slides", "0! . . 0~  3 . . 0!  . 0 . 12~  0 . 7! ."),
      seq("Hypnotic", "Repeating, then a falling run", "0 0 12! 0  0 3~ 5 0  0 0 12! 0  10~ 7 5 3")}},
    {{seq("Driving", "Accented 16ths with an octave", "0! 0 12 0  0! 0 12~ 0  0! 0 12 0  0! 7 10~ 12"),
      seq("Offbeat acid", "Off the kick, sliding up", ". 0 0! 12~  . 0 0! 0  . 0 0! 12~  . 0 3! 5"),
      seq("Climber", "Climbs a fifth and comes back", "0 3 5! 7~  0 3 5 7!  12 10~ 7 5  3! 5 7 0~")}},
}};

// Lead (v1.4), [genre][A, B, C]: melodic lines from the held note. rc.2: an accent on most beats
// and a few slides, so the SEQ's accents and slides speak (Saar). Goa: minor and Phrygian 16th
// runs that climb; melodic techno: short motifs with space; trance: gated arps and an anthem line.
inline constexpr std::array<std::array<SeqPattern, 3>, 3> leadSeq{{
    {{seq("Ascension", "Minor 16ths climbing to the octave and over",
          "0! 3 7 12!  10 7 3 7~  0! 3 7 12!  15! 14 12 10~"),
      seq("Phrygian run", "Down the Phrygian scale and back up",
          "12! 10 8 7!  8 7 5 3~  5! 3 1 0!  1 3 5 7~"),
      seq("Call and answer", "Held notes that answer each other",
          "0! . 7 .  12! . 10 8~  7! . 5 .  3! . 5 7~")}},
    {{seq("Pulse motif", "A three-note motif with room", "0! . . 7  . . 12! .  0! . . 7~  . 10! . ."),
      seq("Rising", "8ths up to the octave and back", "0! . 3 .  7 . 10~ .  12! . 10 .  7 . 3! ."),
      seq("Sparse", "Four notes a bar, falling", "12! . . .  . . 10~ .  7! . . .  . . 3! .")}},
    {{seq("Gated arp", "Octave-jumping 16ths through three chords",
          "0! 12 7 12  0! 12 7 12  3! 15 10 15  5! 17 12 17~"),
      seq("Anthem", "The big held hook", "12! . 12 .  10~ . 12! .  15! . 14~ .  12! . 10 7~"),
      seq("Uplift", "Broken chords climbing", "0! 7 12 7  3! 10 15 10~  5! 12 17 12  7! 14 19! 14~")}},
}};

inline constexpr std::array<std::array<ArpPattern, 3>, 3> leadArp{{
    {{arp("Up 16ths", "Every 16th, up through the chord", ArpOrder::up, "Xxxx Xxxx Xxxx Xxxx"),
      arp("Up-down", "Rolling up and down", ArpOrder::upDown, "Xxxx xxxx Xxxx xxxx"),
      arp("Gallop", "The Goa gallop", ArpOrder::up, "Xx.x Xx.x Xx.x Xx.x")}},
    {{arp("Pulse", "8ths, up", ArpOrder::up, "X.x. x.x. X.x. x.x."),
      arp("Offbeat", "Off the kick, as played", ArpOrder::asPlayed, ".x.X .x.x .x.X .x.x"),
      arp("Broken", "Syncopated, up", ArpOrder::up, "X..x ..x. X..x .x..")}},
    {{arp("Trance gate", "Every 16th, accents moving", ArpOrder::up, "XxxX xxXx xXxx Xxxx"),
      arp("Up-down", "Up and down 16ths", ArpOrder::upDown, "Xxxx Xxxx Xxxx Xxxx"),
      arp("Octaves", "Root and octave", ArpOrder::rootOctave, "XxXx XxXx XxXx XxXx")}},
}};

// Pad (v1.5), [genre][A, B, C]: chord rhythms. Hold a chord: every step plays the whole chord
// (the number moves it, 12 = an octave up). "~" on a Pad step holds the chord until the next step
// that plays (a tie), so "0~" and fifteen rests is one chord a bar. Without "~" a step lasts the
// Length knob. Accents ("!") play the chord louder.
inline constexpr std::array<std::array<SeqPattern, 3>, 3> padSeq{{
    {{seq("Held", "The chord, one a bar", "0~ . . .  . . . .  . . . .  . . . ."),
      seq("Offbeat pulse", "Short chords on the offbeat", ". . 0! .  . . 0 .  . . 0! .  . . 0 ."),
      seq("Gated", "Goa-gated 16ths", "0! 0 . 0  0! . 0 0  0! 0 . 0  0! . 0 0")}},
    {{seq("Held halves", "The chord every half bar", "0~ . . .  . . . .  0~ . . .  . . . ."),
      seq("Syncopated", "Held chords on a 3-3-4 rhythm", "0~ . . 0~  . . 0~ .  . . 0~ .  . . . ."),
      seq("Stabs", "Short, sparse stabs", ". . 0! .  . . . 0  . . 0! .  . 0 . .")}},
    {{seq("Held", "The chord, one a bar", "0~ . . .  . . . .  . . . .  . . . ."),
      seq("Offbeat 8ths", "The trance offbeat, chorded", ". . 0! .  . . 0! .  . . 0! .  . . 0! ."),
      seq("Trance gate", "The gated-pad rhythm", "0! 0 . 0  0! . 0 0  . 0 0! .  0 0 . 0")}},
}};

// Kick (v1.8.0-rc.3), [genre][A, B, C]: a step that plays is a hit ("!" louder); its number is
// ignored. Four on the floor first.
inline constexpr std::array<std::array<SeqPattern, 3>, 3> kickSeq{{
    {{seq("Four on the floor", "A kick on every beat", "0! . . .  0! . . .  0! . . .  0! . . ."),
      seq("Roll in", "Every beat, a ghost before the last", "0! . . .  0! . . .  0! . . .  0! . 0 ."),
      seq("Half time", "Beats 1 and 3", "0! . . .  . . . .  0! . . .  . . . .")}},
    {{seq("Four on the floor", "A kick on every beat", "0! . . .  0! . . .  0! . . .  0! . . ."),
      seq("Off-beat ghost", "Every beat, a ghost on the last 8th", "0! . . .  0! . . .  0! . . .  0! . 0 ."),
      seq("Broken", "Beats 1, 2, 3 and the '3-and'", "0! . . .  0! . . .  0! . 0 .  . . . .")}},
    {{seq("Four on the floor", "A kick on every beat", "0! . . .  0! . . .  0! . . .  0! . . ."),
      seq("Double", "Every beat, the last doubled", "0! . . .  0! . . .  0! . . .  0! . . 0"),
      seq("Break", "The first beat only", "0! . . .  . . . .  . . . .  . . . .")}},
}};

inline constexpr std::array<std::array<ArpPattern, 3>, 3> bassArp{{
    {{arp("Root and fifth", "Rolling, root and fifth", ArpOrder::rootFifth, ".Xxx .Xxx .Xxx .Xxx"),
      arp("Rolling up", "Rolling, up through the chord", ArpOrder::up, ".Xxx .Xxx .Xxx .Xxx"),
      arp("Rolling up-down", "Rolling, up and back down", ArpOrder::upDown, ".Xxx .Xxx .Xxx .Xxx")}},
    {{arp("Root and fifth", "Two 16ths after the kick", ArpOrder::rootFifth, ".Xx. .Xx. .Xx. .Xx."),
      arp("Up", "Offbeat 16ths, up", ArpOrder::up, ".X.x .X.x .X.x .X.x"),
      arp("As played", "Rolling, in the order you played", ArpOrder::asPlayed, ".Xxx .Xxx .Xxx .Xxx")}},
    {{arp("Octave offbeat", "Offbeat, root and octave", ArpOrder::rootOctave, "..X. ..X. ..X. ..X."),
      arp("Offbeat up", "Offbeat pairs, up", ArpOrder::up, "..Xx ..Xx ..Xx ..Xx"),
      arp("Rolling up", "Rolling, up through the chord", ArpOrder::up, ".Xxx .Xxx .Xxx .Xxx")}},
}};

} // namespace detail

// Patterns for the element and genre; index 0..2 = A..C. Acid has its own SEQ lines (v1.2), Lead
// its own SEQ and ARP (v1.4), Pad its chord rhythms (v1.5). Acid shares Bassline's ARP, Pad
// Lead's (a held chord arpeggiated is the classic pad arp).
constexpr const SeqPattern& seqPattern(choices::Element element, choices::Genre genre, int index) noexcept
{
    const auto& table = element == choices::Element::acid   ? detail::acidSeq
                        : element == choices::Element::lead ? detail::leadSeq
                        : element == choices::Element::pad  ? detail::padSeq
                        : element == choices::Element::kick ? detail::kickSeq
                                                            : detail::bassSeq;
    return table[static_cast<size_t>(genre)][static_cast<size_t>(index)];
}

constexpr const ArpPattern& arpPattern(choices::Element element, choices::Genre genre, int index) noexcept
{
    const auto& table = element == choices::Element::lead || element == choices::Element::pad
                            ? detail::leadArp
                            : detail::bassArp;
    return table[static_cast<size_t>(genre)][static_cast<size_t>(index)];
}

// The plain sequence: every 16th, no accents, the notes exactly as you hold them.
inline constexpr ArpPattern plainArp =
    detail::arp("Plain", "Your notes in order, every 16th", ArpOrder::plain, "xxxx xxxx xxxx xxxx");

// How many notes one pass of an order takes, before the octave range moves up.
inline int arpCycleLength(ArpOrder order, int count) noexcept
{
    switch (order)
    {
    case ArpOrder::rootFifth:
    case ArpOrder::rootOctave:
        return 2;
    case ArpOrder::upDown:
        return juce::jmax(1, 2 * count - 2);
    case ArpOrder::up:
    case ArpOrder::asPlayed:
    case ArpOrder::plain:
        break;
    }
    return juce::jmax(1, count);
}

// Which note an ARP plays for its count-th note. tones: the held notes ascending,
// or (one held note, except for Plain) the note, its fifth and its octave. played: in
// pressing order. octaves 1..3: after each full pass the ARP climbs an octave, then wraps.
inline int arpNote(ArpOrder order, const int* tones, const int* played, int count, int counter,
                   int octaves = 1) noexcept
{
    if (count <= 0)
        return -1;
    const int cycle = arpCycleLength(order, count);
    const int octave = (counter / cycle) % juce::jlimit(1, 3, octaves);
    counter %= cycle;
    int note = tones[0];
    switch (order)
    {
    case ArpOrder::rootFifth:
        note = tones[counter % count];
        break;
    case ArpOrder::rootOctave:
        note = tones[0] + (counter == 0 ? 0 : 12);
        break;
    case ArpOrder::up:
        note = tones[counter];
        break;
    case ArpOrder::upDown:
        note = count == 1 ? tones[0] : tones[counter < count ? counter : cycle - counter];
        break;
    case ArpOrder::asPlayed:
    case ArpOrder::plain:
        note = played[counter];
        break;
    }
    return note + 12 * octave;
}

} // namespace elementary::patterns
