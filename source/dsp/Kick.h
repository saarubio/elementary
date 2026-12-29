#pragma once

#include "core/Choices.h"
#include "dsp/Oscillator.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <bitset>
#include <cmath>

namespace elementary::dsp
{

// v1.7.0-rc.3: the Kick, rebuilt from Saar's own kicks. Each was fitted by analysis by synthesis
// (a model kick adjusting itself until its level in 14 bands, every 2 ms, matched; then its
// harmonics and its top end matched too). What modern psy kicks turned out to be: clean (no
// clipping), a long pitch sweep that lands on the note after 70 to 100 ms, a body that holds at
// full level and then fades on a curve, a slightly lifted sub, a breath of 2nd harmonic, and a
// quiet click below 6 kHz. Sonic Academy Kick 3's default agrees (Saar's screenshots): a pitch
// line from about 450 Hz down to the note over nearly an 8th, an amp that holds near full, then
// drops. The rc.1/rc.2 kick was a 909: a fast drop and a decay from the start.
struct KickSettings
{
    bool on = false;
    float fundamentalHz = 43.65f; // F1: the tail's note
    float levelGain = 1.0f;
    // Pitch, in semitones above the note: the snap (fast) plus the sweep (slow), added up. Each
    // time is how long the stage takes (to 5% of its bend). curve: the sweep's shape, 0 =
    // exponential (bends fast, then slowly: the fitted kicks), 1 = a straight line in semitones
    // (Kick 3's default sweep).
    float snapSemitones = 23.5f, snapMs = 5.1f;
    float sweepSemitones = 48.9f, sweepMs = 101.0f, curve = 0.0f;
    // Amplitude: a 0.2 ms ramp, a hold at full level, then a fade of fadeMs whose shape bends it
    // (1 = even, higher = stays up longer and drops late). Never past an 8th note.
    float holdMs = 123.0f, fadeMs = 100.0f, fadeShape = 1.45f;
    // Tone: the sub (below about 90 Hz) lifted or lowered; warmth adds a pure 2nd harmonic.
    float subGain = 1.74f, warmth = 0.015f;
    // Click: noise band-passed around clickHz and kept under 6 kHz, falling over clickMs.
    float clickGain = 0.015f, clickHz = 3000.0f, clickMs = 3.1f;
    // Drive: 0 = clean (the default: Saar's kicks are clean); else a soft clip on the loud start.
    float driveGain = 1.0f, driveMakeUp = 1.0f;
    float outputGain = 0.43f; // peak about 0.75 (-2.5 dB) before Level and the master gain
    // rc.4, the pair: the bass's lows (below splitHz) dip under each kick, on the kick's own
    // shape: down while it holds, back up as it fades, gapMs later than the kick ends.
    float duckDepth = 0.8f, splitHz = 160.0f, gapMs = 10.0f;
};

// From the parameters (plain units) to the sound. The kick ends within an 8th note at the tempo:
// if Hold and Fade add up to more, both are shortened in proportion.
inline KickSettings makeKick(bool on, int tuneIndex, float levelDb, float snapSemitones, float snapMs,
                             float sweepSemitones, float sweepMs, float curvePercent, float holdMs,
                             float fadeMs, float fadeShape, float clickDb, float clickHz, float clickMs,
                             float subDb, float warmthPercent, float drivePercent, float duckPercent,
                             float splitHz, float gapMs, double bpm) noexcept
{
    KickSettings s;
    s.on = on;
    s.fundamentalHz = choices::kickNoteHz(juce::jlimit(0, 12, tuneIndex));
    s.levelGain = levelDb <= -59.5f ? 0.0f : juce::Decibels::decibelsToGain(levelDb); // Off: silent
    s.snapSemitones = juce::jmax(0.0f, snapSemitones);
    s.snapMs = juce::jmax(0.1f, snapMs);
    s.sweepSemitones = juce::jmax(0.0f, sweepSemitones);
    s.sweepMs = juce::jmax(5.0f, sweepMs);
    s.curve = juce::jlimit(0.0f, 1.0f, curvePercent / 100.0f);
    const auto eighth = static_cast<float>(30000.0 / juce::jlimit(40.0, 300.0, bpm));
    const float total = holdMs + fadeMs;
    const float squeeze = total > eighth ? eighth / total : 1.0f;
    s.holdMs = juce::jmax(0.0f, holdMs * squeeze);
    s.fadeMs = juce::jmax(2.0f, fadeMs * squeeze);
    s.fadeShape = juce::jlimit(0.3f, 6.0f, fadeShape);
    s.subGain = juce::Decibels::decibelsToGain(subDb);
    s.warmth = 0.3f * juce::jlimit(0.0f, 1.0f, warmthPercent / 100.0f);
    s.clickGain = clickDb <= -59.5f ? 0.0f : juce::Decibels::decibelsToGain(clickDb);
    s.clickHz = juce::jlimit(500.0f, 9000.0f, clickHz);
    s.clickMs = juce::jmax(0.1f, clickMs);
    const float drive = juce::jlimit(0.0f, 1.0f, drivePercent / 100.0f);
    s.driveGain = juce::Decibels::decibelsToGain(18.0f * drive);
    s.driveMakeUp = juce::Decibels::decibelsToGain(8.6f * std::pow(drive, 1.6f)); // measured in rc.2
    // The lifted sub sets the peak (the tail): keep it at about 0.75.
    s.outputGain = 0.75f / juce::jmax(1.0f, s.subGain);
    s.duckDepth = juce::jlimit(0.0f, 1.0f, duckPercent / 100.0f);
    s.splitHz = juce::jlimit(40.0f, 1000.0f, splitHz);
    s.gapMs = juce::jlimit(0.0f, 250.0f, gapMs);
    return s;
}

// Where the kicks start in a block (v1.7): the pattern player puts them on its beats.
struct KickTriggers
{
    std::array<int, 64> positions{};
    std::array<float, 64> gains{}; // v1.8: a MIDI note's velocity; 1 on the beat
    int count = 0;
    void add(int sample, float gain = 1.0f) noexcept
    {
        if (count < static_cast<int>(positions.size()))
        {
            positions[static_cast<size_t>(count)] = sample;
            gains[static_cast<size_t>(count++)] = gain;
        }
    }
};

// v1.8: what plays the Kick element. Beat: a kick on every beat while Cubase plays; with Cubase
// stopped (or in the standalone app), on every beat from the moment a key goes down while one is
// held. MIDI: a kick for every note-on (any key, any channel), its velocity the hit's level.
class KickClock
{
public:
    void reset() noexcept
    {
        held.reset();
        anchor = -1.0;
    }

