// .gatx — Glinki Audio Texture container. FLAC audio, wrapped in XChaCha20-Poly1305 (Monocypher).
// This is a copy deterrent, not DRM: the key lives in the plugin binary and can be extracted.
#pragma once
#include <juce_core/juce_core.h>

namespace gatx {

inline constexpr char kMagic[4] = { 'G', 'A', 'T', 'X' };
inline constexpr uint16_t kVersion = 1;
inline constexpr const char* kExtension = ".gatx";

struct Meta {
    juce::String name, category;
    int biome = 0;
    double srcRate = 48000.0;
    int channels = 2;
    int nframes = 0;
    float profile[16] {};
    float centroid = 1000.f, rough = 0.f;
};

// Writes a GATX file: 24-byte nonce + ciphertext + 16-byte MAC. No standard audio header is visible.
bool writeFile(const juce::File& dest, const Meta&, const void* flac, size_t flacBytes, juce::String* error = nullptr);

// Reads and authenticates. Returns false on a bad magic, a bad MAC, or a truncated file (nothing is decoded).
bool readFile(const juce::File& src, Meta&, juce::MemoryBlock& flac, juce::String* error = nullptr);

// Header-only: same as readFile, then discards the FLAC payload. Used when scanning a pack.
bool readMeta(const juce::File& src, Meta&, juce::String* error = nullptr);

} // namespace gatx
