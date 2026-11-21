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
};

class Voice
{
public:
    static constexpr int maxUnison = 7;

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
        cutoff.reset(sampleRate, 0.02);
        random.setSeed(static_cast<juce::int64>(seed));
        noise.reset(seed * 2654435761u);
    }

    bool isActive() const noexcept { return amp.isActive(); }

    void start(int newNote, float newVelocity, juce::uint32 order, bool glide, const EngineSettings& s)
    {
        const bool wasActive = isActive();
        if (!wasActive)
        {
            // Free-running unison phases: every note starts slightly differently, like analog.
            for (auto& oscillator : osc1)
                oscillator.reset(random.nextDouble());
            osc2.reset(random.nextDouble());
            sub.reset(0.0);
            filterLeft.reset();
            filterRight.reset();
            cutoff.setCurrentAndTargetValue(s.cutoffHz);
        }

        note = newNote;
        keyDown = true;
        sustained = false;
        age = order;
        velocity = newVelocity;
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

        // Unison layout for this chunk.
        const bool supersaw = s.osc1.wave == choices::OscWave::supersaw;
        const int voices = supersaw ? maxUnison : juce::jlimit(1, maxUnison, s.unison);
        std::array<float, maxUnison> ratio{};
        std::array<float, maxUnison> spread{};
        std::array<float, maxUnison> gain{};
        float gainSum = 0.0f;
        for (int k = 0; k < voices; ++k)
        {
            spread[static_cast<size_t>(k)] =
                voices == 1 ? 0.0f : 2.0f * static_cast<float>(k) / (voices - 1) - 1.0f;
            if (supersaw)
            {
                // JP-8000 style: uneven spacing, centre voice slightly louder than the sides.
                static constexpr float offsets[maxUnison] = {-0.11002313f, -0.06288439f, -0.01952356f, 0.0f,
                                                             0.01991221f,  0.06216538f,  0.10745242f};
                ratio[static_cast<size_t>(k)] = 1.0f + offsets[k] * (s.detuneCents / 100.0f) * 0.45f;
                gain[static_cast<size_t>(k)] = k == 3 ? 1.0f : 0.72f;
            }
            else
            {
                ratio[static_cast<size_t>(k)] =
                    std::exp2(spread[static_cast<size_t>(k)] * s.detuneCents / 1200.0f);
                gain[static_cast<size_t>(k)] = 1.0f;
            }
            gainSum += gain[static_cast<size_t>(k)] * gain[static_cast<size_t>(k)];
        }
        const float unisonNorm = 1.0f / std::sqrt(gainSum);

        const float osc1Offset = 12.0f * s.osc1.octave + s.osc1.semitones + s.osc1.fineCents / 100.0f;
        const float osc2Offset = 12.0f * s.osc2.octave + s.osc2.semitones + s.osc2.fineCents / 100.0f;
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
            float pitch = currentNote + context.pitchBendSemitones + mod.pitchSemitones[i];
            float oscMix = mod.oscMix[i];
            float noiseLevel = s.noiseLevel;
            float cutoffOctaves = mod.cutoffOctaves[i];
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

            const float baseHz = 440.0f * std::exp2((pitch - 69.0f) / 12.0f);
            const float osc1Hz = baseHz * std::exp2(osc1Offset / 12.0f);
            const float osc2Hz = baseHz * std::exp2(osc2Offset / 12.0f);
            const float width = juce::jlimit(0.0f, 1.0f, s.width + mod.width[i]);

            float osc1Left = 0.0f;
            float osc1Right = 0.0f;
            for (int k = 0; k < voices; ++k)
            {
                const auto index = static_cast<size_t>(k);
                osc1[index].setIncrement(osc1Hz * ratio[index] * invSampleRate);
                const float sample = osc1[index].next(s.osc1.wave) * gain[index];
                const float pan = spread[index] * width;
                osc1Left += sample * (1.0f - juce::jmax(0.0f, pan));
                osc1Right += sample * (1.0f + juce::jmin(0.0f, pan));
            }
            osc1Left *= unisonNorm;
            osc1Right *= unisonNorm;

            osc2.setIncrement(osc2Hz * invSampleRate);
            sub.setIncrement(osc1Hz * subRatio * invSampleRate);

            const float level1 = juce::jlimit(0.0f, 1.0f, s.osc1.level - oscMix);
            const float level2 = juce::jlimit(0.0f, 1.0f, s.osc2.level + oscMix);
            const float centre = osc2.next(s.osc2.wave) * level2 + sub.next(subShape) * s.subLevel +
                                 noise.next(s.noiseType) * juce::jlimit(0.0f, 1.0f, noiseLevel);

            const float inputLeft = osc1Left * level1 + centre;
            const float inputRight = osc1Right * level1 + centre;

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
    std::array<Oscillator, maxUnison> osc1;
    Oscillator osc2, sub;
    NoiseSource noise;
    MultiFilter filterLeft, filterRight;
    Envelope amp, filterEnvelope, modEnvelope;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff{1000.0f};
    juce::Random random;
    float currentNote = 60.0f;
    float targetNote = 60.0f;
};

} // namespace elementary::dsp
