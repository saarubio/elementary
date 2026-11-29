#include "lab/LabScore.h"

#include "ui/Theme.h"

#include <algorithm>

namespace elementary::lab
{
namespace
{

// Full marks at `good` or better, none at `bad` or worse, a straight line between.
float scale(float value, float good, float bad, float maxPoints) noexcept
{
    const float t = (value - good) / (bad - good);
    return maxPoints * (1.0f - juce::jlimit(0.0f, 1.0f, t));
}

const TestResult* findTest(const std::vector<TestResult>& tests, const juce::String& name)
{
    const auto it =
        std::find_if(tests.begin(), tests.end(), [&name](const TestResult& t) { return t.name == name; });
    return it != tests.end() ? &*it : nullptr;
}

juce::String number(float value, int decimals)
{
    // (juce::String(value, 0) prints every digit, so whole numbers are rounded explicitly.)
    return decimals == 0 ? juce::String(juce::roundToInt(value)) : juce::String(value, decimals);
}

void add(Score& score, const juce::String& name, float points, float maxPoints, const juce::String& reason)
{
    ScoreItem item{name, points, maxPoints, {}};
    if (item.lost() >= 0.5f)
        item.reason = reason;
    score.items.push_back(item);
}

void total(Score& score)
{
    float points = 0.0f, maxPoints = 0.0f;
    for (const auto& item : score.items)
    {
        points += item.points;
        maxPoints += item.maxPoints;
    }
    score.valid = maxPoints > 0.0f;
    score.value = score.valid ? 100.0f * points / maxPoints : 0.0f;
}

// True when every note of this patch should start the same way, so different starts are a fault.
// Otherwise the difference is a choice (and is not scored).
juce::String startsAreAChoice(const dsp::EngineSettings& s)
{
    if (!s.osc1.resetPhase || !s.osc2.resetPhase)
        return "free-running phase";
    if (s.osc1.phaseRandom > 0.0005f || s.osc2.phaseRandom > 0.0005f)
        return "random phase";
    if (s.driftCents > 0.5f)
        return "analog drift";
    if (s.noiseLevel > 0.01f)
        return "noise";
    if (s.accent > 0.01f)
        return "accents";
    for (const auto& route : s.routes)
        if (route.isActive() &&
            s.modulators[static_cast<size_t>(route.source - 1)].type == modulation::Type::lfo &&
            !s.modulators[static_cast<size_t>(route.source - 1)].lfo.retrigger)
            return "a bar-locked LFO";
    for (const auto& route : s.routes)
        if (route.isActive() &&
            s.modulators[static_cast<size_t>(route.source - 1)].type == modulation::Type::envelope &&
            modulation::destinationAt(route.destination).speed == modulation::Speed::perChunk)
            return "an envelope on a knob (moves every 5 ms)";
    return {};
}

} // namespace

std::vector<juce::String> Score::topReasons(int count) const
{
    auto sorted = items;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const ScoreItem& a, const ScoreItem& b) { return a.lost() > b.lost(); });
    std::vector<juce::String> reasons;
    for (const auto& item : sorted)
        if (item.reason.isNotEmpty() && static_cast<int>(reasons.size()) < count)
            reasons.push_back(item.reason);
    return reasons;
}

