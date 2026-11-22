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
    const float* cutoffOctaves = nullptr;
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
};

// Up to seven detuned copies of one oscillator, spread across the stereo field.
// Supersaw always uses seven voices with JP-8000 style spacing (the Unison count is ignored).
class UnisonOscillator
{
public:
    static constexpr int maxVoices = 7;

    void resetPhases(juce::Random& random, bool toZero) noexcept
    {
        for (auto& oscillator : oscillators)
            oscillator.reset(toZero ? 0.0 : random.nextDouble());
    }

    // Recomputes detune ratios, gains and spread for this chunk.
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

    void prepare(double newSampleRate, juce::uint32 seed)
    {
        sampleRate = newSampleRate;
        amp.setSampleRate(sampleRate);
        filterEnvelope.setSampleRate(sampleRate);
        modEnvelope.setSampleRate(sampleRate);
        filterLeft.prepare(sampleRate);
        filterRight.prepare(sampleRate);
        cutoff.reset(sampleRate, 0.03);
        random.setSeed(static_cast<juce::int64>(seed));
        noise.reset(seed * 2654435761u);
    }

    bool isActive() const noexcept { return amp.isActive(); }

    void start(int newNote, float newVelocity, juce::uint32 order, bool glide, const EngineSettings& s)
    {
        const bool wasActive = isActive();
        if (!wasActive || s.resetPhaseOnNote)
        {
            // Classic: free-running phases, every note slightly different, like analog.
            // Modern: every note starts identically.
            osc1.resetPhases(random, s.resetPhaseOnNote);
            osc2.resetPhases(random, s.resetPhaseOnNote);
            sub.reset(0.0);
        }
        if (!wasActive)
        {
            filterLeft.reset();
            filterRight.reset();
            cutoff.setCurrentAndTargetValue(s.cutoffHz);
        }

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
        filterLeft.setType(s.filterType);
        filterRight.setType(s.filterType);
        noise.setHighPass(s.noiseHighPassHz, sampleRate);
        cutoff.setTargetValue(s.cutoffHz);
        osc1.configure(s.osc1);
        osc2.configure(s.osc2);

        const float osc1Offset = 12.0f * static_cast<float>(s.osc1.octave) +
                                 static_cast<float>(s.osc1.semitones) + s.osc1.fineCents / 100.0f;
        const float osc2Offset = 12.0f * static_cast<float>(s.osc2.octave) +
                                 static_cast<float>(s.osc2.semitones) + s.osc2.fineCents / 100.0f;
        const float osc1Ratio = std::exp2(osc1Offset / 12.0f);
        const float osc2Ratio = std::exp2(osc2Offset / 12.0f);
        const float subRatio = s.subOctaveIndex == 0 ? 0.5f : 0.25f;
        const auto subShape = toOscWave(s.subWave);
        const bool glides = s.glideMs > 0.5f && s.voiceMode != choices::VoiceMode::poly;
        const float glideCoefficient =
            glides ? static_cast<float>(1.0 - std::exp(-1.0 / (s.glideMs * 0.001 * sampleRate))) : 1.0f;
        const float accentScale = 1.0f - s.accent + s.accent * velocity;
        const float level = 0.2f * (0.35f + 0.65f * velocity);
        const float maxCutoff = static_cast<float>(sampleRate * 0.45);
        const auto invSampleRate = static_cast<float>(1.0 / sampleRate);

        for (int i = start; i < start + num; ++i)
        {
            currentNote += (targetNote - currentNote) * glideCoefficient;

            const float modEnv = modEnvelope.next() * s.modAmount;
            float pitch = currentNote + driftSemitones + context.pitchBendSemitones + mod.pitchSemitones[i];
            float oscMix = mod.oscMix[i];
            float noiseLevel = s.noiseLevel;
            float cutoffOctaves = mod.cutoffOctaves[i] + context.modWheel * modWheelOctaves;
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

            const float baseIncrement = 440.0f * std::exp2((pitch - 69.0f) / 12.0f) * invSampleRate;

            float osc1Left = 0.0f, osc1Right = 0.0f, osc2Left = 0.0f, osc2Right = 0.0f;
            osc1.next(baseIncrement * osc1Ratio, mod.width[i], osc1Left, osc1Right);
            osc2.next(baseIncrement * osc2Ratio, mod.width[i], osc2Left, osc2Right);
            sub.setIncrement(baseIncrement * osc1Ratio * subRatio);

            const float level1 = juce::jlimit(0.0f, 1.0f, s.osc1.level - oscMix);
            const float level2 = juce::jlimit(0.0f, 1.0f, s.osc2.level + oscMix);
            const float centre = sub.next(subShape) * s.subLevel +
                                 noise.next(s.noiseType) * juce::jlimit(0.0f, 1.0f, noiseLevel);

            const float inputLeft = osc1Left * level1 + osc2Left * level2 + centre;
            const float inputRight = osc1Right * level1 + osc2Right * level2 + centre;

            const float filterEnv = filterEnvelope.next();
            const float octaves = s.envAmount * 6.0f * filterEnv * accentScale +
                                  s.keyTrack * (currentNote - 60.0f) / 12.0f + cutoffOctaves;
            const float cutoffHz = juce::jlimit(20.0f, maxCutoff, cutoff.getNextValue() * std::exp2(octaves));

            const float outLeft = filterLeft.process(inputLeft, cutoffHz, s.resonance, s.filterDrive);
            const float outRight = filterRight.process(inputRight, cutoffHz, s.resonance, s.filterDrive);

            const float a = amp.next() * level * mod.volumeGain[i];
            left[i] += outLeft * a;
            right[i] += outRight * a;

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
    void applyEnvelopeSettings(const EngineSettings& s) noexcept
    {
        amp.setParameters(s.ampAttackMs, s.ampDecayMs, s.ampSustain, s.ampReleaseMs);
        filterEnvelope.setParameters(s.filterAttackMs, s.filterDecayMs, s.filterSustain, s.filterReleaseMs);
        modEnvelope.setParameters(s.modAttackMs, s.modDecayMs, 0.0f, s.modDecayMs);
    }

    double sampleRate = 44100.0;
    UnisonOscillator osc1, osc2;
    Oscillator sub;
    NoiseSource noise;
    MultiFilter filterLeft, filterRight;
    Envelope amp, filterEnvelope, modEnvelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff{1000.0f};
    juce::Random random;
    float currentNote = 60.0f;
    float targetNote = 60.0f;
    float driftSemitones = 0.0f;
};

} // namespace elementary::dsp
