#pragma once

#include "core/Levels.h"
#include "dsp/EngineSettings.h"
#include "dsp/Envelope.h"
#include "dsp/Filters.h"
#include "dsp/Oscillator.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cmath>

namespace elementary::dsp
{

// Per-sample modulation shared by all voices for the current chunk (from the LFOs).
struct ModulationBuffers
{
    const float* cutoffKnob = nullptr; // a move along the Cutoff knob's travel (v0.11)
    const float* pitchSemitones = nullptr;
    const float* oscMix = nullptr;
    const float* width = nullptr;
    const float* volumeGain = nullptr;
};

struct VoiceContext
{
    const EngineSettings* settings = nullptr;
    ModulationBuffers modulation;
    float pitchBendSemitones = 0.0f;
    float modWheel = 0.0f; // 0..1, opens the filter
    // Acid (v1.2.0-rc.3): the accent's level is applied after the drive, as the 303's own VCA
    // would be heard through a pedal set after it, so the distortion never squashes the accents
    // flat. Each voice adds its accent gain weighted by its level, and its level to accentWeight;
    // the engine applies the weighted mean (v1.4.0-rc.2: with Lead's poly tails a plain note no
    // longer inherits the last accent's gain; one voice, as in Acid, gives the same as before).
    float* accentGain = nullptr;
    float* accentWeight = nullptr;
    float cutoffCeiling = 1.0f; // v1.6: where a per-note route on Cutoff tops out (the element's)
};

// The two oscillators' gains (before each wave's trim, levels::waveTrim) from their Level knobs
// and a route on Osc mix. At rest each knob's own taper. In motion the route moves both knobs in
// opposite directions, and the pair keeps its power through the middle instead of dipping. A
// route can still open a pair with both level knobs down.
inline std::array<float, 2> oscillatorBalance(float a, float b, float offset) noexcept
{
    if (juce::exactlyEqual(offset, 0.0f))
        return {levels::taper(a), levels::taper(b)};
    const float x = levels::taper(a - offset);
    const float y = levels::taper(b + offset);
    const float power = x * x + y * y;
    const float original = levels::taper(a) * levels::taper(a) + levels::taper(b) * levels::taper(b);
    if (power >= original || power < 1.0e-12f)
        return {x, y};
    const float scale = std::sqrt(original / power);
    return {juce::jmin(1.0f, x * scale), juce::jmin(1.0f, y * scale)};
}

// Up to ten detuned copies of one oscillator, spread across the stereo field.
//
// The Smooth unison (v1.3, 1 to 10 voices): measured with the unison harness, even spacing makes
// every voice line up again once per beat cycle, so the stack pulses (a 10 dB dip each cycle at
// 7 voices, 14 dB with phase reset). So the voices are spaced unevenly (denser near the centre, no
// common beat period), start at phases chosen to keep the first seconds even, are panned in pairs
// to opposite sides with flat and sharp mixed on both, and the outer voices lose most of their
// fundamental (a 24 dB/oct low cut at 1.3x the note) so the low end stays one steady voice:
// tight, while the shimmer lives in the harmonics. Changing the count fades voices in and out.
// Supersaw: the JP-8000's seven uneven offsets with the same tight low end.
class UnisonOscillator
{
public:
    static constexpr int maxVoices = 10;
    static constexpr int supersawVoices = 7;

    void prepare(double oscillatorRate) noexcept
    {
        baseWidth.reset(oscillatorRate, 0.010);
        for (auto& v : stack)
        {
            v.ratio.reset(oscillatorRate, 0.020);
            v.pan.reset(oscillatorRate, 0.020);
            v.body.reset(oscillatorRate, 0.020);
            v.outer.reset(oscillatorRate, 0.020);
        }
    }

    // Free: random phases, every note slightly different, like analog.
    // Reset: the centre voice starts exactly at startPhase and the others at fixed offsets, so
    // every note starts identically. Returns the centre voice's phase.
    double resetPhases(juce::Random& random, bool toStart, double startPhase) noexcept
    {
        const auto& offsets = startOffsets(voices, wave == choices::OscWave::supersaw);
        for (int k = 0; k < maxVoices; ++k)
        {
            const auto i = static_cast<size_t>(k);
            const double phase = toStart ? startPhase + static_cast<double>(offsets[i]) : random.nextDouble();
            auto& v = stack[i];
            v.oscillator.reset(phase);
            for (auto* ramp : {&v.body, &v.outer, &v.ratio, &v.pan})
                ramp->setCurrentAndTargetValue(ramp->getTargetValue());
        }
        baseWidth.setCurrentAndTargetValue(baseWidth.getTargetValue());
        for (auto& f : lowCut)
            f = {};
        const double centre = toStart ? startPhase : stack[centreVoice].oscillator.phaseNow();
        return centre - std::floor(centre);
    }

