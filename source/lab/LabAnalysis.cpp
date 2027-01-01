#include "lab/LabAnalysis.h"

#include "dsp/Engine.h"
#include "dsp/Envelope.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace elementary::lab
{
namespace
{

constexpr int fftOrder = 12; // 4096 points
constexpr int fftSize = 1 << fftOrder;
constexpr double lowBandHz = 150.0;
constexpr float silenceDb = -96.0f;

float toDb(double power) noexcept
{
    return power > 1.0e-12 ? static_cast<float>(10.0 * std::log10(power)) : silenceDb;
}

double lufsOf(double meanSquare) noexcept
{
    return meanSquare > 1.0e-12 ? -0.691 + 10.0 * std::log10(meanSquare) : -70.0;
}

// ITU-R BS.1770 integrated loudness from 400 ms block mean squares (absolute and relative gates).
float gatedLoudness(const std::vector<double>& blocks) noexcept
{
    double sum = 0.0;
    int count = 0;
    for (const double b : blocks)
        if (lufsOf(b) > -70.0)
        {
            sum += b;
            ++count;
        }
    if (count == 0)
        return -70.0f;
    const double relativeGate = lufsOf(sum / count) - 10.0;
    sum = 0.0;
    count = 0;
    for (const double b : blocks)
        if (lufsOf(b) > relativeGate)
        {
            sum += b;
            ++count;
        }
    return count == 0 ? -70.0f : static_cast<float>(lufsOf(sum / count));
}

// RBJ low-pass.
void designLowPass(auto& f, double hz, double sampleRate)
{
    const double w0 = juce::MathConstants<double>::twoPi * hz / sampleRate;
    const double alpha = std::sin(w0) / (2.0 * 0.7071);
    const double c = std::cos(w0);
    const double a0 = 1.0 + alpha;
    f.b0 = (1.0 - c) / 2.0 / a0;
    f.b1 = (1.0 - c) / a0;
    f.b2 = f.b0;
    f.a1 = -2.0 * c / a0;
    f.a2 = (1.0 - alpha) / a0;
}

// BS.1770 K-weighting: the head's high shelf, then a 38 Hz high-pass.
void designKWeighting(auto& shelf, auto& highPass, double sampleRate)
{
    {
        const double gain = 3.999843853973347, f0 = 1681.974450955533, q = 0.7071752369554196;
        const double k = std::tan(juce::MathConstants<double>::pi * f0 / sampleRate);
        const double vh = std::pow(10.0, gain / 20.0);
        const double vb = std::pow(vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        shelf.b0 = (vh + vb * k / q + k * k) / a0;
        shelf.b1 = 2.0 * (k * k - vh) / a0;
        shelf.b2 = (vh - vb * k / q + k * k) / a0;
        shelf.a1 = 2.0 * (k * k - 1.0) / a0;
        shelf.a2 = (1.0 - k / q + k * k) / a0;
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan(juce::MathConstants<double>::pi * f0 / sampleRate);
        const double a0 = 1.0 + k / q + k * k;
        highPass.b0 = 1.0;
        highPass.b1 = -2.0;
        highPass.b2 = 1.0;
        highPass.a1 = 2.0 * (k * k - 1.0) / a0;
        highPass.a2 = (1.0 - k / q + k * k) / a0;
    }
}

// True peak: 4x oversampling with a 16-tap windowed sinc per in-between point (BS.1770 style).
constexpr int truePeakTaps = 16;
struct TruePeakKernel
{
    std::array<std::array<float, truePeakTaps>, 3> taps{};
    TruePeakKernel()
    {
        for (int p = 0; p < 3; ++p)
        {
            const double t = 0.25 * (p + 1);
            for (int i = 0; i < truePeakTaps; ++i)
            {
                const double x = t - (i - truePeakTaps / 2 + 1); // distance to sample i
                const double sinc = std::abs(x) < 1.0e-9 ? 1.0
                                                         : std::sin(juce::MathConstants<double>::pi * x) /
                                                               (juce::MathConstants<double>::pi * x);
                const double window =
                    0.5 * (1.0 + std::cos(juce::MathConstants<double>::pi * x / (truePeakTaps / 2)));
                taps[static_cast<size_t>(p)][static_cast<size_t>(i)] = static_cast<float>(sinc * window);
            }
        }
    }
};
const TruePeakKernel truePeakKernel;

// A clean test voice: one saw (or sine), filter wide open, nothing else.
dsp::EngineSettings cleanVoice(choices::OscWave wave)
{
    // Build the reference explicitly. Patch vibrato, saturation, splits and
    // moving formants used to appear as false sidebands in the saw test.
    dsp::EngineSettings s;
    s.osc1.wave = wave;
    s.osc1.level = 1.0f;
    s.osc2.level = 0.0f;
    s.subLevel = 0.0f;
    s.noiseLevel = 0.0f;
    s.filterType = choices::FilterType::ladder24;
    s.cutoffHz = 20000.0f;
    s.resonance = 0.0f;
    s.envAmount = 0.0f;
    s.filterDrive = 0.0f;
    s.keyTrack = 0.0f;
    s.accent = 0.0f;
    s.ampAttackMs = 0.0f;
    s.ampDecayMs = 5.0f;
    s.ampSustain = 1.0f;
    s.ampReleaseMs = 5.0f;
    s.modAmount = 0.0f;
    s.voiceMode = choices::VoiceMode::mono;
    s.glideMs = 0.0f;
    s.polyphony = 1;
    for (auto& route : s.routes)
        route.depth = 0.0f;
    s.driveAmount = 0.0f;
    s.mobileAmount = 0.0f;
    s.chorusMix = 0.0f;
    s.delayMix = 0.0f;
    s.reverbMix = 0.0f;
    s.eqLowDb = s.eqMidDb = s.eqHighDb = 0.0f;
    s.gate.on = false;
    s.duckAmount = 0.0f;
    s.play.pattern = choices::PlayPattern::off;
    s.driftCents = 0.0f;
    s.factorTrimDb = 0.0f;
    s.gainDb = 0.0f;
    return s;
}

// Renders a held note into mono samples (the left channel).
std::vector<float> renderNote(const dsp::EngineSettings& s, int note, int samples, double sampleRate,
                              std::function<void(dsp::EngineSettings&, int)> change = {})
{
    dsp::Engine engine;
    engine.prepare(sampleRate);
    auto settings = s;
    juce::AudioBuffer<float> buffer(2, 512);
    std::vector<float> out;
    out.reserve(static_cast<size_t>(samples));
    dsp::Transport transport;
    transport.bpm = 120.0;
    for (int done = 0; done < samples; done += 512)
    {
        juce::MidiBuffer midi;
        if (done == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, note, 1.0f), 0);
        if (change)
            change(settings, done);
        buffer.clear();
        engine.process(buffer, midi, settings, transport);
        transport.ppqAtStart += 512 * transport.bpm / 60.0 / sampleRate;
        for (int i = 0; i < 512 && done + i < samples; ++i)
            out.push_back(buffer.getSample(0, i));
    }
    return out;
}

} // namespace

LabAnalysis::LabAnalysis(LabTap& tapToRead)
    : tap(tapToRead)
    , histLeft(static_cast<size_t>(historySize))
    , histRight(static_cast<size_t>(historySize))
    , histLowLeft(static_cast<size_t>(historySize))
    , histLowRight(static_cast<size_t>(historySize))
{
    live.fill(silenceDb);
    average.fill(silenceDb);
    designFilters();
}

void LabAnalysis::setSampleRate(double newSampleRate)
{
    if (newSampleRate <= 0.0 || std::abs(newSampleRate - sampleRate) < 1.0)
        return;
    sampleRate = newSampleRate;
    designFilters();
    reset();
}

void LabAnalysis::designFilters()
{
    designLowPass(lowLeft, lowBandHz, sampleRate);
    designLowPass(lowRight, lowBandHz, sampleRate);
    designKWeighting(kShelfLeft, kHighLeft, sampleRate);
    designKWeighting(kShelfRight, kHighRight, sampleRate);
    blockLength = juce::jmax(1, static_cast<int>(sampleRate / 10.0));
}

void LabAnalysis::open()
{
    // Whatever waited in the FIFO is old: drop it, then measure from the tap's own numbering.
    tap.pull([](const float*, const float*, int) {}, [](std::int64_t) {});
    total = tap.readPosition();
    markers.clear();
    reset();
}

void LabAnalysis::reset()
{
    averagePower.fill(0.0);
    averageCount = 0;
    average.fill(silenceDb);
    gatingBlocks.clear();
    clicks.clear();
    integrated = -70.0f;
}

void LabAnalysis::update()
{
    total = tap.readPosition(); // stays in step with the note-start numbering
    tap.pull([this](const float* l, const float* r, int num) { consume(l, r, num); },
             [this](std::int64_t marker)
             {
                 markers.push_back(marker);
                 while (markers.size() > 64)
                     markers.pop_front();
             });

    cpu.push_back(tap.cpu());
    cpuPeaks.push_back(tap.takeCpuPeak());
    while (cpu.size() > static_cast<size_t>(cpuHistoryLength))
        cpu.pop_front();
    while (cpuPeaks.size() > static_cast<size_t>(cpuHistoryLength))
        cpuPeaks.pop_front();

    computeSpectrum();
    computePhase();
    computeLoudness();
    computeNoteStarts();
    computeEnvelope();

    const auto tenSeconds = static_cast<std::int64_t>(10.0 * sampleRate);
    while (!clicks.empty() && total - clicks.front().first > tenSeconds)
        clicks.pop_front();
}

float LabAnalysis::historyLeft(std::int64_t index) const noexcept
{
    return histLeft[static_cast<size_t>(index & (historySize - 1))];
}

float LabAnalysis::historyRight(std::int64_t index) const noexcept
{
    return histRight[static_cast<size_t>(index & (historySize - 1))];
}

void LabAnalysis::consume(const float* l, const float* r, int num)
{
    const auto noteStartWindow = static_cast<std::int64_t>(0.005 * sampleRate);
    for (int i = 0; i < num; ++i)
    {
        const auto slot = static_cast<size_t>(total & (historySize - 1));
        histLeft[slot] = l[i];
        histRight[slot] = r[i];
        histLowLeft[slot] = lowLeft.process(l[i]);
        histLowRight[slot] = lowRight.process(r[i]);

        // Loudness: K-weighted energy in 100 ms blocks.
        const float kl = kHighLeft.process(kShelfLeft.process(l[i]));
        const float kr = kHighRight.process(kShelfRight.process(r[i]));
        blockSquare += static_cast<double>(kl) * kl + static_cast<double>(kr) * kr;

        // True peak: the samples and three points between each pair (8 samples behind, for the taps).
        float peak = juce::jmax(std::abs(l[i]), std::abs(r[i]));
        if (total >= truePeakTaps)
            for (int c = 0; c < 2; ++c)
            {
                const auto& h = c == 0 ? histLeft : histRight;
                const auto first = total - truePeakTaps + 1; // the window ends at the current sample
                for (const auto& phase : truePeakKernel.taps)
                {
                    float y = 0.0f;
                    for (int k = 0; k < truePeakTaps; ++k)
                        y += h[static_cast<size_t>((first + k) & (historySize - 1))] *
                             phase[static_cast<size_t>(k)];
                    peak = juce::jmax(peak, std::abs(y));
                }
            }
        if (blockPeaks.empty() || blockCount == 0)
            blockPeaks.push_back(peak);
        else
            blockPeaks.back() = juce::jmax(blockPeaks.back(), peak);
        const float mid = 0.5f * (l[i] + r[i]);
        if (blockCount == 0)
            blockRms.push_back(0.0f);
        blockRms.back() += mid * mid;

        // DC: a one-second average per channel.
        const double dcCoefficient = 1.0 / sampleRate;
        dcState[0] += (l[i] - dcState[0]) * dcCoefficient;
        dcState[1] += (r[i] - dcState[1]) * dcCoefficient;

        // Clicks: a jump in the second difference far above its recent level.
        const float curvature = std::abs(mid - 2.0f * previousMid + previousMid2);
        if (curvature > 0.05f && curvature > 12.0f * clickFloor &&
            (clicks.empty() || total - clicks.back().first > noteStartWindow * 2))
        {
            const bool atStart =
                std::any_of(markers.begin(), markers.end(), [this, noteStartWindow](std::int64_t m)
                            { return total >= m && total - m <= noteStartWindow; });
            clicks.emplace_back(total, atStart);
        }
        clickFloor += 0.0005f * (curvature - clickFloor);
        previousMid2 = previousMid;
        previousMid = mid;

        ++total;
        if (++blockCount >= blockLength)
        {
            blocks.push_back(blockSquare / blockLength);
            blockRms.back() /= static_cast<float>(blockLength);
            blockSquare = 0.0;
            blockCount = 0;
            while (blocks.size() > 300)
                blocks.pop_front();
            while (blockPeaks.size() > 30)
                blockPeaks.pop_front();
            while (blockRms.size() > 30)
                blockRms.pop_front();
            if (blocks.size() >= 4)
                gatingBlocks.push_back(std::accumulate(blocks.end() - 4, blocks.end(), 0.0) / 4.0);
        }
    }
}

float LabAnalysis::bandFrequency(int band) noexcept
{
    return 20.0f * std::pow(1000.0f, static_cast<float>(band) / static_cast<float>(displayBands - 1));
}

void LabAnalysis::spectrumOf(const float* samples, int count, std::array<float, displayBands>& bandsDb,
                             double rate)
{
    juce::dsp::FFT fft(fftOrder);
    juce::dsp::WindowingFunction<float> window(static_cast<size_t>(fftSize),
                                               juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> data(static_cast<size_t>(fftSize) * 2, 0.0f);
    std::copy(samples + count - fftSize, samples + count, data.begin());
    window.multiplyWithWindowingTable(data.data(), static_cast<size_t>(fftSize));
    fft.performFrequencyOnlyForwardTransform(data.data(), true);

    // dB so a full-scale sine reads 0 (Hann window: coherent gain 0.5).
    const float scale = 4.0f / static_cast<float>(fftSize);
    const double binHz = rate / fftSize;
    for (int band = 0; band < displayBands; ++band)
    {
        const double lo = band == 0 ? 20.0 : std::sqrt(bandFrequency(band - 1) * bandFrequency(band));
        const double hi =
            band == displayBands - 1 ? 20000.0 : std::sqrt(bandFrequency(band) * bandFrequency(band + 1));
        int first = static_cast<int>(std::ceil(lo / binHz));
        int last = static_cast<int>(std::floor(hi / binHz));
        if (last < first) // narrower than one bin: the nearest bin
            first = last = juce::roundToInt(bandFrequency(band) / binHz);
        first = juce::jlimit(1, fftSize / 2 - 1, first);
        last = juce::jlimit(first, fftSize / 2 - 1, last);
        float magnitude = 0.0f;
        for (int bin = first; bin <= last; ++bin)
            magnitude = juce::jmax(magnitude, data[static_cast<size_t>(bin)]);
        bandsDb[static_cast<size_t>(band)] = juce::Decibels::gainToDecibels(magnitude * scale, silenceDb);
    }
}

void LabAnalysis::computeSpectrum()
{
    if (total < fftSize)
        return;
    std::vector<float> mid(static_cast<size_t>(fftSize));
    double energy = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        mid[static_cast<size_t>(i)] = historyMid(total - fftSize + i);
        energy += mid[static_cast<size_t>(i)] * mid[static_cast<size_t>(i)];
    }
    std::array<float, displayBands> now{};
    spectrumOf(mid.data(), fftSize, now, sampleRate);

    const bool sounding = toDb(energy / fftSize) > -70.0f;
    for (size_t k = 0; k < now.size(); ++k)
    {
        live[k] = juce::jmax(now[k], live[k] - 1.5f); // falls slowly, like a hardware analyser
        if (sounding)
            averagePower[k] += std::pow(10.0, now[k] / 10.0);
    }
    if (sounding)
        ++averageCount;
    if (averageCount > 0)
        for (size_t k = 0; k < average.size(); ++k)
            average[k] = toDb(averagePower[k] / averageCount);
}

void LabAnalysis::computePhase()
{
    const int points = static_cast<int>(std::min<std::int64_t>(1024, total));
    scope.resize(static_cast<size_t>(points));
    for (int i = 0; i < points; ++i)
    {
        const float l = historyLeft(total - points + i);
        const float r = historyRight(total - points + i);
        scope[static_cast<size_t>(i)] = {(l - r) * 0.70710678f, (l + r) * 0.70710678f};
    }

    auto correlate =
        [this](const std::vector<float>& left, const std::vector<float>& right, int count, float& side)
    {
        double lr = 0.0, ll = 0.0, rr = 0.0, midEnergy = 0.0, sideEnergy = 0.0;
        for (int i = 0; i < count; ++i)
        {
            const auto slot = static_cast<size_t>((total - count + i) & (historySize - 1));
            const double l = left[slot], r = right[slot];
            lr += l * r;
            ll += l * l;
            rr += r * r;
            midEnergy += (l + r) * (l + r);
            sideEnergy += (l - r) * (l - r);
        }
        // Side's share of the energy: 0 = mono, 1 = fully out of phase.
        side = midEnergy + sideEnergy > 1.0e-9 ? static_cast<float>(sideEnergy / (midEnergy + sideEnergy))
                                               : 0.0f;
        return ll * rr > 1.0e-12 ? static_cast<float>(lr / std::sqrt(ll * rr)) : 1.0f;
    };
    float unused = 0.0f;
    const int window = static_cast<int>(std::min<std::int64_t>(4096, total));
    if (window > 0)
        correlationValue = correlate(histLeft, histRight, window, unused);
    const int lowWindow =
        static_cast<int>(std::min<std::int64_t>(static_cast<std::int64_t>(0.5 * sampleRate), total));
    if (lowWindow > 0)
        lowCorrelationValue = correlate(histLowLeft, histLowRight, lowWindow, lowSide);
}

void LabAnalysis::computeLoudness()
{
    auto meanOfLast = [this](size_t count)
    {
        count = juce::jmin(count, blocks.size());
        return count == 0
                   ? 0.0
                   : std::accumulate(blocks.end() - static_cast<long>(count), blocks.end(), 0.0) / count;
    };
    momentary = static_cast<float>(lufsOf(meanOfLast(4)));
    shortTerm = static_cast<float>(lufsOf(meanOfLast(30)));
    integrated = gatedLoudness(gatingBlocks);

    float peak = 0.0f;
    for (const float p : blockPeaks)
        peak = juce::jmax(peak, p);
    truePeak = juce::Decibels::gainToDecibels(peak, silenceDb);
    const double meanSquare =
        blockRms.empty() ? 0.0 : std::accumulate(blockRms.begin(), blockRms.end(), 0.0) / blockRms.size();
    crest =
        meanSquare > 1.0e-12 && peak > 0.0f ? juce::Decibels::gainToDecibels(peak) - toDb(meanSquare) : 0.0f;
    for (int c = 0; c < 2; ++c)
        dc[static_cast<size_t>(c)] = juce::Decibels::gainToDecibels(
            static_cast<float>(std::abs(dcState[static_cast<size_t>(c)])), silenceDb);
}

void LabAnalysis::computeNoteStarts()
{
    const auto length = static_cast<std::int64_t>(0.030 * sampleRate);
    starts.clear();
    for (auto it = markers.rbegin(); it != markers.rend() && starts.size() < 6; ++it)
    {
        const auto m = *it;
        if (m + length > total || !inHistory(m))
            continue;
        std::vector<float> wave(static_cast<size_t>(length));
        for (std::int64_t i = 0; i < length; ++i)
            wave[static_cast<size_t>(i)] = historyMid(m + i);
        starts.push_back(std::move(wave));
    }

    // How much each earlier start's shape differs from the newest one. Each start is scaled to the
    // same loudness first, so this measures phase and waveform, not level (100% = unrelated).
    for (auto& wave : starts)
    {
        double energy = 0.0;
        for (const float x : wave)
            energy += x * x;
        const auto gain = energy > 1.0e-12 ? static_cast<float>(1.0 / std::sqrt(energy / wave.size())) : 0.0f;
        for (auto& x : wave)
            x *= gain;
    }
    startDifference = 0.0f;
    if (starts.size() >= 2)
    {
        float sum = 0.0f;
        for (size_t k = 1; k < starts.size(); ++k)
        {
            double diff = 0.0;
            for (size_t i = 0; i < starts[k].size(); ++i)
                diff += (starts[k][i] - starts.front()[i]) * (starts[k][i] - starts.front()[i]);
            sum += static_cast<float>(std::sqrt(diff / starts[k].size()) / std::sqrt(2.0));
        }
        startDifference = 100.0f * sum / static_cast<float>(starts.size() - 1);
    }
}

void LabAnalysis::computeEnvelope()
{
    const auto step = static_cast<std::int64_t>(traceStepMs * 0.001 * sampleRate);
    if (markers.empty() || step <= 0)
        return;
    const auto m = markers.back();
    if (total - m < step * 25 || !inHistory(m))
        return;
    const auto end = juce::jmin(total, m + static_cast<std::int64_t>(1.5 * sampleRate));

    // The level per 2 ms step is the highest peak over the last 24 ms: it rises at once, and even a
    // 40 Hz bass gives a steady line (a window shorter than one cycle would ripple).
    std::vector<float> stepPeaks;
    for (auto start = m; start + step <= end; start += step)
    {
        float peak = 0.0f;
        for (auto i = start; i < start + step; ++i)
            peak = juce::jmax(peak, std::abs(historyMid(i)));
        stepPeaks.push_back(peak);
    }
    constexpr size_t holdSteps = 12; // 24 ms
    trace.clear();
    for (size_t k = 0; k < stepPeaks.size(); ++k)
    {
        const size_t from = k >= holdSteps ? k - holdSteps : 0;
        const float held = *std::max_element(stepPeaks.begin() + static_cast<long>(from),
                                             stepPeaks.begin() + static_cast<long>(k) + 1);
        trace.push_back(juce::Decibels::gainToDecibels(held, silenceDb));
    }
    if (trace.empty())
        return;

    // Attack: until the level is within 1 dB of its peak.
    const auto peakAt = std::max_element(trace.begin(), trace.end());
    const auto reached =
        std::find_if(trace.begin(), trace.end(), [peak = *peakAt](float v) { return v >= peak - 1.0f; });
    attackMs = static_cast<float>(std::distance(trace.begin(), reached)) * traceStepMs;
    decayMs = 0.0f;
    if (trace.size() >= 40)
    {
        std::vector<float> tail(trace.end() - static_cast<long>(trace.size() / 5), trace.end());
        std::nth_element(tail.begin(), tail.begin() + static_cast<long>(tail.size() / 2), tail.end());
        const float settled = tail[tail.size() / 2];
        if (*peakAt - settled > 3.0f)
            for (auto it = peakAt; it != trace.end(); ++it)
                if (*it <= settled + 1.0f)
                {
                    // The 24 ms hold shows a falling level that late: take it off.
                    decayMs =
                        juce::jmax(0.0f, static_cast<float>(std::distance(peakAt, it)) * traceStepMs - 24.0f);
                    break;
                }
    }
}

std::vector<LabAnalysis::Click> LabAnalysis::recentClicks() const
{
    std::vector<Click> result;
    for (const auto& [index, atStart] : clicks)
        result.push_back({static_cast<float>(static_cast<double>(total - index) / sampleRate), atStart});
    return result;
}

int LabAnalysis::unexpectedClicks() const
{
    return static_cast<int>(
        std::count_if(clicks.begin(), clicks.end(), [](const auto& c) { return !c.second; }));
}

std::array<float, octaveBands> LabAnalysis::toOctaves(const std::array<float, displayBands>& bandsDb)
{
    std::array<float, octaveBands> result{};
    for (int o = 0; o < octaveBands; ++o)
    {
        const float centre = 31.25f * std::pow(2.0f, static_cast<float>(o));
        double power = 0.0;
        int count = 0;
        for (int b = 0; b < displayBands; ++b)
        {
            const float f = bandFrequency(b);
            if (f >= centre / 1.41421356f && f < centre * 1.41421356f)
            {
                power += std::pow(10.0, bandsDb[static_cast<size_t>(b)] / 10.0);
                ++count;
            }
        }
        result[static_cast<size_t>(o)] = count > 0 ? toDb(power / count) : silenceDb;
    }
    return result;
}

std::array<float, octaveBands> LabAnalysis::octaveDifferences() const
{
    std::array<float, octaveBands> diff{};
    if (!ref.loaded || integrated <= -69.0f)
        return diff;
    const auto ours = toOctaves(average);
    for (size_t o = 0; o < diff.size(); ++o)
        diff[o] = (ours[o] - integrated) - (ref.octaveDb[o] - ref.lufs);
    return diff;
}

bool LabAnalysis::loadReference(const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr)
        return false;

    const double rate = reader->sampleRate;
    const auto frames = static_cast<int>(
        std::min<juce::int64>(reader->lengthInSamples, static_cast<juce::int64>(rate * 60.0)));
    if (frames < fftSize)
        return false;
    juce::AudioBuffer<float> buffer(2, frames);
    reader->read(&buffer, 0, frames, 0, true, true);
    const float* l = buffer.getReadPointer(0);
    const float* r = buffer.getReadPointer(reader->numChannels > 1 ? 1 : 0);

    Reference result;
    result.loaded = true;
    result.name = file.getFileNameWithoutExtension();

    // Average spectrum over the whole clip.
    std::vector<float> mid(static_cast<size_t>(frames));
    for (int i = 0; i < frames; ++i)
        mid[static_cast<size_t>(i)] = 0.5f * (l[i] + r[i]);
    std::array<double, displayBands> power{};
    int count = 0;
    for (int end = fftSize; end <= frames; end += fftSize / 2)
    {
        std::array<float, displayBands> now{};
        spectrumOf(mid.data(), end, now, rate);
        for (size_t k = 0; k < now.size(); ++k)
            power[k] += std::pow(10.0, now[k] / 10.0);
        ++count;
    }
    for (size_t k = 0; k < power.size(); ++k)
        result.spectrumDb[k] = toDb(power[k] / count);
    result.octaveDb = toOctaves(result.spectrumDb);

    // Loudness, correlation, low-end mono and crest, measured the same way as live.
    Biquad shelfL, shelfR, highL, highR, lowL, lowR;
    designKWeighting(shelfL, highL, rate);
    designKWeighting(shelfR, highR, rate);
    designLowPass(lowL, lowBandHz, rate);
    designLowPass(lowR, lowBandHz, rate);
    const int block = static_cast<int>(rate / 10.0);
    std::vector<double> hundred, gating;
    double square = 0.0, lr = 0.0, ll = 0.0, rr = 0.0, lowLR = 0.0, lowLL = 0.0, lowRR = 0.0, lowMid = 0.0,
           lowSideEnergy = 0.0, midEnergy = 0.0;
    float peak = 0.0f;
    for (int i = 0; i < frames; ++i)
    {
        const float kl = highL.process(shelfL.process(l[i]));
        const float kr = highR.process(shelfR.process(r[i]));
        square += static_cast<double>(kl) * kl + static_cast<double>(kr) * kr;
        if ((i + 1) % block == 0)
        {
            hundred.push_back(square / block);
            square = 0.0;
            if (hundred.size() >= 4)
                gating.push_back(std::accumulate(hundred.end() - 4, hundred.end(), 0.0) / 4.0);
        }
        lr += static_cast<double>(l[i]) * r[i];
        ll += static_cast<double>(l[i]) * l[i];
        rr += static_cast<double>(r[i]) * r[i];
        const double a = lowL.process(l[i]), b = lowR.process(r[i]);
        lowLR += a * b;
        lowLL += a * a;
        lowRR += b * b;
        lowMid += (a + b) * (a + b);
        lowSideEnergy += (a - b) * (a - b);
        midEnergy += 0.25 * (l[i] + r[i]) * (l[i] + r[i]);
        peak = juce::jmax(peak, std::abs(l[i]), std::abs(r[i]));
    }
    result.lufs = gatedLoudness(gating);
    result.correlation = ll * rr > 1.0e-12 ? static_cast<float>(lr / std::sqrt(ll * rr)) : 1.0f;
    result.lowCorrelation =
        lowLL * lowRR > 1.0e-12 ? static_cast<float>(lowLR / std::sqrt(lowLL * lowRR)) : 1.0f;
    result.lowSideRatio = lowMid + lowSideEnergy > 1.0e-12
                              ? static_cast<float>(lowSideEnergy / (lowMid + lowSideEnergy))
                              : 0.0f;
    result.crestDb = midEnergy > 0.0 ? juce::Decibels::gainToDecibels(peak) - toDb(midEnergy / frames) : 0.0f;

    ref = result;
    return true;
}

