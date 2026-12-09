// The texture selector: an endlessly rotating "specimen wheel". Every texture is drawn as a living organism whose
// shape is generated from its sound (band profile -> outline, roughness -> spines, spectral centroid -> colour).
// The chosen specimen sits at the top notch and is magnified in the centre. The wheel never ends: it wraps around,
// showing the neighbours (-n .. +n) of the current texture, so 100+ textures work as well as 3. Drag (with inertia)
// to spin, scroll, click a specimen, or use the arrows; clicking the name opens the texture browser.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"
#include "Controls.h"

namespace specimen {
    // draws one texture organism. detail = 0 (tiny icon) .. 1 (hero glyph)
    void draw(juce::Graphics&, juce::Point<float> centre, float radius, const TextureInfo&, float time, float alpha, float detail, float energy);
    juce::Colour colourFor(const TextureInfo&);
}

class SpecimenWheel : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit SpecimenWheel(TexturizerProcessor&);
    ~SpecimenWheel() override;
    void setInfos(std::vector<TextureInfo>);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hoverIdx = -1; hoverName = false; repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void advance(float dt);                     // animation step (the offline renderer calls this)
    void setRealtime(bool on) { if (on) startTimerHz(60); else stopTimer(); }
    void spin(float velocity) { spinning = true; vel = velocity; }   // positions / second (tests, flicks)
    int deltaTo(int idx) const { const int n = count(); int d = ((idx - selected) % n + n) % n; if (d > n / 2) d -= n; return d; }
    void goTo(int idx) { step(deltaTo(idx)); }      // animated move along the shortest way (demo renders)
    void flingTo(int idx, float dt = 1.f / 60.f) {   // a flick whose inertia lands exactly on idx (demo renders)
        const int d = deltaTo(idx); if (d == 0) return;
        const float sgn = d > 0 ? 1.f : -1.f, p0 = sgn * (pos - std::round(pos));
        auto land = [dt, p0](float v) { float p = p0; for (int i = 0; i < 100000 && std::abs(v) >= 1.2f; ++i) { p += v * dt; v *= std::exp(-dt * 2.6f); } return std::round(p + v * 0.15f); };
        auto lowest = [&](float target) { float lo = 1.2f, hi = 2.6f * target + 40.f;
            for (int it = 0; it < 60; ++it) { const float m = 0.5f * (lo + hi); if (land(m) < target) lo = m; else hi = m; } return hi; };
        const float D = (float) std::abs(d);
        spinning = true; vel = sgn * 0.5f * (lowest(D) + lowest(D + 1.f)); }   // the middle of the speeds that land on idx
    int current() const { return selected; }
    bool isSpinning() const { return spinning; }
    std::function<void()> onNameClicked;
    std::function<void()> onFolderClicked;
    IconButton rescan { IconButton::Refresh }, folder { IconButton::Folder };

private:
    void timerCallback() override { advance(1.f / 60.f); repaint(); }
    void select(int idx, float viaPos);
    void step(int d);
    int count() const { return juce::jmax(1, (int) infos.size()); }
    int wrap(int i) const { const int n = count(); return ((i % n) + n) % n; }
    float stepAngle() const;
    bool small() const { return infos.size() <= 13; }
    struct Slot { int idx; float rel; float angle; };
    std::vector<Slot> slots() const;           // what is visible on the ring right now
    int hitEntry(juce::Point<float>, float* rel = nullptr) const;
    juce::Rectangle<float> discArea() const;
    juce::Rectangle<float> nameArea() const;

    TexturizerProcessor& proc;
    juce::ParameterAttachment att;
    std::vector<TextureInfo> infos;
    int selected = 0, hoverIdx = -1;
    bool hoverName = false;
    float pos = 0.f, targetPos = 0.f;           // unbounded: index = wrap(round(pos))
    float time = 0.f, energy = 0.f, flash = 0.f;
    bool dragging = false, spinning = false; float dragAng0 = 0.f, vel = 0.f; double lastDragMs = 0.0;
    IconButton prev { IconButton::Prev }, next { IconButton::Next };
};
