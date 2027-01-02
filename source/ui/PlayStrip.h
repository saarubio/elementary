#pragma once

#include "core/PatternBank.h"
#include "ui/Controls.h"

#include <array>
#include <functional>
#include <memory>

namespace elementary::ui
{

// rc.11: PLAY / STOP, a triangle or a square.
class TransportButton final : public juce::Button
{
public:
    TransportButton()
        : juce::Button("Play")
    {
    }
    bool playing = false;
    bool pauses = false; // rc.17, Jam: two bars instead of the stop square
    void paintButton(juce::Graphics& g, bool over, bool down) override;
};

// The play strip under both views, in three bays: SEQ A / B / C with an LCD
// preview of the pattern; ARP A / B / C / Plain with Latch and the octave range;
// note Length, Swing and Duck. SEQ and ARP share one Pattern parameter, so only one
// runs; pressing the lit switch again turns the pattern off. Clicking the SEQ display
// opens the pattern editor (v0.12); an edited slot has a small orange corner.
class PlayStrip final : public juce::Component, public juce::TooltipClient
{
public:
    PlayStrip(juce::AudioProcessorValueTreeState& parameters, const patterns::PatternBank& bank);

    std::function<void(int slot)> onEditPattern; // the SEQ display was clicked
    std::function<void(bool play)> onPlayStop;   // rc.11

    void refresh(const Frame& frame);
    void setJamMode(bool on);           // rc.3: PLAY / STOP rest in Jam (untick an element to stop it)
    juce::String getTooltip() override; // names the pattern under the mouse
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

    static constexpr int preferredHeight = 78;

private:
    void paintSwitches(juce::Graphics& g, juce::Rectangle<int> area, int firstPattern, int count) const;
    juce::String patternName(choices::PlayPattern p, bool withDescription) const;
    void paintPreview(juce::Graphics& g, juce::Rectangle<int> area) const;

    juce::RangedAudioParameter& pattern;
    const patterns::PatternBank& bank;
    int bankRevision = -1;
    juce::RangedAudioParameter& octavesParameter;
    std::array<juce::TextButton, 3> octaves;
    ToggleSwitch latch{"Latch"}; // v1.6 (Saar): a switch instead of a button
    juce::AudioProcessorValueTreeState::ButtonAttachment latchAttachment;
    ToggleSwitch rollSwitch{"Roll"}; // rc.7: the three 16ths after each beat rise
    juce::AudioProcessorValueTreeState::ButtonAttachment rollAttachment;
    bool kickShown = false;    // v1.8: Roll's place (Bassline and Acid); the kick is an element now
    TransportButton transport; // rc.11
    std::array<std::unique_ptr<LabelledSlider>, 4> sliders;

    choices::PlayPattern current = choices::PlayPattern::off;
    choices::Element element = choices::Element::bassline;
    choices::Genre genre = choices::Genre::goa;
    int playStep = -1;
    int octaveRange = 1;
    juce::Rectangle<int> seqSwitches, arpSwitches, previewArea, octaveLabel, seqBay, arpBay, grooveBay;
};

} // namespace elementary::ui
