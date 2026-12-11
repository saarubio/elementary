#pragma once

#include "dsp/Voice.h"

#include <algorithm>
#include <array>
#include <vector>

namespace elementary::dsp
{

// Turns MIDI into voices: poly with stealing, mono (retrigger + glide) or legato
// (glide without retrigger), plus pitch bend and the sustain pedal.
class VoiceManager
{
public:
    static constexpr int maxVoices = 16;

    void prepare(double sampleRate)
    {
        for (size_t i = 0; i < voices.size(); ++i)
            voices[i].prepare(sampleRate, static_cast<juce::uint32>(i + 1) * 7919u);
        heldKeys.clear();
        heldKeys.reserve(128);
        reset();
    }

    void reset() noexcept
    {
        for (auto& voice : voices)
            voice.kill();
        heldKeys.clear();
        sustainPedal = false;
        accentCharge = 0.0f;
        lastNote = -1;
        pitchWheel = 8192;
        modWheel = 0.0f;
    }

    // Call once per chunk before handling MIDI.
    void update(const EngineSettings& s) noexcept
    {
        settings = &s;
        if (s.voiceMode != mode)
        {
            releaseAll();
            heldKeys.clear();
            mode = s.voiceMode;
        }

        // Fewer voices allowed now: let the extra ones fade out naturally.
        for (int i = s.polyphony; i < maxVoices; ++i)
            if (voices[static_cast<size_t>(i)].keyDown)
                voices[static_cast<size_t>(i)].release();
    }

    float pitchBendNormalised() const noexcept { return static_cast<float>(pitchWheel - 8192) / 8192.0f; }

    float pitchBendSemitones() const noexcept
    {
        const float normalised = static_cast<float>(pitchWheel - 8192) / 8192.0f;
        return normalised * static_cast<float>(settings != nullptr ? settings->bendRangeSemitones : 2);
    }

    // The newest sounding note's filter envelope level (0..1), or -1 when nothing sounds. For the
    // UI's live modulation dots (v0.13).
    float newestFilterEnvelope() const noexcept
    {
        const Voice* newest = nullptr;
        for (const auto& voice : voices)
            if (voice.isActive() && (newest == nullptr || voice.age > newest->age))
                newest = &voice;
        return newest != nullptr ? newest->filterEnvelopeLevel() : -1.0f;
    }

    // The mod wheel (CC 1), 0..1. It opens the filter: up to +3 octaves of cutoff.
    float modWheelValue() const noexcept { return modWheel; }

    void handle(const juce::MidiMessage& message) noexcept
    {
        if (message.isNoteOn())
            noteOn(message.getNoteNumber(), message.getFloatVelocity());
        else if (message.isNoteOff())
            noteOff(message.getNoteNumber());
        else if (message.isPitchWheel())
            pitchWheel = message.getPitchWheelValue();
        else if (message.isControllerOfType(1))
            modWheel = static_cast<float>(message.getControllerValue()) / 127.0f;
        else if (message.isSustainPedalOn())
            sustainPedal = true;
        else if (message.isSustainPedalOff())
            releaseSustained();
        else if (message.isAllSoundOff())
            reset();
        else if (message.isAllNotesOff())
            releaseAll();
    }

    void render(float* left, float* right, int start, int num, const VoiceContext& context) noexcept
    {
        for (auto& voice : voices)
            voice.render(left, right, start, num, context);
    }

    bool anyActive() const noexcept
    {
        return std::any_of(voices.begin(), voices.end(), [](const Voice& v) { return v.isActive(); });
    }

private:
    bool glideEnabled() const noexcept { return settings != nullptr && settings->glideMs > 0.5f; }

