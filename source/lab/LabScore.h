#pragma once

#include "lab/LabAnalysis.h"

#include <vector>

// The Lab's bottom line (Elementary Dev only): two scores out of 100, each with the
// reasons it is not 100.
//
// Health asks "is anything broken?": aliasing, clicks, a stereo sub, envelope timing,
// zipper noise, DC and overs. It does not judge taste: a fuzzy, squeaky patch can score
// 100. Things that are a choice (free-running phases) are left out, not marked down.
//
// Match asks "how close is this to the reference track?": tonal balance, punch, low-end
// mono and width. Loudness is not scored: one synth is never as loud as a mastered mix.

namespace elementary::lab
{

struct ScoreItem
{
    juce::String name;
    float points = 0.0f, maxPoints = 0.0f;
    juce::String reason; // why points were lost, and where to look; empty when full marks
    float lost() const noexcept { return maxPoints - points; }
};

struct Score
{
    bool valid = false;  // enough was measured to say anything
    juce::String status; // why there is no score yet, when not valid
    float value = 0.0f;  // 0..100
    std::vector<ScoreItem> items;

    // The reasons that cost the most points, biggest first.
    std::vector<juce::String> topReasons(int count) const;
};

Score healthScore(const LabAnalysis& analysis, const std::vector<TestResult>& tests,
                  const dsp::EngineSettings& settings);
Score matchScore(const LabAnalysis& analysis);

} // namespace elementary::lab
