#pragma once
#include "PluginProcessor.h"
#include "Theme.h"
#include "Controls.h"
#include "Meadow.h"
#include "SpecimenWheel.h"
#include "TextureBrowser.h"
#include "PackPrompt.h"

class TexturizerEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit TexturizerEditor(TexturizerProcessor&);
    ~TexturizerEditor() override;
    void resized() override;

    // offline rendering helpers (snapshot / video tools)
    void setRealtime(bool on);
    void advanceVisuals(float dt) { content.meadow.advance(dt); content.wheel.advance(dt); timerCallback(); }
    void refreshNow() { refreshTextureList(); }
    MeadowView& getMeadow() { return content.meadow; }
    SpecimenWheel& getWheel() { return content.wheel; }
    TextureBrowser& getBrowser() { return content.browser; }
    void openBrowser();
    void chooseTextureFolder();
    void syncPackPrompt();
    void setBiomeOverride(int b) { biomeOverride = b; }   // snapshot tool: show a given biome regardless of texture

    static constexpr int baseW = 1160, baseH = 740;

private:
    class Content : public juce::Component {
    public:
        explicit Content(TexturizerProcessor&);
        void paint(juce::Graphics&) override;
        void resized() override;
        TexturizerProcessor& proc;
        MeadowView meadow;
        SpecimenWheel wheel;
        PebbleKnob volume, pitch, mix;
        StemSlider stereoWidth;
        FilterPad pad;
        SegmentedChoice ftype;
        PillToggle resOn;
        StemSlider bpWidth, filterEnv, follow, spectral, attack, release, dry, output;
        TideTrace tide;
        TextureBrowser browser;
        PackPrompt packPrompt;
        juce::Rectangle<float> rTexture, rFilter, rDynamics;
        juce::Image deck;
    };
    void timerCallback() override;
    void refreshTextureList();

    TexturizerProcessor& proc;
    // Release the shared typefaces when the final editor closes.
    juce::SharedResourcePointer<th::fonts::TypefaceCache> typefaces;
    th::LookAndFeel lnf;
    juce::TooltipWindow tips { this, 600 };
    Content content;
    int lastGen = -1;
    std::vector<TextureInfo> infos;
    int biomeOverride = -1;
    bool biomeShown = false;
    std::unique_ptr<juce::FileChooser> fileChooser;
};