std::vector<TestResult> LabAnalysis::runSelfTests(const dsp::EngineSettings& current) const
{
    constexpr double rate = 48000.0;
    std::vector<TestResult> results;

    // 1. Aliasing: a saw at 2.6 kHz, filter open. Energy that is not a harmonic is aliasing.
    {
        const int note = 100;
        const double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0);
        const auto wave = renderNote(cleanVoice(choices::OscWave::saw), note, 40000, rate);
        constexpr int order = 14, size = 1 << order;
        juce::dsp::FFT fft(order);
        juce::dsp::WindowingFunction<float> window(
            static_cast<size_t>(size), juce::dsp::WindowingFunction<float>::blackmanHarris, false);
        std::vector<float> data(size * 2, 0.0f);
        std::copy(wave.end() - size, wave.end(), data.begin());
        window.multiplyWithWindowingTable(data.data(), static_cast<size_t>(size));
        fft.performFrequencyOnlyForwardTransform(data.data(), true);
        double harmonic = 0.0, all = 0.0;
        std::vector<bool> isHarmonic(size / 2, false);
        for (int k = 1; k * f0 < rate / 2.0; ++k)
        {
            const int centre = juce::roundToInt(k * f0 / rate * size);
            for (int b = centre - 6; b <= centre + 6; ++b)
                if (b > 0 && b < size / 2)
                    isHarmonic[static_cast<size_t>(b)] = true;
        }
        for (int b = 8; b < size / 2; ++b)
        {
            const double p = static_cast<double>(data[static_cast<size_t>(b)]) * data[static_cast<size_t>(b)];
            all += p;
            if (isHarmonic[static_cast<size_t>(b)])
                harmonic += p;
        }
        results.push_back({"Aliasing", "dB", "Saw at 2.6 kHz: energy between the harmonics",
                           toDb((all - harmonic) / juce::jmax(harmonic, 1.0e-12)), -40.0f, true});
    }

    // 2 and 3. Envelope timing: a stage should reach its target at the time on the knob.
    {
        dsp::Envelope envelope;
        envelope.setSampleRate(rate);
        envelope.setParameters(0.0f, 200.0f, 0.2f, 300.0f);
        envelope.noteOn();
        int samples = 0;
        envelope.next(); // the attack's single sample
        while (envelope.next() > 0.2f + 1.0e-4f && samples < 480000)
            ++samples;
        const auto decay = static_cast<float>(samples / rate * 1000.0);
        envelope.noteOff();
        samples = 0;
        while (envelope.isActive() && samples < 480000)
        {
            envelope.next();
            ++samples;
        }
        const auto release = static_cast<float>(samples / rate * 1000.0);
        results.push_back({"Decay timing", "%", "Decay 200 ms: measured " + juce::String(decay, 1) + " ms",
                           std::abs(decay - 200.0f) / 2.0f, 5.0f, true});
        results.push_back({"Release timing", "%",
                           "Release 300 ms: measured " + juce::String(release, 1) + " ms",
                           std::abs(release - 300.0f) / 3.0f, 5.0f, true});
    }

    // 4. Zipper: jump the master gain by 24 dB mid-note; the change must glide, not step.
    {
        const auto clean = cleanVoice(choices::OscWave::sine);
        const auto wave = renderNote(clean, 69, 24000, rate, [](dsp::EngineSettings& s, int done)
                                     { s.gainDb = done >= 14336 ? -24.0f : 0.0f; });
        auto worst = [&wave](size_t from, size_t to)
        {
            float w = 0.0f;
            for (size_t i = from + 2; i < to; ++i)
                w = juce::jmax(w, std::abs(wave[i] - 2.0f * wave[i - 1] + wave[i - 2]));
            return w;
        };
        const float before = worst(9000, 14336);
        const float after = worst(14336, 14336 + 960);
        results.push_back({"Zipper", "dB", "Master gain jumped 24 dB: biggest kink after vs before",
                           juce::Decibels::gainToDecibels(after / juce::jmax(before, 1.0e-9f)), 3.0f, true});
    }

    // 5. DC: the current patch, one held note for a second.
    {
        auto s = current;
        s.play.pattern = choices::PlayPattern::off;
        const auto wave = renderNote(s, 36, 48000, rate);
        const double mean =
            std::accumulate(wave.begin() + 4800, wave.end(), 0.0) / static_cast<double>(wave.size() - 4800);
        results.push_back({"DC offset", "dB", "Current patch, one held note",
                           juce::Decibels::gainToDecibels(static_cast<float>(std::abs(mean)), -120.0f),
                           -60.0f, true});
    }
    return results;
}

} // namespace elementary::lab
