#include "ui/About.h"

#include <juce_audio_processors/juce_audio_processors.h>

// From git when the build is configured (cmake/ElementaryPlugin.cmake), for this file only.
#ifndef ELEMENTARY_BUILD_COMMIT
#define ELEMENTARY_BUILD_COMMIT "unknown"
#endif
#ifndef ELEMENTARY_BUILD_DATE
#define ELEMENTARY_BUILD_DATE "unknown"
#endif

namespace elementary::ui
{
namespace
{
const char* const pageUrl = "https://elementary-synth.pages.dev";

juce::String processorName()
{
#if JUCE_ARM
    return "Apple Silicon (arm64)";
#else
    return "Intel (x86_64)";
#endif
}
} // namespace

juce::String aboutText()
{
    const juce::PluginHostType host;
    const auto format = juce::PluginHostType::getPluginLoadedAs();
    const bool standalone = format == juce::AudioProcessor::wrapperType_Standalone;
    juce::StringArray lines;
    lines.add(juce::String(JucePlugin_Name) + " " + ELEMENTARY_VERSION_LABEL);
    lines.add("Build: " + juce::String(ELEMENTARY_BUILD_COMMIT) + ", " + ELEMENTARY_BUILD_DATE);
    lines.add("Running as: " + juce::String(juce::AudioProcessor::getWrapperTypeDescription(format)) +
              (standalone ? juce::String() : " in " + juce::String(host.getHostDescription())));
    lines.add("System: " + juce::SystemStats::getOperatingSystemName() + ", " + processorName());
    lines.add("Made with " + juce::SystemStats::getJUCEVersion());
    return lines.joinIntoString("\n");
}

void showAbout(juce::Component& over)
{
    const auto text = aboutText();
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::NoIcon)
                                     .withTitle("About " + juce::String(JucePlugin_Name))
                                     .withMessage(text + "\n\nA synth by Saar. Open source, GNU AGPL v3.")
                                     .withButton("Copy details")
                                     .withButton("Web page")
                                     .withButton("Close")
                                     .withAssociatedComponent(&over),
                                 [text](int button)
                                 {
                                     if (button == 1)
                                         juce::SystemClipboard::copyTextToClipboard(text);
                                     else if (button == 2)
                                         juce::URL(pageUrl).launchInDefaultBrowser();
                                 });
}

} // namespace elementary::ui
