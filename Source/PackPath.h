#pragma once
#include <juce_core/juce_core.h>

// Where the texture folder lives: a user-chosen path, or "Glinki Audio Textures Pack" next to the plugin bundle.
namespace packpath {

inline constexpr const char* kDefaultFolderName = "Glinki Audio Textures Pack";

juce::File settingsFile();
juce::File pluginBundle();          // the .vst3 bundle, or {} if we are not inside one
juce::File pluginNeighbour();       // the folder that contains the bundle (where the default pack should sit)
juce::File defaultPackFolder();     // pluginNeighbour() / kDefaultFolderName
juce::File savedFolder();           // from the global settings file, or {}
void saveFolder(const juce::File&);

// Resolution: TEXTURIZER_TEXTURE_DIR (tests)  >  saved path if it still exists  >  default pack next to the plugin.
// `missing` is set when no existing folder was found (the editor should then show the prompt).
juce::File resolve(bool* missing = nullptr);

} // namespace packpath
