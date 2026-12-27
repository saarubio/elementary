#pragma once

#include "core/FactorModel.h"
#include "dsp/EngineSettings.h"
#include "ui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <optional>
#include <vector>

namespace elementary::ui
{

// What every control needs to draw the current frame. Computed once per UI tick
// with the same function the audio thread uses, so the knobs show what is heard.
struct Frame
{
    factors::Inputs inputs;
    factors::Derived derived;
    dsp::EngineSettings effective; // every value as the engine will use it
    std::array<bool, factors::numLinkables> linked{};
    int playStep = -1;                        // pattern step playing now, -1 when idle
    int gateStep = -1;                        // trance gate step playing now, -1 when off
    float filterEnvelopeNow = -1.0f;          // newest note's filter envelope, -1 when nothing sounds (v0.13)
    std::array<float, 4> modulatorNow{};      // each modulator's value now, before depth (v1.1)
    std::array<float, 4> modulatorPhaseNow{}; // each LFO's place in its cycle, 0..1 (v1.1.1)
    double bpm = 120.0;                       // the tempo the engine plays at (v1.1.1)
    const dsp::KickScope* kickScope = nullptr; // v1.7.0-rc.2: the last beat, kick and bass
    int playedRoot = -1;
    bool patternRunning = false; // rc.11: a pattern plays now                       // rc.4: the note the
                                 // pattern plays from, -1 = none yet
};

// Sets a parameter as one complete user gesture (for buttons and step clicks).
inline void setAsGesture(juce::RangedAudioParameter& parameter, float plainValue)
{
    parameter.beginChangeGesture();
    parameter.setValueNotifyingHost(parameter.convertTo0to1(plainValue));
    parameter.endChangeGesture();
}

// Binds a control to one host parameter and, for Factor-driven parameters, to its
// Link switch. Implements the ownership rule:
//  - linked: the control shows the Factor value; the parameter's own value is ignored
//  - taking over (a drag or a tap on the link) is one user gesture that switches the
//    link off and copies the Factor value into the parameter, so nothing jumps
//  - relinking hands the control back to the Factors
// Nothing here ever writes a Factor-derived value while the link is on.
class ParameterBinding
{
public:
    ParameterBinding(juce::AudioProcessorValueTreeState& parameters, const char* parameterId);

    juce::RangedAudioParameter& parameter() const noexcept { return *value; }
    std::optional<factors::Linkable> linkable() const noexcept { return linkableId; }
    std::uint8_t drivers() const noexcept; // Factor bit mask, 0 when not Factor-driven

    bool isLinkable() const noexcept { return link != nullptr; }
    // Linked: the switch is on and the current element's Factors drive this knob (v1.2). The
    // element comes from the last frame this binding saw (every refresh passes one).
    bool isLinked() const noexcept { return link != nullptr && link->get() && drivers() != 0; }
    void follow(const Frame& frame) const noexcept { element = frame.inputs.element; }

    // 0..1 position to show: the Factor value when linked, the parameter otherwise.
    float shownNormalised(const Frame& frame) const noexcept;
    juce::String textFor(float normalised) const { return value->getText(normalised, 16); }

    void beginEdit(const Frame& frame); // takes over a linked control first
    void setNormalised(float normalised);
    void endEdit();

    void takeOver(const Frame& frame);
    void relink();

private:
    juce::RangedAudioParameter* value = nullptr;
    juce::AudioParameterBool* link = nullptr;
    std::optional<factors::Linkable> linkableId;
    mutable choices::Element element = choices::Element::bassline;
};

// The link toggle. Icon look (Shape strip): a round chain button, filled blue when
// linked. Dot look (Synth view): a dot in the driving Factor's colour, hollow when
// the control has been taken over. A click hands the control back or takes it over.
class LinkButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Look
    {
        icon,
        dot
    };

    explicit LinkButton(Look look);

