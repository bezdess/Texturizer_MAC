// Custom-drawn controls for the Nocturne look.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

// A river-stone dial with a ring of luminous seeds. Used for the primary texture controls.
class PebbleKnob : public juce::Component {
public:
    enum Style { Normal, Bipolar, Balance };
    PebbleKnob(TexturizerProcessor&, const char* paramId, const juce::String& label, juce::Colour accent, Style = Normal, float maxDiameter = 90.f);
    void paint(juce::Graphics&) override;
    void resized() override;
    struct Plain : juce::Slider { void paint(juce::Graphics&) override {} } slider;
private:
    juce::String label; juce::Colour accent; Style style; float maxD;
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::SliderParameterAttachment> att;
    float seed;
};

// A slim horizontal "stem" slider for the secondary modules.
class StemSlider : public juce::Component {
public:
    StemSlider(TexturizerProcessor&, const char* paramId, const juce::String& label, juce::Colour accent, bool bipolar = false);
    void paint(juce::Graphics&) override;
    void resized() override;
    void setActive(bool a) { if (active != a) { active = a; slider.setEnabled(a); repaint(); } }
    struct Plain : juce::Slider { void paint(juce::Graphics&) override {} } slider;
private:
    juce::String label; juce::Colour accent; bool bipolar, active = true;
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::SliderParameterAttachment> att;
};

// LP / HP / BP as three words with a glowing seed under the chosen one.
class SegmentedChoice : public juce::Component {
public:
    SegmentedChoice(TexturizerProcessor&, const char* paramId, juce::StringArray labels, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    juce::RangedAudioParameter* param; juce::StringArray labels; juce::Colour accent; int selected = 0;
    juce::ParameterAttachment att;
};

class PillToggle : public juce::Component, public juce::SettableTooltipClient {
public:
    PillToggle(TexturizerProcessor&, const char* paramId, juce::String text, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool isOn() const { return on; }
private:
    juce::RangedAudioParameter* param; juce::String text; juce::Colour accent; bool on = false;
    juce::ParameterAttachment att;
};

class IconButton : public juce::Button {
public:
    enum Kind { Refresh, Folder, Prev, Next };
    explicit IconButton(Kind k) : juce::Button("icon"), kind(k) {}
    void paintButton(juce::Graphics&, bool over, bool down) override;
private:
    Kind kind;
};

class MeadowView;

// XY pad: x = cutoff (log), y = resonance amount. Shows the live texture spectrum as grass and the filter response.
class FilterPad : public juce::Component, public juce::SettableTooltipClient {
public:
    FilterPad(TexturizerProcessor&, const MeadowView&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void setFromPoint(juce::Point<float>);
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(1.f); }
    TexturizerProcessor& proc; const MeadowView& meadow;
    juce::RangedAudioParameter *cutP, *resP;
    juce::ParameterAttachment cutAtt, resAtt;
    bool dragging = false;
};

// The input envelope as a tide line (dynamics module).
class TideTrace : public juce::Component {
public:
    explicit TideTrace(TexturizerProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
private:
    TexturizerProcessor& proc;
};
