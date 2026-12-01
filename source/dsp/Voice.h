#pragma once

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
    // would be heard through a pedal set after it: each voice writes its accent gain here (the
    // loudest wins), so the distortion never squashes the accents flat.
    float* accentGain = nullptr;
};

// Up to seven detuned copies of one oscillator, spread across the stereo field.
// Supersaw always uses seven voices with JP-8000 style spacing (the Unison count is ignored).
class UnisonOscillator
{
public:
    static constexpr int maxVoices = 7;

    // Free: random phases, every note slightly different, like analog.
    // Reset: the centre voice starts exactly at startPhase and the others at fixed offsets
    // (golden-ratio steps), so every note starts identically. Returns the centre voice's phase.
    double resetPhases(juce::Random& random, bool toStart, double startPhase) noexcept
    {
        static constexpr double goldenStep = 0.6180339887498949;
        const int centreVoice = (voices - 1) / 2; // configure() first, so the count is current
        double centrePhase = 0.0;
        for (int k = 0; k < maxVoices; ++k)
        {
            const double phase = toStart ? startPhase + goldenStep * static_cast<double>(k - centreVoice)
                                         : random.nextDouble();
            oscillators[static_cast<size_t>(k)].reset(phase);
            if (k == centreVoice)
                centrePhase = phase - std::floor(phase);
        }
        return centrePhase;
    }

    // Recomputes detune ratios, gains and spread for this chunk (and before a phase reset).
    void configure(const OscillatorSettings& s) noexcept
    {
        wave = s.wave;
        const bool supersaw = wave == choices::OscWave::supersaw;
        voices = supersaw ? maxVoices : juce::jlimit(1, maxVoices, s.unison);
        baseWidth = s.width;

        float gainSum = 0.0f;
        for (int k = 0; k < voices; ++k)
        {
            const auto i = static_cast<size_t>(k);
            spread[i] =
                voices == 1 ? 0.0f : 2.0f * static_cast<float>(k) / static_cast<float>(voices - 1) - 1.0f;
            if (supersaw)
            {
                // Uneven spacing and a louder centre voice: the shimmer of the original.
                static constexpr float offsets[maxVoices] = {-0.11002313f, -0.06288439f, -0.01952356f, 0.0f,
                                                             0.01991221f,  0.06216538f,  0.10745242f};
                ratio[i] = 1.0f + offsets[i] * (s.detuneCents / 100.0f) * 0.45f;
                gain[i] = k == 3 ? 1.0f : 0.72f;
            }
            else
            {
                ratio[i] = std::exp2(spread[i] * s.detuneCents / 1200.0f);
                gain[i] = 1.0f;
            }
            gainSum += gain[i] * gain[i];
        }
        normalisation = 1.0f / std::sqrt(gainSum);
    }

    // Renders one stereo sample at the given base increment (frequency / sample rate).
    void next(float baseIncrement, float widthOffset, float& left, float& right) noexcept
    {
        const float width = juce::jlimit(0.0f, 1.0f, baseWidth + widthOffset);
        float l = 0.0f;
        float r = 0.0f;
        for (int k = 0; k < voices; ++k)
        {
            const auto i = static_cast<size_t>(k);
            oscillators[i].setIncrement(baseIncrement * ratio[i]);
            const float sample = oscillators[i].next(wave) * gain[i];
            const float pan = spread[i] * width;
            l += sample * (1.0f - juce::jmax(0.0f, pan));
            r += sample * (1.0f + juce::jmin(0.0f, pan));
        }
        left = l * normalisation;
        right = r * normalisation;
    }

private:
    std::array<Oscillator, maxVoices> oscillators;
    std::array<float, maxVoices> ratio{}, spread{}, gain{};
    choices::OscWave wave = choices::OscWave::saw;
    int voices = 1;
    float baseWidth = 0.6f;
    float normalisation = 1.0f;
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
        amp.setSampleRate(sampleRate);
        filterEnvelope.setSampleRate(sampleRate);
        modEnvelope.setSampleRate(sampleRate);
        filter.prepare(2.0 * sampleRate); // oversampled with the oscillators
        cutoff.reset(sampleRate, 0.03);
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