    // Recomputes detune ratios, gains and spread for this chunk (and before a phase reset).
    void configure(const OscillatorSettings& s) noexcept
    {
        wave = s.wave;
        baseWidth.setTargetValue(s.width);
        configureSmooth(s);
    }

    // Renders one stereo sample at the given base increment (frequency / sample rate).
    void next(float baseIncrement, float widthOffset, float& left, float& right) noexcept
    {
        nextSmooth(baseIncrement, widthOffset, left, right);
    }

    // Where the voices sit for a count (v1.3, Smooth): -1..1 of the Detune, from the unison
    // harness's search (unisim.py): power 1.5 towards the centre plus a fixed irregularity.
    static const std::array<float, maxVoices>& positions(int count) noexcept
    {
        static const std::array<std::array<float, maxVoices>, maxVoices> table{{
            {0.0f},
            {-1.0f, 1.0f},
            {-1.0f, 0.0222f, 1.0f},
            {-1.0f, -0.1703f, 0.1751f, 1.0f},
            {-1.0f, -0.3314f, -0.0174f, 0.3854f, 1.0f},
            {-1.0f, -0.4426f, -0.1068f, 0.1212f, 0.4546f, 1.0f},
            {-1.0f, -0.5221f, -0.2099f, 0.0318f, 0.1823f, 0.5509f, 1.0f},
            {-1.0f, -0.5815f, -0.298f, -0.0222f, 0.0438f, 0.2872f, 0.5791f, 1.0f},
            {-1.0f, -0.6273f, -0.371f, -0.0932f, -0.0102f, 0.1316f, 0.329f, 0.6633f, 1.0f},
            {-1.0f, -0.6637f, -0.4315f, -0.1607f, -0.0472f, 0.0436f, 0.1679f, 0.4279f, 0.6817f, 1.0f},
        }};
        return table[static_cast<size_t>(juce::jlimit(1, maxVoices, count) - 1)];
    }

private:
    void configureSmooth(const OscillatorSettings& s) noexcept
    {
        const bool supersaw = wave == choices::OscWave::supersaw;
        voices = supersaw ? supersawVoices : juce::jlimit(1, maxVoices, s.voices);
        const auto& place = positions(voices);
        const auto previousCentre = centreVoice;
        centreVoice = 0;
        std::array<float, maxVoices> ratioTarget{}, target{}, panTarget{};
        float nearest = 2.0f;
        for (int k = 0; k < maxVoices; ++k)
        {
            const auto i = static_cast<size_t>(k);
            if (k >= voices)
            {
                target[i] = 0.0f; // fades out
                continue;
            }
            float position = place[i];
            if (supersaw)
            {
                position = supersawOffsets[i] / supersawOffsets[0] * -1.0f; // -1..1, the JP-8000's shape
                ratioTarget[i] = 1.0f + supersawOffsets[i] * (s.detuneCents / 100.0f) * 0.45f;
                target[i] = k == 3 ? 1.0f : 0.72f;
            }
            else
            {
                ratioTarget[i] = std::exp2(position * s.detuneCents / 1200.0f);
                target[i] = 1.0f;
            }
            if (std::abs(position) < nearest)
            {
                nearest = std::abs(position);
                centreVoice = i;
            }
            // Pairs from the outside in go to opposite sides, flipping each pair, so both ears get
            // flat and sharp voices alike.
            const int partner = voices - 1 - k;
            const bool even = juce::jmin(k, partner) % 2 == 0;
            const float side = (k < partner) == even ? -1.0f : 1.0f;
            panTarget[i] = voices == 1 ? 0.0f : side * std::abs(position);
        }
        // Keep the sounding centre oscillator when the count changes. Otherwise a new
        // fundamental can arrive in opposite phase and hollow out a sustained bass.
        if (previousCentre != centreVoice)
            std::swap(stack[previousCentre], stack[centreVoice]);
        for (size_t i = 0; i < stack.size(); ++i)
        {
            auto& v = stack[i];
            if (target[i] > 0.0f)
            {
                if (v.body.getCurrentValue() + v.outer.getCurrentValue() <= 0.0f)
                {
                    // A newly audible oscillator starts in tune, never gliding up from zero.
                    v.ratio.setCurrentAndTargetValue(ratioTarget[i]);
                    v.pan.setCurrentAndTargetValue(panTarget[i]);
                }
                v.ratio.setTargetValue(ratioTarget[i]);
                v.pan.setTargetValue(panTarget[i]);
            }
            const bool body = supersaw ? i == 3 : std::abs(place[i]) <= nearest + 0.06f;
            v.body.setTargetValue(body ? target[i] : 0.0f);
            v.outer.setTargetValue(body ? 0.0f : target[i]);
        }
    }

