#pragma once

#include "core/Patterns.h"

#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <cstdint>

// The SEQ patterns as this project plays them (v0.12): one per genre and slot (A, B, C),
// each either the factory pattern or your edit. The UI edits steps; the audio thread reads
// them. Every step is one atomic word, so a step is never half-written, and nothing locks.
// Edits are saved with the project as the patterns' own notation ("." "0!" "12~" ...).

namespace elementary::patterns
{

class PatternBank
{
public:
    static constexpr int numGenres = 3;
    static constexpr int numSlots = 3;

    PatternBank() { resetAll(); }

    void resetAll() noexcept
    {
        for (int g = 0; g < numGenres; ++g)
            for (int s = 0; s < numSlots; ++s)
                reset(g, s);
    }

    // Back to the factory pattern for this genre and slot.
    void reset(int genre, int slot) noexcept
    {
        const auto& factory = factoryPattern(genre, slot);
        for (int i = 0; i < numSteps; ++i)
            word(genre, slot, i).store(pack(factory.steps[static_cast<size_t>(i)]));
        flag(genre, slot).store(false);
        ++changes;
    }

    SeqStep step(int genre, int slot, int index) const noexcept
    {
        return unpack(word(genre, slot, index).load());
    }

    void setStep(int genre, int slot, int index, SeqStep value) noexcept
    {
        word(genre, slot, index).store(pack(value));
        flag(genre, slot).store(true);
        ++changes;
    }

    bool isEdited(int genre, int slot) const noexcept { return flag(genre, slot).load(); }

    // Goes up with every change, so the UI knows when to redraw (a project load included).
    int revision() const noexcept { return changes.load(); }

    static const SeqPattern& factoryPattern(int genre, int slot) noexcept
    {
        return seqPattern(choices::Element::bassline,
                          static_cast<choices::Genre>(juce::jlimit(0, numGenres - 1, genre)),
                          juce::jlimit(0, numSlots - 1, slot));
    }

    // The pattern in its notation, as saved: "." rest, "7" semitones, "!" accent, "~" slide.
    juce::String toText(int genre, int slot) const
    {
        juce::StringArray tokens;
        for (int i = 0; i < numSteps; ++i)
        {
            const auto s = step(genre, slot, i);
            juce::String token = s.on ? juce::String(static_cast<int>(s.semitones)) : juce::String(".");
            if (s.on && s.accent)
                token << "!";
            if (s.on && s.slide)
                token << "~";
            tokens.add(token);
        }
        return tokens.joinIntoString(" ");
    }

    void fromText(int genre, int slot, const juce::String& text) noexcept
    {
        const auto parsed = detail::parseSeq(text.toRawUTF8());
        for (int i = 0; i < numSteps; ++i)
        {
            auto s = parsed[static_cast<size_t>(i)];
            s.semitones = static_cast<std::int8_t>(
                juce::jlimit(-maxSemitones, maxSemitones, static_cast<int>(s.semitones)));
            word(genre, slot, i).store(pack(s));
        }
        flag(genre, slot).store(true);
        ++changes;
    }

    // Saved inside the parameter tree as a child: only edited patterns are written.
    void writeTo(juce::ValueTree& state) const
    {
        auto node = state.getOrCreateChildWithName(treeType, nullptr);
        node.removeAllProperties(nullptr);
        for (int g = 0; g < numGenres; ++g)
            for (int s = 0; s < numSlots; ++s)
                if (isEdited(g, s))
                    node.setProperty(keyFor(g, s), toText(g, s), nullptr);
    }

    void readFrom(const juce::ValueTree& state) noexcept
    {
        resetAll();
        const auto node = state.getChildWithName(treeType);
        if (!node.isValid())
            return;
        for (int g = 0; g < numGenres; ++g)
            for (int s = 0; s < numSlots; ++s)
                if (node.hasProperty(keyFor(g, s)))
                    fromText(g, s, node.getProperty(keyFor(g, s)).toString());
    }

    static constexpr int maxSemitones = 24;
    static inline const juce::Identifier treeType{"SeqEdits"};

private:
    static juce::Identifier keyFor(int genre, int slot)
    {
        return juce::Identifier("g" + juce::String(genre) + "s" + juce::String(slot));
    }

    static std::uint32_t pack(SeqStep s) noexcept
    {
        return (s.on ? 1u : 0u) | (s.accent ? 2u : 0u) | (s.slide ? 4u : 0u) |
               (static_cast<std::uint32_t>(static_cast<std::uint8_t>(s.semitones)) << 8);
    }

    static SeqStep unpack(std::uint32_t w) noexcept
    {
        SeqStep s;
        s.on = (w & 1u) != 0;
        s.accent = (w & 2u) != 0;
        s.slide = (w & 4u) != 0;
        s.semitones = static_cast<std::int8_t>(static_cast<std::uint8_t>((w >> 8) & 0xffu));
        return s;
    }

    std::atomic<std::uint32_t>& word(int genre, int slot, int index) noexcept
    {
        return steps[static_cast<size_t>(slotIndex(genre, slot) * numSteps +
                                         juce::jlimit(0, numSteps - 1, index))];
    }
    const std::atomic<std::uint32_t>& word(int genre, int slot, int index) const noexcept
    {
        return steps[static_cast<size_t>(slotIndex(genre, slot) * numSteps +
                                         juce::jlimit(0, numSteps - 1, index))];
    }
    std::atomic<bool>& flag(int genre, int slot) noexcept
    {
        return edited[static_cast<size_t>(slotIndex(genre, slot))];
    }
    const std::atomic<bool>& flag(int genre, int slot) const noexcept
    {
        return edited[static_cast<size_t>(slotIndex(genre, slot))];
    }
    static int slotIndex(int genre, int slot) noexcept
    {
        return juce::jlimit(0, numGenres - 1, genre) * numSlots + juce::jlimit(0, numSlots - 1, slot);
    }

    std::array<std::atomic<std::uint32_t>, numGenres * numSlots * numSteps> steps{};
    std::array<std::atomic<bool>, numGenres * numSlots> edited{};
    std::atomic<int> changes{0};
};

} // namespace elementary::patterns
