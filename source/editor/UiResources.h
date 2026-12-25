#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <optional>

// Serves the web UI's files to the web view. The UI build writes them into assets/ui,
// and CMake embeds them in the plugin as BinaryData.
// Returns nothing for a file that does not exist. If the UI was never built,
// the main page is replaced by a short "build the UI" message, so the window is never blank.
std::optional<juce::WebBrowserComponent::Resource> getUiResource (const juce::String& url);
