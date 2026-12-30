#include "plugin/PluginEditor.h"

namespace elementary
{
namespace
{

const juce::Identifier scaleProperty{"ui.scale"}; // saved with the project, like the view

} // namespace

PluginEditor::PluginEditor(PluginProcessor& processorToEdit)
    : juce::AudioProcessorEditor(processorToEdit)
    , processor(processorToEdit)
    , panel(processorToEdit)
{
    addAndMakeVisible(panel);

    // Read the saved size first: setting the limits resizes the window to the minimum, and
    // resized() must not save that over the project's size.
    const double saved = processor.getParameters().state.getProperty(scaleProperty, 1.0);
    const double scale = juce::jlimit(minScale, maxScale, saved);

    setResizable(true, true);
    fitPanel(scale);
    panel.onDesignHeightChanged = [this]
    { fitPanel(static_cast<double>(getWidth()) / FrontPanel::designWidth); };
    constructed = true;
}

void PluginEditor::fitPanel(double scale)
{
    // rc.5: the panel is taller in Jam; the window keeps its scale and follows.
    const int w = FrontPanel::designWidth, h = panel.getHeight();
    setResizeLimits(juce::roundToInt(w * minScale), juce::roundToInt(h * minScale),
                    juce::roundToInt(w * maxScale), juce::roundToInt(h * maxScale));
    getConstrainer()->setFixedAspectRatio(static_cast<double>(w) / h);
    setSize(juce::roundToInt(w * scale), juce::roundToInt(h * scale));
}

void PluginEditor::resized()
{
    const double scale = static_cast<double>(getWidth()) / FrontPanel::designWidth;
    panel.setTransform(juce::AffineTransform::scale(static_cast<float>(scale)));
    panel.setBounds(0, 0, FrontPanel::designWidth, panel.getHeight());
    if (constructed)
        processor.getParameters().state.setProperty(scaleProperty, scale, nullptr);
}

} // namespace elementary
