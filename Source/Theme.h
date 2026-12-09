// "Nocturne" art direction: palette, typography and small drawing helpers shared by every v2 component.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace th {
    // night & water
    inline const juce::Colour ink { 0xff04070a }, night { 0xff081218 }, deep { 0xff0b1c22 }, teal { 0xff113038 }, moss { 0xff1d3b31 };
    // light
    inline const juce::Colour lume { 0xff8cffd8 },  lumeDeep { 0xff2fd3ae }, gold { 0xffffd27a }, ember { 0xffff9e5e },
                              rose { 0xffff93b9 }, violet { 0xffb197ff }, ice { 0xff9fe4ff };
    // text
    inline const juce::Colour mist { 0xffdce8e3 }, dim { 0xff7f948d }, faint { 0xff31443e }, line { 0x1fdcffe8 };

    // hue for a spectral position 0 (low, warm) .. 1 (high, cold): ember -> gold -> lume -> ice -> violet
    juce::Colour spectrumColour(float pos01);

    namespace fonts {
        struct TypefaceCache {
            TypefaceCache();
            juce::Typeface::Ptr faces[6];
        };

        juce::Font serif(float h);           // Cormorant Garamond SemiBold
        juce::Font serifItalic(float h);     // Cormorant Garamond Medium Italic
        juce::Font sans(float h, bool bold = false);   // Josefin Sans (labels, small caps)
        juce::Font mono(float h, bool medium = false); // DM Mono (values)
    }

    // letter-spaced text (labels are always set in spaced capitals)
    void drawSpaced(juce::Graphics&, const juce::String&, juce::Rectangle<float> area, const juce::Font&, float tracking,
                    juce::Justification = juce::Justification::centred);
    float spacedWidth(const juce::String&, const juce::Font&, float tracking);

    // soft round glow (radial gradient), cheap enough to use for hundreds of particles
    void glow(juce::Graphics&, juce::Point<float> c, float radius, juce::Colour col, float alpha);

    // the frosted secondary-module panel
    void panel(juce::Graphics&, juce::Rectangle<float>, float corner = 14.f);

    class LookAndFeel : public juce::LookAndFeel_V4 {
    public:
        LookAndFeel();
        void drawPopupMenuBackground(juce::Graphics&, int w, int h) override;
        void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>&, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                               const juce::String& text, const juce::String& shortcut, const juce::Drawable*, const juce::Colour*) override;
        juce::Font getPopupMenuFont() override { return fonts::serifItalic(18.f); }
        void drawCornerResizer(juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;
        void drawTooltip(juce::Graphics&, const juce::String& text, int w, int h) override;
        juce::Rectangle<int> getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    };
}