    void start(int newNote, float newVelocity, juce::uint32 order, bool glide, const EngineSettings& s)
    {
        const bool wasActive = isActive();
        if (!wasActive)
        {
            // The filter and mod envelopes stop where the amp envelope ended; a fresh note
            // starts them from zero, or each note would open differently (found with the Lab).
            filterEnvelope.reset();
            modEnvelope.reset();
            filter.reset();
            decimatorLeft.reset();
            decimatorRight.reset();
            cutoff.setCurrentAndTargetValue(s.cutoffHz);
        }

        // A free-running oscillator keeps its phase while the voice is sounding (legato, retrigger)
        // and starts at a random one otherwise; a reset one starts at its Phase on every note,
        // moved by up to Random x half a cycle either way.
        osc1.configure(s.osc1);
        osc2.configure(s.osc2);
        if (!wasActive || s.osc1.resetPhase)
        {
            const double zero1 = zeroCrossingPhase(s.osc1.wave);
            const double osc1Phase =
                osc1.resetPhases(random, s.osc1.resetPhase, startPhase(s.osc1) + zero1) - zero1;
            // The sub is locked to Osc 1's centre voice: at the same point of its own (slower) cycle.
            sub.reset(osc1Phase * subRatioFor(s) + zeroCrossingPhase(toOscWave(s.subWave)));
        }
        if (!wasActive || s.osc2.resetPhase)
            osc2.resetPhases(random, s.osc2.resetPhase, startPhase(s.osc2) + zeroCrossingPhase(s.osc2.wave));

        note = newNote;
        keyDown = true;
        sustained = false;
        age = order;
        velocity = newVelocity;
        driftSemitones = (random.nextFloat() * 2.0f - 1.0f) * s.driftCents / 100.0f;
        targetNote = static_cast<float>(newNote);
        if (!glide || !wasActive)
            currentNote = targetNote;

        applyEnvelopeSettings(s);
        amp.noteOn();
        filterEnvelope.noteOn();
        modEnvelope.noteOn();
    }

    // Mono legato: new pitch, envelopes keep running.
    void legatoTo(int newNote, bool glide) noexcept
    {
        note = newNote;
        targetNote = static_cast<float>(newNote);
        if (!glide)
            currentNote = targetNote;
    }

    void release() noexcept
    {
        keyDown = false;
        sustained = false;
        amp.noteOff();
        filterEnvelope.noteOff();
        modEnvelope.noteOff();
    }

