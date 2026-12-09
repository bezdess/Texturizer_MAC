// The hero display: a living landscape ("biome") that changes with the selected texture and is driven by the audio.
//   * flora stands on log-frequency positions (low left .. high right); tips glow and plants grow with that band of the
//     TEXTURE spectrum, so the landscape is a living spectrum analyser
//   * wind = the INPUT: plants sway with the input envelope, gusts travel, transients shiver the field and drop ripples
//     on the floor (placed by the brightness of the hit)
//   * particles (fireflies / snow / embers / sand / rain / spores / bubbles) spawn at a rate set by the texture level
//   * aurora brightness = texture level, hue = texture centroid; the moon / sun carries a corona = texture spectrum
//     around an aura = input spectrum
// Every visual parameter comes from a biome::Look; switching biomes morphs one Look into the next.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Biomes.h"

class MeadowView : public juce::Component, private juce::Timer {
public:
    explicit MeadowView(TexturizerProcessor&);
    ~MeadowView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void advance(float dt);                    // analyse the audio + step the simulation (the offline renderer calls this)
    void setRealtime(bool on) { if (on) startTimerHz(hz); else stopTimer(); }
    float bandLevel(int b) const { return tex[(size_t) juce::jlimit(0, nb - 1, b)]; }
    void setBiome(int id, bool instant = false);
    int getBiome() const { return target; }
    const biome::Look& look() const { return cur; }

    static constexpr int nb = 48;               // analysis bands, 45 Hz .. 15 kHz
    static double prof[16];                     // paint-section timings (profiling)

private:
    void timerCallback() override;
    void analyse(float dt);
    void buildStatic();
    // per-biome scenery (Scenery.cpp): flora + ground, floor + impacts, foreground framing
    void buildScenery();
    void paintFlora(juce::Graphics&, int style, float a, float grow, float bankA, bool primary);
    void paintFloor(juce::Graphics&, int style, float a);
    void paintImpacts(juce::Graphics&, int style, float a);
    void paintFront(juce::Graphics&, int style, float a, float grow);
    void drawBlades(juce::Graphics&, const biome::Look&, float a, float grow, bool primary, int headStyle);
    void floorWater(juce::Graphics&, const biome::Look&, float a);
    float swayAt(float x01, float phase, float stiff) const;
    juce::Point<float> celCentre() const;
    // soft light is accumulated in low-resolution float buffers and blitted once (fast on any renderer)
    struct LightBuffer {
        int w = 0, h = 0; float scale = 0.5f;
        std::vector<float> r, g, b;
        juce::Image img;
        void resize(int fullW, int fullH, float s);
        void clear();
        void splat(float x, float y, float radius, juce::Colour, float intensity, float aspectY = 1.f);
        void addPixel(int x, int y, float cr, float cg, float cb) { const size_t i = (size_t) (y * w + x); r[i] += cr; g[i] += cg; b[i] += cb; }
        void draw(juce::Graphics&, juce::Rectangle<float> dest);
    };
    LightBuffer light, aurora;

    TexturizerProcessor& proc;
    static constexpr int fftOrder = 11, fftN = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, fftBuf;
    std::array<float, nb> tex {}, inp {};       // smoothed band levels 0..1
    std::array<int, nb + 1> edges {};
    float env = 0.f, envSlow = 0.f, texLvl = 0.f, texCentroid = 0.5f, inCentroid = 0.5f;
    float envDbShown = -100.f, texDbShown = -100.f;

    // biome morph
    biome::Look cur, from, to;
    int target = -1; float morph = 1.f; unsigned morphTick = 0; bool staticDirty = true;
    juce::String prevName;

    // simulation
    double t = 0.0, lastMs = 0.0;
    float windPhase = 0.f, gustPos = -0.3f, gustAmp = 0.f, shiver = 0.f;
    uint32_t lastOnset = 0;
    juce::Random rng { 0x7e57 };

    struct Blade { float x, base, len, w, phase, stiff, lean; int band; int layer; float tone, keep; bool head; };
    struct Fly { float x, y, vx, vy, age, life, size, hue, seed; };
    struct Ripple { float x, y, age, life, strength, seed; };
    struct Prop { float x, y, s, seed, phase, d; int band, kind; };
    struct Emit { juce::Point<float> p; int band; };
    struct Seg { juce::Point<float> a, b; int band; float ph; };
    std::array<std::vector<Prop>, biome::Count> props;
    std::array<juce::Path, biome::Count> banks;
    juce::Path iceCracks, needles, earthCracks;
    std::vector<Seg> lavaSegs;
    std::vector<juce::Point<float>> duckweed;
    juce::Image sandRip; float sandRipKey = 0.f;      // cached dune ripple strips (scrolled per row, never re-stroked)
    std::vector<Emit> emit;                     // where particles spawn: tips of the current biome's flora
    int fromId = 0;
    struct Star { float x, y, size, phase, speed; };
    std::vector<Blade> blades, reeds;
    std::vector<Fly> flies;
    std::vector<Ripple> ripples;
    std::vector<Star> stars;
    std::vector<juce::Point<float>> tips;
    float spawnAcc = 0.f;

    juce::Image sky, terrain, overlay;
    juce::Path bank;
    float horizonY = 0, groundY = 0, waterY = 0, moonR = 30.f;
    float paintMs = 0.f; int hz = 60;
};
