#pragma once

#include "core/Patterns.h"

#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <cstdint>

// The SEQ patterns as this project plays them (v0.12): one per element, genre and slot (A, B,
// C; per element since v1.2), each either the factory pattern or your edit. The UI edits steps; the audio
// thread reads them. Every step is one atomic word, so a step is never half-written, and nothing locks. Edits
// are saved with the project as the patterns' own notation ("." "0!" "12~" ...).
// v1.7.0-rc.8: each pattern is 16 steps of 1/16 (the factory patterns) or 32 of 1/32, chosen in
// the editor's header, and a step can tie on into the next ("_"). A 32-step pattern is saved
// with "32:" in front of its 32 steps.

namespace elementary::patterns
{

class PatternBank
{
public:
    static constexpr int numElements = 5; // v1.8.0-rc.3: the Kick has patterns too
    static constexpr int numGenres = 3;
    static constexpr int numSlots = 3;

    PatternBank() { resetAll(); }

    void resetAll() noexcept
    {
        for (int e = 0; e < numElements; ++e)
            for (int g = 0; g < numGenres; ++g)
                for (int s = 0; s < numSlots; ++s)
                    reset(e, g, s);
    }

    // Back to the factory pattern for this element, genre and slot.
    void reset(int element, int genre, int slot) noexcept
    {
        const auto& factory = factoryPattern(element, genre, slot);
        for (int i = 0; i < maxSteps; ++i)
            word(element, genre, slot, i)
                .store(i < numSteps ? pack(factory.steps[static_cast<size_t>(i)]) : pack(SeqStep{}));
        fineFlag(element, genre, slot).store(false);
        twoBarFlag(element, genre, slot).store(false);
        flag(element, genre, slot).store(false);
        ++changes;
    }

    // rc.8: steps of 1/16 or 1/32; v1.8.0-rc.2: one bar or two. 16, 32 or 64 steps.
    bool isFine(int element, int genre, int slot) const noexcept
    {
        return fineFlag(element, genre, slot).load();
    }
    int bars(int element, int genre, int slot) const noexcept
    {
        return twoBarFlag(element, genre, slot).load() ? 2 : 1;
    }
    int length(int element, int genre, int slot) const noexcept
    {
        return numSteps * (isFine(element, genre, slot) ? 2 : 1) * bars(element, genre, slot);
    }

    // rc.8: switching keeps what plays. 1/16 to 1/32: each step's note starts on the same beat and
    // is tied over the second 32nd, so it still lasts its 16th. 1/32 to 1/16: the notes on 16ths
    // stay (with their ties); a note that starts between two 16ths cannot, and is dropped.
    void setFine(int element, int genre, int slot, bool fine) noexcept
    {
        if (fine == isFine(element, genre, slot))
            return;
        const int count = length(element, genre, slot); // now
        std::array<SeqStep, maxSteps> was{}, now{};
        for (int i = 0; i < maxSteps; ++i)
            was[static_cast<size_t>(i)] = step(element, genre, slot, i);
        if (fine)
        {
            bool sounding = false;
            for (int i = 0; i < count; ++i)
            {
                auto s = was[static_cast<size_t>(i)];
                sounding = s.on || (sounding && i > 0 && was[static_cast<size_t>(i - 1)].tie);
                SeqStep second;
                second.tie = sounding && s.tie;
                s.tie = sounding;
                now[static_cast<size_t>(2 * i)] = s;
                now[static_cast<size_t>(2 * i + 1)] = second;
            }
        }
        else
        {
            bool sounding = false;
            std::array<bool, maxSteps> sounds{};
            for (int i = 0; i < count; ++i)
            {
                const auto& s = was[static_cast<size_t>(i)];
                sounding = s.on || (sounding && i > 0 && was[static_cast<size_t>(i - 1)].tie);
                sounds[static_cast<size_t>(i)] = sounding;
            }
            for (int i = 0; i < count / 2; ++i)
            {
                auto s = was[static_cast<size_t>(2 * i)];
                // It ties on to the next 16th if it still sounds on the next 16th's 32nd.
                const bool nextIsHeld = 2 * i + 2 < count && !was[static_cast<size_t>(2 * i + 2)].on &&
                                        sounds[static_cast<size_t>(2 * i + 2)];
                s.tie = sounds[static_cast<size_t>(2 * i)] && nextIsHeld;
                now[static_cast<size_t>(i)] = s;
            }
        }
        store(element, genre, slot, now);
        fineFlag(element, genre, slot).store(fine);
        ++changes;
    }