    void nextSmooth(float baseIncrement, float widthOffset, float& left, float& right) noexcept
    {
        const float width = juce::jlimit(0.0f, 1.0f, baseWidth.getNextValue() + widthOffset);
        float coreLeft = 0.0f, coreRight = 0.0f, sideLeft = 0.0f, sideRight = 0.0f;
        float power = 0.0f;
        for (auto& v : stack)
        {
            const float body = v.body.getNextValue();
            const float outer = v.outer.getNextValue();
            if (body + outer <= 0.0f)
                continue;
            v.oscillator.setIncrement(baseIncrement * v.ratio.getNextValue());
            const float sample = v.oscillator.next(wave);
            const float angle =
                (v.pan.getNextValue() * width + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            const float l = sample * std::cos(angle) * juce::MathConstants<float>::sqrt2;
            const float r = sample * std::sin(angle) * juce::MathConstants<float>::sqrt2;
            coreLeft += l * body;
            coreRight += r * body;
            sideLeft += l * outer;
            sideRight += r * outer;
            // The outer high-pass keeps about 42% of a saw's power. Follow the actual
            // gains during the transition so the first sample never sees the final trim.
            power += body * body + 0.42f * outer * outer;
        }
        const float normalisation = 1.0f / std::sqrt(juce::jmax(1.0f, power));
        if (std::abs(baseIncrement - lowCutIncrement) > lowCutIncrement * 1.0e-3f)
            setLowCut(baseIncrement);
        left = (coreLeft +
                lowCut[1].process(lowCut[0].process(sideLeft, lowCutCoefficients), lowCutCoefficients)) *
               normalisation;
        right = (coreRight +
                 lowCut[3].process(lowCut[2].process(sideRight, lowCutCoefficients), lowCutCoefficients)) *
                normalisation;
    }

    // Phase offsets from the centre voice for Reset, per count (the harness's best of 80 tries:
    // the first seconds flutter about 0.12 instead of 0.23 with golden-ratio steps).
    static const std::array<float, maxVoices>& startOffsets(int count, bool supersaw) noexcept
    {
        static const std::array<std::array<float, maxVoices>, maxVoices> table{{
            {0.0f},
            {0.0f, 0.0638f},
            {0.5045f, 0.0f, 0.8511f},
            {0.9153f, 0.0f, 0.1344f, 0.3654f},
            {0.5127f, 0.433f, 0.0f, 0.9598f, 0.103f},
            {0.5974f, 0.6689f, 0.0f, 0.9455f, 0.3925f, 0.9239f},
            {0.2457f, 0.2307f, 0.0272f, 0.0f, 0.71f, 0.6356f, 0.744f},
            {0.3944f, 0.5655f, 0.1059f, 0.0f, 0.8407f, 0.3966f, 0.3941f, 0.246f},
            {0.9023f, 0.0204f, 0.7918f, 0.4511f, 0.0f, 0.0067f, 0.2882f, 0.7513f, 0.793f},
            {0.2766f, 0.0302f, 0.8158f, 0.1765f, 0.0518f, 0.0f, 0.35f, 0.3893f, 0.2471f, 0.8592f},
        }};
        return table[static_cast<size_t>(supersaw ? supersawVoices - 1
                                                  : juce::jlimit(1, maxVoices, count) - 1)];
    }

    // The low cut for the outer voices: two 12 dB/oct sections (TPT state variable) at 1.3x the
    // note: the fundamental down to about a quarter, the 2nd harmonic at 0.85, the 3rd at 0.96.
    struct LowCutCoefficients
    {
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    };
    struct HighPass
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        float process(float x, const LowCutCoefficients& c) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            return x - juce::MathConstants<float>::sqrt2 * v1 - v2;
        }
    };
    void setLowCut(float increment) noexcept
    {
        lowCutIncrement = increment;
        const float g =
            std::tan(juce::MathConstants<float>::pi * juce::jlimit(1.0e-5f, 0.45f, 1.3f * increment));
        lowCutCoefficients.a1 = 1.0f / (1.0f + g * (g + juce::MathConstants<float>::sqrt2));
        lowCutCoefficients.a2 = g * lowCutCoefficients.a1;
        lowCutCoefficients.a3 = g * lowCutCoefficients.a2;
    }