    void noteOn(int note, float velocity) noexcept
    {
        ++counter;
        const int previous = lastNote;
        lastNote = note;
        // The 303 accent sweep (v1.2, Acid): accents in a row charge up and each pushes the
        // filter further than the last; a plain note drains it. Off (0) for Bassline.
        const bool accented = velocity > 0.9f;
        accentCharge = accented ? accentCharge + (1.0f - accentCharge) * 0.5f : accentCharge * 0.35f;
        const float sweep = accented ? 0.9f * settings->accentSweep * accentCharge : 0.0f;
        auto begin = [&](Voice& voice, bool glide)
        {
            voice.start(note, velocity, counter, glide, *settings);
            voice.accentSweep = sweep;
        };
        if (mode != choices::VoiceMode::poly)
        {
            removeHeld(note);
            heldKeys.push_back(note);
            auto& voice = voices[0];
            // Acid (v1.2.0-rc.3) and Lead (v1.4.0-rc.2), as on a 303: only a slide (a note that
            // starts while the last is still held) glides; a new note after a gap jumps straight to
            // its pitch.
            const bool slidesOnly =
                settings->element == choices::Element::acid || settings->element == choices::Element::lead;
            if (mode == choices::VoiceMode::legato && voice.keyDown)
                voice.legatoTo(note, glideEnabled());
            else
                begin(voice, glideEnabled() && !slidesOnly);
            return;
        }

        const int limit = juce::jlimit(1, maxVoices, settings->polyphony);

        // v1.4.0-rc.2, Lead in poly with the SEQ playing: a slide (the next note starts while the
        // slid one is still held) moves that same voice to the new note, no new attack, gliding
        // by Expression; plain steps start their own voices straight. Played keys keep the
        // poly glide below.
        const bool lead = settings->element == choices::Element::lead;
        const bool sequenced = settings->play.pattern != choices::PlayPattern::off;
        if (lead && sequenced && previous >= 0 && previous != note)
            for (int i = 0; i < limit; ++i)
            {
                auto& voice = voices[static_cast<size_t>(i)];
                if (voice.isActive() && voice.note == previous && voice.keyDown)
                {
                    voice.legatoTo(note, glideEnabled());
                    voice.age = counter;
                    return;
                }
            }

        // Same key again (or still ringing under the pedal): retrigger that voice. v1.5, Pad: a
        // note still in its release is picked up too, so a long release and a chord played again
        // (by hand or by the SEQ) never stack two copies of the same note.
        const bool pad = settings->element == choices::Element::pad;
        for (int i = 0; i < limit; ++i)
        {
            auto& voice = voices[static_cast<size_t>(i)];
            if (voice.isActive() && voice.note == note && (voice.keyDown || voice.sustained || pad))
            {
                begin(voice, false);
                return;
            }
        }

        Voice* target = nullptr;
        for (int i = 0; i < limit && target == nullptr; ++i)
            if (!voices[static_cast<size_t>(i)].isActive())
                target = &voices[static_cast<size_t>(i)];

        // Steal: the oldest released voice, otherwise the oldest of all.
        if (target == nullptr)
            for (int i = 0; i < limit; ++i)
            {
                auto& voice = voices[static_cast<size_t>(i)];
                if (!voice.keyDown && (target == nullptr || voice.age < target->age))
                    target = &voice;
            }
        if (target == nullptr)
            for (int i = 0; i < limit; ++i)
            {
                auto& voice = voices[static_cast<size_t>(i)];
                if (target == nullptr || voice.age < target->age)
                    target = &voice;
            }

        // v1.4, Lead in poly, played keys: with Glide up, each new note slides in from the last one.
        const bool polyGlide = lead && !sequenced && glideEnabled() && previous >= 0;
        target->start(note, velocity, counter, false, *settings, polyGlide ? previous : -1);
        target->accentSweep = sweep;
    }

    void noteOff(int note) noexcept
    {
        if (mode != choices::VoiceMode::poly)
        {
            removeHeld(note);
            auto& voice = voices[0];
            if (voice.note != note || !voice.keyDown)
                return;
            if (!heldKeys.empty())
                voice.legatoTo(heldKeys.back(), glideEnabled()); // fall back to the previous key
            else if (sustainPedal)
                voice.sustained = true;
            else
                voice.release();
            return;
        }

        for (auto& voice : voices)
        {
            if (voice.note != note || !voice.keyDown)
                continue;
            if (sustainPedal)
            {
                voice.keyDown = false;
                voice.sustained = true;
            }
            else
            {
                voice.release();
            }
        }
    }

    void releaseSustained() noexcept
    {
        sustainPedal = false;
        for (auto& voice : voices)
            if (voice.sustained)
                voice.release();
    }

    void releaseAll() noexcept
    {
        for (auto& voice : voices)
            if (voice.isActive())
                voice.release();
        heldKeys.clear();
    }

    void removeHeld(int note) noexcept
    {
        heldKeys.erase(std::remove(heldKeys.begin(), heldKeys.end(), note), heldKeys.end());
    }

    std::array<Voice, maxVoices> voices;
    std::vector<int> heldKeys;
    const EngineSettings* settings = nullptr;
    choices::VoiceMode mode = choices::VoiceMode::poly;
    juce::uint32 counter = 0;
    int lastNote = -1;         // v1.4: where a Lead's poly glide starts
    float accentCharge = 0.0f; // v1.2: the accent sweep's charge
    int pitchWheel = 8192;
    bool sustainPedal = false;
    float modWheel = 0.0f;
};

} // namespace elementary::dsp