    void process(const juce::MidiBuffer& midi, int numSamples, double ppqStart, double bpm, double sampleRate,
                 bool hostPlaying, bool fromMidi, KickTriggers& out) noexcept
    {
        out.count = 0;
        const double ppqPerSample = bpm / 60.0 / sampleRate;
        if (fromMidi)
        {
            for (const auto metadata : midi)
                if (const auto message = metadata.getMessage(); message.isNoteOn())
                    out.add(juce::jlimit(0, numSamples - 1, metadata.samplePosition),
                            static_cast<float>(message.getVelocity()) / 127.0f);
            anchor = -1.0;
            return;
        }
        if (hostPlaying)
        {
            anchor = -1.0;
            beats(0.0, ppqStart, ppqPerSample, 0, numSamples, out);
            return;
        }
        // Stopped: from the first key down, while keys are held.
        int at = 0;
        for (const auto metadata : midi)
        {
            const auto message = metadata.getMessage();
            const int sample = juce::jlimit(0, numSamples, metadata.samplePosition);
            if (!message.isNoteOnOrOff())
                continue;
            if (anchor >= 0.0)
                beats(anchor, ppqStart, ppqPerSample, at, sample, out);
            at = sample;
            const auto note = static_cast<size_t>(message.getNoteNumber());
            if (message.isNoteOn())
            {
                if (held.none())
                {
                    anchor = ppqStart + sample * ppqPerSample;
                    out.add(juce::jmin(sample, numSamples - 1));
                    at = sample + 1;
                }
                held.set(note);
            }
            else
            {
                held.reset(note);
                if (held.none())
                    anchor = -1.0;
            }
        }
        if (anchor >= 0.0)
            beats(anchor, ppqStart, ppqPerSample, at, numSamples, out);
    }

private:
    // Every beat (origin + whole beats) that falls on a sample in [from, to).
    static void beats(double origin, double ppqStart, double ppqPerSample, int from, int to,
                      KickTriggers& out) noexcept
    {
        const double first = ppqStart + from * ppqPerSample - origin;
        for (auto beat = std::ceil(first - 1.0e-9);; beat += 1.0)
        {
            const auto sample =
                static_cast<int>(std::ceil((origin + beat - ppqStart) / ppqPerSample - 1.0e-4));
            if (sample >= to)
                break;
            if (sample >= from)
                out.add(sample);
        }
    }