    std::function<void()> onClick;
    void setState(bool isLinked, juce::Colour factorColour);
    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    Look look;
    bool linked = true;
    juce::Colour colour = colours::ink;
};

// A rotary knob with a name and a value. Two looks:
//  - synth: label above, value below, a Factor dot at the top right
//  - shape: a card with category, name, value and "from <Factors>", a link icon
class Knob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Style
    {
        synth,  // label above, value below
        shape,  // Shape strip card
        compact // small knob with its value on the right, for one-line rows
    };

    Knob(juce::AudioProcessorValueTreeState& parameters, const char* parameterId, const juce::String& name,
         Style style = Style::synth, const juce::String& category = {});

    // v1.6: replaces the value's text when it returns something (the Isolator's "Kill").
    std::function<juce::String(float plainValue, const Frame& frame)> textOverride;

    void refresh(const Frame& frame, bool animate);
    ParameterBinding& binding() noexcept { return bindingState; }

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    // A stretch of the knob's travel that something moves it over (v0.11): the filter
    // envelope's sweep and the LFOs' swing on the Cutoff knob. 0..1 along the travel.
    struct ModArc
    {
        float from = 0.0f, to = 0.0f;
        juce::Colour colour;
        float now = -1.0f; // where the modulator has it now (v0.13), -1 = nothing playing
    };

    static constexpr int synthWidth = 50;
    static constexpr int synthHeight = 66;
    static constexpr int synthKnobSize = 38;

private:
    void toggleLink();
    juce::String driverNames(const Frame& frame) const;

    ParameterBinding bindingState;
    juce::String name, category, caption;
    Style style;
    juce::Slider slider{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox};
    std::unique_ptr<LinkButton> linkButton;
    const Frame* lastFrame = nullptr;
    juce::String shownText;
    float shown = 0.0f;
    float lastParameterValue = -1.0f;
    juce::uint32 automatedUntilMs = 0;
    bool editing = false;
    bool updating = false;
    std::vector<ModArc> arcs;
    // The live dots, one per arc: a gliding position and a fade (v0.13).
    struct Dot
    {
        float position = 0.0f, alpha = 0.0f;
    };
    std::vector<Dot> dots;
    void updateArcs(const Frame& frame);
};

// A menu with a small label underneath. Linkable menus (voice mode) are disabled
// while linked and show the Factor's choice; the dot relinks or takes over.
class Menu final : public juce::Component
{
public:
    Menu(juce::AudioProcessorValueTreeState& parameters, const char* parameterId, const juce::String& name,
         bool showLabel = true);

    void refresh(const Frame& frame);
    void paint(juce::Graphics& g) override;
    void resized() override;

    static constexpr int synthHeight = 64;

private:
    void toggleLink();

    ParameterBinding bindingState;
    juce::String name;
    bool showLabel;
    juce::ComboBox box;
    std::unique_ptr<LinkButton> linkButton;
    const Frame* lastFrame = nullptr;
    bool updating = false;
};

// A horizontal slider with its name and value above it, attached to a parameter.
class LabelledSlider final : public juce::Component, public juce::SettableTooltipClient
{
public:
    // showParameterText: the value as the parameter prints it ("+12.0 ms") instead of 0..100.
    LabelledSlider(juce::AudioProcessorValueTreeState& parameters, const char* parameterId,
                   const juce::String& name, bool showParameterText = false);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(); // repaints the value when it changed
    // v1.6: the travel a modulator sweeps (0..1 of the slider), drawn under it; low > high: none.
    void setModulation(float low, float high);

private:
    juce::String name, shownText;
    float modLow = 1.0f, modHigh = 0.0f;
    juce::RangedAudioParameter& parameter;
    bool parameterText = false;
    juce::Slider slider{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// v1.6 (Saar): an on/off switch, its name above a sliding pill (Latch on the play strip).
class ToggleSwitch final : public juce::Button
{
public:
    explicit ToggleSwitch(const juce::String& name);

protected:
    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;
};

} // namespace elementary::ui