    void kill() noexcept
    {
        note = -1;
        keyDown = false;
        sustained = false;
        amp.reset();
        filterEnvelope.reset();
        modEnvelope.reset();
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
        const auto subShape = toOscWave(s.subWave);
        const bool glides = s.glideMs > 0.5f && s.voiceMode != choices::VoiceMode::poly;
        const float glideCoefficient =
            glides ? static_cast<float>(1.0 - std::exp(-1.0 / (s.glideMs * 0.001 * sampleRate))) : 1.0f;
        // Bassline: velocity shapes level and envelope depth, Accent scales the envelope part.
        // Acid (v1.2), as on a 303: Accent owns the whole difference. At zero an accented step
        // sounds like any other; up full it hits about 4 dB louder with a much deeper sweep,
        // plus the sweep of accents in a row.
        const bool acid = s.element == choices::Element::acid;
        const float accented = acidAccent(velocity);
        // v1.2.0-rc.3: a plain note's envelope is the knob's (100% reaches the top of the
        // travel); an accent adds up to twice as much on top.
        const float accentScale = acid ? 1.0f + 2.0f * s.accent * accented + 1.4f * accentSweep
                                       : 1.0f - s.accent + s.accent * velocity + accentSweep;
        // Acid: half a step more into the drive on an accent, and the rest after it (accentAfter).
        const float level = acid ? 1.0f + 0.5f * s.accent * accented : 0.2f * (0.35f + 0.65f * velocity);
        const float accentAfter = 1.0f + 0.8f * s.accent * accented;
        float* const accentGain = acid ? context.accentGain : nullptr;
        const float maxCutoff = static_cast<float>(sampleRate * 0.45);
        const auto invSampleRate = static_cast<float>(1.0 / sampleRate);

        for (int i = start; i < start + num; ++i)
        {
            currentNote += (targetNote - currentNote) * glideCoefficient;

            const float modEnv = modEnvelope.next() * s.modAmount;
            float pitch = currentNote + driftSemitones + context.pitchBendSemitones + mod.pitchSemitones[i];
            float oscMix = mod.oscMix[i];
            float noiseLevel = s.noiseLevel;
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
            const float swept = knob +
                                choices::cutoffKnob::offset(knob, s.envAmount * accentScale, filterEnv) +
                                mod.cutoffKnob[i];
            const float octaves =
                s.keyTrack * (currentNote - static_cast<float>(choices::keyTrackCentreNote)) / 12.0f +
                cutoffOctaves;
            const float cutoffHz =
                juce::jlimit(20.0f, maxCutoff, choices::cutoffKnob::fromNormal(swept) * std::exp2(octaves));
            filter.setCoefficients(cutoffHz, s.resonance, s.filterDrive);

            // Oscillators, noise and filter run at twice the host rate, then are decimated:
            // neither the waveforms nor the filter's saturation fold back as aliasing.
            const float halfIncrement = 0.5f * 440.0f * std::exp2((pitch - 69.0f) / 12.0f) * invSampleRate;
            const float level1 = juce::jlimit(0.0f, 1.0f, s.osc1.level - oscMix);
            const float level2 = juce::jlimit(0.0f, 1.0f, s.osc2.level + oscMix);
            // Noise at twice the rate spreads over twice the bandwidth: sqrt(2) keeps its level.
            const float noiseGain = juce::jlimit(0.0f, 1.0f, noiseLevel) * juce::MathConstants<float>::sqrt2;
            sub.setIncrement(halfIncrement * osc1Ratio * subRatio);
            std::array<float, 2> fastLeft{}, fastRight{};
            for (size_t k = 0; k < 2; ++k)
            {
                float osc1Left = 0.0f, osc1Right = 0.0f, osc2Left = 0.0f, osc2Right = 0.0f;
                osc1.next(halfIncrement * osc1Ratio, mod.width[i], osc1Left, osc1Right);
                osc2.next(halfIncrement * osc2Ratio, mod.width[i], osc2Left, osc2Right);
                const float centre = sub.next(subShape) * s.subLevel + noise.next(s.noiseType) * noiseGain;
                fastLeft[k] = osc1Left * level1 + osc2Left * level2 + centre;
                fastRight[k] = osc1Right * level1 + osc2Right * level2 + centre;
                filter.process(fastLeft[k], fastRight[k]);
            }
            const float outLeft = decimatorLeft.process(fastLeft[0], fastLeft[1]);
            const float outRight = decimatorRight.process(fastRight[0], fastRight[1]);

            const float a = amp.next() * level * mod.volumeGain[i];
            left[i] += outLeft * a;
            right[i] += outRight * a;
            if (accentGain != nullptr)
                accentGain[i] = juce::jmax(accentGain[i], accentAfter);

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
        // Acid (v1.2): an accented note's filter decays faster, the 303's sharper "wow".
        const bool acid = s.element == choices::Element::acid;
        const float accented = acidAccent(velocity);
        const float filterDecay =
            acid ? s.filterDecayMs * (1.0f - 0.7f * s.accent * accented) : s.filterDecayMs;
        amp.setParameters(s.ampAttackMs, s.ampDecayMs, s.ampSustain, s.ampReleaseMs);
        filterEnvelope.setParameters(s.filterAttackMs, filterDecay, s.filterSustain, s.filterReleaseMs,
                                     s.filterCurve);
        modEnvelope.setParameters(s.modAttackMs, s.modDecayMs, 0.0f, s.modDecayMs);
    }

    double sampleRate = 44100.0;
    UnisonOscillator osc1, osc2;
    Oscillator sub;
    HalfBandDecimator decimatorLeft, decimatorRight;
    NoiseSource noise;
    StereoFilter filter;
    Envelope amp, filterEnvelope, modEnvelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff{1000.0f};
    juce::Random random;
    float currentNote = 60.0f;
    float targetNote = 60.0f;
    float driftSemitones = 0.0f;
};

} // namespace elementary::dsp