    std::bitset<128> held;
    double anchor = -1.0; // where the held keys' beat started, -1 = none
};

// rc.2: the last beat as the engine played it, for the Kick panel: from each kick to the next,
// the kick and everything else (the bass) as min/max columns, and per column how the two line
// up (+1 in phase, -1 cancelling). Written by the audio thread as it plays (the picture sweeps
// left to right like a scope), read by the UI; every value is atomic, so a torn column is the
// worst that can happen.
struct KickScope
{
    static constexpr int columns = 360;
    std::array<std::atomic<float>, columns> kickLow{}, kickHigh{}, bassLow{}, bassHigh{}, agreement{};
    std::atomic<float> position{-1.0f}; // where the beat is now, 0..1; -1: no kick playing
};

// A biquad (RBJ), for the kick's sub shelf and its click. Coefficients set per hit.
struct KickBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    void lowPass(double hz, double q, double rate) noexcept
    {
        const double w = juce::MathConstants<double>::twoPi * hz / rate, c = std::cos(w);
        const double alpha = std::sin(w) / (2.0 * q), a0 = 1.0 + alpha;
        set((1.0 - c) / 2.0 / a0, (1.0 - c) / a0, (1.0 - c) / 2.0 / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }
    void highPass(double hz, double q, double rate) noexcept
    {
        const double w = juce::MathConstants<double>::twoPi * hz / rate, c = std::cos(w);
        const double alpha = std::sin(w) / (2.0 * q), a0 = 1.0 + alpha;
        set((1.0 + c) / 2.0 / a0, -(1.0 + c) / a0, (1.0 + c) / 2.0 / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }
    void bandPass(double hz, double q, double rate) noexcept // 0 dB at the centre
    {
        const double w = juce::MathConstants<double>::twoPi * hz / rate, c = std::cos(w);
        const double alpha = std::sin(w) / (2.0 * q), a0 = 1.0 + alpha;
        set(alpha / a0, 0.0, -alpha / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }
    void set(double nb0, double nb1, double nb2, double na1, double na2) noexcept
    {
        b0 = static_cast<float>(nb0);
        b1 = static_cast<float>(nb1);
        b2 = static_cast<float>(nb2);
        a1 = static_cast<float>(na1);
        a2 = static_cast<float>(na2);
    }
    void reset() noexcept { z1 = z2 = 0.0f; }
    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// The kick voice: rendered at twice the host rate and decimated (the snap starts kHz high).
// Every hit is identical: the noise restarts from the same seed.
class KickVoice
{
public:
    void prepare(double sampleRate) noexcept
    {
        fastRate = 2.0 * sampleRate;
        reset();
    }

    void reset() noexcept
    {
        active = false;
        decimator.reset();
        samples = 0;
    }

    void trigger(const KickSettings& s, float gain = 1.0f) noexcept
    {
        hitGain = gain; // v1.8: a MIDI note's velocity
        active = true;
        samples = 0;
        phase = 0.0;
        noiseState = 22222u;
        sub.lowPass(90.0, 0.7071, fastRate);
        clickBand.bandPass(s.clickHz, 1.2, fastRate);
        clickTop1.lowPass(6000.0, 0.7071, fastRate);
        clickTop2.lowPass(6000.0, 0.7071, fastRate);
        for (auto* f : {&sub, &clickBand, &clickTop1, &clickTop2})
            f->reset();
    }

    bool isActive() const noexcept { return active; }

    // Adds the kick (mono) into out, at the host rate.
    void render(float* out, int num, const KickSettings& s) noexcept
    {
        if (!active)
            return;
        for (int i = 0; i < num; ++i)
        {
            const float a = next(s), b = next(s);
            out[i] += decimator.process(a, b);
        }
        // Done once the fade has ended and the filters and the decimator have let the last out.
        if (static_cast<double>(samples) / fastRate * 1000.0 > static_cast<double>(endMs(s)) + 5.0)
            active = false;
    }

    // One hit, offline, for the panel's picture: the waveform and the pitch at the host rate.
    static void renderHit(const KickSettings& s, double sampleRate, float* wave, float* pitchHz,
                          int num) noexcept
    {
        KickVoice voice;
        voice.prepare(sampleRate);
        voice.trigger(s);
        for (int i = 0; i < num; ++i)
        {
            wave[i] = 0.0f;
            const float t = static_cast<float>(i / sampleRate * 1000.0);
            pitchHz[i] = pitchAt(s, t);
            if (voice.active)
            {
                const float a = voice.next(s), b = voice.next(s);
                wave[i] = voice.decimator.process(a, b);
            }
        }
    }

    static float endMs(const KickSettings& s) noexcept { return s.holdMs + s.fadeMs; }

    static float pitchAt(const KickSettings& s, float ms) noexcept
    {
        const float exponential = std::exp(-3.0f * ms / s.sweepMs);
        const float straight = juce::jmax(0.0f, 1.0f - ms / s.sweepMs);
        const float semitones = s.snapSemitones * std::exp(-3.0f * ms / s.snapMs) +
                                s.sweepSemitones * ((1.0f - s.curve) * exponential + s.curve * straight);
        return juce::jmin(s.fundamentalHz * std::exp2(semitones / 12.0f), 20000.0f);
    }

    static float amplitudeAt(const KickSettings& s, float ms) noexcept
    {
        if (ms >= endMs(s))
            return 0.0f;
        const float attack = juce::jmin(1.0f, ms / 0.2f);
        const float u = juce::jlimit(0.0f, 1.0f, (ms - s.holdMs) / s.fadeMs);
        const float fall = 1.0f - std::pow(u, s.fadeShape);
        return attack * fall * fall;
    }

private:
    float next(const KickSettings& s) noexcept
    {
        const auto ms = static_cast<float>(static_cast<double>(samples) / fastRate * 1000.0);
        ++samples;
        if (ms >= endMs(s) + 4.0f)
            return 0.0f;
        const float hz = juce::jmin(pitchAt(s, ms), static_cast<float>(0.45 * fastRate));
        phase += static_cast<double>(hz) / fastRate;
        phase -= std::floor(phase);
        const float amp = amplitudeAt(s, ms);
        // The body at full level: a pure 2nd harmonic (DC-free) for warmth, the sub lifted or
        // lowered below about 90 Hz; then the amp, last, so the kick ends exactly where it should
        // (a filter after the amp rang on past the end: -72 dB, but there).
        const auto angle = juce::MathConstants<double>::twoPi * phase;
        float body =
            static_cast<float>(std::sin(angle)) - s.warmth * 0.5f * static_cast<float>(std::cos(2.0 * angle));
        body += (s.subGain - 1.0f) * sub.process(body);
        float x = body * amp;

        // The click: noise, band-passed around clickHz, kept under 6 kHz.
        noiseState = noiseState * 1664525u + 1013904223u;
        const float noise = (static_cast<float>(noiseState >> 8) / 8388608.0f - 1.0f) * 1.7320508f;
        const float band = clickTop2.process(clickTop1.process(clickBand.process(noise)));
        x += 4.0f * s.clickGain * band * std::exp(-ms / s.clickMs) * juce::jmin(1.0f, ms / 0.2f);

        if (s.driveGain > 1.001f)
            x = std::tanh(s.driveGain * x) / s.driveGain * s.driveMakeUp;
        return safety(x * s.outputGain * s.levelGain * hitGain);
    }

    // A soft knee above 0.8 that never passes 1.0 (0 dBFS before the master gain).
    static float safety(float x) noexcept
    {
        const float magnitude = std::abs(x);
        if (magnitude <= 0.8f)
            return x;
        const float over = (magnitude - 0.8f) / 0.2f;
        return std::copysign(0.8f + 0.2f * std::tanh(over), x);
    }

    double fastRate = 96000.0;
    float hitGain = 1.0f;
    bool active = false;
    juce::int64 samples = 0;
    double phase = 0.0;
    juce::uint32 noiseState = 22222u;
    KickBiquad sub, clickBand, clickTop1, clickTop2;
    HalfBandDecimator decimator;
};

// rc.4: the bass's lows dip under the kick, on the kick's own shape: at the kick's start (1 ms,
// so the dip never clicks), held while the kick holds, back as the kick fades, the fade stretched
// by the Gap. Only below the split: the bass's top (the squelch, the pluck) plays on. No look-
// ahead is needed: the engine knows each kick's sample. The split is a Linkwitz-Riley crossover
// (24 dB per octave; the two bands add back up flat, so between kicks the bass sounds as it did,
// its phase only turned, as any crossover turns it). A first try took the lows out by
// subtraction (x - dip x low-pass): the low-pass's own phase left most of the lows in (-2.5 dB
// for a -14 dB dip, measured).
class KickDucker
{
public:
    void prepare(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() noexcept
    {
        samples = -1;
        for (auto& channel : bands)
            for (auto& f : channel)
                f.reset();
        splitHz = 0.0f;
    }

    void trigger() noexcept { samples = 0; }

    // The dip, 0 (none) to 1 (the lows gone), ms after a kick.
    static float dipAt(const KickSettings& s, float ms) noexcept
    {
        const float fade = s.fadeMs + s.gapMs;
        if (ms >= s.holdMs + fade)
            return 0.0f;
        const float attack = juce::jmin(1.0f, ms / 1.0f);
        const float u = juce::jlimit(0.0f, 1.0f, (ms - s.holdMs) / fade);
        const float fall = 1.0f - std::pow(u, s.fadeShape);
        return s.duckDepth * attack * fall * fall;
    }

    // Duck 0: nothing touched at all.
    void process(float* left, float* right, int num, const KickSettings& s) noexcept
    {
        if (s.duckDepth <= 0.0f)
        {
            samples = -1;
            return;
        }
        if (std::abs(s.splitHz - splitHz) > 1.0e-3f)
        {
            const bool cold = splitHz <= 0.0f;
            splitHz = s.splitHz;
            for (auto& channel : bands)
            {
                channel[0].lowPass(splitHz, 0.7071, sampleRate);
                channel[1].lowPass(splitHz, 0.7071, sampleRate);
                channel[2].highPass(splitHz, 0.7071, sampleRate);
                channel[3].highPass(splitHz, 0.7071, sampleRate);
                if (cold)
                    for (auto& f : channel)
                        f.reset();
            }
        }
        float* data[] = {left, right};
        for (int i = 0; i < num; ++i)
        {
            float gain = 1.0f;
            if (samples >= 0)
            {
                gain =
                    1.0f - dipAt(s, static_cast<float>(static_cast<double>(samples) / sampleRate * 1000.0));
                if (static_cast<double>(++samples) / sampleRate * 1000.0 >
                    s.holdMs + s.fadeMs + s.gapMs + 1.0)
                    samples = -1;
            }
            for (size_t c = 0; c < 2; ++c)
            {
                auto& f = bands[c];
                const float x = data[c][i];
                const float low = f[1].process(f[0].process(x)), high = f[3].process(f[2].process(x));
                data[c][i] = high + gain * low;
            }
        }
    }

private:
    double sampleRate = 44100.0;
    juce::int64 samples = -1; // since the last kick; -1 = no dip under way
    float splitHz = 0.0f;
    std::array<std::array<KickBiquad, 4>, 2> bands; // per channel: low-pass x2, high-pass x2
};

// v1.7.0-rc.7, FX split (Saar: "a split-effects knob with frequencies"): the bass's lows go
// around the drive, distortion, chorus, delay and reverb, clean, and come back after them; only
// the top is coloured (the research: the modern low octave is clean and dry, the Goa grit lives
// above it). The same Linkwitz-Riley crossover as the kick's duck: the two bands add back up flat.
class BandSplit
{
public:
    void prepare(double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() noexcept
    {
        for (auto& channel : bands)
            for (auto& f : channel)
                f.reset();
        for (auto& channel : cleanUp)
            for (auto& f : channel)
                f.reset();
        splitHz = 0.0f;
    }

    // What the effects added to the top, high-passed at the split again: a distortion regenerates
    // the lows from the top's harmonics (their difference tones; measured: the lows changed by
    // -12 dB of themselves with the split alone). With no effect the sound is untouched.
    void keepAboveSplit(float* left, float* right, const float* dryLeft, const float* dryRight,
                        int num) noexcept
    {
        float* tops[] = {left, right};
        const float* drys[] = {dryLeft, dryRight};
        for (size_t c = 0; c < 2; ++c)
        {
            auto& f = cleanUp[c];
            for (int i = 0; i < num; ++i)
            {
                const float added = tops[c][i] - drys[c][i];
                tops[c][i] = drys[c][i] + f[1].process(f[0].process(added));
            }
        }
    }

    // Splits left/right in place into the top; the lows go to lowLeft/lowRight.
    void split(float* left, float* right, float* lowLeft, float* lowRight, int num, float hz) noexcept
    {
        if (std::abs(hz - splitHz) > 1.0e-3f)
        {
            const bool cold = splitHz <= 0.0f;
            splitHz = hz;
            for (auto& channel : bands)
            {
                channel[0].lowPass(hz, 0.7071, sampleRate);
                channel[1].lowPass(hz, 0.7071, sampleRate);
                channel[2].highPass(hz, 0.7071, sampleRate);
                channel[3].highPass(hz, 0.7071, sampleRate);
                if (cold)
                    for (auto& f : channel)
                        f.reset();
            }
            for (auto& channel : cleanUp)
                for (auto& f : channel)
                {
                    f.highPass(hz, 0.7071, sampleRate);
                    if (cold)
                        f.reset();
                }
        }
        float* tops[] = {left, right};
        float* lows[] = {lowLeft, lowRight};
        for (size_t c = 0; c < 2; ++c)
        {
            auto& f = bands[c];
            for (int i = 0; i < num; ++i)
            {
                const float x = tops[c][i];
                lows[c][i] = f[1].process(f[0].process(x));
                tops[c][i] = f[3].process(f[2].process(x));
            }
        }
    }

private:
    double sampleRate = 44100.0;
    float splitHz = 0.0f;
    std::array<std::array<KickBiquad, 4>, 2> bands;
    std::array<std::array<KickBiquad, 2>, 2> cleanUp; // per channel: high-pass x2, on what the effects add
};

} // namespace elementary::dsp
