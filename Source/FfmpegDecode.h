#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

// Off-audio-thread decode of anything ffmpeg can read, used as a fallback after JUCE / Media Foundation.
// Looks for a sidecar binary (plugin Resources, next to the plugin, next to the pack) and then PATH.
namespace ffmpegx {

juce::File findBinary(const juce::File& packDir = {});
bool decode(const juce::File& src, juce::AudioBuffer<float>& buf, double& sr, juce::String* error = nullptr);

} // namespace ffmpegx
