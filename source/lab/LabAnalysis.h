#pragma once

#include "dsp/EngineSettings.h"
#include "lab/LabTap.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_graphics/juce_graphics.h>

#include <array>
#include <deque>
#include <vector>

// The Lab's measurements (Elementary Dev only). Everything runs on the message thread,
// from the samples the LabTap hands over; the audio thread only copies.

namespace elementary::lab
{

inline constexpr int displayBands = 160;     // spectrum points, log-spaced 20 Hz to 20 kHz
inline constexpr int octaveBands = 10;       // 31.5 Hz to 16 kHz, for the reference comparison
inline constexpr int cpuHistoryLength = 300; // 10 s at 30 updates a second

struct Reference
{
    bool loaded = false;
    juce::String name;
    std::array<float, displayBands> spectrumDb{};
    std::array<float, octaveBands> octaveDb{};
    float lufs = -70.0f, correlation = 1.0f, lowCorrelation = 1.0f, lowSideRatio = 0.0f, crestDb = 0.0f;
};

struct TestResult
{
    juce::String name, unit, detail;
    float value = 0.0f, limit = 0.0f;
    bool lowerIsBetter = true;
    bool passed() const noexcept { return lowerIsBetter ? value <= limit : value >= limit; }
};

class LabAnalysis
{
public:
    explicit LabAnalysis(LabTap& tapToRead);

    void setSampleRate(double newSampleRate);
    void open();   // drains old samples and starts measuring
    void reset();  // clears averages, the click list and integrated loudness
    void update(); // pull new samples and recompute (about 30 times a second)

    // Spectrum, dB per display band: live, long-term average since reset, the reference.
    const std::array<float, displayBands>& liveSpectrum() const noexcept { return live; }
    const std::array<float, displayBands>& averageSpectrum() const noexcept { return average; }
    static float bandFrequency(int band) noexcept;

    // Phase and stereo
    const std::vector<juce::Point<float>>& scopePoints() const noexcept { return scope; } // (side, mid)
    float correlation() const noexcept { return correlationValue; }
    float lowCorrelation() const noexcept { return lowCorrelationValue; }
    float lowSideRatio() const noexcept { return lowSide; } // side energy / mid energy below 150 Hz

    // Levels
    float momentaryLufs() const noexcept { return momentary; }
    float shortTermLufs() const noexcept { return shortTerm; }
    float integratedLufs() const noexcept { return integrated; }
    float truePeakDb() const noexcept { return truePeak; }
    float dcDb(int channel) const noexcept { return dc[static_cast<size_t>(channel)]; }
    float crestDb() const noexcept { return crest; }

    // Note starts: the last few attacks (30 ms each, each scaled to the same loudness) and
    // how alike their shapes are (0% = identical, 100% = unrelated).
    const std::vector<std::vector<float>>& noteStarts() const noexcept { return starts; }
    float startDifferencePercent() const noexcept { return startDifference; }

    // The newest note's level over time (dB per 2 ms) and what was measured from it.
    const std::vector<float>& envelopeTrace() const noexcept { return trace; }
    static constexpr float traceStepMs = 2.0f;
    float measuredAttackMs() const noexcept { return attackMs; }
    float measuredDecayMs() const noexcept { return decayMs; }

    // Clicks in the last 10 s: seconds ago, and whether it was at a note start (expected).
    struct Click
    {
        float secondsAgo;
        bool atNoteStart;
    };
    std::vector<Click> recentClicks() const;
    int unexpectedClicks() const;

    // CPU, fraction of real time per update.
    const std::deque<float>& cpuHistory() const noexcept { return cpu; }
    const std::deque<float>& cpuPeakHistory() const noexcept { return cpuPeaks; }

    // Reference track
    bool loadReference(const juce::File& file);
    const Reference& reference() const noexcept { return ref; }
    std::array<float, octaveBands> octaveDifferences() const; // ours minus reference, loudness-matched

    // Self-tests run on a private engine with the current settings.
    std::vector<TestResult> runSelfTests(const dsp::EngineSettings& settings) const;

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float process(float x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return static_cast<float>(y);
        }
        void clear() noexcept { z1 = z2 = 0; }
    };

    void consume(const float* l, const float* r, int num);
    void computeSpectrum();
    void computePhase();
    void computeLoudness();
    void computeNoteStarts();
    void computeEnvelope();
    float historyLeft(std::int64_t index) const noexcept;
    float historyRight(std::int64_t index) const noexcept;
    float historyMid(std::int64_t index) const noexcept
    {
        return 0.5f * (historyLeft(index) + historyRight(index));
    }
    bool inHistory(std::int64_t index) const noexcept
    {
        return index < total && total - index <= historySize;
    }
    void designFilters();

    static void spectrumOf(const float* samples, int count, std::array<float, displayBands>& bandsDb,
                           double sampleRate);
    static std::array<float, octaveBands> toOctaves(const std::array<float, displayBands>& bandsDb);

    LabTap& tap;
    double sampleRate = 48000.0;

    static constexpr int historySize = 1 << 18; // ~5.5 s
    std::vector<float> histLeft, histRight, histLowLeft, histLowRight;
    std::int64_t total = 0; // frames pulled since the tap was created
    std::deque<std::int64_t> markers;

    Biquad lowLeft, lowRight, kShelfLeft, kShelfRight, kHighLeft, kHighRight;
    double blockSquare = 0.0;
    int blockCount = 0, blockLength = 4800;
    std::deque<double> blocks;        // mean square per 100 ms
    std::vector<double> gatingBlocks; // 400 ms loudness since reset, for integrated
    std::deque<float> blockPeaks, blockRms;
    std::array<double, 2> dcState{};
    float previousMid = 0.0f, previousMid2 = 0.0f, clickFloor = 0.001f;
    std::deque<std::pair<std::int64_t, bool>> clicks;

    std::array<float, displayBands> live{}, average{};
    std::array<double, displayBands> averagePower{};
    int averageCount = 0;
    std::vector<juce::Point<float>> scope;
    float correlationValue = 1.0f, lowCorrelationValue = 1.0f, lowSide = 0.0f;
    float momentary = -70.0f, shortTerm = -70.0f, integrated = -70.0f, truePeak = -96.0f, crest = 0.0f;
    std::array<float, 2> dc{-96.0f, -96.0f};
    std::vector<std::vector<float>> starts;
    float startDifference = 0.0f;
    std::vector<float> trace;
    float attackMs = 0.0f, decayMs = 0.0f;
    std::deque<float> cpu, cpuPeaks;
    Reference ref;
};

} // namespace elementary::lab
