#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace elementary::ui
{

// rc.15 (Saar): About, in the preset menu: exactly which build this is and where it runs, with a
// Copy button for a bug report.
juce::String aboutText();
void showAbout(juce::Component& over);

} // namespace elementary::ui