    // v1.8.0-rc.2 (Saar): one bar or two. To two: the bar plays twice, as it did, ready to change.
    // To one: the first bar stays.
    void setBars(int element, int genre, int slot, int newBars) noexcept
    {
        const bool two = newBars >= 2;
        if (two == (bars(element, genre, slot) == 2))
            return;
        const int count = length(element, genre, slot); // now
        std::array<SeqStep, maxSteps> now{};
        for (int i = 0; i < maxSteps; ++i)
        {
            const int from = two ? i % count : i;
            if (two ? i < 2 * count : i < count / 2)
                now[static_cast<size_t>(i)] = step(element, genre, slot, from);
        }
        if (!two) // the last step of the first bar no longer ties into the second
            now[static_cast<size_t>(count / 2 - 1)].tie = false;
        store(element, genre, slot, now);
        twoBarFlag(element, genre, slot).store(two);
        ++changes;
    }

    SeqStep step(int element, int genre, int slot, int index) const noexcept
    {
        return unpack(word(element, genre, slot, index).load());
    }

    void setStep(int element, int genre, int slot, int index, SeqStep value) noexcept
    {
        word(element, genre, slot, index).store(pack(value));
        flag(element, genre, slot).store(true);
        ++changes;
    }

    bool isEdited(int element, int genre, int slot) const noexcept
    {
        return flag(element, genre, slot).load();
    }

    // Goes up with every change, so the UI knows when to redraw (a project load included).
    int revision() const noexcept { return changes.load(); }

    static const SeqPattern& factoryPattern(int element, int genre, int slot) noexcept
    {
        return seqPattern(static_cast<choices::Element>(juce::jlimit(0, numElements - 1, element)),
                          static_cast<choices::Genre>(juce::jlimit(0, numGenres - 1, genre)),
                          juce::jlimit(0, numSlots - 1, slot));
    }

    // The pattern in its notation, as saved: "." rest, "7" semitones, "!" accent, "~" slide,
    // "_" tie (rc.8; on a rest: "_" alone, the tie running on); "32:" first for 32 steps.
    juce::String toText(int element, int genre, int slot) const
    {
        juce::StringArray tokens;
        const int count = length(element, genre, slot);
        for (int i = 0; i < count; ++i)
        {
            const auto s = step(element, genre, slot, i);
            juce::String token =
                s.on ? juce::String(static_cast<int>(s.semitones)) : juce::String(s.tie ? "" : ".");
            if (s.on && s.accent)
                token << "!";
            if (s.on && s.slide)
                token << "~";
            if (s.tie)
                token << "_";
            tokens.add(token);
        }
        // "32:" 1/32 steps, "2b:" two bars, "2b32:" both.
        const bool fine = isFine(element, genre, slot), two = bars(element, genre, slot) == 2;
        const juce::String prefix = juce::String(two ? "2b" : "") + (fine ? "32" : "");
        return (prefix.isEmpty() ? juce::String() : prefix + ": ") + tokens.joinIntoString(" ");
    }

    void fromText(int element, int genre, int slot, const juce::String& text) noexcept
    {
        auto body = text.trim();
        juce::String prefix;
        if (body.containsChar(':'))
        {
            prefix = body.upToFirstOccurrenceOf(":", false, false).trim();
            body = body.fromFirstOccurrenceOf(":", false, false);
        }
        const bool fine = prefix.endsWith("32");
        const bool two = prefix.startsWith("2b");
        auto tokens = juce::StringArray::fromTokens(body, " ", "");
        tokens.removeEmptyStrings();
        const int count = numSteps * (fine ? 2 : 1) * (two ? 2 : 1);
        for (int i = 0; i < maxSteps; ++i)
        {
            SeqStep s;
            if (i < count && i < tokens.size())
            {
                auto token = tokens[i];
                s.tie = token.containsChar('_');
                s.accent = token.containsChar('!');
                s.slide = token.containsChar('~');
                const auto number = token.retainCharacters("-0123456789");
                s.on = number.containsAnyOf("0123456789");
                s.semitones =
                    static_cast<std::int8_t>(juce::jlimit(-maxSemitones, maxSemitones, number.getIntValue()));
                if (!s.on)
                    s.accent = s.slide = false;
            }
            word(element, genre, slot, i).store(pack(s));
        }
        fineFlag(element, genre, slot).store(fine);
        twoBarFlag(element, genre, slot).store(two);
        flag(element, genre, slot).store(true);
        ++changes;
    }

