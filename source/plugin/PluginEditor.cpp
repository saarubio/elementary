#include "plugin/PluginEditor.h"

#include "core/ParameterIds.h"

namespace elementary
{
namespace colours
{

const juce::Colour background{0xffffffff};
const juce::Colour title{0xff1d5fd1};
const juce::Colour text{0xff15161a};
const juce::Colour quiet{0xff5a5f6b};
const juce::Colour track{0xffe4e9f2};
const juce::Colour devBadge{0xfff6ad73};

} // namespace colours

PluginEditor::PluginEditor(PluginProcessor& processorToEdit)
    : juce::AudioProcessorEditor(processorToEdit)
    , processor(processorToEdit)
    , keyboard(processorToEdit.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    lookAndFeel.setColour(juce::Slider::rotarySliderFillColourId, colours::title);
    lookAndFeel.setColour(juce::Slider::rotarySliderOutlineColourId, colours::track);
    lookAndFeel.setColour(juce::Slider::thumbColourId, colours::text);
    lookAndFeel.setColour(juce::Slider::textBoxTextColourId, colours::text);
    lookAndFeel.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lookAndFeel.setColour(juce::Label::textColourId, colours::quiet);
    setLookAndFeel(&lookAndFeel);

    addKnob(ids::masterGain, "Gain");
    addKnob(ids::shapeCutoff, "Cutoff");
    addKnob(ids::shapeResonance, "Resonance");
    addKnob(ids::shapeAttack, "Attack");
    addKnob(ids::shapeDecay, "Decay");
    addKnob(ids::shapeSustain, "Sustain");
    addKnob(ids::shapeRelease, "Release");

    keyboard.setAvailableRange(24, 96);
    keyboard.setKeyPressBaseOctave(4);
    addAndMakeVisible(keyboard);

    setSize(820, 330);
}

PluginEditor::~PluginEditor()
{
    setLookAndFeel(nullptr);
}

void PluginEditor::addKnob(const char* parameterId, const juce::String& labelText)
{
    auto knob = std::make_unique<Knob>();

    knob->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, true, 80, 18);
    knob->label.setText(labelText, juce::dontSendNotification);
    knob->label.setJustificationType(juce::Justification::centred);

    // The attachment sends begin/end gestures, so Touch and Latch automation work in Cubase.
    knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getParameters(), parameterId, knob->slider);

    if (auto* parameter = processor.getParameters().getParameter(parameterId))
        knob->slider.setDoubleClickReturnValue(true,
                                               parameter->convertFrom0to1(parameter->getDefaultValue()));

    addAndMakeVisible(knob->slider);
    addAndMakeVisible(knob->label);
    knobs.push_back(std::move(knob));
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::background);

    g.setColour(colours::title);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("ELEMENTARY", 20, 14, 220, 30, juce::Justification::centredLeft);

    g.setColour(colours::quiet);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("v" + juce::String(JucePlugin_VersionString) + "  ·  foundation build", 200, 14, 300, 30,
               juce::Justification::centredLeft);

    if (PluginProcessor::isDevBuild)
    {
        const auto badge =
            juce::Rectangle<float>(static_cast<float>(getWidth()) - 76.0f, 18.0f, 56.0f, 22.0f);
        g.setColour(colours::devBadge);
        g.fillRoundedRectangle(badge, 11.0f);
        g.setColour(colours::text);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText("DEV", badge, juce::Justification::centred);
    }
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(40);

    keyboard.setBounds(area.removeFromBottom(90));
    area.removeFromBottom(14);

    const int width = area.getWidth() / static_cast<int>(knobs.size());
    for (auto& knob : knobs)
    {
        auto cell = area.removeFromLeft(width).reduced(4, 0);
        knob->label.setBounds(cell.removeFromTop(18));
        knob->slider.setBounds(cell);
    }
}

} // namespace elementary