Score healthScore(const LabAnalysis& analysis, const std::vector<TestResult>& tests,
                  const dsp::EngineSettings& settings)
{
    Score score;

    // From the self-tests (rendered privately with this patch).
    if (const auto* t = findTest(tests, "Aliasing"))
        add(score, "Aliasing", scale(t->value, -40.0f, -20.0f, 25.0f), 25.0f,
            "Aliasing " + number(t->value, 0) + " dB (aim -40): harsh, inharmonic top" + ui::separator() +
                "Self-tests");
    const auto* decay = findTest(tests, "Decay timing");
    const auto* release = findTest(tests, "Release timing");
    if (decay != nullptr && release != nullptr)
    {
        const float error = juce::jmax(decay->value, release->value);
        add(score, "Envelope timing", scale(error, 5.0f, 20.0f, 10.0f), 10.0f,
            "Envelope off its knobs by " + number(error, 0) + "%" + ui::separator() + "Self-tests");
    }
    if (const auto* t = findTest(tests, "Zipper"))
        add(score, "Zipper", scale(t->value, 3.0f, 9.0f, 10.0f), 10.0f,
            "Stepping when a knob moves (" + number(t->value, 1) + " dB)" + ui::separator() + "Self-tests");

    // From what is playing now.
    const bool heard = analysis.integratedLufs() > -69.0f;
    if (heard)
    {
        const int clicks = analysis.unexpectedClicks();
        add(score, "Clicks", juce::jmax(0.0f, 15.0f - 5.0f * static_cast<float>(clicks)), 15.0f,
            juce::String(clicks) + " click" + (clicks == 1 ? "" : "s") + " away from note starts" +
                ui::separator() + "Clicks");

        const float side = analysis.lowSideRatio() * 100.0f;
        add(score, "Mono sub", scale(side, 2.0f, 20.0f, 15.0f), 15.0f,
            "Low end " + number(side, 0) + "% stereo: thins out in mono (try Low mono)" + ui::separator() +
                "Phase");

        const float dc = juce::jmax(analysis.dcDb(0), analysis.dcDb(1));
        const float peak = analysis.truePeakDb();
        add(score, "DC and overs", scale(dc, -60.0f, -30.0f, 5.0f) + scale(peak, -1.0f, 1.0f, 5.0f), 10.0f,
            dc > -60.0f ? "DC offset " + number(dc, 0) + " dB" + ui::separator() + "Levels"
                        : "True peak " + number(peak, 1) + " dB: over 0 dBFS" + ui::separator() + "Levels");

        const auto choice = startsAreAChoice(settings);
        if (choice.isEmpty() && analysis.noteStarts().size() >= 3)
        {
            const float difference = analysis.startDifferencePercent();
            add(score, "Note starts", scale(difference, 5.0f, 60.0f, 15.0f), 15.0f,
                "Notes start " + number(difference, 0) + "% differently with nothing to vary them" +
                    ui::separator() + "Note starts");
        }
    }

    total(score);
    if (!score.valid)
        score.status = "Run the self-tests";
    else if (!heard)
        score.status = "Self-tests only: play to check the live sound too";
    return score;
}

Score matchScore(const LabAnalysis& analysis)
{
    Score score;
    const auto& ref = analysis.reference();
    if (!ref.loaded)
    {
        score.status = "Load a reference track";
        return score;
    }
    if (analysis.integratedLufs() <= -69.0f)
    {
        score.status = "Play to compare with " + ref.name;
        return score;
    }

    // Tonal balance: octave by octave, loudness-matched.
    static constexpr const char* bandNames[octaveBands] = {"31 Hz", "63 Hz", "125 Hz", "250 Hz", "500 Hz",
                                                           "1 kHz", "2 kHz", "4 kHz",  "8 kHz",  "16 kHz"};
    const auto diffs = analysis.octaveDifferences();
    float mean = 0.0f;
    size_t worst = 0;
    for (size_t o = 0; o < diffs.size(); ++o)
    {
        mean += std::abs(diffs[o]);
        if (std::abs(diffs[o]) > std::abs(diffs[worst]))
            worst = o;
    }
    mean /= static_cast<float>(diffs.size());
    add(score, "Tone", scale(mean, 0.0f, 8.0f, 45.0f), 45.0f,
        "Tone: " + juce::String(bandNames[worst]) + " is " + number(std::abs(diffs[worst]), 0) + " dB " +
            (diffs[worst] > 0.0f ? "louder" : "quieter") + " than the reference" + ui::separator() +
            "Reference");

    const float crest = analysis.crestDb() - ref.crestDb;
    add(score, "Punch", scale(std::abs(crest), 0.0f, 6.0f, 20.0f), 20.0f,
        "Punch: crest " + number(std::abs(crest), 1) + " dB " + (crest > 0.0f ? "spikier" : "flatter") +
            " than the reference" + ui::separator() + "Levels");

    const float lowSide = (analysis.lowSideRatio() - ref.lowSideRatio) * 100.0f;
    add(score, "Low mono", scale(std::abs(lowSide), 0.0f, 15.0f, 15.0f), 15.0f,
        "Low end " + number(std::abs(lowSide), 0) + "% " + (lowSide > 0.0f ? "more" : "less") +
            " stereo than the reference" + ui::separator() + "Phase");

    const float width = analysis.correlation() - ref.correlation;
    add(score, "Width", scale(std::abs(width), 0.0f, 0.5f, 20.0f), 20.0f,
        "Width: correlation " + number(analysis.correlation(), 2) + " vs " + number(ref.correlation, 2) +
            " (" + (width < 0.0f ? "wider" : "narrower") + ")" + ui::separator() + "Phase");

    total(score);
    return score;
}

} // namespace elementary::lab