    // Saved inside the parameter tree as a child: only edited patterns are written.
    void writeTo(juce::ValueTree& state) const
    {
        auto node = state.getOrCreateChildWithName(treeType, nullptr);
        node.removeAllProperties(nullptr);
        for (int e = 0; e < numElements; ++e)
            for (int g = 0; g < numGenres; ++g)
                for (int s = 0; s < numSlots; ++s)
                    if (isEdited(e, g, s))
                        node.setProperty(keyFor(e, g, s), toText(e, g, s), nullptr);
    }

    void readFrom(const juce::ValueTree& state) noexcept
    {
        resetAll();
        const auto node = state.getChildWithName(treeType);
        if (!node.isValid())
            return;
        for (int e = 0; e < numElements; ++e)
            for (int g = 0; g < numGenres; ++g)
                for (int s = 0; s < numSlots; ++s)
                    if (node.hasProperty(keyFor(e, g, s)))
                        fromText(e, g, s, node.getProperty(keyFor(e, g, s)).toString());
    }

    static constexpr int maxSemitones = 24;
    static inline const juce::Identifier treeType{"SeqEdits"};

private:
    // Bassline keeps its v0.12 keys ("g0s1"), so older projects read their edits; other elements
    // add their number ("e1g0s1"). An older Elementary ignores keys it does not know.
    static juce::Identifier keyFor(int element, int genre, int slot)
    {
        const juce::String prefix = element == 0 ? juce::String() : "e" + juce::String(element);
        return juce::Identifier(prefix + "g" + juce::String(genre) + "s" + juce::String(slot));
    }

    static std::uint32_t pack(SeqStep s) noexcept
    {
        return (s.on ? 1u : 0u) | (s.accent ? 2u : 0u) | (s.slide ? 4u : 0u) | (s.tie ? 8u : 0u) |
               (static_cast<std::uint32_t>(static_cast<std::uint8_t>(s.semitones)) << 8);
    }

    static SeqStep unpack(std::uint32_t w) noexcept
    {
        SeqStep s;
        s.on = (w & 1u) != 0;
        s.accent = (w & 2u) != 0;
        s.slide = (w & 4u) != 0;
        s.tie = (w & 8u) != 0;
        s.semitones = static_cast<std::int8_t>(static_cast<std::uint8_t>((w >> 8) & 0xffu));
        return s;
    }

    std::atomic<std::uint32_t>& word(int element, int genre, int slot, int index) noexcept
    {
        return steps[static_cast<size_t>(slotIndex(element, genre, slot) * maxSteps +
                                         juce::jlimit(0, maxSteps - 1, index))];
    }
    const std::atomic<std::uint32_t>& word(int element, int genre, int slot, int index) const noexcept
    {
        return steps[static_cast<size_t>(slotIndex(element, genre, slot) * maxSteps +
                                         juce::jlimit(0, maxSteps - 1, index))];
    }
    void store(int element, int genre, int slot, const std::array<SeqStep, maxSteps>& values) noexcept
    {
        for (int i = 0; i < maxSteps; ++i)
            word(element, genre, slot, i).store(pack(values[static_cast<size_t>(i)]));
        flag(element, genre, slot).store(true);
    }
    std::atomic<bool>& twoBarFlag(int element, int genre, int slot) noexcept
    {
        return twoBars[static_cast<size_t>(slotIndex(element, genre, slot))];
    }
    const std::atomic<bool>& twoBarFlag(int element, int genre, int slot) const noexcept
    {
        return twoBars[static_cast<size_t>(slotIndex(element, genre, slot))];
    }
    std::atomic<bool>& fineFlag(int element, int genre, int slot) noexcept
    {
        return fineSteps[static_cast<size_t>(slotIndex(element, genre, slot))];
    }
    const std::atomic<bool>& fineFlag(int element, int genre, int slot) const noexcept
    {
        return fineSteps[static_cast<size_t>(slotIndex(element, genre, slot))];
    }
    std::atomic<bool>& flag(int element, int genre, int slot) noexcept
    {
        return edited[static_cast<size_t>(slotIndex(element, genre, slot))];
    }
    const std::atomic<bool>& flag(int element, int genre, int slot) const noexcept
    {
        return edited[static_cast<size_t>(slotIndex(element, genre, slot))];
    }
    static int slotIndex(int element, int genre, int slot) noexcept
    {
        return (juce::jlimit(0, numElements - 1, element) * numGenres +
                juce::jlimit(0, numGenres - 1, genre)) *
                   numSlots +
               juce::jlimit(0, numSlots - 1, slot);
    }

    std::array<std::atomic<std::uint32_t>, numElements * numGenres * numSlots * maxSteps> steps{};
    std::array<std::atomic<bool>, numElements * numGenres * numSlots> edited{}, fineSteps{}, twoBars{};
    std::atomic<int> changes{0};
};

} // namespace elementary::patterns
