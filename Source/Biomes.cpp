#include "Biomes.h"

using namespace juce;

namespace biome {

Colour Look::spectrum(float p) const
{
    p = jlimit(0.f, 1.f, p);
    const float x = p * 4.f; const int i = jmin(3, (int) x);
    return pal[i].interpolatedWith(pal[i + 1], x - (float) i);
}

static float lf(float a, float b, float t) { return a + (b - a) * t; }
static Colour lc(Colour a, Colour b, float t) { return a.interpolatedWith(b, t); }

Look lerp(const Look& a, const Look& b, float t)
{
    Look o = t < 0.5f ? a : b;
#define LF(f) o.f = lf(a.f, b.f, t);
#define LC(f) o.f = lc(a.f, b.f, t);
    LC(skyTop) LC(skyMid) LC(skyHorizon) LC(skyGlow) LF(stars)
    LC(farTop) LC(farBottom) LC(nearTop) LC(nearBottom) LC(rim) LF(farAmp) LF(farJag) LF(nearAmp) LF(nearJag)
    LC(mist) LC(bank) LC(floorTop) LC(floorBottom) LC(rippleCol) LF(reflect) LF(waves) LF(ripple)
    LC(bladeFar) LC(bladeNear) LF(bladeLen) LF(bladeWidth) LF(bladeCurve) LF(density) LF(tipTint) LF(headGlow) LF(shard) LF(trees)
    for (int i = 0; i < 5; ++i) o.pal[i] = lc(a.pal[i], b.pal[i], t);
    LF(aurora) LF(auroraTintMix) LC(auroraTint)
    LF(sun) LF(haloSize) LF(coronaTint) LF(craters) LF(celX) LF(celY) LF(celSize) LC(discA) LC(discB) LC(halo) LC(aura)
    LF(pRise) LF(pSky) LF(pDrift) LF(pBlink) LF(pStreak) LF(pSize) LF(pTint) LC(pCol)
    LF(fg) LF(fgHeads) LC(fgCol)
#undef LF
#undef LC
    return o;
}

static Colour C(uint32 argb) { return Colour(argb); }
static void pal(Look& l, uint32 a, uint32 b, uint32 c, uint32 d, uint32 e) { l.pal[0] = C(a); l.pal[1] = C(b); l.pal[2] = C(c); l.pal[3] = C(d); l.pal[4] = C(e); }

static Look meadow()
{
    Look l; l.name = "Moonlit Meadow";
    l.skyTop = C(0xff02050a); l.skyMid = C(0xff061019); l.skyHorizon = C(0xff10303a); l.skyGlow = C(0x2a3a2f7a);
    l.farTop = C(0xff123640); l.farBottom = C(0xff0c242a); l.nearTop = C(0xff0a1c1f); l.nearBottom = C(0xff081613); l.rim = C(0x129fe4ff);
    l.mist = C(0x2a3f8a80); l.bank = C(0xff040a08);
    l.floorTop = C(0xff0b1e24); l.floorBottom = C(0xff03080a); l.rippleCol = C(0xffb8f0e0);
    l.bladeFar = C(0xff12302a); l.bladeNear = C(0xff09180f);
    pal(l, 0xffff9e5e, 0xffffd27a, 0xff8cffd8, 0xff9fe4ff, 0xffb197ff);
    l.auroraTint = C(0xff8cffd8);
    l.discA = C(0xfff4fbf6); l.discB = C(0xff8db2ad); l.halo = C(0xff9fe4ff); l.aura = C(0xffff93b9);
    l.pCol = C(0xffffe9a8); l.fgCol = C(0xff010403);
    return l;
}

static std::vector<Look> build()
{
    std::vector<Look> v((size_t) Count);
    v[Meadow] = meadow();
    { Look l = meadow(); l.name = "Desert Dunes";
      l.skyTop = C(0xff0b0a1e); l.skyMid = C(0xff3a1f3a); l.skyHorizon = C(0xffd06a3e); l.skyGlow = C(0x30ff8a4a); l.stars = 0.35f;
      l.farTop = C(0xff7a3f2c); l.farBottom = C(0xff4a2418); l.nearTop = C(0xff5c2e1c); l.nearBottom = C(0xff3a1b10); l.rim = C(0x50ffd27a);
      l.farAmp = 0.06f; l.nearAmp = 0.035f; l.mist = C(0x22ffb07a); l.bank = C(0xff2a140b);
      l.floorTop = C(0xff5a2d18); l.floorBottom = C(0xff1c0d07); l.rippleCol = C(0xffffd2a0); l.reflect = 0.f; l.waves = 0.f; l.ripple = 0.5f;
      l.bladeFar = C(0xff4a2a18); l.bladeNear = C(0xff2a160c); l.bladeLen = 0.7f; l.bladeWidth = 0.7f; l.bladeCurve = 0.6f; l.density = 0.3f; l.tipTint = 0.5f; l.headGlow = 0.7f;
      pal(l, 0xffff5a3d, 0xffff9e47, 0xffffd27a, 0xffffe2c8, 0xffd0a8ff);
      l.aurora = 0.25f; l.auroraTintMix = 0.85f; l.auroraTint = C(0xffff9e5e);
      l.sun = 1.f; l.discA = C(0xfffff2c4); l.discB = C(0xffff9e3d); l.halo = C(0xffff8a3d); l.haloSize = 1.5f; l.coronaTint = 0.5f; l.craters = 0.f;
      l.celX = 0.74f; l.celY = 0.50f; l.celSize = 1.25f; l.aura = C(0xffffd27a);
      l.pRise = 0.05f; l.pSky = 0.6f; l.pDrift = 2.6f; l.pBlink = 0.f; l.pStreak = 0.5f; l.pSize = 0.7f; l.pTint = 0.7f; l.pCol = C(0xffffd2a0);
      l.fg = 0.f; v[Dunes] = l; }
    { Look l = meadow(); l.name = "Snow Tundra";
      l.skyTop = C(0xff01040c); l.skyMid = C(0xff07182a); l.skyHorizon = C(0xff1d4a5e); l.skyGlow = C(0x203affc0);
      l.farTop = C(0xff6a8fa0); l.farBottom = C(0xff3e5c6a); l.nearTop = C(0xff9ab8c4); l.nearBottom = C(0xff5a7684); l.rim = C(0x50ffffff);
      l.farAmp = 0.07f; l.farJag = 0.35f; l.nearAmp = 0.03f; l.mist = C(0x26cfe9ff); l.bank = C(0xff8fa9b4);
      l.floorTop = C(0xff3d6070); l.floorBottom = C(0xff0b1a24); l.rippleCol = C(0xffe8ffff); l.reflect = 0.6f; l.waves = 0.2f; l.ripple = 0.7f;
      l.bladeFar = C(0xff6f8a92); l.bladeNear = C(0xff3c535c); l.bladeLen = 0.45f; l.bladeWidth = 0.8f; l.bladeCurve = 0.4f; l.density = 0.5f; l.tipTint = 0.4f; l.headGlow = 0.7f;
      pal(l, 0xff7fd6ff, 0xffa8f0ff, 0xffe8ffff, 0xffb8c8ff, 0xffd6a8ff);
      l.aurora = 1.9f; l.auroraTintMix = 0.35f; l.auroraTint = C(0xff7dffc0);
      l.discA = C(0xffffffff); l.discB = C(0xffbcd2e0); l.halo = C(0xffcfe9ff); l.haloSize = 1.25f; l.celX = 0.80f; l.celY = 0.22f;
      l.pRise = 0.6f; l.pSky = 1.f; l.pDrift = 1.f; l.pBlink = 0.f; l.pSize = 1.2f; l.pTint = 0.8f; l.pCol = C(0xffffffff);
      l.fg = 0.f; v[Tundra] = l; }
    { Look l = meadow(); l.name = "Ocean Coast";
      l.skyTop = C(0xff020612); l.skyMid = C(0xff0a1838); l.skyHorizon = C(0xff2a4a78); l.skyGlow = C(0x204a7dff); l.stars = 0.9f;
      l.farTop = C(0xff15233a); l.farBottom = C(0xff0d1828); l.nearTop = C(0xff1a1e2a); l.nearBottom = C(0xff10141c); l.rim = C(0x1ac8d8ff);
      l.farAmp = 0.05f; l.farJag = 0.5f; l.nearAmp = 0.025f; l.mist = C(0x1e4a6aa0); l.bank = C(0xff1a1810);
      l.floorTop = C(0xff14304e); l.floorBottom = C(0xff040a14); l.rippleCol = C(0xffe8f6ff); l.reflect = 1.f; l.waves = 2.6f; l.ripple = 1.f;
      l.bladeFar = C(0xff1e2a28); l.bladeNear = C(0xff0f1614); l.bladeLen = 0.8f; l.bladeWidth = 0.7f; l.bladeCurve = 1.3f; l.density = 0.55f;
      pal(l, 0xff4a7dff, 0xff5ec8ff, 0xff8affe8, 0xffe8f6ff, 0xffb197ff);
      l.aurora = 0.4f; l.halo = C(0xff9fc8ff); l.haloSize = 1.3f; l.celX = 0.62f; l.celY = 0.20f;
      l.pRise = -0.3f; l.pSky = 0.3f; l.pDrift = 1.7f; l.pBlink = 0.3f; l.pTint = 0.5f; l.pCol = C(0xffe8f6ff);
      l.fg = 0.3f; v[Coast] = l; }
    { Look l = meadow(); l.name = "Pine Forest";
      l.skyTop = C(0xff02060a); l.skyMid = C(0xff0a1a1a); l.skyHorizon = C(0xff1e3a34); l.skyGlow = C(0x1a6ab0a0); l.stars = 0.7f;
      l.farTop = C(0xff0e2a24); l.farBottom = C(0xff0a1e1a); l.nearTop = C(0xff07120f); l.nearBottom = C(0xff050d0b); l.rim = C(0x0d9fe4c0);
      l.farAmp = 0.09f; l.farJag = 0.1f; l.mist = C(0x386ab0a0); l.bank = C(0xff030806);
      l.floorTop = C(0xff0a1a16); l.floorBottom = C(0xff020605); l.reflect = 0.7f; l.waves = 0.6f;
      l.bladeLen = 0.9f; l.density = 0.7f; l.trees = 1.f;
      pal(l, 0xffff9e5e, 0xffffd27a, 0xffc8ff8a, 0xff8affd6, 0xff9fe4ff);
      l.aurora = 0.3f; l.halo = C(0xffd8ffe8); l.celX = 0.70f; l.celY = 0.18f;
      l.pTint = 0.45f; l.pCol = C(0xffffe27a); l.fg = 0.6f; v[Forest] = l; }
    { Look l = meadow(); l.name = "Alpine Dawn";
      l.skyTop = C(0xff0d0f2a); l.skyMid = C(0xff4a3a6a); l.skyHorizon = C(0xfff0a0a8); l.skyGlow = C(0x30ffb0c8); l.stars = 0.3f;
      l.farTop = C(0xff4a5a80); l.farBottom = C(0xff2a3450); l.nearTop = C(0xff1a2238); l.nearBottom = C(0xff10162a); l.rim = C(0x80ffffff);
      l.farAmp = 0.22f; l.farJag = 1.f; l.nearAmp = 0.08f; l.nearJag = 0.6f; l.mist = C(0x1effd0e0); l.bank = C(0xff0a0e18);
      l.floorTop = C(0xff3a4a70); l.floorBottom = C(0xff0a0e1c); l.reflect = 1.f; l.waves = 0.5f; l.rippleCol = C(0xffffe8f0);
      l.bladeFar = C(0xff1a2a2a); l.bladeNear = C(0xff0c1616); l.bladeLen = 0.6f; l.density = 0.6f;
      pal(l, 0xffff8fb8, 0xffffb07a, 0xffffe29a, 0xffcfe9ff, 0xffa8c0ff);
      l.aurora = 0.15f; l.sun = 0.7f; l.discA = C(0xfffff0e8); l.discB = C(0xffffb0a0); l.halo = C(0xffffa0b0); l.haloSize = 1.6f; l.craters = 0.f;
      l.celX = 0.70f; l.celY = 0.40f; l.aura = C(0xffffe29a);
      l.pRise = -0.2f; l.pSky = 0.3f; l.pDrift = 1.2f; l.pBlink = 0.2f; l.pTint = 0.5f; l.pCol = C(0xfffff0f5); l.fg = 0.f; v[Alpine] = l; }
    { Look l = meadow(); l.name = "Volcanic Night";
      l.skyTop = C(0xff0a0204); l.skyMid = C(0xff2a0806); l.skyHorizon = C(0xff7a1a08); l.skyGlow = C(0x30ff3a10); l.stars = 0.2f;
      l.farTop = C(0xff1a0a08); l.farBottom = C(0xff0e0504); l.nearTop = C(0xff0e0604); l.nearBottom = C(0xff080302); l.rim = C(0x60ff5a1a);
      l.farAmp = 0.15f; l.farJag = 0.8f; l.nearAmp = 0.06f; l.nearJag = 0.5f; l.mist = C(0x26ff4a10); l.bank = C(0xff0a0302);
      l.floorTop = C(0xff8a2004); l.floorBottom = C(0xff1a0402); l.rippleCol = C(0xffffc060); l.reflect = 0.8f; l.waves = 1.5f; l.ripple = 1.f;
      l.bladeFar = C(0xff1a0a06); l.bladeNear = C(0xff0c0403); l.bladeLen = 0.7f; l.bladeWidth = 0.9f; l.bladeCurve = 0.3f; l.density = 0.5f; l.tipTint = 0.7f;
      pal(l, 0xffff3a1a, 0xffff7a2a, 0xffffb347, 0xffffe29a, 0xfffff5d0);
      l.aurora = 0.5f; l.auroraTintMix = 0.9f; l.auroraTint = C(0xffff5a1a);
      l.discA = C(0xffffb08a); l.discB = C(0xffa03a1a); l.halo = C(0xffff4a10); l.haloSize = 1.5f; l.coronaTint = 0.4f; l.craters = 0.6f; l.aura = C(0xffffd27a);
      l.pRise = -1.7f; l.pDrift = 1.f; l.pBlink = 0.6f; l.pStreak = 0.3f; l.pSize = 0.9f; l.pTint = 0.8f; l.pCol = C(0xffff7a2a);
      l.fg = 0.4f; l.fgHeads = 0.f; l.fgCol = C(0xff050101); v[Volcanic] = l; }
    { Look l = meadow(); l.name = "Crystal Cave";
      l.skyTop = C(0xff05020c); l.skyMid = C(0xff120a24); l.skyHorizon = C(0xff2a1448); l.skyGlow = C(0x30a07aff); l.stars = 0.3f;
      l.farTop = C(0xff1a0f30); l.farBottom = C(0xff120a24); l.nearTop = C(0xff0e0820); l.nearBottom = C(0xff08041a); l.rim = C(0x50c8a8ff);
      l.farAmp = 0.12f; l.farJag = 1.f; l.nearAmp = 0.07f; l.nearJag = 0.9f; l.mist = C(0x20a07aff); l.bank = C(0xff06030e);
      l.floorTop = C(0xff1a1040); l.floorBottom = C(0xff05020c); l.rippleCol = C(0xffe0c8ff); l.reflect = 1.f; l.waves = 0.3f;
      l.bladeFar = C(0xff3a2a6a); l.bladeNear = C(0xff1e1440); l.bladeLen = 0.8f; l.bladeWidth = 2.2f; l.bladeCurve = 0.f; l.density = 0.6f; l.tipTint = 0.8f; l.headGlow = 0.8f; l.shard = 1.f;
      pal(l, 0xffff8fd8, 0xffd08aff, 0xffa8a0ff, 0xff8ae8ff, 0xffaaffee);
      l.aurora = 0.25f; l.auroraTintMix = 0.6f; l.auroraTint = C(0xffc08aff);
      l.discA = C(0xfff0e0ff); l.discB = C(0xff9a7ad0); l.halo = C(0xffb08aff); l.haloSize = 1.3f; l.coronaTint = 0.3f; l.craters = 0.f; l.celX = 0.78f; l.celY = 0.28f;
      l.pRise = -0.4f; l.pSky = 0.5f; l.pDrift = 0.4f; l.pBlink = 0.8f; l.pTint = 0.6f; l.pCol = C(0xffd8b0ff); l.fg = 0.f; v[Crystal] = l; }
    { Look l = meadow(); l.name = "Firefly Swamp";
      l.skyTop = C(0xff030604); l.skyMid = C(0xff0e1a0e); l.skyHorizon = C(0xff2e3a1a); l.skyGlow = C(0x1ab0ff7a); l.stars = 0.5f;
      l.farTop = C(0xff1a2a14); l.farBottom = C(0xff101c0c); l.nearTop = C(0xff0c140a); l.nearBottom = C(0xff080e06); l.rim = C(0x0ad0ff9a);
      l.farAmp = 0.04f; l.mist = C(0x489ab06a); l.bank = C(0xff0a0c06);
      l.floorTop = C(0xff1a2412); l.floorBottom = C(0xff060904); l.rippleCol = C(0xffc8e8a0); l.reflect = 0.6f; l.waves = 0.4f; l.ripple = 0.8f;
      l.bladeFar = C(0xff1e2e16); l.bladeNear = C(0xff0e180a); l.bladeLen = 1.0f; l.bladeWidth = 1.2f; l.bladeCurve = 1.2f; l.density = 0.45f;
      pal(l, 0xffd0a040, 0xffe8d060, 0xffc8ff7a, 0xff8affb0, 0xff9fe4ff);
      l.aurora = 0.2f; l.auroraTintMix = 0.5f; l.auroraTint = C(0xffb0ff7a);
      l.discA = C(0xfffffbe0); l.discB = C(0xffc8c090); l.halo = C(0xffe8f0a0); l.haloSize = 1.2f; l.celX = 0.72f; l.celY = 0.30f;
      l.pBlink = 1.4f; l.pTint = 0.7f; l.pCol = C(0xfffff07a); l.fg = 1.3f; v[Swamp] = l; }
    { Look l = meadow(); l.name = "Savanna Sunset";
      l.skyTop = C(0xff1a0a20); l.skyMid = C(0xff8a3020); l.skyHorizon = C(0xffffb040); l.skyGlow = C(0x40ff8a20); l.stars = 0.f;
      l.farTop = C(0xff6a2a20); l.farBottom = C(0xff4a1a14); l.nearTop = C(0xff2a1008); l.nearBottom = C(0xff1a0804); l.rim = C(0x40ffd080);
      l.farAmp = 0.035f; l.farJag = 0.3f; l.nearAmp = 0.02f; l.mist = C(0x26ffa040); l.bank = C(0xff1a0804);
      l.floorTop = C(0xff3a1408); l.floorBottom = C(0xff100402); l.rippleCol = C(0xffffe0a0); l.reflect = 0.15f; l.waves = 0.f; l.ripple = 0.4f;
      l.bladeFar = C(0xff8a5a20); l.bladeNear = C(0xff4a2a0c); l.bladeLen = 1.3f; l.bladeCurve = 0.8f; l.tipTint = 0.6f;
      pal(l, 0xffff5a2a, 0xffff9e3d, 0xffffd27a, 0xfffff0b0, 0xffffc8a0);
      l.aurora = 0.f; l.sun = 1.f; l.discA = C(0xfffff4c0); l.discB = C(0xffff8a20); l.halo = C(0xffff8a20); l.haloSize = 2.f; l.coronaTint = 0.5f; l.craters = 0.f;
      l.celX = 0.50f; l.celY = 0.52f; l.celSize = 1.6f; l.aura = C(0xfffff0b0);
      l.pRise = -0.1f; l.pSky = 0.4f; l.pDrift = 1.5f; l.pBlink = 0.f; l.pTint = 0.7f; l.pCol = C(0xffffe0a0); l.fg = 0.2f; v[Savanna] = l; }
    { Look l = meadow(); l.name = "Rainforest Storm";
      l.skyTop = C(0xff020806); l.skyMid = C(0xff0a1a14); l.skyHorizon = C(0xff1a3a30); l.skyGlow = C(0x1a8affc0); l.stars = 0.f;
      l.farTop = C(0xff0e2a1e); l.farBottom = C(0xff0a2016); l.nearTop = C(0xff08180f); l.nearBottom = C(0xff05100a); l.rim = C(0x0d8affc0);
      l.farAmp = 0.12f; l.farJag = 0.4f; l.nearAmp = 0.06f; l.mist = C(0x4c6ab090); l.bank = C(0xff030a06);
      l.floorTop = C(0xff0e2018); l.floorBottom = C(0xff030805); l.reflect = 0.7f; l.waves = 0.8f; l.ripple = 1.4f;
      l.bladeFar = C(0xff0e2a18); l.bladeNear = C(0xff06160c); l.bladeLen = 1.2f; l.bladeWidth = 1.6f; l.bladeCurve = 1.4f; l.trees = 0.5f;
      pal(l, 0xffffd27a, 0xffc8ff7a, 0xff6affb0, 0xff6ae0ff, 0xffb197ff);
      l.aurora = 0.f; l.discA = C(0xffa0b8b0); l.discB = C(0xff506860); l.halo = C(0xff9fe4c0); l.haloSize = 0.8f; l.celX = 0.80f; l.celY = 0.20f;
      l.pRise = 2.6f; l.pSky = 1.f; l.pDrift = 0.3f; l.pBlink = 0.f; l.pStreak = 1.f; l.pSize = 0.8f; l.pTint = 0.8f; l.pCol = C(0xffa8d8ff);
      l.fg = 0.8f; v[Rainforest] = l; }
    { Look l = meadow(); l.name = "Abyssal Reef";
      l.skyTop = C(0xff000208); l.skyMid = C(0xff001428); l.skyHorizon = C(0xff003a5a); l.skyGlow = C(0x303ad0ff); l.stars = 0.35f;
      l.farTop = C(0xff002030); l.farBottom = C(0xff001424); l.nearTop = C(0xff000c18); l.nearBottom = C(0xff000810); l.rim = C(0x1a3affff);
      l.farAmp = 0.06f; l.farJag = 0.6f; l.mist = C(0x1a2ad0ff); l.bank = C(0xff00060c);
      l.floorTop = C(0xff001a2a); l.floorBottom = C(0xff000408); l.reflect = 0.3f; l.waves = 0.2f; l.rippleCol = C(0xffb0ffff);
      l.bladeFar = C(0xff003a3a); l.bladeNear = C(0xff001c20); l.bladeLen = 1.5f; l.bladeWidth = 1.3f; l.bladeCurve = 1.6f; l.density = 0.7f; l.tipTint = 0.6f;
      pal(l, 0xff3a7aff, 0xff3ad0ff, 0xff3affd0, 0xffb0ffea, 0xffff8fd8);
      l.aurora = 0.6f; l.auroraTintMix = 0.5f; l.auroraTint = C(0xff3ad0ff);
      l.sun = 0.5f; l.discA = C(0xffd0ffff); l.discB = C(0xff3ab0d0); l.halo = C(0xff3ad0ff); l.haloSize = 1.6f; l.craters = 0.f; l.celX = 0.52f; l.celY = 0.10f;
      l.pRise = -1.2f; l.pDrift = 0.3f; l.pBlink = 0.f; l.pSize = 1.3f; l.pTint = 0.6f; l.pCol = C(0xffb0ffff); l.fg = 0.f; v[Abyss] = l; }
    { Look l = meadow(); l.name = "Night City";
      l.skyTop = C(0xff04010a); l.skyMid = C(0xff1a0a18); l.skyHorizon = C(0xff6a3a28); l.skyGlow = C(0x40ff8a3a); l.stars = 0.45f;
      l.farTop = C(0xff1a1028); l.farBottom = C(0xff0a0614); l.nearTop = C(0xff120c1c); l.nearBottom = C(0xff08040c); l.rim = C(0x40ffc070);
      l.farAmp = 0.11f; l.farJag = 0.95f; l.nearAmp = 0.07f; l.nearJag = 0.9f;
      l.mist = C(0x28ff7a3a); l.bank = C(0xff0a0810);
      l.floorTop = C(0xff141018); l.floorBottom = C(0xff050308); l.rippleCol = C(0xffffc890); l.reflect = 0.7f; l.waves = 0.15f; l.ripple = 0.6f;
      l.bladeFar = C(0xff2a2030); l.bladeNear = C(0xff100c14); l.bladeLen = 1.15f; l.density = 0.7f; l.headGlow = 1.2f;
      pal(l, 0xffff5a3a, 0xffffb060, 0xffffe08a, 0xff8ad0ff, 0xffff80d0);
      l.aurora = 0.35f; l.auroraTintMix = 0.8f; l.auroraTint = C(0xffff7a3a);
      l.sun = 0.2f; l.discA = C(0xfffff0d0); l.discB = C(0xffc0a070); l.halo = C(0xffff9a50); l.haloSize = 1.3f; l.craters = 0.4f; l.celX = 0.78f; l.celY = 0.22f;
      l.pRise = 0.15f; l.pSky = 0.25f; l.pDrift = 1.4f; l.pBlink = 0.6f; l.pStreak = 0.55f; l.pSize = 1.1f; l.pTint = 0.55f; l.pCol = C(0xffffd090); l.fg = 0.9f; l.fgCol = C(0xff08060c); v[City] = l; }
    { Look l = meadow(); l.name = "Factory Yard";
      l.skyTop = C(0xff0c0806); l.skyMid = C(0xff2a1410); l.skyHorizon = C(0xff6a3020); l.skyGlow = C(0x38ff6a20); l.stars = 0.2f;
      l.farTop = C(0xff3a2418); l.farBottom = C(0xff1c100c); l.nearTop = C(0xff2a1810); l.nearBottom = C(0xff100808); l.rim = C(0x50ff8a40);
      l.farAmp = 0.09f; l.farJag = 0.7f; l.nearAmp = 0.05f; l.nearJag = 0.85f;
      l.mist = C(0x30a08070); l.bank = C(0xff140c0a);
      l.floorTop = C(0xff241818); l.floorBottom = C(0xff0a0606); l.rippleCol = C(0xffff8a40); l.reflect = 0.15f; l.waves = 0.f; l.ripple = 0.4f;
      l.bladeFar = C(0xff3a2018); l.bladeNear = C(0xff1a0c0a); l.bladeLen = 1.4f; l.bladeWidth = 1.2f; l.density = 0.55f; l.headGlow = 1.1f;
      pal(l, 0xffff3a10, 0xffff8a30, 0xffffc060, 0xffc0c0c8, 0xff80d0ff);
      l.aurora = 0.2f; l.auroraTintMix = 0.9f; l.auroraTint = C(0xffff6a20);
      l.sun = 0.85f; l.discA = C(0xffffe0a0); l.discB = C(0xffff6010); l.halo = C(0xffff4a10); l.haloSize = 1.4f; l.coronaTint = 0.6f; l.craters = 0.f; l.celX = 0.72f; l.celY = 0.20f;
      l.pRise = -0.4f; l.pSky = 0.35f; l.pDrift = 0.7f; l.pBlink = 0.8f; l.pStreak = 0.2f; l.pSize = 0.85f; l.pTint = 0.7f; l.pCol = C(0xffff8a30); l.fg = 0.85f; l.fgCol = C(0xff0c0806); v[Factory] = l; }
    { Look l = meadow(); l.name = "Signal Field";
      l.skyTop = C(0xff020008); l.skyMid = C(0xff0c0420); l.skyHorizon = C(0xff1a1840); l.skyGlow = C(0x3040ff80); l.stars = 0.7f;
      l.farTop = C(0xff141428); l.farBottom = C(0xff080814); l.nearTop = C(0xff0c0c1c); l.nearBottom = C(0xff04040c); l.rim = C(0x4030ff90);
      l.farAmp = 0.05f; l.farJag = 0.4f; l.nearAmp = 0.03f; l.nearJag = 0.5f;
      l.mist = C(0x2230ff80); l.bank = C(0xff060610);
      l.floorTop = C(0xff0c1020); l.floorBottom = C(0xff020208); l.rippleCol = C(0xff60ffc0); l.reflect = 0.25f; l.waves = 0.05f; l.ripple = 0.8f;
      l.bladeFar = C(0xff182028); l.bladeNear = C(0xff0a1014); l.bladeLen = 1.35f; l.bladeWidth = 0.7f; l.density = 0.5f; l.headGlow = 1.3f; l.shard = 0.8f;
      pal(l, 0xff20ff80, 0xff40ffd0, 0xff80c0ff, 0xffff40d0, 0xffffffa0);
      l.aurora = 0.85f; l.auroraTintMix = 0.55f; l.auroraTint = C(0xff40ff90);
      l.sun = 0.15f; l.discA = C(0xffd0ffe8); l.discB = C(0xff208060); l.halo = C(0xff40ff80); l.haloSize = 1.7f; l.coronaTint = 0.4f; l.craters = 0.15f; l.celX = 0.70f; l.celY = 0.18f;
      l.pRise = 0.f; l.pSky = 0.5f; l.pDrift = 0.4f; l.pBlink = 1.4f; l.pStreak = 0.15f; l.pSize = 0.7f; l.pTint = 0.65f; l.pCol = C(0xff80ffc0); l.fg = 0.7f; l.fgCol = C(0xff04060a); v[Signal] = l; }

    { Look l = meadow(); l.name = "Sunlit City";
      l.skyTop = C(0xff6aa0d8); l.skyMid = C(0xffb8d4ea); l.skyHorizon = C(0xfff2d8b0); l.skyGlow = C(0x55ffe8b0); l.stars = 0.f;
      l.farTop = C(0xff8aa8c0); l.farBottom = C(0xff6a8898); l.nearTop = C(0xff5a7080); l.nearBottom = C(0xff3a4850); l.rim = C(0x30fff0d0);
      l.farAmp = 0.055f; l.farJag = 0.55f; l.nearAmp = 0.03f; l.nearJag = 0.7f;
      l.mist = C(0x28fff0d0); l.bank = C(0xff3a3a38);
      l.floorTop = C(0xff8a8880); l.floorBottom = C(0xff3a3834); l.rippleCol = C(0xfffff0c0); l.reflect = 0.15f; l.waves = 0.f; l.ripple = 0.2f;
      l.bladeFar = C(0xff4a5a48); l.bladeNear = C(0xff2a3028); l.bladeLen = 0.7f; l.density = 0.25f; l.headGlow = 0.6f;
      pal(l, 0xffffc070, 0xffffe0a0, 0xff80c8ff, 0xfff0f4ff, 0xffff9060);
      l.aurora = 0.08f; l.auroraTintMix = 0.8f; l.auroraTint = C(0xffffe0a0);
      l.sun = 1.f; l.discA = C(0xfffff8e0); l.discB = C(0xffffc060); l.halo = C(0xffffe8a0); l.haloSize = 1.9f; l.coronaTint = 0.25f; l.craters = 0.f;
      l.celX = 0.68f; l.celY = 0.16f; l.celSize = 1.15f;
      l.pRise = -0.15f; l.pSky = 0.55f; l.pDrift = 1.1f; l.pBlink = 0.3f; l.pStreak = 0.f; l.pSize = 0.7f; l.pTint = 0.35f; l.pCol = C(0xfffff0d0);
      l.fg = 0.7f; l.fgCol = C(0xff1a1814); v[DayCity] = l; }
    { Look l = meadow(); l.name = "Park Promenade";
      l.skyTop = C(0xff3a6a9a); l.skyMid = C(0xff7aaa9a); l.skyHorizon = C(0xffd8e8b0); l.skyGlow = C(0x40ffe8a0); l.stars = 0.05f;
      l.farTop = C(0xff4a6a48); l.farBottom = C(0xff2a3a28); l.nearTop = C(0xff3a4a30); l.nearBottom = C(0xff1c2418); l.rim = C(0x28e8ffc0);
      l.farAmp = 0.05f; l.farJag = 0.15f; l.nearAmp = 0.03f; l.nearJag = 0.1f;
      l.mist = C(0x22d0e8b0); l.bank = C(0xff2a3218);
      l.floorTop = C(0xff6a7a48); l.floorBottom = C(0xff2a2818); l.rippleCol = C(0xffe8f0a0); l.reflect = 0.05f; l.waves = 0.f; l.ripple = 0.15f;
      l.bladeFar = C(0xff3a5a30); l.bladeNear = C(0xff1a2814); l.bladeLen = 0.85f; l.density = 0.45f; l.headGlow = 0.7f; l.trees = 0.8f;
      pal(l, 0xff88c060, 0xffe8d070, 0xffffb070, 0xfff0e8d0, 0xff70b0ff);
      l.aurora = 0.12f; l.auroraTintMix = 0.6f; l.auroraTint = C(0xffc0e080);
      l.sun = 0.85f; l.discA = C(0xfffff4d0); l.discB = C(0xffffc878); l.halo = C(0xffffe0a0); l.haloSize = 1.45f; l.coronaTint = 0.2f; l.craters = 0.f;
      l.celX = 0.78f; l.celY = 0.20f; l.celSize = 0.95f;
      l.pRise = -0.2f; l.pSky = 0.3f; l.pDrift = 0.8f; l.pBlink = 0.5f; l.pStreak = 0.f; l.pSize = 0.85f; l.pTint = 0.25f; l.pCol = C(0xfffff0b0);
      l.fg = 0.8f; l.fgCol = C(0xff12180c); v[Park] = l; }
    { Look l = meadow(); l.name = "Radio Ridge";
      l.skyTop = C(0xff081428); l.skyMid = C(0xff1a3a5a); l.skyHorizon = C(0xffc07040); l.skyGlow = C(0x40ff9050); l.stars = 0.45f;
      l.farTop = C(0xff2a3848); l.farBottom = C(0xff141c24); l.nearTop = C(0xff1c242c); l.nearBottom = C(0xff0c1014); l.rim = C(0x30ffc070);
      l.farAmp = 0.07f; l.farJag = 0.35f; l.nearAmp = 0.04f; l.nearJag = 0.4f;
      l.mist = C(0x22ffb080); l.bank = C(0xff12161a);
      l.floorTop = C(0xff2a2c28); l.floorBottom = C(0xff0c0e10); l.rippleCol = C(0xffffc070); l.reflect = 0.08f; l.waves = 0.f; l.ripple = 0.3f;
      l.bladeFar = C(0xff243038); l.bladeNear = C(0xff12181c); l.bladeLen = 1.2f; l.bladeWidth = 0.6f; l.density = 0.35f; l.headGlow = 1.1f;
      pal(l, 0xffff7030, 0xffffc060, 0xff70c8ff, 0xffe8f0ff, 0xffff4060);
      l.aurora = 0.35f; l.auroraTintMix = 0.5f; l.auroraTint = C(0xffff9040);
      l.sun = 0.7f; l.discA = C(0xffffe0c0); l.discB = C(0xffff7020); l.halo = C(0xffff8040); l.haloSize = 1.55f; l.coronaTint = 0.45f; l.craters = 0.f;
      l.celX = 0.22f; l.celY = 0.22f; l.celSize = 0.85f;
      l.pRise = -1.f; l.pSky = 0.7f; l.pDrift = 0.35f; l.pBlink = 0.6f; l.pStreak = 0.f; l.pSize = 1.15f; l.pTint = 0.4f; l.pCol = C(0xffffd0a0);
      l.fg = 0.55f; l.fgCol = C(0xff0a0c10); v[Radio] = l; }
    { Look l = meadow(); l.name = "Vinyl Vale";
      l.skyTop = C(0xff1a0810); l.skyMid = C(0xff4a1820); l.skyHorizon = C(0xffc06030); l.skyGlow = C(0x48ffb060); l.stars = 0.25f;
      l.farTop = C(0xff3a2018); l.farBottom = C(0xff1a0c0a); l.nearTop = C(0xff2a1410); l.nearBottom = C(0xff120808); l.rim = C(0x40ffd080);
      l.farAmp = 0.045f; l.farJag = 0.05f; l.nearAmp = 0.028f; l.nearJag = 0.0f;
      l.mist = C(0x22ffc080); l.bank = C(0xff1a0c0a);
      l.floorTop = C(0xff2a1814); l.floorBottom = C(0xff0a0606); l.rippleCol = C(0xffffd090); l.reflect = 0.35f; l.waves = 0.15f; l.ripple = 0.7f;
      l.bladeFar = C(0xff3a2018); l.bladeNear = C(0xff1a0c08); l.bladeLen = 0.6f; l.density = 0.2f; l.headGlow = 0.9f;
      pal(l, 0xffff6a30, 0xffffc060, 0xffe8c8a0, 0xffffe8c0, 0xffc04030);
      l.aurora = 0.3f; l.auroraTintMix = 0.75f; l.auroraTint = C(0xffffb060);
      l.sun = 0.55f; l.discA = C(0xffffe0b0); l.discB = C(0xffa04020); l.halo = C(0xffffa050); l.haloSize = 1.35f; l.coronaTint = 0.4f; l.craters = 0.35f;
      l.celX = 0.76f; l.celY = 0.18f; l.celSize = 1.05f;
      l.pRise = 0.15f; l.pSky = 0.4f; l.pDrift = 0.5f; l.pBlink = 0.7f; l.pStreak = 0.05f; l.pSize = 0.55f; l.pTint = 0.5f; l.pCol = C(0xffffe0b0);
      l.fg = 0.5f; l.fgCol = C(0xff0c0604); v[Tape] = l; }
    { Look l = meadow(); l.name = "Grain Bloom";
      l.skyTop = C(0xff1a1030); l.skyMid = C(0xff204060); l.skyHorizon = C(0xff806040); l.skyGlow = C(0x00ffffff); l.stars = 0.f;
      l.farTop = C(0x00000000); l.farBottom = C(0x00000000); l.nearTop = C(0x00000000); l.nearBottom = C(0x00000000); l.rim = C(0x00000000);
      l.farAmp = 0.f; l.farJag = 0.f; l.nearAmp = 0.f; l.nearJag = 0.f;
      l.mist = C(0x00ffffff); l.bank = C(0x00000000);
      l.floorTop = C(0x00000000); l.floorBottom = C(0x00000000); l.rippleCol = C(0xffffffff); l.reflect = 0.f; l.waves = 0.f; l.ripple = 0.f;
      l.bladeFar = C(0x00000000); l.bladeNear = C(0x00000000); l.bladeLen = 0.f; l.density = 0.f; l.headGlow = 0.f; l.fg = 0.f;
      pal(l, 0xffff6a4a, 0xffffd070, 0xff50e0c0, 0xff70a0ff, 0xffe070ff);
      l.aurora = 0.f; l.auroraTintMix = 0.f; l.auroraTint = C(0xff80e0ff);
      l.sun = 0.f; l.celSize = 0.f; l.haloSize = 0.f; l.craters = 0.f; l.discA = C(0x00000000); l.discB = C(0x00000000); l.halo = C(0x00000000); l.aura = C(0x00000000);
      l.pRise = 0.f; l.pSky = 1.f; l.pDrift = 0.6f; l.pBlink = 1.6f; l.pStreak = 0.f; l.pSize = 0.45f; l.pTint = 0.55f; l.pCol = C(0xffffffff);
      l.fgCol = C(0x00000000); v[Grain] = l; }
    return v;
}

const Look& get(int id)
{
    static const std::vector<Look> looks = build();
    return looks[(size_t) jlimit(0, (int) Count - 1, id)];
}

String name(int id) { return get(id).name; }

// keyword table: index = biome id
static const char* const keywords[Count] = {
    "meadow field grass cricket insect frog pond night summer moon",
    "desert sand dune dry arid sahara",
    "snow ice icy glacier frost cold winter arctic tundra blizzard white",
    "ocean sea seaside surf wave beach shore coast tide gull",
    "forest wood tree leaf leaves bird pine owl",
    "mountain alpine wind breath peak dawn",
    "fire lava volcan crackle burn ember camp flame",
    "crystal glass chime metal cave shimmer granular bell",
    "swamp bog marsh mud drip",
    "savanna sun warm analog dust vintage",
    "rain jungle storm thunder drop tropical",
    "underwater water deep bubble hydro sonar whale abyss reef river stream",
    "city urban street traffic siren train tram skyline balcony night-traffic",
    "machine factory industrial motor engine steam workshop mechanical",
    "electric digital glitch hum beep monitor dial static",
    "daytime midday daylight noon sunlit boulevard haze",
    "park cafe bicycle bike bench promenade picnic patio cyclist awning playground garden walk square market crowd theatre",
    "radio transmission antenna satellite dish transceiver walkie sonde balloon shortwave broadcast transmitter",
    "tape vinyl cassette acetate turntable stylus flutter hiss",
    "noise dither grain pink",
};

// earliest keyword occurrence wins (so "Rain on Leaves" -> rain, not leaves); ties -> longer keyword
static int bestKeyword(const String& text)
{
    const String s = text.toLowerCase();
    int best = -1, bestPos = 1 << 30, bestLen = 0;
    for (int b = 0; b < Count; ++b) {
        StringArray words; words.addTokens(keywords[b], " ", "");
        for (auto& w : words) {
            int p = s.indexOf(w);
            while (p > 0 && CharacterFunctions::isLetter(s[p - 1])) p = s.indexOf(p + 1, w);   // keywords must start a word
            if (p >= 0 && (p < bestPos || (p == bestPos && w.length() > bestLen))) { best = b; bestPos = p; bestLen = w.length(); }
        }
    }
    return best;
}


int fromCategory(const String& group)
{
    const String g = group.trim().toLowerCase();
    if (g == "city day") return DayCity;
    if (g == "people & places" || g == "people and places") return Park;
    if (g == "radio & transmission" || g == "radio and transmission") return Radio;
    if (g == "tape & vinyl" || g == "tape and vinyl") return Tape;
    if (g == "noise") return Grain;
    if (g == "electric & digital" || g == "electric and digital") return Signal;
    if (g == "city night & traffic" || g == "city night and traffic") return City;
    if (g == "machines") return Factory;
    return -1;
}

int fromWord(const String& word)
{
    const String w = word.trim().toLowerCase();
    if (w.isEmpty()) return -1;
    if (const int c = fromCategory(word); c >= 0) return c;
    for (int b = 0; b < Count; ++b)
        if (get(b).name.toLowerCase() == w || get(b).name.toLowerCase().contains(w)) return b;
    return bestKeyword(w);
}

int resolve(const String& name, const String& tag, const String& group, bool procedural)
{
    if (procedural) {
        if (name == "White Noise") return Tundra;
        if (name == "Pink Noise") return Meadow;
        if (name == "Vinyl Crackle") return Volcanic;
    }
    if (const int t = fromWord(tag); t >= 0) return t;
    if (const int g = fromWord(group); g >= 0) return g;
    if (const int k = bestKeyword(name); k >= 0) return k;
    uint32 h = 2166136261u;                                   // FNV-1a: the same file always lands in the same biome
    for (auto c : name.toLowerCase()) { h ^= (uint32) c; h *= 16777619u; }
    return (int) (h % (uint32) Count);
}
}