    static constexpr float supersawOffsets[supersawVoices] = {-0.11002313f, -0.06288439f, -0.01952356f, 0.0f,
                                                              0.01991221f,  0.06216538f,  0.10745242f};

    struct Lane
    {
        Oscillator oscillator;
        juce::SmoothedValue<float> ratio, pan, body, outer;
    };
    std::array<Lane, maxVoices> stack;
    juce::SmoothedValue<float> baseWidth;
    std::array<HighPass, 4> lowCut{}; // two sections, left and right
    LowCutCoefficients lowCutCoefficients;
    float lowCutIncrement = -1.0f;
    choices::OscWave wave = choices::OscWave::saw;
    int voices = 1;
    size_t centreVoice = 0;
};

class Voice
{
public:
    static constexpr float modWheelOctaves = 3.0f;

    int note = -1;
    bool keyDown = false;   // the key is physically held
    bool sustained = false; // released while the sustain pedal was down
    juce::uint32 age = 0;
    float velocity = 1.0f;
    float accentSweep = 0.0f; // v1.2: extra filter envelope depth from chained accents (Acid)

    void prepare(double newSampleRate, juce::uint32 seed)
    {
        sampleRate = newSampleRate;
        osc1.prepare(2.0 * sampleRate);
        osc2.prepare(2.0 * sampleRate);
        subSend.reset(sampleRate, 0.010);
        amp.setSampleRate(sampleRate);
        filterEnvelope.setSampleRate(sampleRate);
        modEnvelope.setSampleRate(sampleRate);
        for (auto& envelope : noteEnvelopes)
            envelope.setSampleRate(sampleRate);
        filter.prepare(2.0 * sampleRate); // oversampled with the oscillators
        cutoff.reset(sampleRate, 0.03);
        levelGlide = static_cast<float>(1.0 - std::exp(-1.0 / (0.001 * sampleRate)));
        random.setSeed(static_cast<juce::int64>(seed));
        noise.reset(seed * 2654435761u);
    }

    bool isActive() const noexcept { return amp.isActive(); }
    float filterEnvelopeLevel() const noexcept { return filterEnvelope.current(); } // for the UI

    // How accented an Acid note is (v1.2.0-rc.3): the sequencer sends 127 or 64; a played key
    // is accented from about velocity 76 and fully from 121, so a normal touch (100) is half.
    static float acidAccent(float velocity) noexcept
    {
        return juce::jlimit(0.0f, 1.0f, (velocity - 0.6f) / 0.35f);
    }
    // Lead (v1.4.0-rc.2): a SEQ accent is velocity 127 (the held key + 30) against about 88 for a
    // plain step; on the keys the top quarter of the velocity range accents.
    static float leadAccent(float velocity) noexcept
    {
        return juce::jlimit(0.0f, 1.0f, (velocity - 0.75f) / 0.25f);
    }

    // fromNote (v1.4, Lead in poly): a new voice slides in from the last note played (poly glide).
    void start(int newNote, float newVelocity, juce::uint32 order, bool glide, const EngineSettings& s,
               int fromNote = -1)
    {
        const bool wasActive = isActive();
        if (!wasActive)
        {
            // The filter and mod envelopes stop where the amp envelope ended; a fresh note
            // starts them from zero, or each note would open differently (found with the Lab).
            filterEnvelope.reset();
            modEnvelope.reset();
            for (auto& envelope : noteEnvelopes)
                envelope.reset();
            noteRouteKey.fill(-1); // each per-note route starts where its note puts it
            filter.reset();
            decimatorLeft.reset();
            decimatorRight.reset();
            cutoff.setCurrentAndTargetValue(s.cutoffHz);
            subSend.setCurrentAndTargetValue(s.subThroughFilter ? 1.0f : 0.0f);
            levels = {s.osc1.level, s.osc2.level, s.subLevel, s.noiseLevel};
        }

        // A free-running oscillator keeps its phase while the voice is sounding (legato, retrigger)
        // and starts at a random one otherwise; a reset one starts at its Phase on every note,
        // moved by up to Random x half a cycle either way.
        osc1.configure(s.osc1);
        osc2.configure(s.osc2);
        if (!wasActive || s.osc1.resetPhase)
        {
            const double zero1 = zeroCrossingPhase(s.osc1.wave);
            // Divide the phase before wrapping. A saw crosses zero halfway through its
            // cycle. Wrapping it first flips a -1 octave sine sub at that point.
            const double start = startPhase(s.osc1);
            const double centre = osc1.resetPhases(random, s.osc1.resetPhase, start + zero1);
            const double reference = s.osc1.resetPhase ? start : centre - zero1;
            sub.reset(reference * subRatioFor(s) + zeroCrossingPhase(toOscWave(s.subWave)));
        }
        if (!wasActive || s.osc2.resetPhase)
            osc2.resetPhases(random, s.osc2.resetPhase, startPhase(s.osc2) + zeroCrossingPhase(s.osc2.wave));

        // v1.5, Pad: a chord struck again while it still sounds (the SEQ's held bars) keeps its
        // drift and its vibrato running, so the re-strike is not heard as a small pitch shift.
        const bool restrike = wasActive && s.element == choices::Element::pad && newNote == note;
        note = newNote;
        keyDown = true;
        sustained = false;
        age = order;
        velocity = newVelocity;
        if (!restrike)
            driftSemitones = (random.nextFloat() * 2.0f - 1.0f) * s.driftCents / 100.0f;
        targetNote = static_cast<float>(newNote);
        if (!glide || !wasActive)
            currentNote = fromNote >= 0 ? static_cast<float>(fromNote) : targetNote;
        if (!restrike)
            noteSamples = 0; // the vibrato waits from here

        applyEnvelopeSettings(s);
        amp.noteOn();
        filterEnvelope.noteOn();
        modEnvelope.noteOn();
        for (size_t m = 0; m < noteEnvelopes.size(); ++m)
        {
            const auto& modulator = s.modulators[m];
            noteEnvelopes[m].setParameters(modulator.attackMs, modulator.decayMs, modulator.sustain,
                                           modulator.releaseMs);
            noteEnvelopes[m].noteOn();
        }
    }

