// Biomes: every texture lives in a landscape. A biome is a bundle of numbers and colours ("Look") that the scene
// renderer reads; switching textures morphs the current Look into the next one, so landscapes, light and palette
// blend continuously.
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace biome {

enum Id { Meadow, Dunes, Tundra, Coast, Forest, Alpine, Volcanic, Crystal, Swamp, Savanna, Rainforest, Abyss, City, Factory, Signal,
          DayCity, Park, Radio, Tape, Grain, Count };

struct Look {
    juce::String name;
    // sky
    juce::Colour skyTop, skyMid, skyHorizon, skyGlow;          // skyGlow alpha = strength
    float stars = 1.f;
    // terrain (far / near ridges): amplitude (fraction of height), jaggedness 0 = rolling .. 1 = sharp peaks
    juce::Colour farTop, farBottom, nearTop, nearBottom, rim;   // rim alpha = snow-cap / moon-lit edge strength
    float farAmp = 0.075f, farJag = 0.f, nearAmp = 0.045f, nearJag = 0.f;
    juce::Colour mist;                                          // alpha = density
    juce::Colour bank;
    // floor: water / sand / ice / lava
    juce::Colour floorTop, floorBottom, rippleCol;
    float reflect = 1.f, waves = 1.f, ripple = 1.f;
    // flora (the spectrum meadow)
    juce::Colour bladeFar, bladeNear;
    float bladeLen = 1.f, bladeWidth = 1.f, bladeCurve = 1.f, density = 1.f, tipTint = 0.3f, headGlow = 1.f, shard = 0.f, trees = 0.f;
    juce::Colour pal[5];                                        // spectrum palette, low .. high
    // aurora
    float aurora = 1.f, auroraTintMix = 0.f; juce::Colour auroraTint;
    // celestial body
    float sun = 0.f, haloSize = 1.f, coronaTint = 0.f, craters = 1.f, celX = 0.785f, celY = 0.255f, celSize = 1.f;
    juce::Colour discA, discB, halo, aura;
    // particles: rise (<0 up, >0 falls), share spawned from the sky, wind drift, blink, streak (rain), size, own-colour mix
    float pRise = -1.f, pSky = 0.f, pDrift = 1.f, pBlink = 1.f, pStreak = 0.f, pSize = 1.f, pTint = 0.f;
    juce::Colour pCol;
    // foreground reeds
    float fg = 1.f, fgHeads = 1.f; juce::Colour fgCol;

    juce::Colour spectrum(float pos01) const;
};

Look lerp(const Look& a, const Look& b, float t);
const Look& get(int id);
juce::String name(int id);

// Which biome a texture lives in. Priority: [tag] in the file name  >  sub-folder name  >  keyword in the file name
// >  deterministic hash of the name. Built-ins are hand-picked.
int resolve(const juce::String& name, const juce::String& tag, const juce::String& group, bool procedural);
int fromWord(const juce::String& word);   // a biome name or keyword -> id, or -1
// Factory-pack category (or a user-folder name that matches one) -> biome. Used so v6 visuals
// do not require a re-transfer of the .gatx pack (whose embedded biome ids predate these looks).
int fromCategory(const juce::String& group);  // -1 if the group is not a known pack category override
}
