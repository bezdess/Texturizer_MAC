// Texture list: a chosen folder of pack files (.gatx) and/or ordinary audio files.
// Samples are decoded on a background thread (the audio thread only reads a ready buffer).
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <condition_variable>
#include <mutex>
#include <thread>
#include "Dsp.h"

namespace textureCats {
inline constexpr const char* const order[] = {
    "Birds", "Forest", "Wind & Weather", "Water", "Night & Insects",
    "City Day", "City Night & Traffic", "People & Places",
    "Machines", "Electric & Digital", "Radio & Transmission",
    "Tape & Vinyl", "Noise"
};
inline constexpr int count = (int) (sizeof(order) / sizeof(order[0]));
int indexOf(const juce::String& name);   // -1 if unknown
}

class TextureLibrary {
public:
    TextureLibrary();
    ~TextureLibrary();

    std::shared_ptr<tx::TextureBank> scan(double hostRate);

    // Queue a decode. waitLoaded is for tests and the offline renderer (never call from the audio thread).
    void requestLoad(const tx::TexturePtr&);
    bool waitLoaded(const tx::TexturePtr&, int timeoutMs = 30000);

    bool folderMissing() const { return missing; }
    juce::File currentFolder() const { return folder; }

    // Shared prep used for user-folder files (loop crossfade, DC, RMS, analysis).
    static void finalise(tx::Texture&);

private:
    void loaderLoop();
    bool loadOne(const tx::TexturePtr&);
    bool decodeFile(const juce::File&, juce::AudioBuffer<float>&, double& sr, juce::String* err);
    bool decodeGatxAudio(const juce::MemoryBlock& flac, tx::Texture&);

    juce::AudioFormatManager formats;
    juce::File folder;
    bool missing = false;
    std::mutex qmu;
    std::condition_variable cv;
    std::vector<tx::TexturePtr> queue;
    std::atomic<bool> stop { false };
    std::thread loader;
};
