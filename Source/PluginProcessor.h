#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <mutex>
#include "Dsp.h"
#include "TextureLibrary.h"

namespace ids {
    inline constexpr const char* texture = "texture";
    inline constexpr const char* volume = "volume";
    inline constexpr const char* pitch = "pitch";
    inline constexpr const char* ftype = "ftype";
    inline constexpr const char* cutoff = "cutoff";
    inline constexpr const char* resOn = "resOn";
    inline constexpr const char* resAmt = "resAmt";
    inline constexpr const char* bpWidth = "bpWidth";
    inline constexpr const char* filterEnv = "filterEnv";
    inline constexpr const char* follow = "follow";
    inline constexpr const char* spectral = "spectral";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* dry = "dry";
    inline constexpr const char* output = "output";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* texWidth = "texWidth";
}

struct TextureInfo {
    juce::String name;
    float profile[16] {};
    float centroid = 1000.f, rough = 0.f;
    bool procedural = false;
    juce::String group, tag;
    int biome = 0;
};

class TexturizerProcessor : public juce::AudioProcessor {
public:
    TexturizerProcessor();
    ~TexturizerProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Texturizer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int index) override { return index == 0 ? juce::String("Default") : juce::String(); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // texture list (message thread)
    void rescanTextures();
    juce::StringArray getTextureNames() const;
    std::vector<TextureInfo> getTextureInfos() const;
    juce::File getUserTextureFolder() const;          // current texture folder (may not exist)
    juce::File getTextureFolder() const { return getUserTextureFolder(); }
    bool isTextureFolderMissing() const;
    void setTextureFolder(const juce::File&);         // saved globally and in plugin state, then rescans
    void retryTextureFolder();
    void ensureTextureLoaded(int index = -1, int timeoutMs = 30000);
    int getTextureGeneration() const { return textureGen.load(); }

    tx::Params readParams() const;
    juce::AudioProcessorValueTreeState apvts;
    tx::VisBridge vis;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout(TexturizerProcessor* self);

private:
    tx::Engine engine;
    TextureLibrary library;
    mutable std::mutex bankMutex;
    std::vector<std::shared_ptr<tx::TextureBank>> banks;     // never freed while the processor lives (audio thread may still read old ones)
    std::atomic<const tx::TextureBank*> bankPtr { nullptr };
    std::atomic<int> textureGen { 0 };
    double hostRate = 48000.0;
    juce::String pendingTextureName;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TexturizerProcessor)
};