    // Mono legato: new pitch, envelopes keep running.
    void legatoTo(int newNote, bool glide) noexcept
    {
        note = newNote;
        targetNote = static_cast<float>(newNote);
        if (!glide)
            currentNote = targetNote;
        noteSamples = 0; // a new note in legato waits for its own vibrato
    }

    void release() noexcept
    {
        keyDown = false;
        sustained = false;
        amp.noteOff();
        filterEnvelope.noteOff();
        modEnvelope.noteOff();
        for (auto& envelope : noteEnvelopes)
            envelope.noteOff();
    }

    void kill() noexcept
    {
        note = -1;
        keyDown = false;
        sustained = false;
        amp.reset();
        filterEnvelope.reset();
        modEnvelope.reset();
        for (auto& envelope : noteEnvelopes)
            envelope.reset();
    }

    // Adds this voice into left/right, chunk-local indices [start, start + num).
    void render(float* left, float* right, int start, int num, const VoiceContext& context) noexcept
    {
        if (!isActive() || num <= 0)
            return;

        const EngineSettings& s = *context.settings;
        const ModulationBuffers& mod = context.modulation;
        applyEnvelopeSettings(s);
        filter.setType(s.filterType);
        noise.setHighPass(s.noiseHighPassHz, 2.0 * sampleRate);
        cutoff.setTargetValue(s.cutoffHz);
        osc1.configure(s.osc1);
        osc2.configure(s.osc2);

        const float osc1Offset = 12.0f * static_cast<float>(s.osc1.octave) +
                                 static_cast<float>(s.osc1.semitones) + s.osc1.fineCents / 100.0f;
        const float osc2Offset = 12.0f * static_cast<float>(s.osc2.octave) +
                                 static_cast<float>(s.osc2.semitones) + s.osc2.fineCents / 100.0f;
        const float osc1Ratio = std::exp2(osc1Offset / 12.0f);
        const float osc2Ratio = std::exp2(osc2Offset / 12.0f);
        const float subRatio = subRatioFor(s);
        subSend.setTargetValue(s.subThroughFilter ? 1.0f : 0.0f);
        const auto subShape = toOscWave(s.subWave);
        // rc.15: every wave as loud as a saw at the same Level.
        const float trim1 = levels::waveTrim(s.osc1.wave), trim2 = levels::waveTrim(s.osc2.wave);
        const float subTrim = levels::waveTrim(subShape);
        const bool glides = s.glideMs > 0.5f && (s.voiceMode != choices::VoiceMode::poly ||
                                                 s.element == choices::Element::lead); // v1.4: poly glide
        // v1.4: delayed vibrato. It waits Delay ms into the note, then fades in over half as long
        // again (at least 60 ms), so short notes stay straight and held ones start to sing.
        const float vibratoDepth = s.vibratoDepthCents / 100.0f;
        const auto vibratoWait = static_cast<float>(s.vibratoDelayMs * 0.001 * sampleRate);
        const float vibratoFade = juce::jmax(static_cast<float>(0.06 * sampleRate), 0.5f * vibratoWait);
        const auto vibratoStep =
            static_cast<float>(juce::MathConstants<double>::twoPi * s.vibratoRateHz / sampleRate);
        const float glideCoefficient =
            glides ? static_cast<float>(1.0 - std::exp(-1.0 / (s.glideMs * 0.001 * sampleRate))) : 1.0f;
        // Bassline: velocity shapes level and envelope depth, Accent scales the envelope part.
        // Acid (v1.2), as on a 303: Accent owns the whole difference. At zero an accented step
        // sounds like any other; up full it hits about 4 dB louder with a much deeper sweep,
        // plus the sweep of accents in a row.
        const bool acid = s.element == choices::Element::acid;
        const bool lead = s.element == choices::Element::lead;
        const float accented = acid ? acidAccent(velocity) : leadAccent(velocity);
        // v1.2.0-rc.3: a plain note's envelope is the knob's (100% reaches the top of the
        // travel); an accent adds up to twice as much on top. Lead (v1.4.0-rc.2): up to 1.5 times
        // more filter envelope on an accent (Accent follows Bite), so accented steps speak.
        const float accentScale = acid   ? 1.0f + 2.0f * s.accent * accented + 1.4f * accentSweep
                                  : lead ? 1.0f + 1.5f * s.accent * accented
                                         : 1.0f - s.accent + s.accent * velocity + accentSweep;
        // Acid: half a step more into the drive on an accent, and the rest after it (accentAfter).
        // Lead: the velocity's own lift, then up to +4 dB after the drive and the Distortion, so
        // the saw stack and the effects don't swallow it.
        const float level = acid ? 1.0f + 0.5f * s.accent * accented : 0.2f * (0.35f + 0.65f * velocity);
        const float accentAfter =
            acid ? 1.0f + 0.8f * s.accent * accented : 1.0f + 1.2f * s.accent * accented;
        float* const accentGain = acid || lead ? context.accentGain : nullptr;
        // v1.6: the routes this voice plays by its own note (its velocity, or its own envelope with
        // NOTE on), on Cutoff, Pitch, Osc mix, Width or Volume.
        struct NoteRoute
        {
            size_t index;
            int destination;
            float depth, smoothing;
            int slot; // the envelope's, or -1 for velocity
        };
        std::array<NoteRoute, modulation::numRoutes> noteRoutes{};
        size_t numNoteRoutes = 0;
        for (size_t r = 0; r < s.routes.size(); ++r)
        {
            const auto& route = s.routes[r];
            if (!playsPerNote(s, route))
                continue;
            const auto slot = static_cast<size_t>(route.source - 1);
            const bool byVelocity = s.modulators[slot].type == modulation::Type::velocity;
            const float smoothing =
                route.smoothMs < 0.5f
                    ? 1.0f
                    : static_cast<float>(1.0 - std::exp(-1.0 / (route.smoothMs * 0.001 * sampleRate)));
            noteRoutes[numNoteRoutes++] = {r, route.destination, route.depth, smoothing,
                                           byVelocity ? -1 : static_cast<int>(slot)};
        }
        std::array<bool, modulation::numModulators> ownEnvelope{};
        for (size_t m = 0; m < ownEnvelope.size(); ++m)
        {
            const auto& modulator = s.modulators[m];
            ownEnvelope[m] = modulator.type == modulation::Type::envelope && modulator.perNote;
            if (ownEnvelope[m])
                noteEnvelopes[m].setParameters(modulator.attackMs, modulator.decayMs, modulator.sustain,
                                               modulator.releaseMs);
        }
        const float maxCutoff = static_cast<float>(sampleRate * 0.45);
        const auto invSampleRate = static_cast<float>(1.0 / sampleRate);

        for (int i = start; i < start + num; ++i)
        {
            currentNote += (targetNote - currentNote) * glideCoefficient;

            // v1.6: this note's own modulation.
            std::array<float, modulation::numModulators> envelopeNow{};
            for (size_t m = 0; m < envelopeNow.size(); ++m)
                if (ownEnvelope[m])
                    envelopeNow[m] = noteEnvelopes[m].next();
            float noteCutoff = 0.0f, notePitch = 0.0f, noteMix = 0.0f, noteWidth = 0.0f, noteGain = 1.0f;
            for (size_t n = 0; n < numNoteRoutes; ++n)
            {
                const auto& route = noteRoutes[n];
                const float swing = route.slot < 0 ? velocity : envelopeNow[static_cast<size_t>(route.slot)];
                const bool volume = route.destination == modulation::destination::volume;
                // As the engine's routes: an offset, or for Volume a gain that dips, never boosts.
                const float target =
                    volume ? 1.0f - std::abs(route.depth) * (1.0f - swing) : swing * route.depth;
                float& value = noteRouteState[route.index];
                const int key = s.routes[route.index].source * 1000 + route.destination;
                if (noteRouteKey[route.index] != key)
                {
                    noteRouteKey[route.index] = key;
                    value = target;
                }
                else
                    value += route.smoothing * (target - value);
                switch (route.destination)
                {
                case modulation::destination::cutoff:
                    noteCutoff += value;
                    break;
                case modulation::destination::pitch:
                    notePitch += value * 2.0f; // up to +/- 2 semitones, as the engine's
                    break;
                case modulation::destination::oscMix:
                    noteMix += value;
                    break;
                case modulation::destination::width:
                    noteWidth += value;
                    break;
                default:
                    noteGain *= value;
                    break;
                }
            }

            const float modEnv = modEnvelope.next() * s.modAmount;
            float pitch =
                currentNote + driftSemitones + context.pitchBendSemitones + mod.pitchSemitones[i] + notePitch;
            if (vibratoDepth > 0.0f)
            {
                const float fade =
                    juce::jlimit(0.0f, 1.0f, (static_cast<float>(noteSamples) - vibratoWait) / vibratoFade);
                pitch += vibratoDepth * fade * std::sin(vibratoPhase);
                vibratoPhase += vibratoStep;
                if (vibratoPhase > juce::MathConstants<float>::twoPi)
                    vibratoPhase -= juce::MathConstants<float>::twoPi;
            }
            noteSamples = juce::jmin(noteSamples + 1, 1 << 30);
            float oscMix = mod.oscMix[i] + noteMix;
            const float width = mod.width[i] + noteWidth;
            // v1.6: the levels follow their knobs over about a millisecond, so a knob route's steps
            // (every 32 samples) never click (a fast LFO on Osc 1 level zippered).
            levels[0] += (s.osc1.level - levels[0]) * levelGlide;
            levels[1] += (s.osc2.level - levels[1]) * levelGlide;
            levels[2] += (s.subLevel - levels[2]) * levelGlide;
            levels[3] += (s.noiseLevel - levels[3]) * levelGlide;
            float noiseLevel = levels[3];
            float cutoffOctaves = context.modWheel * modWheelOctaves;
            switch (s.modTarget)
            {
            case choices::ModEnvTarget::pitch:
                pitch += modEnv * 24.0f;
                break;
            case choices::ModEnvTarget::cutoff:
                cutoffOctaves += modEnv * 5.0f;
                break;
            case choices::ModEnvTarget::oscMix:
                oscMix += modEnv;
                break;
            case choices::ModEnvTarget::noise:
                noiseLevel += modEnv;
                break;
            }

            const float filterEnv = filterEnvelope.next();
            // The envelope and LFOs move along the Cutoff knob (Serum-style): Env Amount 100%
            // sweeps from where the knob stands to the end of its travel. Key tracking, the mod
            // wheel and the mod envelope then shift the result in octaves.
            const float knob = choices::cutoffKnob::toNormal(cutoff.getNextValue());
            const float swept =
                knob + choices::cutoffKnob::offset(knob, s.envAmount * accentScale, filterEnv) +
                mod.cutoffKnob[i] +
                (numNoteRoutes > 0
                     ? choices::cutoffKnob::offset(knob, noteCutoff, 1.0f, context.cutoffCeiling)
                     : 0.0f);
            const float octaves =
                s.keyTrack * (currentNote - static_cast<float>(choices::keyTrackCentreNote)) / 12.0f +
                cutoffOctaves;
            const float cutoffHz =
                juce::jlimit(20.0f, maxCutoff, choices::cutoffKnob::fromNormal(swept) * std::exp2(octaves));
            filter.setCoefficients(cutoffHz, s.resonance, s.filterDrive);

            // Oscillators, noise and filter run at twice the host rate, then are decimated:
            // neither the waveforms nor the filter's saturation fold back as aliasing.
            const float halfIncrement = 0.5f * 440.0f * std::exp2((pitch - 69.0f) / 12.0f) * invSampleRate;
            const auto balance = oscillatorBalance(levels[0], levels[1], oscMix);
            const float level1 = balance[0] * trim1, level2 = balance[1] * trim2;
            const float subGain = levels::taper(levels[2]) * subTrim;
            const float send = subSend.getNextValue();
            // Noise at twice the rate spreads over twice the bandwidth: sqrt(2) keeps its level.
            const float noiseGain = juce::jlimit(0.0f, 1.0f, noiseLevel) * juce::MathConstants<float>::sqrt2;
            sub.setIncrement(halfIncrement * osc1Ratio * subRatio);
            std::array<float, 2> fastLeft{}, fastRight{};
            for (size_t k = 0; k < 2; ++k)
            {
                float osc1Left = 0.0f, osc1Right = 0.0f, osc2Left = 0.0f, osc2Right = 0.0f;
                osc1.next(halfIncrement * osc1Ratio, width, osc1Left, osc1Right);
                osc2.next(halfIncrement * osc2Ratio, width, osc2Left, osc2Right);
                // v1.6: the sub goes through the filter, or (Saar) joins after it, so the lows stay
                // solid while the filter sweeps the oscillators.
                const float subNow = sub.next(subShape) * subGain;
                const float centre = subNow * send + noise.next(s.noiseType) * noiseGain;
                fastLeft[k] = osc1Left * level1 + osc2Left * level2 + centre;
                fastRight[k] = osc1Right * level1 + osc2Right * level2 + centre;
                filter.process(fastLeft[k], fastRight[k]);
                // Complementary gains keep the sub at unity when the filter is transparent.
                fastLeft[k] += subNow * (1.0f - send);
                fastRight[k] += subNow * (1.0f - send);
            }
            const float outLeft = decimatorLeft.process(fastLeft[0], fastLeft[1]);
            const float outRight = decimatorRight.process(fastRight[0], fastRight[1]);

            const float a = amp.next() * level * mod.volumeGain[i] * noteGain;
            left[i] += outLeft * a;
            right[i] += outRight * a;
            if (accentGain != nullptr)
            {
                const float weight = std::abs(a) + 1.0e-9f;
                accentGain[i] += weight * accentAfter;
                context.accentWeight[i] += weight;
            }

            if (!amp.isActive())
            {
                note = -1;
                keyDown = false;
                sustained = false;
                break;
            }
        }
    }

private:
    double startPhase(const OscillatorSettings& o) noexcept
    {
        if (o.phaseRandom < 0.0005f)
            return o.phase;
        return o.phase + (random.nextDouble() - 0.5) * o.phaseRandom;
    }

