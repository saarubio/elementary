#include "plugin/PluginEditor.h"

namespace elementary
{
namespace
{

constexpr int editorWidth = 1200;
constexpr int editorHeight = 900;
constexpr int headerHeight = 52;
constexpr int keyboardHeight = 96;
constexpr int margin = 16;

} // namespace

PluginEditor::PluginEditor(PluginProcessor& processorToEdit)
    : juce::AudioProcessorEditor(processorToEdit)
    , processor(processorToEdit)
    , panel(processorToEdit.getParameters())
    , keyboard(processorToEdit.getKeyboardState())
{
    setLookAndFeel(&theme);

    ui::neverTakeFocus(*this);
    ui::neverTakeFocus(viewport);
    viewport.setViewedComponent(&panel, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);

    keyboard.setAvailableRange(24, 96);
    addAndMakeVisible(keyboard);

    setSize(editorWidth, editorHeight);
    startTimerHz(10);
}

PluginEditor::~PluginEditor()
{
    setLookAndFeel(nullptr);
}

void PluginEditor::timerCallback()
{
    // Standalone app: keep the computer keys playing notes, even after a menu was used.
    // In Cubase we never take focus, so Cubase's own shortcuts keep working.
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone &&
        juce::Process::isForegroundProcess() && isShowing() && !keyboard.hasKeyboardFocus(false))
    {
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        if (focused == nullptr || dynamic_cast<juce::TextEditor*>(focused) == nullptr)
            keyboard.grabKeyboardFocus();
    }

    const auto text = juce::String(juce::roundToInt(processor.getCurrentBpm())) + " BPM";
    if (text != bpmText)
    {
        bpmText = text;
        repaint(0, 0, getWidth(), headerHeight);
    }
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::colours::background);

    auto header = getLocalBounds().removeFromTop(headerHeight).reduced(margin, 0);

    g.setColour(ui::colours::title);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("ELEMENTARY", header.removeFromLeft(170), juce::Justification::centredLeft);

    g.setColour(ui::colours::quiet);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("v" + juce::String(JucePlugin_VersionString) + "  ·  engine build", header.removeFromLeft(260),
               juce::Justification::centredLeft);

    if (PluginProcessor::isDevBuild)
    {
        auto badge = header.removeFromRight(56).withSizeKeepingCentre(56, 22).toFloat();
        g.setColour(ui::colours::devBadge);
        g.fillRoundedRectangle(badge, 11.0f);
        g.setColour(ui::colours::text);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText("DEV", badge, juce::Justification::centred);
        header.removeFromRight(12);
    }

    g.setColour(ui::colours::text);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText(bpmText, header.removeFromRight(120), juce::Justification::centredRight);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop(headerHeight);
    keyboard.setBounds(
        area.removeFromBottom(keyboardHeight).reduced(margin, 0).withTrimmedBottom(margin / 2));
    area.removeFromBottom(margin / 2);

    viewport.setBounds(area.reduced(margin, 0));
    const int panelWidth = viewport.getWidth() - viewport.getScrollBarThickness() - 4;
    panel.setSize(panelWidth, panel.layoutForWidth(panelWidth));
}

} // namespace elementary
