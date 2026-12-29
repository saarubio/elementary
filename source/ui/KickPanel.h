#pragma once

#include "ui/Controls.h"

#include <array>
#include <memory>
#include <vector>

namespace elementary::ui
{

// v1.8: the Kick element's page, in its red. Its title; its presets (the factory kicks, then
// yours); what plays it (every beat, or MIDI notes); its sound in three rows; and one beat drawn,
// live as it plays (sweeping left to right like a scope) or, when nothing plays, the hit as the
// settings make it, its pitch falling onto the key.
class KickPanel final : public juce::Component
{
public:
    explicit KickPanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int preferredHeight = 420; // v1.8: the Kick page (it grows to fill)

private:
    void renderPicture();
    void applyPreset(int index);
    int matchingPreset() const; // rc.11: the menu id of the kick the knobs match (0 = custom)
    // rc.11, your own kicks (Saar): saved in ~/Music/Elementary/Kicks, one file each, the same
    // fourteen sound values as the factory kicks (Tune and Level stay yours).
    struct UserKick
    {
        juce::String name;
        juce::File file;
        std::array<float, 14> values{};
    };
    static juce::File kicksFolder();
    void loadUserKicks();
    void rebuildMenu();
    void applyValues(const float* values);
    void openNaming();
    void closeNaming(bool save);
    void deleteUserKick(int index);
    void paintScope(juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintLive(juce::Graphics& g, juce::Rectangle<float> plot) const;
    void paintHit(juce::Graphics& g, juce::Rectangle<float> plot) const;

    juce::AudioProcessorValueTreeState& parameters;
    juce::ComboBox presets;
    std::vector<UserKick> userKicks;
    juce::TextEditor nameBox;
    juce::TextButton saveButton{"SAVE"}, cancelButton{"CANCEL"};
    bool naming = false;
    int menuFor = -1;                   // the kick the menu was built for (its Delete item)
    std::unique_ptr<Menu> tune, source; // v1.8: source = Beat or MIDI
    juce::Rectangle<int> titleArea, sourceLabel;
    std::vector<std::unique_ptr<Knob>> knobs;

    dsp::KickSettings shownSettings;
    double shownBpm = 0.0;
    bool on = false;
    std::vector<float> wave, pitch;
    juce::Rectangle<int> scopeArea;
    std::array<juce::Rectangle<int>, 3> rowLabels; // PITCH, AMP, CLICK

    // The live beat, copied from the engine each frame.
    using Column = std::array<float, dsp::KickScope::columns>;
    Column kickLow{}, kickHigh{}, bassLow{}, bassHigh{}, agreement{};
    float position = -1.0f;
    bool live = false; // a kick has played since the panel opened
};

// v1.8, Bassline and Acid: the bass's lows dip on every beat (Cubase's, or the pattern's), shaped
// like a kick Length ms long, so the bass makes room for a kick on another track without a
// sidechain. Duck, Split, Gap, Length, and the dip drawn over one beat. In the kick's red.
class DuckPanel final : public juce::Component
{
public:
    explicit DuckPanel(juce::AudioProcessorValueTreeState& parameters);

    void refresh(const Frame& frame, bool animate);
    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int preferredHeight = 112;

private:
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<int> titleArea, pictureArea;
    dsp::KickSettings dip;
    double bpm = 145.0;
};

} // namespace elementary::ui
