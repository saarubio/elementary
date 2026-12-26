#pragma once

#include "ui/Controls.h"

#include <array>
#include <memory>
#include <vector>

namespace elementary::ui
{

// v1.7: the Kick (Bassline and Acid). Its title is its on/off, as the trance gate's; factory kick
// presets (rc.2); its sound in three rows (rc.3); how the bass makes room for it (rc.4); and one
// beat drawn. While the
// kick plays, the beat is drawn live as the engine plays it (it sweeps left to right like a
// scope); BASS adds the bass over it, with the moments the two cancel shaded red. When nothing
// plays, the hit as the settings make it, with its pitch falling onto the key.
class KickPanel final : public juce::Component
{
public:
    explicit KickPanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int preferredHeight = 342; // rc.4: four rows of controls

private:
    void renderPicture();
    void applyPreset(int index);
    int matchingPreset() const;
    void paintScope(juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintLive(juce::Graphics& g, juce::Rectangle<float> plot) const;
    void paintHit(juce::Graphics& g, juce::Rectangle<float> plot) const;

    juce::AudioProcessorValueTreeState& parameters;
    juce::TextButton onButton{"KICK"};
    juce::AudioProcessorValueTreeState::ButtonAttachment onAttachment;
    juce::ComboBox presets;
    juce::TextButton bassButton{"BASS"};
    juce::TextButton keyButton{"KEY"}; // rc.4: tune the kick to the note the bass plays from
    int playedRoot = -1;
    std::unique_ptr<Menu> tune;
    std::vector<std::unique_ptr<Knob>> knobs;

    dsp::KickSettings shownSettings;
    double shownBpm = 0.0;
    bool on = false;
    std::vector<float> wave, pitch;
    juce::Rectangle<int> scopeArea;
    std::array<juce::Rectangle<int>, 4> rowLabels; // PITCH, AMP, CLICK, BASS

    // The live beat, copied from the engine each frame.
    using Column = std::array<float, dsp::KickScope::columns>;
    Column kickLow{}, kickHigh{}, bassLow{}, bassHigh{}, agreement{};
    float position = -1.0f;
    bool live = false; // a kick has played since the panel opened
};

} // namespace elementary::ui