    static float subRatioFor(const EngineSettings& s) noexcept
    {
        return s.subOctaveIndex == 0 ? 0.5f : 0.25f;
    }

    void applyEnvelopeSettings(const EngineSettings& s) noexcept
    {
        // Acid (v1.2): an accented note's filter decays faster, the 303's sharper "wow". Lead
        // (v1.4.0-rc.2): a little snappier too.
        const bool acid = s.element == choices::Element::acid;
        const bool lead = s.element == choices::Element::lead;
        const float filterDecay = acid   ? s.filterDecayMs * (1.0f - 0.7f * s.accent * acidAccent(velocity))
                                  : lead ? s.filterDecayMs * (1.0f - 0.4f * s.accent * leadAccent(velocity))
                                         : s.filterDecayMs;
        amp.setParameters(s.ampAttackMs, s.ampDecayMs, s.ampSustain, s.ampReleaseMs);
        filterEnvelope.setParameters(s.filterAttackMs, filterDecay, s.filterSustain, s.filterReleaseMs,
                                     s.filterCurve);
        modEnvelope.setParameters(s.modAttackMs, s.modDecayMs, 0.0f, s.modDecayMs);
    }

    double sampleRate = 44100.0;
    int noteSamples = 0;       // v1.4: samples since the note began (the vibrato's delay)
    float vibratoPhase = 0.0f; // v1.4
    UnisonOscillator osc1, osc2;
    Oscillator sub;
    juce::SmoothedValue<float> subSend;
    HalfBandDecimator decimatorLeft, decimatorRight;
    NoiseSource noise;
    StereoFilter filter;
    Envelope amp, filterEnvelope, modEnvelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff{1000.0f};
    juce::Random random;
    float currentNote = 60.0f;
    float targetNote = 60.0f;
    float driftSemitones = 0.0f;
    std::array<Envelope, modulation::numModulators> noteEnvelopes; // v1.6: each modulator's, this note's
    std::array<float, modulation::numRoutes> noteRouteState{};     // where each per-note route has got to
    std::array<int, modulation::numRoutes> noteRouteKey{};         // and what it was connected to
    std::array<float, 4> levels{}; // v1.6: osc 1, osc 2, sub, noise, gliding to their knobs
    float levelGlide = 0.02f;
};

} // namespace elementary::dsp
