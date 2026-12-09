// Per-biome scenery for the hero display. Each biome has its own flora (standing on log-frequency positions:
// height / glow = that band of the TEXTURE spectrum), its own ground and floor (water, sand, ice, lava, stone,
// forest floor, cracked earth, seabed), its own impact for input transients and its own framing foreground.
// Sway comes from the INPUT (wind = envelope, gusts, transient shiver).
#include "Meadow.h"
#include "Theme.h"

using namespace juce;
using B = biome::Id;

namespace {
inline float sq(float x) { return x * x; }
inline Colour mulA(Colour c, float a) { return c.withMultipliedAlpha(jlimit(0.f, 1.f, a)); }

Image grainTile()
{
    static Image img;
    if (img.isValid()) return img;
    img = Image(Image::ARGB, 128, 128, false);
    Random rng(0x9a15e);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float n = rng.nextFloat();
            const juce::uint8 v = (juce::uint8) (30.f + n * 225.f);
            const juce::uint8 a = (juce::uint8) (18.f + n * 90.f);
            img.setPixelAt(x, y, Colour::fromRGBA(v, v, v, a));
        }
    return img;
}


Path bladeShape(float rx, float ry, Point<float> tip, float w, float curve)
{
    const Point<float> root { rx, ry };
    const float len = root.getDistanceFrom(tip);
    const Point<float> curved { rx + (tip.x - rx) * 0.30f, ry - len * 0.55f };
    const Point<float> straight = (root + tip) * 0.5f;
    const Point<float> ctrl = straight + (curved - straight) * jmin(1.f, curve);
    Path p;
    p.startNewSubPath(rx - w * 0.5f, ry);
    p.quadraticTo(ctrl.x - w * 0.35f, ctrl.y, tip.x, tip.y);
    p.quadraticTo(ctrl.x + w * 0.35f, ctrl.y, rx + w * 0.5f, ry);
    p.closeSubPath();
    return p;
}

// a leaf pointing up from (0,0) to (0,-len)
void addLeaf(Path& p, float len, float wid, const AffineTransform& tr)
{
    Path l;
    l.startNewSubPath(0.f, 0.f);
    l.quadraticTo(-wid, -len * 0.42f, 0.f, -len);
    l.quadraticTo(wid, -len * 0.42f, 0.f, 0.f);
    l.closeSubPath();
    p.addPath(l, tr);
}

// a jagged line between two points (cracks)
void jagged(Path& p, Random& r, Point<float> a, Point<float> b, int steps, float jit)
{
    p.startNewSubPath(a);
    for (int i = 1; i <= steps; ++i) {
        const float t = (float) i / (float) steps;
        Point<float> q = a + (b - a) * t;
        if (i < steps) q += Point<float>((r.nextFloat() - 0.5f) * jit, (r.nextFloat() - 0.5f) * jit * 0.4f);
        p.lineTo(q);
    }
}
}

float MeadowView::swayAt(float x01, float ph, float stiff) const
{
    const float tt = (float) t;
    const float s = 0.045f * std::sin(tt * 0.9f + ph) + env * 0.30f * std::sin(windPhase + x01 * 7.f + ph * 0.5f)
                  + gustAmp * 0.5f * std::exp(-sq((x01 - gustPos) * 5.f)) + shiver * 0.11f * std::sin(tt * 23.f + ph * 9.f);
    return s / stiff;
}

Point<float> MeadowView::celCentre() const
{
    // keep the corona clear of the level read-outs in the top-right corner
    const float W = (float) getWidth(), H = (float) getHeight();
    const auto& L = cur;
    Point<float> c { L.celX * W, L.celY * H };
    const float reach = moonR * L.celSize + 64.f;
    const float textTop = 62.f, textLeft = W - 345.f;
    if (c.y - reach < textTop && c.x + reach > textLeft) {
        c.y = jmin(c.y + 26.f, jmax(c.y, textTop + reach));                                // a little lower ...
        if (c.y - reach < textTop) c.x = jmax(W * 0.42f, jmin(c.x, textLeft - reach));   // ... and to the left if still needed
    }
    return c;
}

// ------------------------------------------------------------------------------------------------ layout
void MeadowView::buildScenery()
{
    const float W = (float) getWidth(), H = (float) getHeight(), u = H / 430.f;
    if (W <= 0.f || H <= 0.f) return;
    Random r(0xb10e5);
    for (auto& v : props) v.clear();
    const float g0 = groundY - 0.012f * H, g1 = groundY + 0.024f * H;   // plants stand here
    const float f0 = waterY + 8.f * u, f1 = H - 16.f * u;               // things lying on the floor
    auto add = [&](int st, int kind, int n, float y0, float y1, float x0 = 0.f, float x1 = 1.f) {
        for (int i = 0; i < n; ++i) {
            Prop p; p.kind = kind; p.x = x0 + (x1 - x0) * (((float) i + r.nextFloat()) / (float) n);   // stratified: evenly spread
            p.d = r.nextFloat(); p.y = y0 + (y1 - y0) * p.d; p.s = r.nextFloat(); p.seed = r.nextFloat(); p.phase = r.nextFloat() * 6.283f;
            p.band = jlimit(0, nb - 1, (int) (p.x * (float) nb));
            props[(size_t) st].push_back(p);
        }
    };
    add(B::Dunes, 0, 8, g0 - 4.f * u, g0 + 6.f * u, 0.04f, 0.96f);  add(B::Dunes, 1, 26, g0, g1);  add(B::Dunes, 2, 8, f0, f1);
    add(B::Tundra, 0, 15, g0, g1, 0.03f, 0.97f);  add(B::Tundra, 1, 40, g0, g1);
    add(B::Coast, 0, 7, g0 + 4.f * u, g1);  add(B::Coast, 1, 26, g0, g1);
    add(B::Forest, 0, 30, g0, g1);  add(B::Forest, 2, 16, f0, f1);  add(B::Forest, 3, 11, f0, f1 - 10.f * u);
    add(B::Alpine, 0, 9, g0, g1);  add(B::Alpine, 1, 54, g0, g1);  add(B::Alpine, 2, 26, g0, g1);  add(B::Alpine, 3, 30, f0, f1);
    add(B::Volcanic, 0, 24, g0, g1);
    add(B::Crystal, 0, 17, g0, g1);
    add(B::Swamp, 1, 3, g0 - 4.f * u, g0);  add(B::Swamp, 0, 13, g0 + 6.f * u, g1 + 8.f * u);  add(B::Swamp, 2, 15, f0, f1);
    add(B::Savanna, 0, 3, g0 - 3.f * u, g0);
    add(B::Rainforest, 1, 6, g0 - 6.f * u, g0 - 2.f * u);  add(B::Rainforest, 0, 22, g0, g1);
    add(B::Abyss, 0, 12, g0, g1);  add(B::Abyss, 1, 10, g0, g1);  add(B::Abyss, 2, 13, g0 + 4.f * u, g1 + 12.f * u);
    add(B::City, 0, 18, g0 - 2.f * u, g0 + 4.f * u, 0.02f, 0.98f);  add(B::City, 1, 11, g0, g1, 0.04f, 0.96f);
    add(B::Factory, 0, 9, g0 - 8.f * u, g0, 0.06f, 0.94f);  add(B::Factory, 1, 14, g0, g1);
    add(B::Signal, 0, 10, g0 - 4.f * u, g0 + 2.f * u, 0.05f, 0.95f);  add(B::Signal, 1, 8, g0, g1);
    add(B::DayCity, 0, 16, g0 - 2.f * u, g0 + 4.f * u, 0.02f, 0.98f); add(B::DayCity, 1, 9, g0, g1, 0.05f, 0.95f); add(B::DayCity, 2, 14, g0 - 20.f * u, g0 - 4.f * u);
    add(B::Park, 0, 9, g0 - 6.f * u, g0 + 2.f * u, 0.04f, 0.96f); add(B::Park, 1, 7, g0, g1, 0.08f, 0.92f); add(B::Park, 2, 6, g0, g1, 0.06f, 0.94f);
    add(B::Radio, 0, 6, g0 - 4.f * u, g0 + 2.f * u, 0.06f, 0.94f); add(B::Radio, 1, 5, g0 - 8.f * u, g0, 0.10f, 0.90f); add(B::Radio, 2, 7, g0 - 80.f * u, g0 - 20.f * u, 0.08f, 0.92f);
    add(B::Tape, 0, 3, g0 - 10.f * u, g0, 0.12f, 0.88f);
    { auto& v = props[(size_t) B::Savanna]; const float xs[3] = { 0.17f, 0.57f, 0.83f };
      for (size_t i = 0; i < v.size(); ++i) { v[i].x = xs[i % 3]; v[i].band = 3 + (int) i * 2; } }
    { const float xs[3] = { 0.10f, 0.34f, 0.57f }; int i = 0;
      for (auto& p : props[(size_t) B::Swamp]) if (p.kind == 1) { p.x = xs[i % 3]; p.band = 2 + i; ++i; } }
    for (auto& v : props) std::stable_sort(v.begin(), v.end(), [](const Prop& a, const Prop& b) { return a.y < b.y; });

    // ground strips (the near bank between the plants and the floor)
    for (auto& bp : banks) bp = bank;
    auto strip = [&](std::function<float(float)> y) {
        Path p; p.startNewSubPath(0.f, H);
        for (float x = 0.f; x <= W + 6.f; x += 6.f) p.lineTo(x, y(x));
        p.lineTo(W + 6.f, H); p.closeSubPath(); return p;
    };
    banks[B::Dunes] = strip([&](float x) { return groundY - 1.f * u - 10.f * u * sq(std::sin(x * 0.0058f + 0.4f)) - 4.f * u * std::sin(x * 0.017f + 1.3f); });
    banks[B::Tundra] = strip([&](float x) { return groundY + 4.f * u - 7.f * u * sq(std::sin(x * 0.0095f + 0.8f)) - 3.f * u * std::sin(x * 0.027f + 0.2f); });
    banks[B::Coast] = strip([&](float x) { return groundY + 0.022f * H + 2.f * u * std::sin(x * 0.012f); });
    { Random jr(77); banks[B::Volcanic] = strip([&](float) { return groundY + 0.016f * H + (jr.nextFloat() - 0.5f) * 7.f * u; }); }
    { Random jr(78); banks[B::Crystal] = strip([&](float x) { return groundY + 0.016f * H - 4.f * u * std::abs(std::sin(x * 0.031f)) + (jr.nextFloat() - 0.5f) * 3.f * u; }); }
    banks[B::Abyss] = strip([&](float x) { return groundY + 0.02f * H - 6.f * u * std::abs(std::sin(x * 0.019f + 0.3f)) - 3.f * u * std::abs(std::sin(x * 0.061f)); });
    banks[B::Savanna] = strip([&](float x) { return groundY + 0.02f * H + 1.5f * u * std::sin(x * 0.02f); });
    banks[B::City] = strip([&](float x) { return groundY + 0.018f * H + 1.2f * u * std::sin(x * 0.015f); });
    banks[B::Factory] = strip([&](float x) { return groundY + 0.016f * H + (std::fmod(x * 0.04f, 1.f) < 0.7f ? 0.f : 3.f * u); });
    banks[B::Signal] = strip([&](float x) { return groundY + 0.018f * H + 2.f * u * std::sin(x * 0.04f); });
    banks[B::DayCity] = strip([&](float x) { return groundY + 0.018f * H + 1.0f * u * std::sin(x * 0.012f); });
    banks[B::Park] = strip([&](float x) { return groundY + 0.016f * H + 2.0f * u * std::sin(x * 0.018f + 0.6f); });
    banks[B::Radio] = strip([&](float x) { return groundY + 0.02f * H + 3.f * u * std::sin(x * 0.011f); });
    banks[B::Tape] = strip([&](float x) { return groundY + 0.014f * H + 2.5f * u * std::sin(x * 0.008f); });
    banks[B::Grain] = Path();

    // floor details
    const float fh = H - waterY;
    iceCracks.clear(); needles.clear(); earthCracks.clear(); lavaSegs.clear(); duckweed.clear();
    for (int i = 0; i < 16; ++i) {
        const Point<float> a { r.nextFloat() * W, waterY + 6.f * u + r.nextFloat() * (fh - 20.f * u) };
        const float ang = (r.nextFloat() - 0.5f) * 1.2f, len = (40.f + 90.f * r.nextFloat()) * u;
        const Point<float> b = a + Point<float>(std::cos(ang) * len, std::sin(ang) * len * 0.25f);
        jagged(iceCracks, r, a, b, 6, 10.f * u);
        if (r.nextFloat() < 0.6f) jagged(iceCracks, r, (a + b) * 0.5f, (a + b) * 0.5f + Point<float>((r.nextFloat() - 0.5f) * 50.f * u, 8.f * u * r.nextFloat()), 3, 6.f * u);
    }
    for (int i = 0; i < 300; ++i) {
        const Point<float> a { r.nextFloat() * W, waterY + 3.f * u + std::pow(r.nextFloat(), 0.8f) * (fh - 6.f * u) };
        const float ang = r.nextFloat() * 6.283f, len = (2.5f + 4.f * r.nextFloat()) * u * (0.6f + 0.6f * (a.y - waterY) / fh);
        needles.startNewSubPath(a); needles.lineTo(a + Point<float>(std::cos(ang) * len, std::sin(ang) * len * 0.5f));
    }
    // cracked earth: rows of jagged lines (closer together near the horizon) + connectors
    std::vector<float> rows;
    for (int k = 0; k < 7; ++k) rows.push_back(waterY + 4.f * u + std::pow((float) k / 6.f, 1.5f) * (fh - 8.f * u));
    for (size_t k = 0; k < rows.size(); ++k) {
        jagged(earthCracks, r, { -10.f, rows[k] }, { W + 10.f, rows[k] + (r.nextFloat() - 0.5f) * 4.f * u }, 40, 9.f * u);
        if (k + 1 < rows.size()) {
            const float cell = (30.f + 60.f * (float) k) * u;
            for (float x = r.nextFloat() * cell; x < W; x += cell * (0.6f + 0.8f * r.nextFloat()))
                jagged(earthCracks, r, { x, rows[k] }, { x + (r.nextFloat() - 0.5f) * cell * 0.5f, rows[k + 1] }, 3, 5.f * u);
        }
    }
    // lava: a network of glowing fissures, each segment tied to the band under it
    for (int k = 0; k < 5; ++k) {
        float y = waterY + 6.f * u + std::pow((float) k / 4.f, 1.3f) * (fh - 18.f * u);
        Point<float> p { -10.f, y };
        while (p.x < W + 10.f) {
            const Point<float> q { p.x + (14.f + 26.f * r.nextFloat()) * u * (1.f + 0.5f * (float) k), jlimit(waterY + 2.f, H - 4.f, p.y + (r.nextFloat() - 0.5f) * 10.f * u) };
            lavaSegs.push_back({ p, q, jlimit(0, nb - 1, (int) (p.x / W * (float) nb)), r.nextFloat() * 6.283f });
            if (k < 4 && r.nextFloat() < 0.22f) {
                const Point<float> d { q.x + (r.nextFloat() - 0.5f) * 30.f * u, q.y + (12.f + 20.f * (float) k) * u };
                lavaSegs.push_back({ q, d, jlimit(0, nb - 1, (int) (q.x / W * (float) nb)), r.nextFloat() * 6.283f });
            }
            p = q;
        }
    }
    for (int i = 0; i < 170; ++i) duckweed.push_back({ r.nextFloat() * W, waterY + 3.f * u + std::pow(r.nextFloat(), 1.3f) * (fh - 10.f * u) });
}

// ------------------------------------------------------------------------------------------------ flora
void MeadowView::drawBlades(Graphics& g, const biome::Look& S, float a, float grow, bool primary, int headStyle)
{
    const float W = (float) getWidth(), u = (float) getHeight() / 430.f;
    for (int layer = 0; layer < 2; ++layer) {
        for (size_t i = 0; i < blades.size(); ++i) {
            const auto& b = blades[i]; if (b.layer != layer) continue;
            const float vis = jlimit(0.f, 1.f, (S.density + 0.05f - b.keep) * 10.f) * a;
            if (vis <= 0.f) continue;
            const Point<float> root { b.x * W, b.base };
            const Point<float> tip = root + (tips[i] - root) * grow;
            const Colour base = layer == 0 ? S.bladeFar.interpolatedWith(S.bladeFar.brighter(0.25f), b.tone) : S.bladeNear.interpolatedWith(S.bladeNear.brighter(0.3f), b.tone);
            const float l = tex[(size_t) b.band];
            const Colour tipC = base.interpolatedWith(S.spectrum((float) b.band / (float) (nb - 1)), jmin(1.f, (layer == 0 ? 0.18f : 0.28f) * (0.5f + S.tipTint * 1.7f) + 0.42f * l));
            g.setGradientFill(ColourGradient(base.withMultipliedAlpha(vis), root.x, root.y, tipC.withMultipliedAlpha(vis), tip.x, tip.y, false));
            g.fillPath(bladeShape(root.x, root.y, tip, b.w * S.bladeWidth, S.bladeCurve));
        }
        for (size_t i = 0; i < blades.size(); ++i) {
            const auto& b = blades[i]; if (b.layer != layer || !b.head) continue;
            const float vis = jlimit(0.f, 1.f, (S.density + 0.05f - b.keep) * 10.f) * S.headGlow * a;
            if (vis <= 0.01f) continue;
            const Point<float> root { b.x * W, b.base };
            const Point<float> tip = root + (tips[i] - root) * grow;
            const float l = tex[(size_t) b.band];
            const Colour col = S.spectrum((float) b.band / (float) (nb - 1));
            const float k = (layer == 0 ? 0.75f : 1.f) * vis;
            if (primary && vis > 0.4f) emit.push_back({ tip, b.band });
            if (headStyle == 1) {            // wheat-like seed heads (savanna)
                const Point<float> dir = (tip - root) / jmax(1.f, root.getDistanceFrom(tip));
                const float hl = (7.f + 7.f * l) * u * (layer == 0 ? 0.7f : 1.f);
                Path h; h.addEllipse(-1.7f * u, -hl, 3.4f * u, hl);
                g.setColour(col.interpolatedWith(Colour(0xffffd27a), 0.5f).withAlpha((0.45f + 0.5f * l) * vis));
                g.fillPath(h, AffineTransform::rotation(std::atan2(dir.x, -dir.y)).translated(tip));
                light.splat(tip.x, tip.y, (3.f + 7.f * l), col, (0.04f + 0.35f * l) * k);
            } else {
                light.splat(tip.x, tip.y, (4.f + 12.f * l) * (layer == 0 ? 0.75f : 1.f), col, (0.08f + 0.62f * l) * k);
                const float cr = (1.0f + 1.3f * l) * (layer == 0 ? 0.75f : 1.f);
                g.setColour(col.brighter(0.5f).withAlpha((0.30f + 0.70f * l) * vis));
                g.fillEllipse(tip.x - cr, tip.y - cr, 2.f * cr, 2.f * cr);
            }
        }
    }
}

void MeadowView::paintFlora(Graphics& g, int style, float a, float grow, float bankA, bool primary)
{
    if (a <= 0.003f) return;
    const auto& S = biome::get(style);
    const float W = (float) getWidth(), H = (float) getHeight(), u = H / 430.f, tt = (float) t;
    auto& P = props[(size_t) style];
    auto lv = [&](const Prop& p) { return tex[(size_t) p.band]; };
    auto spec = [&](int band) { return S.spectrum((float) band / (float) (nb - 1)); };
    auto depth = [&](const Prop& p) { return (0.62f + 0.38f * p.d) * 1.65f; };
    auto fillBank = [&](Colour top, Colour bottom, Colour rim) {
        const auto& bp = banks[(size_t) style];
        const float y0 = bp.getBounds().getY();
        g.setGradientFill(ColourGradient(mulA(top, bankA), 0.f, y0, mulA(bottom, bankA), 0.f, waterY + 4.f, false));
        g.fillPath(bp);
        if (rim.getAlpha() > 0) { g.setColour(mulA(rim, bankA)); g.strokePath(bp, PathStrokeType(1.2f * u)); }
    };

    switch (style) {
    default:
    case B::Meadow:
        drawBlades(g, S, a, grow, primary, 0);
        g.setColour(mulA(S.bank, bankA)); g.fillPath(banks[(size_t) style]);
        break;

    case B::Dunes: {
        // the dune crest behind the plants, lit by the low sun; sand blows off it
        fillBank(Colour(0xff8a4a2a), Colour(0xff3a1b10), Colour(0x66ffc890));
        for (int k = 0; k < 14; ++k) {
            const float x = std::fmod((float) k * 97.f + tt * (30.f + 90.f * env), W + 80.f) - 40.f;
            const float y = groundY - 1.f * u - 10.f * u * sq(std::sin(x * 0.0058f + 0.4f)) - 4.f * u * std::sin(x * 0.017f + 1.3f);
            light.splat(x, y - 2.f * u, (14.f + 20.f * env) * u, Colour(0xffffc890), (0.05f + 0.25f * env + 0.15f * texLvl) * a, 0.25f);
        }
        for (auto& p : P) {
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 2.f);
            if (p.kind == 0) {        // saguaro
                const float h = (0.06f + 0.07f * p.s) * H * depth(p) * (0.75f + 0.45f * l) * grow, w = jmax(3.f, h * 0.13f);
                Path c;
                c.addRoundedRectangle(x - w * 0.5f, p.y - h, w, h, w * 0.5f);
                if (p.seed > 0.25f) { c.addRoundedRectangle(x - w * 1.7f, p.y - h * 0.44f, w * 1.7f, w * 0.75f, w * 0.37f); c.addRoundedRectangle(x - w * 1.7f, p.y - h * 0.74f, w * 0.75f, h * 0.32f, w * 0.37f); }
                if (p.seed < 0.75f) { c.addRoundedRectangle(x, p.y - h * 0.56f, w * 1.6f, w * 0.75f, w * 0.37f); c.addRoundedRectangle(x + w * 0.85f, p.y - h * 0.80f, w * 0.75f, h * 0.27f, w * 0.37f); }
                const auto tr = AffineTransform::rotation(sw * 0.12f, x, p.y);
                g.setColour(mulA(Colour(0xff2a1a10).interpolatedWith(Colour(0xff3a2a14), p.d), a)); g.fillPath(c, tr);
                g.setColour(mulA(Colour(0xffffb070), a * (0.25f + 0.35f * l))); g.strokePath(c, PathStrokeType(0.9f), tr);
                const auto top = Point<float>(x, p.y - h).transformedBy(tr);
                light.splat(top.x, top.y, (4.f + 8.f * l) * u, spec(p.band), (0.06f + 0.6f * l) * a);
                g.setColour(mulA(spec(p.band).brighter(0.4f), a * (0.4f + 0.6f * l))); g.fillEllipse(top.x - 1.6f * u, top.y - 1.6f * u, 3.2f * u, 3.2f * u);
                if (primary) emit.push_back({ top, p.band });
            } else if (p.kind == 1) { // dry scrub: radiating twigs with tiny dry flowers
                const float len = (7.f + 12.f * p.s) * u * depth(p) * (0.6f + 0.7f * l) * grow;
                Path tw;
                for (int k = 0; k < 7; ++k) {
                    const float ang = -1.25f + 2.5f * (float) k / 6.f + sw * 0.6f + 0.15f * std::sin(p.phase + (float) k);
                    const float ll = len * (0.6f + 0.4f * std::abs(std::sin(p.phase * 3.f + (float) k)));
                    const Point<float> e { x + std::sin(ang) * ll, p.y - std::cos(ang) * ll };
                    tw.startNewSubPath(x, p.y); tw.quadraticTo(x + std::sin(ang) * ll * 0.5f, p.y - std::cos(ang) * ll * 0.7f, e.x, e.y);
                    if (k % 3 == 1) {
                        g.setColour(mulA(spec(p.band), a * (0.35f + 0.65f * l))); g.fillEllipse(e.x - 1.3f, e.y - 1.3f, 2.6f, 2.6f);
                        if (primary && k == 4) emit.push_back({ e, p.band });
                    }
                }
                g.setColour(mulA(Colour(0xff4a2a16), a)); g.strokePath(tw, PathStrokeType(0.9f * u));
            }
        }
        break;
    }

    case B::Tundra: {
        for (auto& p : P) {
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, p.kind == 0 ? 6.f : 1.4f);
            if (p.kind == 0) {        // ice shards: translucent prisms growing with their band
                for (int k = 0; k < 3; ++k) {
                    const float h = (0.035f + 0.07f * std::abs(std::sin(p.seed * 9.f + (float) k * 2.1f))) * H * depth(p) * (0.6f + 0.8f * l) * grow * (k == 1 ? 1.f : 0.7f);
                    const float w = h * 0.22f, lean = (float) (k - 1) * 0.35f + (p.s - 0.5f) * 0.3f + sw * 0.2f;
                    Path s; s.startNewSubPath(-w * 0.5f, 0.f); s.lineTo(-w * 0.35f, -h * 0.78f); s.lineTo(0.f, -h); s.lineTo(w * 0.4f, -h * 0.72f); s.lineTo(w * 0.5f, 0.f); s.closeSubPath();
                    const auto tr = AffineTransform::rotation(lean).translated(x + (float) (k - 1) * w * 0.7f, p.y);
                    g.setColour(mulA(Colour(0xffa8dcf0), a * (0.22f + 0.25f * l))); g.fillPath(s, tr);
                    Path f; f.startNewSubPath(0.f, -h); f.lineTo(-w * 0.1f, 0.f);
                    g.setColour(mulA(Colours::white, a * (0.25f + 0.4f * l))); g.strokePath(f, PathStrokeType(0.8f), tr); g.strokePath(s, PathStrokeType(0.9f), tr);
                    const auto top = Point<float>(0.f, -h).transformedBy(tr);
                    if (k == 1) { light.splat(top.x, top.y, (5.f + 10.f * l) * u, spec(p.band), (0.08f + 0.7f * l) * a); if (primary) emit.push_back({ top, p.band }); }
                }
            } else {                  // frosted grass tufts
                Path tuft; Point<float> lastTip;
                const float len = (8.f + 11.f * p.s) * u * depth(p) * (0.7f + 0.5f * l) * grow;
                for (int k = 0; k < 5; ++k) {
                    const float ang = -0.55f + 0.275f * (float) k + sw + 0.1f * std::sin(p.phase + (float) k * 1.7f);
                    const Point<float> tip { x + std::sin(ang) * len, p.y - std::cos(ang) * len * (0.75f + 0.25f * std::sin((float) k + p.phase)) };
                    tuft.addPath(bladeShape(x + (float) (k - 2) * 1.2f, p.y, tip, 2.f * u, 0.6f));
                    lastTip = tip;
                    g.setColour(mulA(Colours::white, a * (0.35f + 0.55f * l))); g.fillEllipse(tip.x - 1.1f, tip.y - 1.1f, 2.2f, 2.2f);
                }
                g.setColour(mulA(Colour(0xff5a7480).interpolatedWith(Colour(0xff8fb0bc), p.d), a)); g.fillPath(tuft);
                if (primary && p.s > 0.5f) emit.push_back({ lastTip, p.band });
            }
        }
        // snow drifts half-bury the tufts
        fillBank(Colour(0xffe4f2f8), Colour(0xff7a96a4), Colour(0xccffffff));
        break;
    }

    case B::Coast: {
        g.setColour(mulA(Colour(0xff15181e), bankA)); g.fillPath(banks[(size_t) style]);
        g.setColour(mulA(Colour(0x55c8d8ff), bankA)); g.strokePath(banks[(size_t) style], PathStrokeType(1.f));
        {   // foam washing up the shore, surging with the input
            Path foam; const float yb = groundY + 0.022f * H + 3.f * u;
            for (float x = 0.f; x <= W + 6.f; x += 6.f) {
                const float y = yb + 2.f * u * std::sin(x * 0.012f) + (2.f + 4.f * env) * u * std::sin(x * 0.05f - tt * 2.2f);
                if (x == 0.f) foam.startNewSubPath(x, y); else foam.lineTo(x, y);
            }
            g.setColour(mulA(Colours::white, a * (0.25f + 0.35f * env + 0.2f * texLvl))); g.strokePath(foam, PathStrokeType((1.5f + 1.5f * env) * u));
        }
        for (auto& p : P) {
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 0.8f);
            if (p.kind == 0) {        // black rocks with foam licking them
                const float w = (16.f + 24.f * p.s) * u * depth(p), h = w * 0.5f;
                Path rk; rk.startNewSubPath(x - w * 0.5f, p.y + 4.f * u); rk.quadraticTo(x - w * 0.45f, p.y - h, x + w * (p.seed - 0.5f) * 0.3f, p.y - h);
                rk.quadraticTo(x + w * 0.5f, p.y - h * 0.8f, x + w * 0.5f, p.y + 4.f * u); rk.closeSubPath();
                g.setColour(mulA(Colour(0xff0a0d14), a)); g.fillPath(rk);
                g.setColour(mulA(Colour(0xff9fc8ff), a * 0.25f)); g.strokePath(rk, PathStrokeType(0.8f));
                const float foam = 0.5f + 0.5f * std::sin(tt * 1.3f + p.phase);
                g.setColour(mulA(Colours::white, a * (0.15f + 0.4f * foam * (0.4f + env))));
                g.drawEllipse(x - w * 0.6f, p.y + 1.f * u, w * 1.2f, 4.f * u, 1.f);
            } else {                  // marram grass: long thin wind-combed blades
                Path tuft; const float len = (18.f + 24.f * p.s) * u * depth(p) * (0.7f + 0.6f * l) * grow;
                Point<float> lastTip;
                for (int k = 0; k < 6; ++k) {
                    const float ang = -0.35f + 0.14f * (float) k + sw * 1.4f + 0.25f + 0.08f * std::sin(p.phase + (float) k);
                    const Point<float> tip { x + std::sin(ang) * len, p.y - std::cos(ang) * len * (0.8f + 0.2f * std::sin((float) k * 2.f + p.phase)) };
                    tuft.addPath(bladeShape(x + (float) (k - 3) * 1.5f, p.y, tip, 2.2f * u, 1.3f));
                    lastTip = tip;
                }
                g.setGradientFill(ColourGradient(mulA(Colour(0xff3a4a40), a), x, p.y, mulA(Colour(0xffc8c8a0).interpolatedWith(spec(p.band), 0.3f + 0.4f * l), a), lastTip.x, lastTip.y, false));
                g.fillPath(tuft);
                light.splat(lastTip.x, lastTip.y, (3.f + 6.f * l) * u, spec(p.band), (0.03f + 0.4f * l) * a);
                if (primary) emit.push_back({ lastTip, p.band });
            }
        }
        break;
    }

    case B::Forest: {
        // conifers rise out of the far layer
        const Colour tc = S.farBottom.interpolatedWith(S.bladeNear, 0.6f);
        for (size_t i = 0; i < blades.size(); ++i) {
            const auto& b = blades[i]; if (b.layer != 0 || b.keep > 0.42f) continue;
            const float h = (H * 0.10f + b.len * 1.5f) * grow * (0.8f + 0.25f * tex[(size_t) b.band]);
            const float x = b.x * W, y = b.base + 2.f, w = h * 0.34f;
            const float skew = (tips[i].x - x) * 0.25f;
            Path p;
            for (int k = 0; k < 3; ++k) {
                const float top = y - h * (0.45f + 0.275f * (float) (k + 1)), bot = y - h * (0.12f + 0.28f * (float) k);
                const float ww = w * (1.f - 0.25f * (float) k);
                p.addTriangle(x - ww * 0.5f, bot, x + ww * 0.5f, bot, x + skew * (float) (k + 1) / 3.f, top);
            }
            p.addRectangle(x - w * 0.04f, y - h * 0.15f, w * 0.08f, h * 0.15f);
            g.setColour(mulA(tc, a)); g.fillPath(p);
        }
        // ferns: arching fronds of leaflets
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 1.6f);
            const float len = (16.f + 20.f * p.s) * u * depth(p) * (0.7f + 0.6f * l) * grow;
            Path fern; Point<float> tipTop { x, p.y };
            for (int f = 0; f < 3; ++f) {
                const float ang = (float) (f - 1) * (0.75f + 0.3f * p.seed) + sw;
                const Point<float> dir { std::sin(ang), -std::cos(ang) };
                const Point<float> nrm { -dir.y, dir.x };
                Point<float> prev { x, p.y };
                for (int k = 1; k <= 9; ++k) {
                    const float s = (float) k / 9.f;
                    const Point<float> q = Point<float>(x, p.y) + dir * (len * s) + Point<float>(0.f, sq(s) * len * 0.45f * std::abs(dir.x));
                    const float ls = len * 0.2f * (1.f - s * 0.8f);
                    fern.addTriangle(q.x, q.y, prev.x, prev.y, q.x + nrm.x * ls - dir.x * ls * 0.4f, q.y + nrm.y * ls - dir.y * ls * 0.4f);
                    fern.addTriangle(q.x, q.y, prev.x, prev.y, q.x - nrm.x * ls - dir.x * ls * 0.4f, q.y - nrm.y * ls - dir.y * ls * 0.4f);
                    prev = q;
                }
                if (f == 1) tipTop = prev;
            }
            g.setColour(mulA(Colour(0xff1e4a2c).interpolatedWith(Colour(0xff3e8a50), p.d * 0.6f + 0.4f * l), a)); g.fillPath(fern);
            light.splat(tipTop.x, tipTop.y, (3.f + 7.f * l) * u, spec(p.band), (0.04f + 0.45f * l) * a);
            if (primary) emit.push_back({ tipTop, p.band });
        }
        g.setColour(mulA(Colour(0xff050a06), bankA)); g.fillPath(banks[(size_t) style]);
        break;
    }

    case B::Alpine: {
        for (auto& p : P) {
            const float l = lv(p), x = p.x * W;
            if (p.kind == 0) {        // boulders lit pink by the dawn
                const float w = (16.f + 26.f * p.s) * u * depth(p), h = w * (0.45f + 0.3f * p.seed);
                Path rk; Random rr((int64) (p.seed * 1e6));
                for (int k = 0; k <= 7; ++k) {
                    const float ang = MathConstants<float>::pi * (1.f + (float) k / 7.f);
                    const float rad = 0.8f + 0.25f * rr.nextFloat();
                    const Point<float> q { x + std::cos(ang) * w * 0.5f * rad, p.y + 2.f * u + std::sin(ang) * h * rad };
                    if (k == 0) rk.startNewSubPath(q); else rk.lineTo(q);
                }
                rk.closeSubPath();
                g.setColour(mulA(Colour(0xff222a40), a)); g.fillPath(rk);
                Path facet; facet.addTriangle(x - w * 0.42f, p.y - h * 0.2f, x + w * 0.05f, p.y - h * 0.95f, x - w * 0.1f, p.y - h * 0.15f);
                g.setColour(mulA(Colour(0xffffb0c0), a * 0.18f)); g.fillPath(facet);
                g.setColour(mulA(Colour(0xffffd0e0), a * 0.3f)); g.strokePath(rk, PathStrokeType(0.7f));
            } else if (p.kind == 1) { // alpine flowers: edelweiss / gentian / campion on short stems
                const float sw = swayAt(p.x, p.phase, 1.8f);
                const float len = (6.f + 10.f * p.s) * u * depth(p) * (0.6f + 0.6f * l) * grow;
                const Point<float> tip { x + std::sin(sw) * len, p.y - std::cos(sw) * len };
                g.setColour(mulA(Colour(0xff1e3428), a)); g.drawLine(x, p.y, tip.x, tip.y, 1.f * u);
                const Colour fc = p.seed < 0.45f ? Colour(0xfff4f0e8) : (p.seed < 0.75f ? Colour(0xff5a7aff) : Colour(0xffff8fb8));
                const float rr = (3.f + 3.5f * l) * u * (0.8f + 0.5f * p.d) * jmax(0.2f, grow);
                Path st; st.addStar(tip, p.seed < 0.45f ? 6 : 5, rr * 0.4f, rr, p.phase);
                g.setColour(mulA(fc, a * (0.75f + 0.25f * l))); g.fillPath(st);
                g.setColour(mulA(Colour(0xffffe29a), a)); g.fillEllipse(tip.x - 0.8f, tip.y - 0.8f, 1.6f, 1.6f);
                light.splat(tip.x, tip.y, (3.f + 6.f * l) * u, fc.interpolatedWith(spec(p.band), 0.4f), (0.03f + 0.4f * l) * a);
                if (primary && p.s > 0.3f) emit.push_back({ tip, p.band });
            } else if (p.kind == 2) { // short alpine grass
                const float sw = swayAt(p.x, p.phase, 1.2f);
                Path tuft; const float len = (5.f + 6.f * p.s) * u * depth(p) * (0.7f + 0.4f * l) * grow;
                for (int k = 0; k < 4; ++k) {
                    const float ang = -0.5f + 0.33f * (float) k + sw;
                    tuft.addPath(bladeShape(x + (float) k, p.y, { x + std::sin(ang) * len, p.y - std::cos(ang) * len }, 1.6f * u, 0.5f));
                }
                g.setColour(mulA(Colour(0xff2a4438), a)); g.fillPath(tuft);
            }
        }
        g.setColour(mulA(Colour(0xff0e1220), bankA)); g.fillPath(banks[(size_t) style]);
        break;
    }

    case B::Volcanic: {
        for (auto& p : P) {           // obsidian spires with molten rims
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 8.f);
            const float h = (0.05f + 0.13f * p.s) * H * depth(p) * (0.7f + 0.55f * l) * grow, w = (4.f + 6.f * p.seed) * u * depth(p);
            Path s; s.startNewSubPath(x - w, p.y); s.lineTo(x - w * 0.45f, p.y - h * 0.45f); s.lineTo(x - w * 0.6f, p.y - h * 0.55f);
            const Point<float> tip { x + (p.seed - 0.5f) * w + sw * h * 0.3f, p.y - h };
            s.lineTo(tip); s.lineTo(x + w * 0.35f, p.y - h * 0.5f); s.lineTo(x + w * 0.9f, p.y); s.closeSubPath();
            g.setColour(mulA(Colour(0xff070203), a)); g.fillPath(s);
            g.setColour(mulA(spec(jmin(nb - 1, p.band / 3)), a * (0.25f + 0.6f * l))); g.strokePath(s, PathStrokeType((0.8f + 0.8f * l) * u));
            light.splat(tip.x, tip.y, (4.f + 9.f * l) * u, spec(p.band), (0.08f + 0.7f * l) * a);
            light.splat(x, p.y, (10.f + 10.f * l) * u, Colour(0xffff5a1a), (0.1f + 0.3f * texLvl) * a, 0.5f);
            if (primary) emit.push_back({ tip, p.band });
        }
        g.setColour(mulA(Colour(0xff0a0302), bankA)); g.fillPath(banks[(size_t) style]);
        g.setColour(mulA(Colour(0xffff6a1a), bankA * (0.25f + 0.55f * texLvl))); g.strokePath(banks[(size_t) style], PathStrokeType(1.4f * u));
        break;
    }

    case B::Crystal: {
        for (auto& p : P) {           // crystal clusters: faceted prisms, each one growing with its band
            const float l = lv(p), x = p.x * W;
            const Colour base = spec(p.band);
            for (int k = 0; k < 3; ++k) {
                const float h = (0.04f + 0.11f * std::abs(std::sin(p.seed * 7.f + (float) k * 1.9f))) * H * depth(p) * (0.6f + 0.7f * l) * grow * (k == 1 ? 1.f : 0.72f);
                const float w = h * 0.2f, ang = (float) (k - 1) * 0.42f + (p.s - 0.5f) * 0.3f;
                Path s; s.startNewSubPath(-w * 0.5f, 0.f); s.lineTo(-w * 0.5f, -h * 0.8f); s.lineTo(0.f, -h); s.lineTo(w * 0.5f, -h * 0.8f); s.lineTo(w * 0.5f, 0.f); s.closeSubPath();
                Path lf; lf.startNewSubPath(-w * 0.5f, 0.f); lf.lineTo(-w * 0.5f, -h * 0.8f); lf.lineTo(0.f, -h); lf.lineTo(0.f, 0.f); lf.closeSubPath();
                const auto tr = AffineTransform::rotation(ang).translated(x + (float) (k - 1) * w * 0.8f, p.y);
                g.setColour(mulA(base.darker(0.6f), a * (0.55f + 0.3f * l))); g.fillPath(s, tr);
                g.setColour(mulA(base.brighter(0.4f), a * (0.18f + 0.3f * l))); g.fillPath(lf, tr);
                g.setColour(mulA(base.brighter(0.8f), a * (0.35f + 0.55f * l))); g.strokePath(s, PathStrokeType(0.8f), tr);
                const auto top = Point<float>(0.f, -h).transformedBy(tr);
                light.splat(top.x, top.y, (5.f + 12.f * l) * u, base, (0.08f + 0.75f * l) * a * (k == 1 ? 1.f : 0.6f));
                if (primary && k == 1) emit.push_back({ top, p.band });
            }
        }
        g.setColour(mulA(Colour(0xff07040f), bankA)); g.fillPath(banks[(size_t) style]);
        g.setColour(mulA(Colour(0xffc8a8ff), bankA * 0.25f)); g.strokePath(banks[(size_t) style], PathStrokeType(0.8f));
        break;
    }

    case B::Swamp: {
        for (auto& p : P) {
            if (p.kind != 1) continue;            // bald cypress trees in the mist, moss hanging from the boughs
            const float x = p.x * W, h = (0.30f + 0.12f * p.s) * H * grow, w = (6.f + 4.f * p.seed) * u;
            const float sw = swayAt(p.x, p.phase, 6.f) * h * 0.1f;
            Path t; t.startNewSubPath(x - w * 2.6f, p.y); t.quadraticTo(x - w * 0.6f, p.y - h * 0.15f, x - w * 0.5f + sw * 0.3f, p.y - h * 0.5f);
            t.lineTo(x - w * 0.3f + sw, p.y - h); t.lineTo(x + w * 0.3f + sw, p.y - h); t.lineTo(x + w * 0.5f + sw * 0.3f, p.y - h * 0.5f);
            t.quadraticTo(x + w * 0.6f, p.y - h * 0.15f, x + w * 2.6f, p.y); t.closeSubPath();
            Path crown, moss;
            for (int k = 0; k < 5; ++k) {
                const float cy = p.y - h * (0.62f + 0.09f * (float) k), cw = (60.f - 8.f * (float) k) * u * (0.8f + 0.4f * p.seed) * grow;
                const float cx = x + sw * (0.6f + 0.1f * (float) k) + (float) ((k % 2) * 2 - 1) * 6.f * u;
                for (int c = 0; c < 6; ++c) { const float ox = (std::sin((float) (k * 5 + c) * 1.7f + p.phase)) * cw * 0.4f, oy = std::cos((float) (k * 3 + c) * 2.3f + p.phase) * 4.f * u, cs = cw * (0.42f + 0.12f * (float) (c % 3)); crown.addEllipse(cx + ox - cs * 0.5f, cy + oy - cs * 0.27f, cs, cs * 0.55f); }
                for (int m = 0; m < 4; ++m) {
                    const float mx = cx - cw * 0.4f + cw * 0.8f * (float) m / 3.f, ml = (14.f + 14.f * std::abs(std::sin((float) (k * 4 + m) + p.phase))) * u * grow;
                    const float ms = (2.f + 4.f * env) * u * std::sin(tt * 0.9f + (float) (k + m));
                    moss.startNewSubPath(mx, cy + 3.f * u); moss.quadraticTo(mx + ms * 0.5f, cy + ml * 0.5f, mx + ms, cy + ml);
                }
            }
            const Colour tc = Colour(0xff0c140a).interpolatedWith(Colour(0xff3a4a30), 0.25f + 0.25f * (1.f - p.d));
            g.setColour(mulA(tc, a)); g.fillPath(t); g.fillPath(crown);
            g.setColour(mulA(Colour(0xff5a6a4a), a * 0.4f)); g.strokePath(moss, PathStrokeType(1.3f * u));
        }
        drawBlades(g, S, a, grow, primary, 0);   // rushes
        g.setColour(mulA(S.bank, bankA)); g.fillPath(banks[(size_t) style]);
        for (auto& p : P) {
            if (p.kind != 0) continue;            // cypress knees standing in the water
            const float l = lv(p), x = p.x * W;
            const float w = (4.f + 6.f * p.s) * u * depth(p), h = (8.f + 16.f * p.seed) * u * depth(p) * (0.8f + 0.4f * l) * grow;
            Path k; k.startNewSubPath(x - w, p.y); k.quadraticTo(x - w * 0.25f, p.y - h * 0.6f, x, p.y - h); k.quadraticTo(x + w * 0.25f, p.y - h * 0.6f, x + w, p.y); k.closeSubPath();
            g.setColour(mulA(Colour(0xff151a0c), a)); g.fillPath(k);
            g.setColour(mulA(Colour(0xffc8e8a0), a * 0.15f)); g.drawLine(x - w, p.y, x + w, p.y, 1.f);
        }
        break;
    }

    case B::Savanna: {
        for (auto& p : P) {           // acacias: flat-topped silhouettes on the horizon, canopy breathing with the lows
            const float x = p.x * W, l = tex[(size_t) p.band];
            const float h = (0.12f + 0.05f * p.s) * H * grow, cw = (60.f + 30.f * p.seed) * u * (1.f + 0.06f * l) * grow;
            Path tr;
            tr.startNewSubPath(x - 1.5f * u, p.y); tr.lineTo(x - 1.f * u, p.y - h * 0.6f); tr.lineTo(x - cw * 0.25f, p.y - h * 0.92f);
            tr.lineTo(x - cw * 0.22f, p.y - h * 0.95f); tr.lineTo(x, p.y - h * 0.68f); tr.lineTo(x + cw * 0.28f, p.y - h * 0.94f);
            tr.lineTo(x + cw * 0.3f, p.y - h * 0.9f); tr.lineTo(x + 1.5f * u, p.y - h * 0.6f); tr.lineTo(x + 2.f * u, p.y); tr.closeSubPath();
            for (int k = 0; k < 6; ++k) {
                const float cx = x + cw * (-0.42f + 0.17f * (float) k), cy = p.y - h * (0.98f + 0.05f * std::sin((float) k * 2.3f + p.phase));
                tr.addEllipse(cx - cw * 0.16f, cy - cw * 0.05f, cw * 0.32f, cw * 0.1f + 2.f * u);
            }
            g.setColour(mulA(Colour(0xff1c0804), a)); g.fillPath(tr);
        }
        drawBlades(g, S, a, grow, primary, 1);   // tall golden grass with wheat-like heads
        g.setColour(mulA(Colour(0xff2a1206), bankA)); g.fillPath(banks[(size_t) style]);
        break;
    }

    case B::Rainforest: {
        for (auto& p : P) {           // palms and jungle giants behind, fronds tossed by the storm (= input)
            if (p.kind != 1) continue;
            const float x = p.x * W, h = (0.30f + 0.16f * p.s) * H * grow, sw = swayAt(p.x, p.phase, 3.f);
            const Point<float> top { x + (p.seed - 0.5f) * h * 0.4f + sw * h * 0.15f, p.y - h };
            Path trunk; trunk.startNewSubPath(x - 3.f * u, p.y); trunk.quadraticTo(x + (top.x - x) * 0.2f, p.y - h * 0.5f, top.x - 1.5f * u, top.y);
            trunk.lineTo(top.x + 1.5f * u, top.y); trunk.quadraticTo(x + (top.x - x) * 0.2f + 3.f * u, p.y - h * 0.5f, x + 3.f * u, p.y); trunk.closeSubPath();
            Path fronds;
            for (int k = 0; k < 8; ++k) {
                const float ang = -2.1f + 4.2f * (float) k / 7.f + sw * 1.5f + 0.1f * std::sin(tt * 1.4f + (float) k + p.phase) * (0.3f + 2.f * env);
                const float fl = (34.f + 18.f * std::abs(std::sin((float) k * 1.3f + p.phase))) * u * grow;
                const Point<float> d { std::sin(ang), -std::cos(ang) };
                const Point<float> e = top + d * fl + Point<float>(0.f, fl * 0.45f * std::abs(d.x));
                const Point<float> c = top + d * (fl * 0.6f) - Point<float>(0.f, fl * 0.1f);
                fronds.startNewSubPath(top); fronds.quadraticTo(c.x - d.y * 4.f * u, c.y + d.x * 4.f * u, e.x, e.y); fronds.quadraticTo(c.x + d.y * 4.f * u, c.y - d.x * 4.f * u, top.x, top.y);
            }
            const Colour pc = Colour(0xff030c07).interpolatedWith(Colour(0xff1a3a28), 0.3f * (1.f - p.d));
            g.setColour(mulA(pc, a)); g.fillPath(trunk); g.fillPath(fronds);
        }
        for (auto& p : P) {           // big leaves
            if (p.kind != 0) continue;   // on arching stems; rain beads shine on their tips
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 1.5f);
            const float h = (0.07f + 0.11f * p.s) * H * depth(p) * (0.7f + 0.5f * l) * grow;
            const Point<float> top { x + std::sin(sw) * h, p.y - std::cos(sw) * h };
            Path stem; stem.startNewSubPath(x, p.y); stem.quadraticTo(x, p.y - h * 0.6f, top.x, top.y);
            const Colour lc = Colour(0xff17402a).interpolatedWith(Colour(0xff2e7a48), p.seed * 0.6f + 0.3f * p.d);
            g.setColour(mulA(lc.darker(0.3f), a)); g.strokePath(stem, PathStrokeType(1.4f * u));
            Path leaves; Path ribs;
            Point<float> lastTip = top;
            for (int k = 0; k < 3; ++k) {
                const float side = k == 1 ? 0.f : (k == 0 ? -1.f : 1.f);
                const float ang = side * (1.0f + 0.3f * p.seed) + sw * 0.8f + 0.12f * std::sin(tt * 1.7f + p.phase + (float) k) * (0.3f + env + shiver);
                const float len = (18.f + 16.f * p.s) * u * depth(p) * (0.75f + 0.5f * l) * grow * (k == 1 ? 1.1f : 1.f);
                const auto at = k == 1 ? top : Point<float>(x + (top.x - x) * 0.7f, p.y - h * 0.7f);
                const auto trf = AffineTransform::rotation(ang + (k == 1 ? 0.f : side * 0.35f)).translated(at);
                addLeaf(leaves, len, len * 0.42f, trf);
                ribs.startNewSubPath(Point<float>(0.f, 0.f).transformedBy(trf)); ribs.lineTo(Point<float>(0.f, -len * 0.9f).transformedBy(trf));
                const auto lt = Point<float>(0.f, -len).transformedBy(trf);
                if (k != 1) light.splat(lt.x, lt.y, (2.5f + 5.f * l) * u, spec(p.band), (0.05f + 0.5f * l + 0.4f * shiver) * a);
                lastTip = lt;
            }
            g.setColour(mulA(lc, a)); g.fillPath(leaves);
            g.setColour(mulA(spec(p.band), a * (0.15f + 0.45f * l))); g.strokePath(leaves, PathStrokeType(0.8f));
            g.setColour(mulA(lc.brighter(0.8f), a * 0.4f)); g.strokePath(ribs, PathStrokeType(0.8f));
            if (primary) emit.push_back({ lastTip, p.band });
        }
        g.setColour(mulA(S.bank, bankA)); g.fillPath(banks[(size_t) style]);
        break;
    }

    case B::Abyss: {
        g.setColour(mulA(Colour(0xff03141c), bankA)); g.fillPath(banks[(size_t) style]);
        for (auto& p : P) {
            const float l = lv(p), x = p.x * W;
            const float cur = std::sin(tt * 0.5f + p.x * 3.f) * 0.5f + env * 0.6f * std::sin(windPhase * 0.4f + p.x * 4.f);
            if (p.kind == 0) {        // kelp ribbons
                const float h = (0.16f + 0.16f * p.s) * H * depth(p) * (0.7f + 0.45f * l) * grow;
                const int n = 14; Array<Point<float>> lft, rgt; Point<float> tip;
                for (int k = 0; k <= n; ++k) {
                    const float s = (float) k / (float) n;
                    const float dx = (6.f + 10.f * p.seed) * u * std::sin(tt * 0.9f + s * 4.f + p.phase) * s + cur * 24.f * u * s * s;
                    const Point<float> c { x + dx, p.y - h * s };
                    const float w = (3.f + 3.f * p.seed) * u * (1.f - 0.55f * s) * (1.f + 0.35f * std::sin(s * 13.f + tt * 1.3f + p.phase));
                    lft.add(c - Point<float>(w, 0.f)); rgt.add(c + Point<float>(w, 0.f)); tip = c;
                }
                Path k; k.startNewSubPath(lft[0]);
                for (int i = 1; i <= n; ++i) k.lineTo(lft[i]);
                for (int i = n; i >= 0; --i) k.lineTo(rgt[i]);
                k.closeSubPath();
                g.setGradientFill(ColourGradient(mulA(Colour(0xff0c3a2a), a), x, p.y, mulA(Colour(0xff2a9a6a).interpolatedWith(spec(p.band), 0.25f + 0.4f * l), a), tip.x, tip.y, false));
                g.fillPath(k);
                light.splat(tip.x, tip.y, (4.f + 9.f * l) * u, spec(p.band), (0.06f + 0.6f * l) * a);
                if (primary) emit.push_back({ tip, p.band });
            } else if (p.kind == 1) { // branching coral fans
                Random rr((int64) (p.seed * 1e6) + 3);
                const float sc = (18.f + 18.f * p.s) * u * depth(p) * (0.65f + 0.55f * l) * grow;
                Path br; std::vector<Point<float>> ends;
                std::function<void(Point<float>, float, float, int)> branch = [&](Point<float> o, float ang, float len, int depthLeft) {
                    const float a2 = ang + cur * 0.08f;
                    const Point<float> e { o.x + std::sin(a2) * len, o.y - std::cos(a2) * len };
                    br.startNewSubPath(o); br.lineTo(e);
                    if (depthLeft == 0) { ends.push_back(e); return; }
                    branch(e, ang - 0.35f - 0.25f * rr.nextFloat(), len * (0.62f + 0.15f * rr.nextFloat()), depthLeft - 1);
                    branch(e, ang + 0.35f + 0.25f * rr.nextFloat(), len * (0.62f + 0.15f * rr.nextFloat()), depthLeft - 1);
                };
                branch({ x, p.y }, (p.seed - 0.5f) * 0.3f, sc * 0.45f, 3);
                const Colour cc = (p.seed < 0.5f ? Colour(0xffff6a8a) : Colour(0xffff9e5e)).interpolatedWith(spec(p.band), 0.3f);
                g.setColour(mulA(cc.darker(0.5f), a * 0.95f)); g.strokePath(br, PathStrokeType(2.2f * u * depth(p), PathStrokeType::curved, PathStrokeType::rounded));
                for (size_t i = 0; i < ends.size(); i += 2) {
                    g.setColour(mulA(cc.brighter(0.4f), a * (0.4f + 0.6f * l))); g.fillEllipse(ends[i].x - 1.4f, ends[i].y - 1.4f, 2.8f, 2.8f);
                    light.splat(ends[i].x, ends[i].y, (3.f + 5.f * l) * u, cc, (0.03f + 0.3f * l) * a);
                }
                if (primary && ! ends.empty()) emit.push_back({ ends[ends.size() / 2], p.band });
            } else {                  // anemones: tentacles reaching with their band, glowing tips
                const float r0 = (4.f + 4.f * p.s) * u * depth(p);
                g.setColour(mulA(Colour(0xff3a1430), a)); g.fillEllipse(x - r0, p.y - r0 * 0.9f, r0 * 2.f, r0 * 1.2f);
                Path tn; const float len = (6.f + 8.f * p.seed) * u * depth(p) * (0.6f + 0.8f * l) * grow;
                const Colour ac = Colour(0xffff8fd8).interpolatedWith(spec(p.band), 0.4f);
                for (int k = 0; k < 9; ++k) {
                    const float ang = -1.1f + 2.2f * (float) k / 8.f + 0.25f * std::sin(tt * 2.f + (float) k + p.phase) + cur * 0.3f;
                    const Point<float> o { x + (float) (k - 4) * r0 * 0.18f, p.y - r0 * 0.8f };
                    const Point<float> e { o.x + std::sin(ang) * len, o.y - std::cos(ang) * len };
                    tn.startNewSubPath(o); tn.quadraticTo(o.x + std::sin(ang * 0.5f) * len * 0.6f, o.y - len * 0.6f, e.x, e.y);
                    if (k % 2 == 0) { g.setColour(mulA(ac.brighter(0.5f), a * (0.4f + 0.6f * l))); g.fillEllipse(e.x - 1.1f, e.y - 1.1f, 2.2f, 2.2f); }
                    if (k == 4) { light.splat(e.x, e.y, (4.f + 7.f * l) * u, ac, (0.05f + 0.5f * l) * a); if (primary) emit.push_back({ e, p.band }); }
                }
                g.setColour(mulA(ac.darker(0.3f), a * 0.85f)); g.strokePath(tn, PathStrokeType(1.3f * u, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
        break;
    }
    case B::City: {                   // a wet street under a skyline: windows and lamps follow the texture bands
        // buildings, back to front (already y-sorted)
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W;
            const float w = (16.f + 22.f * p.s) * u * depth(p);
            const float h = (0.10f + 0.22f * p.s) * H * depth(p) * (0.75f + 0.4f * l) * grow;
            Path bld; bld.addRectangle(x - w * 0.5f, p.y - h, w, h + 4.f * u);
            const Colour wall = Colour(0xff0a0812).interpolatedWith(Colour(0xff1a1220), p.seed);
            g.setColour(mulA(wall, a)); g.fillPath(bld);
            g.setColour(mulA(Colour(0xff2a2030), a * 0.5f)); g.drawLine(x - w * 0.5f, p.y - h, x - w * 0.5f, p.y, 1.f);
            const int cols = 3 + (int) (p.s * 3.f), rows = 4 + (int) (h / (7.f * u));
            for (int r = 0; r < rows; ++r) for (int c = 0; c < cols; ++c) {
                const float wx = x - w * 0.38f + (float) c * (w * 0.76f / (float) (cols - 1));
                const float wy = p.y - h + 5.f * u + (float) r * (h - 8.f * u) / (float) jmax(1, rows);
                const int band = jlimit(0, nb - 1, (int) ((wx / W) * (float) nb));
                const float on = tex[(size_t) band] * (0.5f + 0.5f * std::sin(tt * (1.2f + p.phase) + (float) (r * 3 + c)));
                if (on < 0.12f) { g.setColour(mulA(Colour(0xff08060c), a * 0.8f)); g.fillRect(wx - 1.1f * u, wy - 1.4f * u, 2.2f * u, 2.6f * u); continue; }
                const Colour wc = spec(band).interpolatedWith(Colour(0xffffc070), 0.35f);
                g.setColour(mulA(wc, a * jmin(1.f, 0.35f + 0.8f * on))); g.fillRect(wx - 1.1f * u, wy - 1.4f * u, 2.2f * u, 2.6f * u);
                if (on > 0.55f) light.splat(wx, wy, (3.f + 6.f * on) * u, wc, 0.12f * on * a);
            }
            if (primary) emit.push_back({ { x, p.y - h }, p.band });
        }
        fillBank(Colour(0xff121018), Colour(0xff08060c), Colour(0x30ffc070));
        for (auto& p : P) {           // street lamps, globes glow with their band
            if (p.kind != 1) continue;
            const float l = lv(p), x = p.x * W, h = (0.11f + 0.07f * p.s) * H * grow;
            const float sw = swayAt(p.x, p.phase, 8.f);
            const Point<float> top { x + sw * h * 0.08f, p.y - h };
            Path pole; pole.startNewSubPath(x - 1.1f * u, p.y); pole.lineTo(top.x - 0.7f * u, top.y); pole.lineTo(top.x + 0.7f * u, top.y); pole.lineTo(x + 1.1f * u, p.y); pole.closeSubPath();
            g.setColour(mulA(Colour(0xff08060c), a)); g.fillPath(pole);
            Path arm; arm.startNewSubPath(top); arm.quadraticTo(top.x + 8.f * u, top.y - 2.f * u, top.x + 11.f * u, top.y + 4.f * u);
            g.setColour(mulA(Colour(0xff1a1418), a)); g.strokePath(arm, PathStrokeType(1.4f * u));
            const Point<float> bulb { top.x + 11.f * u, top.y + 5.f * u };
            const Colour lc = Colour(0xffffe0a0).interpolatedWith(spec(p.band), 0.4f);
            g.setColour(mulA(lc, a * (0.5f + 0.5f * l))); g.fillEllipse(bulb.x - 3.f * u, bulb.y - 2.4f * u, 6.f * u, 5.f * u);
            light.splat(bulb.x, bulb.y, (10.f + 22.f * l) * u, lc, (0.08f + 0.55f * l) * a, 1.6f);
            if (primary) emit.push_back({ bulb, p.band });
        }
        break;
    }
    case B::Factory: {                // chimneys and tanks; steam and sparks live with the input
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W;
            const float w = (7.f + 6.f * p.s) * u * depth(p);
            const float h = (0.22f + 0.20f * p.s) * H * depth(p) * (0.7f + 0.45f * l) * grow;
            Path st; st.addRectangle(x - w * 0.5f, p.y - h, w, h);
            // a slight taper
            Path tap; tap.startNewSubPath(x - w * 0.55f, p.y); tap.lineTo(x - w * 0.38f, p.y - h); tap.lineTo(x + w * 0.38f, p.y - h); tap.lineTo(x + w * 0.55f, p.y); tap.closeSubPath();
            g.setColour(mulA(Colour(0xff1a100c).interpolatedWith(Colour(0xff3a2018), p.d), a)); g.fillPath(tap);
            g.setColour(mulA(Colour(0xff4a2818), a * 0.7f)); g.drawLine(x - w * 0.38f, p.y - h, x - w * 0.55f, p.y, 1.f);
            // bands / rust rings
            for (int k = 0; k < 3; ++k) {
                const float y = p.y - h * (0.25f + 0.25f * (float) k);
                g.setColour(mulA(Colour(0xff2a140e), a * 0.8f)); g.fillRect(x - w * 0.42f, y, w * 0.84f, 1.6f * u);
            }
            // steam, tossed by the input
            Path steam;
            const Point<float> lip { x, p.y - h };
            for (int k = 0; k < 5; ++k) {
                const float s = (float) k / 4.f;
                const float dx = (8.f + 18.f * env) * u * std::sin(tt * 1.1f + p.phase + s * 3.f) * s;
                steam.addEllipse(lip.x + dx - (4.f + 8.f * s) * u, lip.y - (8.f + 22.f * s) * u * (0.5f + 0.8f * l) * grow, (8.f + 16.f * s) * u, (6.f + 10.f * s) * u);
            }
            g.setColour(mulA(Colour(0xffc8b8a8), a * (0.08f + 0.18f * l + 0.15f * env))); g.fillPath(steam);
            if (l > 0.4f) light.splat(lip.x, lip.y, (6.f + 14.f * l) * u, Colour(0xffff8a30), (l - 0.3f) * 0.4f * a);
            if (primary) emit.push_back({ lip, p.band });
        }
        fillBank(Colour(0xff241410), Colour(0xff100808), Colour(0x40ff6a20));
        for (auto& p : P) {           // tanks and low pipes
            if (p.kind != 1) continue;
            const float l = lv(p), x = p.x * W, w = (10.f + 14.f * p.s) * u * depth(p), h = w * (0.7f + 0.3f * p.seed) * grow;
            g.setColour(mulA(Colour(0xff1c1210), a)); g.fillRoundedRectangle(x - w * 0.5f, p.y - h, w, h, 2.f * u);
            g.setColour(mulA(Colour(0xffff8a30).interpolatedWith(spec(p.band), 0.4f), a * (0.15f + 0.5f * l)));
            g.drawLine(x - w * 0.4f, p.y - h * 0.5f, x + w * 0.4f, p.y - h * 0.5f, 1.4f * u);
            if (primary && l > 0.3f) emit.push_back({ { x, p.y - h }, p.band });
        }
        break;
    }
    case B::Signal: {                 // antenna masts and dishes; height and glow follow each band
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W;
            const float h = (0.20f + 0.22f * p.s) * H * depth(p) * (0.55f + 0.7f * l) * grow;
            const float sw = swayAt(p.x, p.phase, 7.f);
            const Point<float> top { x + sw * h * 0.12f, p.y - h };
            Path mast; mast.startNewSubPath(x - 1.2f * u, p.y); mast.lineTo(top.x - 0.4f * u, top.y); mast.lineTo(top.x + 0.4f * u, top.y); mast.lineTo(x + 1.2f * u, p.y); mast.closeSubPath();
            g.setColour(mulA(Colour(0xff10141c), a)); g.fillPath(mast);
            // guy wires and crossbars
            Path bars;
            for (int k = 1; k <= 4; ++k) {
                const float s = (float) k / 4.f;
                const Point<float> c { x + (top.x - x) * s, p.y - h * s };
                const float w = (10.f - 2.f * (float) k) * u * grow;
                bars.startNewSubPath(c.x - w, c.y); bars.lineTo(c.x + w, c.y);
                bars.startNewSubPath(c.x - w, c.y); bars.lineTo(x - 8.f * u, p.y);
                bars.startNewSubPath(c.x + w, c.y); bars.lineTo(x + 8.f * u, p.y);
            }
            g.setColour(mulA(Colour(0xff2a3040), a * 0.7f)); g.strokePath(bars, PathStrokeType(0.8f * u));
            const Colour tipc = Colour(0xff40ff90).interpolatedWith(spec(p.band), 0.5f);
            g.setColour(mulA(tipc, a * (0.5f + 0.5f * l))); g.fillEllipse(top.x - 2.2f * u, top.y - 2.2f * u, 4.4f * u, 4.4f * u);
            light.splat(top.x, top.y, (6.f + 16.f * l) * u, tipc, (0.08f + 0.6f * l) * a);
            if (primary) emit.push_back({ top, p.band });
        }
        fillBank(Colour(0xff0c1018), Colour(0xff06080c), Colour(0x3040ff90));
        for (auto& p : P) {           // dishes, tilted, flashing with their band
            if (p.kind != 1) continue;
            const float l = lv(p), x = p.x * W, r = (8.f + 10.f * p.s) * u * depth(p) * grow;
            const float ang = -0.5f + p.seed * 0.8f;
            Path dish; dish.addEllipse(-r, -r * 0.45f, r * 2.f, r * 0.9f);
            g.setColour(mulA(Colour(0xff141820), a)); g.fillPath(dish, AffineTransform::rotation(ang).translated(x, p.y - r * 0.3f));
            g.setColour(mulA(Colour(0xff40ff90).interpolatedWith(spec(p.band), 0.4f), a * (0.15f + 0.55f * l)));
            g.strokePath(dish, PathStrokeType(1.2f * u), AffineTransform::rotation(ang).translated(x, p.y - r * 0.3f));
            if (l > 0.35f) light.splat(x, p.y - r * 0.3f, (8.f + 14.f * l) * u, spec(p.band), (l - 0.2f) * 0.4f * a);
            if (primary) emit.push_back({ { x, p.y - r * 0.3f }, p.band });
        }
        break;
    }
    case B::DayCity: {               // a pale daytime skyline; windows catch the sun, pigeons wheel
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W;
            const float w = (14.f + 20.f * p.s) * u * depth(p);
            const float h = (0.11f + 0.24f * p.s) * H * depth(p) * (0.85f + 0.25f * l) * grow;
            Path bld; bld.addRectangle(x - w * 0.5f, p.y - h, w, h + 4.f * u);
            const Colour wall = Colour(0xffc8c0b4).interpolatedWith(Colour(0xff8a9098), p.seed).interpolatedWith(Colour(0xffd8c8a8), 0.3f);
            g.setColour(mulA(wall, a)); g.fillPath(bld);
            g.setColour(mulA(Colour(0xfffff4e0), a * 0.32f)); g.fillRect(x + w * 0.12f, p.y - h, w * 0.38f, h);
            g.setColour(mulA(Colour(0xff6a7068), a * 0.35f)); g.drawLine(x - w * 0.5f, p.y - h, x - w * 0.5f, p.y, 1.f);
            if (p.seed > 0.45f) {
                const float tw = w * 0.28f, th = 5.f * u * grow;
                g.setColour(mulA(Colour(0xff8a8480), a)); g.fillRoundedRectangle(x - tw * 0.5f, p.y - h - th, tw, th, 1.f);
            }
            const int cols = 3 + (int) (p.s * 3.f), rows = 4 + (int) (h / (7.f * u));
            for (int r = 0; r < rows; ++r) for (int c = 0; c < cols; ++c) {
                const float wx = x - w * 0.38f + (float) c * (w * 0.76f / (float) jmax(1, cols - 1));
                const float wy = p.y - h + 5.f * u + (float) r * (h - 8.f * u) / (float) jmax(1, rows);
                const int band = jlimit(0, nb - 1, (int) ((wx / W) * (float) nb));
                const float on = 0.4f + 0.6f * tex[(size_t) band] * (0.5f + 0.5f * std::sin(tt * (0.7f + p.phase) + (float) (r + c)));
                const Colour wc = Colour(0xff8ec8e8).interpolatedWith(Colour(0xffffe8b0), 0.4f + 0.35f * on).interpolatedWith(spec(band), 0.22f);
                g.setColour(mulA(wc, a * jmin(1.f, 0.45f + 0.55f * on))); g.fillRect(wx - 1.1f * u, wy - 1.4f * u, 2.2f * u, 2.6f * u);
                if (on > 0.72f) light.splat(wx, wy, (3.f + 5.f * on) * u, wc, 0.08f * on * a);
            }
            if (primary) emit.push_back({ { x, p.y - h }, p.band });
        }
        fillBank(Colour(0xff8a8880), Colour(0xff4a4840), Colour(0x40fff0c0));
        for (auto& p : P) {           // a few plane trees along the kerb
            if (p.kind != 1) continue;
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 4.f);
            const float h = (0.10f + 0.08f * p.s) * H * grow;
            Path trunk; trunk.startNewSubPath(x - 1.2f * u, p.y); trunk.lineTo(x + sw - 0.6f * u, p.y - h); trunk.lineTo(x + sw + 0.6f * u, p.y - h); trunk.lineTo(x + 1.2f * u, p.y); trunk.closeSubPath();
            g.setColour(mulA(Colour(0xff3a2a1c), a)); g.fillPath(trunk);
            const Point<float> c { x + sw, p.y - h * 1.05f };
            const float R = (8.f + 10.f * p.s) * u * (0.8f + 0.4f * l) * grow;
            g.setColour(mulA(Colour(0xff4a6a38).interpolatedWith(Colour(0xff8aaa50), p.seed), a * 0.85f));
            g.fillEllipse(c.x - R, c.y - R * 0.8f, R * 2.f, R * 1.6f);
            if (l > 0.4f) light.splat(c.x, c.y, R * 1.1f, Colour(0xffe8f0a0), 0.08f * l * a);
            if (primary) emit.push_back({ c, p.band });
        }
        for (auto& p : P) {           // pigeons: perched on ledges or gliding on the input
            if (p.kind != 2) continue;
            const float l = lv(p);
            const bool fly = p.seed > 0.42f;
            const float x = p.x * W + (fly ? (16.f * u * std::sin(tt * (0.55f + p.phase * 0.4f) + p.seed * 8.f) + env * 10.f * u) : 0.f);
            const float y = p.y - (fly ? (8.f + 14.f * p.s) * u * (0.35f + 0.65f * l) : 2.f * u);
            const float s = (1.8f + 1.4f * p.s) * u;
            const float flap = fly ? 0.45f + 0.55f * std::sin(tt * 9.f + p.phase) : 0.12f;
            Path bird;
            bird.startNewSubPath(x - s * 2.2f, y);
            bird.quadraticTo(x - s * 0.8f, y - s * (1.5f + 2.0f * flap), x, y);
            bird.quadraticTo(x + s * 0.8f, y - s * (1.5f + 2.0f * flap), x + s * 2.2f, y);
            g.setColour(mulA(Colour(0xff3a3834).interpolatedWith(Colour(0xff8a8480), p.seed), a * (0.55f + 0.45f * l)));
            g.strokePath(bird, PathStrokeType(1.1f * u, PathStrokeType::curved, PathStrokeType::rounded));
            g.fillEllipse(x - s * 0.45f, y - s * 0.35f, s * 0.9f, s * 0.7f);
        }
        break;
    }
    case B::Park: {                   // park trees, benches and lamps; canopies breathe with their band
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W, sw = swayAt(p.x, p.phase, 5.f);
            const float h = (0.16f + 0.16f * p.s) * H * depth(p) * (0.75f + 0.4f * l) * grow;
            Path trunk; trunk.startNewSubPath(x - 2.2f * u, p.y); trunk.lineTo(x + sw * 0.3f - 1.1f * u, p.y - h); trunk.lineTo(x + sw * 0.3f + 1.1f * u, p.y - h); trunk.lineTo(x + 2.2f * u, p.y); trunk.closeSubPath();
            g.setColour(mulA(Colour(0xff2a1c12).interpolatedWith(Colour(0xff4a3020), p.d), a)); g.fillPath(trunk);
            const Point<float> c { x + sw * 0.35f, p.y - h * 1.02f };
            const float R = (14.f + 16.f * p.s) * u * depth(p) * (0.85f + 0.3f * l) * grow;
            g.setColour(mulA(Colour(0xff2a4a22).interpolatedWith(Colour(0xff6a8a38), p.seed), a * 0.92f));
            g.fillEllipse(c.x - R, c.y - R * 0.75f, R * 2.f, R * 1.55f);
            g.setColour(mulA(Colour(0xff88c060).interpolatedWith(spec(p.band), 0.4f), a * (0.12f + 0.35f * l)));
            g.fillEllipse(c.x - R * 0.55f, c.y - R * 0.7f, R * 1.1f, R * 0.7f);
            light.splat(c.x, c.y, R * 0.9f, spec(p.band).interpolatedWith(Colour(0xffe8f0a0), 0.4f), (0.05f + 0.22f * l) * a);
            if (primary) emit.push_back({ c, p.band });
        }
        fillBank(Colour(0xff4a5a30), Colour(0xff2a2818), Colour(0x30c8e080));
        for (auto& p : P) {           // benches
            if (p.kind != 1) continue;
            const float x = p.x * W, w = (12.f + 8.f * p.s) * u * grow, h = 5.5f * u * grow;
            g.setColour(mulA(Colour(0xff3a2a18), a));
            g.fillRoundedRectangle(x - w * 0.5f, p.y - h, w, 1.8f * u, 0.6f);
            g.fillRect(x - w * 0.42f, p.y - h + 1.8f * u, 1.4f * u, h - 1.8f * u);
            g.fillRect(x + w * 0.42f - 1.4f * u, p.y - h + 1.8f * u, 1.4f * u, h - 1.8f * u);
            g.setColour(mulA(Colour(0xff5a3a20), a * 0.85f));
            g.fillRoundedRectangle(x - w * 0.5f, p.y - h - 4.2f * u * grow, w, 1.5f * u, 0.5f);
            g.fillRect(x - w * 0.45f, p.y - h - 4.2f * u * grow, 1.2f * u, 4.2f * u * grow);
            g.fillRect(x + w * 0.45f - 1.2f * u, p.y - h - 4.2f * u * grow, 1.2f * u, 4.2f * u * grow);
        }
        for (auto& p : P) {           // promenade lamps, warm globes
            if (p.kind != 2) continue;
            const float l = lv(p), x = p.x * W, h = (0.12f + 0.06f * p.s) * H * grow;
            Path pole; pole.startNewSubPath(x - 1.0f * u, p.y); pole.lineTo(x - 0.55f * u, p.y - h); pole.lineTo(x + 0.55f * u, p.y - h); pole.lineTo(x + 1.0f * u, p.y); pole.closeSubPath();
            g.setColour(mulA(Colour(0xff2a2418), a)); g.fillPath(pole);
            const Point<float> bulb { x, p.y - h };
            const Colour lc = Colour(0xffffe0a0).interpolatedWith(spec(p.band), 0.3f);
            g.setColour(mulA(lc, a * (0.45f + 0.55f * l))); g.fillEllipse(bulb.x - 3.2f * u, bulb.y - 3.2f * u, 6.4f * u, 6.4f * u);
            light.splat(bulb.x, bulb.y, (10.f + 18.f * l) * u, lc, (0.06f + 0.4f * l) * a);
            if (primary) emit.push_back({ bulb, p.band });
        }
        break;
    }
    case B::Radio: {                  // lattice masts, dishes with radiating waves, sondes rising
        for (auto& p : P) {           // masts
            if (p.kind != 1) continue;
            const float l = lv(p), x = p.x * W;
            const float h = (0.24f + 0.26f * p.s) * H * depth(p) * (0.6f + 0.55f * l) * grow;
            const float sw = swayAt(p.x, p.phase, 5.f);
            const Point<float> top { x + sw * h * 0.08f, p.y - h };
            Path mast; mast.startNewSubPath(x - 2.0f * u, p.y); mast.lineTo(top.x - 0.5f * u, top.y); mast.lineTo(top.x + 0.5f * u, top.y); mast.lineTo(x + 2.0f * u, p.y); mast.closeSubPath();
            g.setColour(mulA(Colour(0xff1a1c20), a)); g.fillPath(mast);
            Path lattice;
            for (int k = 1; k <= 5; ++k) {
                const float s = (float) k / 5.f;
                const Point<float> c { x + (top.x - x) * s, p.y - h * s };
                const float w = (14.f - 2.2f * (float) k) * u * grow;
                lattice.startNewSubPath(c.x - w, c.y); lattice.lineTo(c.x + w, c.y);
                lattice.startNewSubPath(c.x - w, c.y); lattice.lineTo(c.x + w, c.y - h * 0.18f);
                lattice.startNewSubPath(c.x + w, c.y); lattice.lineTo(c.x - w, c.y - h * 0.18f);
                lattice.startNewSubPath(c.x - w, c.y); lattice.lineTo(x - 10.f * u, p.y);
                lattice.startNewSubPath(c.x + w, c.y); lattice.lineTo(x + 10.f * u, p.y);
            }
            g.setColour(mulA(Colour(0xff3a4048), a * 0.75f)); g.strokePath(lattice, PathStrokeType(0.85f * u));
            const Colour tipc = Colour(0xffff7030).interpolatedWith(spec(p.band), 0.45f);
            g.setColour(mulA(tipc, a * (0.5f + 0.5f * l))); g.fillEllipse(top.x - 2.4f * u, top.y - 2.4f * u, 4.8f * u, 4.8f * u);
            light.splat(top.x, top.y, (7.f + 18.f * l) * u, tipc, (0.1f + 0.55f * l) * a);
            if (primary) emit.push_back({ top, p.band });
        }
        fillBank(Colour(0xff2a2c28), Colour(0xff121416), Colour(0x30ffc070));
        for (auto& p : P) {           // dishes, waves pulsing with the signal
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W, r = (11.f + 13.f * p.s) * u * depth(p) * grow;
            const float ang = -0.85f + p.seed * 0.7f;
            const Point<float> c { x, p.y - r * 0.35f };
            Path dish; dish.addEllipse(-r, -r * 0.48f, r * 2.f, r * 0.96f);
            const auto tr = AffineTransform::rotation(ang).translated(c.x, c.y);
            g.setColour(mulA(Colour(0xff2a2e32), a)); g.fillPath(dish, tr);
            g.setColour(mulA(Colour(0xffffc070).interpolatedWith(spec(p.band), 0.4f), a * (0.2f + 0.6f * l)));
            g.strokePath(dish, PathStrokeType(1.4f * u), tr);
            Path stand; stand.startNewSubPath(c.x, c.y); stand.lineTo(x - 3.f * u, p.y); stand.lineTo(x + 3.f * u, p.y); stand.closeSubPath();
            g.setColour(mulA(Colour(0xff181a1c), a)); g.fillPath(stand);
            for (int k = 1; k <= 4; ++k) {
                const float phase = std::fmod(tt * (0.7f + 0.6f * l) + p.phase + (float) k * 0.55f, 1.f);
                const float rad = r * (1.15f + 1.7f * phase);
                const float alw = (1.f - phase) * (0.12f + 0.55f * l) * a;
                Path arc; arc.addCentredArc(c.x, c.y, rad, rad * 0.72f, ang, -0.7f, 0.7f, true);
                g.setColour(mulA(spec(p.band).interpolatedWith(Colour(0xffffc070), 0.35f), alw));
                g.strokePath(arc, PathStrokeType((1.1f + 1.4f * (1.f - phase)) * u));
            }
            if (l > 0.3f) light.splat(c.x, c.y, (10.f + 16.f * l) * u, spec(p.band), (l - 0.15f) * 0.4f * a);
            if (primary) emit.push_back({ c, p.band });
        }
        for (auto& p : P) {           // weather sondes and balloons climbing on the envelope
            if (p.kind != 2) continue;
            const float l = lv(p);
            const float rise = std::fmod(tt * (10.f + 22.f * env) * u + p.phase * 90.f * u, groundY + 50.f * u);
            const float x = p.x * W + 8.f * u * std::sin(tt * 0.4f + p.phase);
            const float y = p.y - rise;
            const float br = (5.f + 6.f * p.s) * u * (0.85f + 0.3f * l) * grow;
            const Colour bc = Colour(0xffe8f0ff).interpolatedWith(spec(p.band), 0.35f);
            g.setColour(mulA(bc, a * (0.7f + 0.3f * l))); g.fillEllipse(x - br, y - br * 1.15f, br * 2.f, br * 2.15f);
            g.setColour(mulA(Colours::white, a * 0.35f)); g.fillEllipse(x - br * 0.45f, y - br * 0.85f, br * 0.7f, br * 0.5f);
            g.setColour(mulA(Colour(0xff2a2c30), a * 0.85f));
            g.drawLine(x, y + br * 0.95f, x, y + br * 2.1f, 0.8f * u);
            g.fillRect(x - 2.2f * u, y + br * 2.0f, 4.4f * u, 3.2f * u);
            if (l > 0.35f) light.splat(x, y, br * 1.6f, bc, (l - 0.2f) * 0.25f * a);
            if (primary) emit.push_back({ { x, y }, p.band });
        }
        break;
    }
    case B::Tape: {                   // tape-reel hubs; a ribbon of tape unspools between them
        fillBank(Colour(0xff2a1814), Colour(0xff120808), Colour(0x40ffd080));
        for (auto& p : P) {
            if (p.kind != 0) continue;
            const float l = lv(p), x = p.x * W;
            const float R = (16.f + 14.f * p.s) * u * depth(p) * grow;
            const float cy = p.y - R * 0.85f;
            const float spin = tt * (0.4f + 0.8f * l) * (p.seed > 0.5f ? 1.f : -1.f) + p.phase;
            g.setColour(mulA(Colour(0xff1a1010), a)); g.fillEllipse(x - R, cy - R, R * 2.f, R * 2.f);
            g.setColour(mulA(Colour(0xff3a2018), a)); g.drawEllipse(x - R, cy - R, R * 2.f, R * 2.f, 2.2f * u);
            for (int k = 1; k <= 4; ++k) {
                const float rr = R * (0.25f + 0.16f * (float) k);
                g.setColour(mulA(Colour(0xff4a2818).interpolatedWith(spec(p.band), 0.2f), a * 0.7f));
                g.drawEllipse(x - rr, cy - rr, rr * 2.f, rr * 2.f, 1.1f * u);
            }
            Path spokes;
            for (int k = 0; k < 6; ++k) {
                const float ang = spin + (float) k * MathConstants<float>::pi / 3.f;
                spokes.startNewSubPath(x + std::cos(ang) * R * 0.22f, cy + std::sin(ang) * R * 0.22f);
                spokes.lineTo(x + std::cos(ang) * R * 0.92f, cy + std::sin(ang) * R * 0.92f);
            }
            g.setColour(mulA(Colour(0xff6a4030), a * 0.8f)); g.strokePath(spokes, PathStrokeType(1.4f * u));
            g.setColour(mulA(Colour(0xffffc060).interpolatedWith(spec(p.band), 0.4f), a * (0.25f + 0.6f * l)));
            g.fillEllipse(x - R * 0.16f, cy - R * 0.16f, R * 0.32f, R * 0.32f);
            light.splat(x, cy, R * 0.9f, spec(p.band).interpolatedWith(Colour(0xffffc060), 0.4f), (0.06f + 0.28f * l) * a);
            if (primary) emit.push_back({ { x, cy }, p.band });
        }
        // a long ribbon of tape flowing like a river behind the hubs
        {
            Path ribbon;
            const int n = 28;
            Array<Point<float>> lft, rgt;
            const float y0 = groundY - 8.f * u, flutter = 6.f * u * std::sin(tt * 2.4f + env * 4.f);
            for (int i = 0; i <= n; ++i) {
                const float s = (float) i / (float) n;
                const float x = -20.f * u + s * (W + 40.f * u);
                const float y = y0 + 10.f * u * std::sin(s * 4.2f + tt * 0.6f) + flutter * std::sin(s * 7.f + tt * 1.7f) * s;
                const float w = (3.2f + 1.4f * std::sin(s * 9.f + tt)) * u;
                lft.add({ x, y - w }); rgt.add({ x, y + w });
            }
            ribbon.startNewSubPath(lft[0]);
            for (int i = 1; i <= n; ++i) ribbon.lineTo(lft[i]);
            for (int i = n; i >= 0; --i) ribbon.lineTo(rgt[i]);
            ribbon.closeSubPath();
            g.setColour(mulA(Colour(0xff2a1814).interpolatedWith(Colour(0xff5a3020), 0.4f), a * 0.85f)); g.fillPath(ribbon);
            g.setColour(mulA(Colour(0xffffc080), a * (0.12f + 0.25f * texLvl))); g.strokePath(ribbon, PathStrokeType(0.8f * u));
        }
        break;
    }
    case B::Grain: {                  // the landscape has dissolved; only flowing colour fields remain
        const float drift = tt * (10.f + 32.f * env);
        for (int k = 0; k < 6; ++k) {
            const float t0 = (float) k / 6.f;
            const Colour c = S.spectrum(std::fmod(t0 + 0.08f * std::sin(tt * 0.35f + (float) k), 1.f));
            const float cx = std::fmod(W * (0.12f + 0.76f * t0) + drift * (k % 2 == 0 ? 1.f : -0.7f) + 70.f * std::sin(tt * 0.22f + (float) k), W + 240.f) - 120.f;
            const float cy = H * (0.12f + 0.76f * (0.5f + 0.5f * std::sin(tt * 0.17f + t0 * 5.f + env * 1.6f)));
            const float rx = (200.f + 90.f * std::sin(tt * 0.3f + (float) k)) * u;
            const float ry = (100.f + 55.f * std::cos(tt * 0.25f + (float) k)) * u;
            ColourGradient cg(c.withAlpha(0.22f * a), cx, cy, c.withAlpha(0.f), cx + rx, cy, true);
            g.setGradientFill(cg);
            g.fillEllipse(cx - rx, cy - ry, rx * 2.f, ry * 2.f);
            light.splat(cx, cy, rx * 0.55f, c, (0.07f + 0.14f * env + 0.08f * texLvl) * a, ry / jmax(1.f, rx));
        }
        {
            const float y0 = H * (0.35f + 0.25f * std::sin(tt * 0.15f + env * 2.2f));
            ColourGradient wash(S.spectrum(0.12f).withAlpha(0.12f * a), 0.f, y0 - 90.f * u,
                                S.spectrum(0.82f).withAlpha(0.00f), 0.f, y0 + 160.f * u, false);
            wash.addColour(0.5, S.spectrum(0.48f).withAlpha(0.14f * a));
            g.setGradientFill(wash);
            g.fillRect(0.f, 0.f, W, H);
        }
        break;
    }


    }
}

// ------------------------------------------------------------------------------------------------ floors
void MeadowView::floorWater(Graphics& g, const biome::Look& S, float a)
{
    const float W = (float) getWidth(), H = (float) getHeight(), tt = (float) t;
    g.setGradientFill(ColourGradient(mulA(S.floorTop, a), 0.f, waterY, mulA(S.floorBottom, a), 0.f, H, false));
    g.fillRect(0.f, waterY, W, H - waterY);
    g.setColour(mulA(S.rippleCol, a * (0.04f + 0.08f * S.reflect))); g.fillRect(0.f, waterY, W, 1.f);
    const float cx = celCentre().x;
    if (S.reflect > 0.01f)
        for (int j = 0; j < 16; ++j) {
            const float y = waterY + 5.f + (float) j * (H - waterY - 10.f) / 16.f;
            const float hw = (5.f + (float) j * 2.2f) * (0.55f + 0.45f * std::sin(tt * 1.6f + (float) j * 1.31f)) * (0.8f + 0.4f * S.celSize);
            const float xo = 3.f * std::sin(tt * 1.05f + (float) j * 0.9f);
            g.setColour(S.discA.interpolatedWith(S.halo, 0.3f).withAlpha(jmax(0.f, 0.32f - (float) j * 0.016f) * (0.6f + 0.4f * texLvl) * S.reflect * a));
            g.fillRoundedRectangle(cx + xo - hw, y, 2.f * hw, 1.6f, 0.8f);
        }
    if (S.reflect > 0.01f)
        for (size_t i = 0; i < emit.size(); i += 2) {
            const auto& e = emit[i];
            const float l = tex[(size_t) e.band]; if (l < 0.12f) continue;
            const float ry = waterY + (groundY - e.p.y) * 0.45f + 6.f;
            if (ry > H - 4.f || ry < waterY) continue;
            light.splat(e.p.x + 1.5f * std::sin(tt * 2.3f + ry * 0.2f), ry, 3.f + 4.f * l, S.spectrum((float) e.band / (float) (nb - 1)), 0.30f * l * S.reflect * a, 3.5f);
        }
    if (S.waves > 0.01f)
        for (int k = 0; k < 8; ++k) {
            const float y = waterY + 7.f + (float) (k * k) * 1.45f;
            if (y > H) break;
            const float speed = (6.f + (float) k * 3.f) * (0.6f + 0.4f * S.waves);
            g.setColour(mulA(S.rippleCol, a * (0.035f + 0.01f * (float) k) * jmin(1.5f, S.waves)));
            const float dash = 22.f * (0.7f + 0.3f * S.waves);
            for (float x = std::fmod(tt * speed + (float) k * 37.f, 70.f) - 70.f; x < W; x += 70.f)
                g.fillRect(x, y, dash + 10.f * std::sin(x * 0.03f + (float) k), 1.f);
        }
}

void MeadowView::paintFloor(Graphics& g, int style, float a)
{
    if (a <= 0.003f) return;
    const auto& S = biome::get(style);
    const float W = (float) getWidth(), H = (float) getHeight(), u = H / 430.f, tt = (float) t;
    const float fh = H - waterY;
    auto& P = props[(size_t) style];
    auto spec = [&](int band) { return S.spectrum((float) band / (float) (nb - 1)); };
    auto grad = [&](Colour top, Colour bottom) { g.setGradientFill(ColourGradient(mulA(top, a), 0.f, waterY, mulA(bottom, a), 0.f, H, false)); g.fillRect(0.f, waterY, W, fh); };

    switch (style) {
    default:
    case B::Meadow:
    case B::Rainforest:
        floorWater(g, S, a);
        break;

    case B::Swamp: {                  // murky water, duckweed, lily pads with glowing flowers
        floorWater(g, S, a);
        g.setColour(mulA(Colour(0xff6a8a3a), a * 0.35f));
        {   Path weed;   // one batched fill instead of 170 ellipse fills
            for (size_t i = 0; i < duckweed.size(); ++i) {
                const auto& d = duckweed[i];
                const float x = std::fmod(d.x + tt * 2.f * (0.5f + 0.5f * (float) (i % 3)), W);
                const float s = (0.8f + 1.4f * (d.y - waterY) / fh) * u;
                weed.addRectangle(x, d.y, s * 1.6f, s * 0.6f);
            }
            g.fillPath(weed);
        }
        for (auto& p : P) {
            const float l = tex[(size_t) p.band], x = p.x * W;
            const float w = (10.f + 16.f * p.s) * u * (0.5f + 0.8f * (p.y - waterY) / fh), h = w * 0.32f;
            const float y = p.y + 1.2f * u * std::sin(tt * 1.3f + p.phase) + shiver * 1.5f * u * std::sin(tt * 17.f + p.phase);
            Path pad; pad.addPieSegment(x - w * 0.5f, y - h * 0.5f, w, h, 0.35f + p.seed, 0.35f + p.seed + 5.8f, 0.f);
            g.setColour(mulA(Colour(0xff1e3a16).interpolatedWith(Colour(0xff2e5020), p.seed), a)); g.fillPath(pad);
            g.setColour(mulA(Colour(0xffa8d080), a * 0.25f)); g.strokePath(pad, PathStrokeType(0.7f));
            if (p.seed > 0.55f) {
                const Colour fc = p.seed > 0.8f ? Colour(0xffffb8d8) : Colour(0xfffff4e0);
                Path fl; fl.addStar({ x + w * 0.1f, y - h * 0.3f }, 6, 1.2f * u, (2.4f + 2.f * l) * u, p.phase);
                g.setColour(mulA(fc, a * (0.6f + 0.4f * l))); g.fillPath(fl);
                light.splat(x + w * 0.1f, y - h * 0.3f, (5.f + 8.f * l) * u, fc.interpolatedWith(spec(p.band), 0.5f), (0.06f + 0.5f * l) * a);
            }
        }
        break;
    }

    case B::Coast: {                  // the sea: rollers come in and break into foam on the sand
        floorWater(g, S, a);
        const float beachY = H - 30.f * u;
        g.setGradientFill(ColourGradient(mulA(Colour(0xff2a3040), a), 0.f, beachY, mulA(Colour(0xff10141c), a), 0.f, H, false));
        Path beach; beach.startNewSubPath(0.f, H);
        for (float x = 0.f; x <= W + 8.f; x += 8.f) beach.lineTo(x, beachY + 4.f * u * std::sin(x * 0.006f + 0.5f));
        beach.lineTo(W + 8.f, H); beach.closeSubPath();
        g.fillPath(beach);
        for (int k = 0; k < 4; ++k) {
            const float ph = std::fmod(tt * (0.16f + 0.12f * env) + (float) k * 0.25f, 1.f);
            const float y = waterY + 4.f * u + std::pow(ph, 1.4f) * (beachY - waterY - 2.f * u);
            const float alpha = std::sin(MathConstants<float>::pi * ph) * (0.25f + 0.55f * texLvl + 0.3f * env) * a;
            const float amp = (1.f + 3.f * ph) * u;
            Path w; w.startNewSubPath(-5.f, y);
            for (float x = 0.f; x <= W + 10.f; x += 10.f) w.lineTo(x, y + amp * std::sin(x * 0.018f + (float) k * 1.7f + tt * 0.6f));
            g.setColour(Colours::white.withAlpha(jmin(1.f, alpha * 0.8f))); g.strokePath(w, PathStrokeType((0.8f + 1.6f * ph) * u));
            if (ph > 0.65f) {          // breaking: foam
                Random rr(k * 131 + (int) (tt * 0.16f));
                g.setColour(Colours::white.withAlpha(jmin(1.f, alpha * 0.6f)));
                Path foam;
                for (int i = 0; i < 60; ++i) {
                    const float x = rr.nextFloat() * W, fy = y + amp * std::sin(x * 0.018f + (float) k * 1.7f + tt * 0.6f) + (rr.nextFloat() * 6.f - 1.f) * u * ph;
                    const float s = (1.f + 1.6f * rr.nextFloat()) * u;
                    foam.addRoundedRectangle(x, fy, s * 1.8f, s * 0.8f, s * 0.4f);
                }
                g.fillPath(foam);
                if (k % 2 == 0) for (int i = 0; i < 8; ++i) { const float x = W * ((float) i + 0.5f) / 8.f; light.splat(x, y, 26.f * u, Colour(0xffe8f6ff), alpha * 0.25f, 0.3f); }
            }
        }
        break;
    }

    case B::Dunes: {                  // sand: wind ripples drifting with the input
        grad(Colour(0xff7a4024), Colour(0xff1e0e07));
        {   // wind ripples: each row is a strip of a cached image, scrolled at its own speed (cheap blits, no stroking)
            const float sc = jlimit(1.f, 3.f, g.getInternalContext().getPhysicalPixelScaleFactor());
            const float pmax = MathConstants<float>::twoPi / 0.015f, iw = W + pmax + 4.f;
            const float key = W * 7.f + H * 13.f + sc;
            if (sandRip.isNull() || sandRipKey != key) {
                sandRipKey = key;
                sandRip = Image(Image::ARGB, (int) std::ceil(iw * sc), (int) std::ceil(fh * sc) + 4, true);
                Graphics ig(sandRip); ig.addTransform(AffineTransform::scale(sc));
                for (int k = 0; k < 11; ++k) {
                    const float y0 = 4.f * u + std::pow((float) k / 10.f, 1.4f) * (fh - 10.f * u);
                    const float amp = (1.f + 2.5f * (float) k / 10.f) * u, f = 0.035f - 0.002f * (float) k;
                    Path r; r.startNewSubPath(0.f, y0 + amp * std::sin((float) k));
                    for (float x = 3.f; x <= iw; x += 3.f) r.lineTo(x, y0 + amp * std::sin(x * f + (float) k));
                    ig.setColour(Colour(0xff1a0904).withAlpha(0.25f)); ig.strokePath(r, PathStrokeType(0.9f * u), AffineTransform::translation(0.f, 1.6f * u));
                    ig.setColour(Colour(0xffffc890).withAlpha(0.10f + 0.03f * (float) k)); ig.strokePath(r, PathStrokeType(0.9f * u));
                }
            }
            g.setOpacity(jlimit(0.f, 1.f, a));
            for (int k = 0; k < 11; ++k) {
                const float y0 = 4.f * u + std::pow((float) k / 10.f, 1.4f) * (fh - 10.f * u);
                const float amp = (1.f + 2.5f * (float) k / 10.f) * u, f = 0.035f - 0.002f * (float) k;
                const float period = MathConstants<float>::twoPi / f, drift = tt * (6.f + 18.f * env) * (1.f + 0.2f * (float) k);
                const float sx = std::fmod(drift, period), top = jmax(0.f, y0 - amp - 2.f * u), hh = amp * 2.f + 6.f * u;
                g.drawImage(sandRip, 0, (int) (waterY + top), (int) W, (int) hh, (int) (sx * sc), (int) (top * sc), (int) (W * sc), (int) (hh * sc));
            }
            g.setOpacity(1.f);
        }
        for (auto& p : P) {           // half-buried stones
            if (p.kind != 2) continue;
            const float x = p.x * W, w = (6.f + 10.f * p.s) * u * (0.6f + 0.7f * (p.y - waterY) / fh);
            g.setColour(mulA(Colour(0xff2a140a), a)); g.fillEllipse(x - w * 0.5f, p.y - w * 0.18f, w, w * 0.36f);
            g.setColour(mulA(Colour(0xffffc890), a * 0.25f)); g.fillEllipse(x - w * 0.35f, p.y - w * 0.18f, w * 0.5f, w * 0.12f);
        }
        break;
    }

    case B::Tundra: {                 // a frozen lake: clear ice, cracks, glints, the moon mirrored
        floorWater(g, S, a);
        g.setColour(mulA(Colour(0xffcfefff), a * 0.07f)); g.fillRect(0.f, waterY, W, fh);
        g.setColour(mulA(Colours::white, a * 0.22f)); g.strokePath(iceCracks, PathStrokeType(0.8f * u));
        g.setColour(mulA(Colour(0xff0a1a24), a * 0.35f)); g.strokePath(iceCracks, PathStrokeType(0.8f * u), AffineTransform::translation(0.f, 1.2f * u));
        for (int i = 0; i < 26; ++i) {
            const float x = std::fmod((float) i * 173.3f, W), y = waterY + 6.f * u + std::fmod((float) i * 37.1f, fh - 14.f * u);
            const int band = jlimit(0, nb - 1, (int) (x / W * (float) nb));
            const float l = tex[(size_t) band], tw = 0.5f + 0.5f * std::sin(tt * (1.5f + (float) (i % 5)) + (float) i);
            const float s = (2.f + 6.f * l) * u * tw;
            if (s < 0.6f) continue;
            g.setColour(mulA(Colours::white, a * (0.25f + 0.6f * l) * tw));
            g.fillRect(x - s, y - 0.4f, s * 2.f, 0.8f); g.fillRect(x - 0.4f, y - s, 0.8f, s * 2.f);
            light.splat(x, y, (3.f + 6.f * l) * u, spec(band), (0.05f + 0.4f * l) * tw * a);
        }
        break;
    }

    case B::Forest: {                 // forest floor: loam, moss, fallen needles, glowing mushrooms
        grad(Colour(0xff0f1a12), Colour(0xff030604));
        g.setColour(mulA(Colour(0xff5a3a1e), a * 0.45f)); g.strokePath(needles, PathStrokeType(0.7f * u));
        for (auto& p : P) {
            const float x = p.x * W, l = tex[(size_t) p.band], near = 0.5f + 0.8f * (p.y - waterY) / fh;
            if (p.kind == 2) {        // moss
                const float w = (22.f + 30.f * p.s) * u * near;
                g.setColour(mulA(Colour(0xff1e4a24), a * 0.45f)); g.fillEllipse(x - w * 0.5f, p.y - w * 0.12f, w, w * 0.24f);
                g.setColour(mulA(Colour(0xff4a8a3a).interpolatedWith(spec(p.band), 0.3f), a * (0.10f + 0.3f * l))); g.fillEllipse(x - w * 0.3f, p.y - w * 0.08f, w * 0.6f, w * 0.12f);
            } else if (p.kind == 3) { // bioluminescent mushrooms: glow with their band
                const float h = (5.f + 6.f * p.s) * u * near, cw = h * 1.1f;
                const Colour mc = Colour(0xff8affd6).interpolatedWith(spec(p.band), 0.4f);
                g.setColour(mulA(Colour(0xffd8e8d0), a * 0.6f)); g.fillRect(x - 0.8f * u, p.y - h, 1.6f * u, h);
                Path cap; cap.addPieSegment(x - cw * 0.5f, p.y - h - cw * 0.35f, cw, cw * 0.7f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, 0.f);
                g.setColour(mulA(mc, a * (0.45f + 0.55f * l))); g.fillPath(cap);
                light.splat(x, p.y - h, (7.f + 12.f * l) * u, mc, (0.10f + 0.7f * l) * a);
            }
        }
        break;
    }

    case B::Alpine: {                 // scree: stones and old snow patches
        grad(Colour(0xff2e3450), Colour(0xff090c18));
        for (int i = 0; i < 6; ++i) {
            const float x = std::fmod((float) i * 211.f + 60.f, W), y = waterY + (10.f + (float) i * 9.f) * u, w = (50.f + 30.f * (float) (i % 3)) * u;
            g.setColour(mulA(Colour(0xffe8e0f0), a * 0.18f)); g.fillEllipse(x - w * 0.5f, y - w * 0.06f, w, w * 0.12f);
        }
        for (auto& p : P) {
            if (p.kind != 3) continue;
            const float x = p.x * W, w = (5.f + 10.f * p.s) * u * (0.5f + 0.9f * (p.y - waterY) / fh);
            g.setColour(mulA(Colour(0xff1a1f30), a)); g.fillEllipse(x - w * 0.5f, p.y - w * 0.25f, w, w * 0.5f);
            g.setColour(mulA(Colour(0xffffc0d0), a * 0.22f)); g.fillEllipse(x - w * 0.38f, p.y - w * 0.25f, w * 0.55f, w * 0.18f);
        }
        break;
    }

    case B::Volcanic: {               // basalt crust over lava: fissures glow and flow with their band
        grad(Colour(0xff140605), Colour(0xff040101));
        Path dim, bright;
        for (auto& s : lavaSegs) {
            const float l = tex[(size_t) s.band];
            const float flow = 0.6f + 0.4f * std::sin(tt * 2.2f - s.a.x * 0.02f + s.ph);
            const float I = (0.25f + 0.75f * l) * flow;
            if (I > 0.45f) { bright.startNewSubPath(s.a); bright.lineTo(s.b); }
            else { dim.startNewSubPath(s.a); dim.lineTo(s.b); }
            if (I > 0.5f && (s.band & 1)) light.splat((s.a.x + s.b.x) * 0.5f, (s.a.y + s.b.y) * 0.5f, (8.f + 10.f * l) * u, Colour(0xffff6a1a), (I - 0.4f) * 0.8f * a, 0.45f);
        }
        g.setColour(mulA(Colour(0xffff4a10), a * 0.25f)); g.strokePath(bright, PathStrokeType(4.5f * u));
        g.setColour(mulA(Colour(0xffc83a0a), a * 0.8f)); g.strokePath(dim, PathStrokeType(1.0f * u));
        g.setColour(mulA(Colour(0xffffc060), a)); g.strokePath(bright, PathStrokeType(1.4f * u));
        break;
    }

    case B::Crystal: {                // polished cave floor: faceted tiles, mirrored crystal light
        grad(Colour(0xff160c2c), Colour(0xff04020a));
        Path lines;
        const Point<float> vp { W * 0.5f, horizonY };
        for (int k = -14; k <= 14; ++k) {
            const float xb = W * 0.5f + (float) k * W * 0.11f;
            const float t0 = (waterY - vp.y) / (H - vp.y);
            lines.startNewSubPath(vp.x + (xb - vp.x) * t0, waterY); lines.lineTo(xb, H);
        }
        for (int k = 0; k < 7; ++k) { const float y = waterY + std::pow((float) k / 6.f, 1.8f) * fh; lines.startNewSubPath(0.f, y); lines.lineTo(W, y); }
        g.setColour(mulA(Colour(0xffc8a8ff), a * 0.08f)); g.strokePath(lines, PathStrokeType(0.8f));
        for (size_t i = 0; i < emit.size(); ++i) {   // crystal reflections
            const auto& e = emit[i]; const float l = tex[(size_t) e.band];
            const float ry = waterY + (groundY - e.p.y) * 0.5f + 4.f;
            if (ry > H - 4.f) continue;
            light.splat(e.p.x, ry, (4.f + 6.f * l) * u, spec(e.band), (0.08f + 0.4f * l) * a, 2.5f);
        }
        break;
    }

    case B::Savanna: {                // dry cracked earth, heat haze
        grad(Colour(0xff4a2210), Colour(0xff0e0502));
        g.setColour(mulA(Colour(0xff180803), a * 0.7f)); g.strokePath(earthCracks, PathStrokeType(1.0f * u));
        g.setColour(mulA(Colour(0xffffb070), a * 0.10f)); g.strokePath(earthCracks, PathStrokeType(0.8f * u), AffineTransform::translation(0.f, -1.f * u));
        for (int k = 0; k < 3; ++k) {
            const float y = waterY + (3.f + (float) k * 4.f) * u;
            g.setColour(mulA(Colour(0xffffd0a0), a * (0.05f + 0.06f * texLvl)));
            for (float x = std::fmod(tt * 14.f * (float) (k + 1), 90.f) - 90.f; x < W; x += 90.f) g.fillRect(x, y + std::sin(x * 0.05f + tt * 3.f) * u, 40.f * u, 1.f);
        }
        break;
    }

    case B::Abyss: {                  // seabed: sand ripples + dancing caustics (no surface, no reflection)
        grad(Colour(0xff0a3040), Colour(0xff020a10));
        for (int k = 0; k < 8; ++k) {
            const float y = waterY + 4.f * u + std::pow((float) k / 7.f, 1.4f) * (fh - 8.f * u);
            Path r; r.startNewSubPath(0.f, y);
            for (float x = 0.f; x <= W + 10.f; x += 10.f) r.lineTo(x, y + (1.f + (float) k * 0.4f) * u * std::sin(x * 0.03f + (float) k * 2.f));
            g.setColour(mulA(Colour(0xff6ad0e0), a * 0.07f)); g.strokePath(r, PathStrokeType(0.9f));
        }
        const float sc = 0.6f + 0.5f * texLvl;
        for (int iy = 0; iy < 6; ++iy)
            for (int ix = 0; ix < 40; ++ix) {
                const float x = ((float) ix + 0.5f + 0.3f * std::sin((float) iy * 2.f)) * W / 40.f;
                const float y = waterY + std::pow(((float) iy + 0.5f) / 6.f, 1.3f) * fh;
                const float v = std::sin(x * 0.045f + tt * 1.1f) + std::sin(y * 0.11f - tt * 0.9f + x * 0.01f) + std::sin((x + y) * 0.03f + tt * 0.7f);
                const float k = jmax(0.f, v - 0.9f);
                if (k > 0.01f) light.splat(x, y, (10.f + (float) iy * 3.f) * u, Colour(0xff8affff), k * 0.22f * sc * a, 0.4f);
            }
        break;
    }
    case B::City: {                   // wet asphalt, dashed lane, elongated lamp reflections
        grad(Colour(0xff16121a), Colour(0xff060408));
        // kerb
        g.setColour(mulA(Colour(0xff2a2430), a * 0.7f)); g.fillRect(0.f, waterY, W, 3.f * u);
        g.setColour(mulA(Colour(0xffffc070), a * 0.12f)); g.fillRect(0.f, waterY, W, 1.f);
        // lane dashes, scrolling slightly
        for (int k = 0; k < 2; ++k) {
            const float y = waterY + fh * (0.45f + 0.22f * (float) k);
            g.setColour(mulA(Colour(0xffffe0a0), a * 0.18f));
            for (float x = std::fmod(tt * 8.f, 50.f) - 50.f; x < W; x += 50.f) g.fillRoundedRectangle(x, y, 18.f * u, 1.6f * u, 0.8f);
        }
        // stretched reflections of lamps / windows
        for (size_t i = 0; i < emit.size(); ++i) {
            const auto& e = emit[i]; const float l = tex[(size_t) e.band]; if (l < 0.15f) continue;
            const float ry = waterY + jmax(6.f * u, (groundY - e.p.y) * 0.35f);
            if (ry > H - 4.f) continue;
            light.splat(e.p.x, ry, (8.f + 16.f * l) * u, spec(e.band).interpolatedWith(Colour(0xffffc070), 0.4f), (0.08f + 0.35f * l) * a, 4.5f);
        }
        break;
    }
    case B::Factory: {                // stained concrete, grating, glowing vents
        grad(Colour(0xff2a1c18), Colour(0xff0c0808));
        Path grate;
        for (int k = 0; k < 8; ++k) {
            const float y = waterY + 6.f * u + std::pow((float) k / 7.f, 1.3f) * (fh - 10.f * u);
            grate.startNewSubPath(0.f, y); grate.lineTo(W, y);
        }
        for (int i = 0; i < 20; ++i) {
            const float x = ((float) i + 0.5f) * W / 20.f;
            grate.startNewSubPath(x, waterY + 4.f * u); grate.lineTo(x, H);
        }
        g.setColour(mulA(Colour(0xff4a3028), a * 0.18f)); g.strokePath(grate, PathStrokeType(0.8f));
        for (int i = 0; i < 10; ++i) {
            const float x = ((float) i + 0.5f) * W / 10.f, y = waterY + fh * (0.55f + 0.08f * std::sin((float) i));
            const int band = jlimit(0, nb - 1, (int) (x / W * (float) nb));
            const float l = tex[(size_t) band];
            if (l < 0.2f) continue;
            const Colour vc = Colour(0xffff6a20).interpolatedWith(spec(band), 0.3f);
            g.setColour(mulA(vc, a * (0.2f + 0.5f * l))); g.fillRoundedRectangle(x - 7.f * u, y, 14.f * u, 3.f * u, 1.f);
            light.splat(x, y, (8.f + 14.f * l) * u, vc, (0.08f + 0.4f * l) * a, 0.5f);
        }
        break;
    }
    case B::Signal: {                 // a scrolling spectrogram floor, scanlines, no water
        grad(Colour(0xff0c1020), Colour(0xff020208));
        Path lines;
        for (int k = 0; k < 10; ++k) {
            const float y = waterY + 3.f * u + std::pow((float) k / 9.f, 1.2f) * (fh - 6.f * u);
            lines.startNewSubPath(0.f, y); lines.lineTo(W, y);
        }
        g.setColour(mulA(Colour(0xff40ff90), a * 0.07f)); g.strokePath(lines, PathStrokeType(0.7f));
        const float scroll = std::fmod(tt * 40.f, W);
        for (int i = 0; i < nb; ++i) {
            const float l = tex[(size_t) i]; if (l < 0.08f) continue;
            const float x = std::fmod(((float) i + 0.5f) / (float) nb * W + scroll, W);
            const float h = l * fh * 0.55f;
            g.setColour(mulA(spec(i), a * (0.15f + 0.45f * l)));
            g.fillRect(x - 2.f * u, waterY + fh - h, 4.f * u, h);
        }
        // a radar sweep
        const float ang = std::fmod(tt * 0.7f, MathConstants<float>::twoPi);
        const Point<float> c { W * 0.5f, waterY + fh * 0.2f };
        g.setColour(Colour(0xff40ff90).withAlpha(0.08f * a));
        Path sweep; sweep.addPieSegment(c.x - 80.f * u, c.y - 80.f * u, 160.f * u, 160.f * u, ang, ang + 0.45f, 0.f);
        g.fillPath(sweep);
        break;
    }
    case B::DayCity: {               // dry pavement, heat shimmer, a pale kerb, passing traffic
        grad(Colour(0xff8a8880), Colour(0xff3a3834));
        g.setColour(mulA(Colour(0xffb0aaa0), a * 0.7f)); g.fillRect(0.f, waterY, W, 3.f * u);
        g.setColour(mulA(Colour(0xfffff0c0), a * 0.18f)); g.fillRect(0.f, waterY, W, 1.f);
        for (int k = 0; k < 2; ++k) {
            const float y = waterY + fh * (0.42f + 0.24f * (float) k);
            g.setColour(mulA(Colour(0xfffff4d0), a * 0.22f));
            for (float x = std::fmod(tt * 18.f, 56.f) - 56.f; x < W; x += 56.f) g.fillRoundedRectangle(x, y, 20.f * u, 1.8f * u, 0.8f);
        }
        for (int i = 0; i < 5; ++i) {
            const float speed = 36.f + 18.f * (float) i;
            const float x = std::fmod(tt * speed * u + (float) i * 210.f * u, W + 80.f * u) - 40.f * u;
            const float y = waterY + fh * (0.62f + 0.08f * (float) (i % 2));
            const int band = jlimit(0, nb - 1, (int) (x / W * (float) nb));
            const float l = tex[(size_t) band];
            const float cw = (14.f + 8.f * l) * u, ch = 5.f * u;
            g.setColour(mulA(Colour(0xff2a2c30).interpolatedWith(spec(band), 0.25f), a * 0.85f));
            g.fillRoundedRectangle(x, y, cw, ch, 1.2f * u);
            g.setColour(mulA(Colour(0xfffff0c0), a * (0.2f + 0.5f * l)));
            g.fillRect(x + cw - 2.4f * u, y + 1.1f * u, 1.6f * u, 2.6f * u);
        }
        if (texLvl + env > 0.08f)
            for (int k = 0; k < 6; ++k) {
                const float y = waterY + 8.f * u + (float) k * fh * 0.12f;
                const float amp = (3.f + 6.f * env) * u;
                Path sh;
                sh.startNewSubPath(0.f, y);
                for (float x = 0.f; x <= W; x += 16.f)
                    sh.lineTo(x, y + amp * std::sin(x * 0.04f + tt * 3.2f + (float) k));
                g.setColour(mulA(Colour(0xfffff4d8), a * (0.04f + 0.08f * env)));
                g.strokePath(sh, PathStrokeType(1.2f * u));
            }
        break;
    }
    case B::Park: {                   // grass, a pale bike lane, a cyclist rolling past
        grad(Colour(0xff6a7a48), Colour(0xff2a2818));
        g.setColour(mulA(Colour(0xff3a4a28), a * 0.35f));
        for (int i = 0; i < 40; ++i) {
            const float x = ((float) i + 0.4f) * W / 40.f;
            const float y = waterY + fh * (0.15f + 0.7f * std::fmod((float) i * 0.37f, 1.f));
            g.fillRect(x, y, 1.1f * u, 4.f * u);
        }
        const float laneY = waterY + fh * 0.52f;
        g.setColour(mulA(Colour(0xffc8c4b0), a * 0.85f)); g.fillRect(0.f, laneY - 7.f * u, W, 14.f * u);
        g.setColour(mulA(Colour(0xff6a6a58), a * 0.7f));
        g.fillRect(0.f, laneY - 7.4f * u, W, 1.1f * u); g.fillRect(0.f, laneY + 6.3f * u, W, 1.1f * u);
        g.setColour(mulA(Colour(0xfff0ece0), a * 0.7f));
        for (float x = std::fmod(tt * 14.f, 42.f) - 42.f; x < W; x += 42.f)
            g.fillRoundedRectangle(x, laneY - 0.8f * u, 16.f * u, 1.6f * u, 0.6f);
        {
            const float cx = std::fmod(tt * (32.f + 36.f * env) * u, W + 50.f * u) - 25.f * u;
            const float cy = laneY - 2.f * u;
            const float wr = 3.4f * u;
            g.setColour(mulA(Colour(0xff1a1814), a * 0.9f));
            g.drawEllipse(cx - 8.f * u - wr, cy - wr, wr * 2.f, wr * 2.f, 1.2f * u);
            g.drawEllipse(cx + 5.f * u - wr, cy - wr, wr * 2.f, wr * 2.f, 1.2f * u);
            Path frame; frame.startNewSubPath(cx - 8.f * u, cy); frame.lineTo(cx, cy - 7.f * u); frame.lineTo(cx + 5.f * u, cy); frame.lineTo(cx, cy - 7.f * u); frame.lineTo(cx - 1.f * u, cy - 12.f * u);
            g.strokePath(frame, PathStrokeType(1.3f * u, PathStrokeType::curved, PathStrokeType::rounded));
            g.fillEllipse(cx - 2.4f * u, cy - 16.5f * u, 4.4f * u, 4.4f * u);
            Path body; body.startNewSubPath(cx - 1.f * u, cy - 12.f * u); body.lineTo(cx + 1.5f * u, cy - 6.f * u);
            g.strokePath(body, PathStrokeType(2.0f * u, PathStrokeType::curved, PathStrokeType::rounded));
        }
        break;
    }
    case B::Radio: {                  // a dry ridgeline pad, faint range rings around the dishes
        grad(Colour(0xff2a2c28), Colour(0xff0c0e10));
        Path cracks;
        for (int k = 0; k < 6; ++k) {
            const float y = waterY + 4.f * u + std::pow((float) k / 5.f, 1.25f) * (fh - 8.f * u);
            cracks.startNewSubPath(0.f, y + 2.f * u * std::sin((float) k + 0.4f)); cracks.lineTo(W, y);
        }
        g.setColour(mulA(Colour(0xff4a4038), a * 0.22f)); g.strokePath(cracks, PathStrokeType(0.8f));
        const Point<float> c { W * 0.52f, waterY + fh * 0.28f };
        for (int k = 1; k <= 5; ++k) {
            const float rad = (18.f + 22.f * (float) k) * u * (0.9f + 0.15f * texLvl);
            g.setColour(mulA(Colour(0xffffc070), a * (0.05f + 0.07f * texLvl)));
            g.drawEllipse(c.x - rad, c.y - rad * 0.45f, rad * 2.f, rad * 0.9f, 0.9f);
        }
        break;
    }
    case B::Tape: {                   // a giant record: groove rings with wow-and-flutter wobble, dust
        grad(Colour(0xff2a1814), Colour(0xff0a0606));
        const Point<float> c { W * 0.5f, waterY + fh * 0.12f };
        const float flutter = 0.012f * std::sin(tt * 2.2f) + 0.008f * env * std::sin(tt * 5.5f);
        const float spin = tt * 0.15f;
        for (int k = 3; k < 22; ++k) {
            const float radx = (18.f + 14.f * (float) k) * u;
            const float rady = radx * 0.22f;
            const float wob = 1.f + flutter * std::sin((float) k * 0.7f + spin);
            const int band = jlimit(0, nb - 1, (int) ((float) (k - 3) / 18.f * (float) (nb - 1)));
            const float l = tex[(size_t) band];
            g.setColour(mulA(Colour(0xff1a0c0a).interpolatedWith(spec(band), 0.15f + 0.25f * l), a * (0.35f + 0.4f * l)));
            g.drawEllipse(c.x - radx * wob, c.y - rady * wob, radx * 2.f * wob, rady * 2.f * wob, 1.0f + 0.5f * l);
        }
        const float lr = 22.f * u;
        g.setColour(mulA(Colour(0xff4a2018).interpolatedWith(Colour(0xffffc060), 0.25f + 0.3f * texLvl), a * 0.85f));
        g.fillEllipse(c.x - lr, c.y - lr * 0.22f, lr * 2.f, lr * 0.44f);
        g.setColour(mulA(Colour(0xff1a0a08), a)); g.fillEllipse(c.x - 4.f * u, c.y - 1.2f * u, 8.f * u, 2.4f * u);
        {
            Random dust(11);
            const int n = 18 + (int) (22.f * texLvl);
            for (int i = 0; i < n; ++i) {
                const float x = std::fmod(dust.nextFloat() * W + tt * (4.f + 10.f * dust.nextFloat()), W);
                const float y = waterY + dust.nextFloat() * fh;
                const float sz = (0.7f + 1.4f * dust.nextFloat()) * u;
                g.setColour(mulA(Colour(0xffffe8c0), a * (0.15f + 0.35f * texLvl)));
                g.fillEllipse(x, y, sz, sz);
            }
        }
        break;
    }
    case B::Grain: {                  // visible film grain over the whole field; density follows the texture
        const float dens = 0.20f + 0.70f * texLvl;
        const auto tile = grainTile();
        const float tw = (float) tile.getWidth(), th = (float) tile.getHeight();
        const float ox = std::fmod(tt * (8.f + 22.f * env), tw);
        const float oy = std::fmod(tt * 5.f, th);
        g.setOpacity(jmin(1.f, dens * a));
        for (float y = -oy; y < H; y += th)
            for (float x = -ox; x < W; x += tw)
                g.drawImageAt(tile, (int) x, (int) y);
        g.setOpacity(1.f);
        break;
    }

    }
}

// ------------------------------------------------------------------------------------------------ transients
void MeadowView::paintImpacts(Graphics& g, int style, float a)
{
    if (a <= 0.003f || ripples.empty()) return;
    const auto& S = biome::get(style);
    const float u = (float) getHeight() / 430.f;
    auto rings = [&](const Ripple& r, Colour c, float flatten) {
        const float uu = r.age / r.life, rad = 6.f + r.age * 95.f;
        const float al = r.strength * std::pow(1.f - uu, 1.6f) * a;
        for (int ring = 0; ring < 3; ++ring) {
            const float rr = rad * (1.f - 0.28f * (float) ring);
            g.setColour(c.withAlpha(jmin(1.f, al * (0.55f - 0.15f * (float) ring))));
            g.drawEllipse(r.x - rr, r.y - rr * flatten, rr * 2.f, rr * 2.f * flatten, 1.2f);
        }
    };
    for (auto& r : ripples) {
        const float uu = r.age / r.life, al = r.strength * a;
        Random rr((int64) ((r.seed + 1.f) * 1e6));
        if (r.seed < 0.f) {           // tiny raindrop rings (only where there is water)
            if (style == B::Rainforest || style == B::Meadow || style == B::Swamp || style == B::Coast) rings(r, S.rippleCol, 0.2f);
            continue;
        }
        auto drops = [&](int n, Colour c, float speed, float spread, float gravity, float size) {
            for (int i = 0; i < n; ++i) {
                const float ang = (rr.nextFloat() - 0.5f) * spread, v = speed * (0.5f + 0.7f * rr.nextFloat()) * u;
                const float x = r.x + std::sin(ang) * v * r.age, y = r.y - std::cos(ang) * v * r.age + 0.5f * gravity * u * r.age * r.age;
                if (y > r.y + 4.f * u) continue;
                const float s = size * u * (1.f - uu * 0.5f);
                g.setColour(c.withAlpha(jmin(1.f, al * (1.f - uu) * 0.9f))); g.fillEllipse(x - s * 0.5f, y - s * 0.5f, s, s);
            }
        };
        auto puff = [&](Colour c) {
            for (int i = 0; i < 3; ++i) {
                const float ox = (rr.nextFloat() - 0.5f) * 30.f * u, rad = (8.f + 46.f * std::sqrt(uu)) * u * (0.6f + 0.6f * rr.nextFloat());
                g.setColour(c.withAlpha(jmin(1.f, al * 0.3f * std::pow(1.f - uu, 1.5f))));
                g.fillEllipse(r.x + ox * (0.5f + uu) - rad, r.y - rad * 0.55f - uu * 14.f * u, rad * 2.f, rad * 1.0f);
            }
        };
        switch (style) {
        default:
        case B::Meadow:
            rings(r, S.rippleCol, 0.2f);
            if (r.age < 0.35f) light.splat(r.x, r.y, 16.f, S.rippleCol, (0.35f - r.age) * 1.6f * al, 0.5f);
            break;
        case B::Rainforest:          // splash crown
            rings(r, S.rippleCol, 0.2f);
            drops(14, Colour(0xffc8f0ff), 120.f, 1.6f, 520.f, 2.2f);
            if (r.age < 0.3f) light.splat(r.x, r.y, 18.f * u, Colour(0xffc8f0ff), (0.3f - r.age) * 2.f * al, 0.5f);
            break;
        case B::Swamp:               // murky rings + rising bubbles of marsh gas
            rings(r, S.rippleCol.withMultipliedAlpha(0.8f), 0.22f);
            for (int i = 0; i < 5; ++i) {
                const float bt = r.age - (float) i * 0.18f; if (bt < 0.f || bt > 0.9f) continue;
                const float s = (2.f + 3.f * rr.nextFloat()) * u * (1.f + bt);
                g.setColour(Colour(0xffc8e8a0).withAlpha(jmin(1.f, al * (0.9f - bt))));
                g.drawEllipse(r.x + (rr.nextFloat() - 0.5f) * 16.f * u - s, r.y - bt * 8.f * u - s, s * 2.f, s * 1.4f, 0.9f);
            }
            break;
        case B::Coast: {             // wave crash: spray thrown up + a foam sheet spreading out
            const float w = (20.f + 220.f * std::sqrt(uu)) * u;
            g.setColour(Colours::white.withAlpha(jmin(1.f, al * 0.5f * (1.f - uu))));
            g.fillEllipse(r.x - w * 0.5f, r.y - 3.f * u, w, 6.f * u * (1.f - uu * 0.5f));
            drops(26, Colours::white, 160.f, 1.4f, 380.f, 2.4f);
            if (r.age < 0.5f) light.splat(r.x, r.y - 10.f * u, 40.f * u, Colour(0xffe8f6ff), (0.5f - r.age) * 1.4f * al, 0.6f);
            break;
        }
        case B::Dunes:   puff(Colour(0xffe0a070)); drops(10, Colour(0xffffd0a0), 70.f, 2.f, 300.f, 1.4f); break;
        case B::Savanna: puff(Colour(0xffc88050)); drops(8, Colour(0xffffc890), 60.f, 2.f, 300.f, 1.3f); break;
        case B::Alpine:  puff(Colour(0xffa0a0c0)); drops(6, Colour(0xff40465e), 90.f, 1.8f, 600.f, 2.6f); break;
        case B::Forest: {            // leaves and needles kicked up
            puff(Colour(0xff4a6a3a));
            for (int i = 0; i < 9; ++i) {
                const float ang = (rr.nextFloat() - 0.5f) * 2.f, v = (40.f + 60.f * rr.nextFloat()) * u;
                const float x = r.x + std::sin(ang) * v * r.age, y = r.y - std::cos(ang) * v * r.age + 90.f * u * r.age * r.age;
                Path lf; lf.addEllipse(-2.4f * u, -1.f * u, 4.8f * u, 2.f * u);
                g.setColour((i % 2 ? Colour(0xffc8782a) : Colour(0xff8aa83a)).withAlpha(jmin(1.f, al * (1.f - uu))));
                g.fillPath(lf, AffineTransform::rotation(r.age * 8.f + (float) i).translated(x, y));
            }
            break;
        }
        case B::Tundra: {            // the ice cracks and glints
            if (r.age < 1.6f) {
                Path c; const float len = (30.f + 60.f * r.strength) * u * jmin(1.f, r.age * 8.f);
                for (int k = 0; k < 5; ++k) {
                    const float ang = (float) k * 1.257f + rr.nextFloat() * 0.6f;
                    jagged(c, rr, { r.x, r.y }, { r.x + std::cos(ang) * len * (0.5f + 0.5f * rr.nextFloat()), r.y + std::sin(ang) * len * 0.25f }, 5, 6.f * u);
                }
                g.setColour(Colours::white.withAlpha(jmin(1.f, al * (1.f - r.age / 1.6f)))); g.strokePath(c, PathStrokeType(1.f * u));
            }
            if (r.age < 0.4f) {
                const float s = (6.f + 26.f * (0.4f - r.age)) * u;
                g.setColour(Colours::white.withAlpha(jmin(1.f, al * (0.4f - r.age) * 2.5f)));
                g.fillRect(r.x - s, r.y - 0.6f, s * 2.f, 1.2f); g.fillRect(r.x - 0.6f, r.y - s * 0.6f, 1.2f, s * 1.2f);
                light.splat(r.x, r.y, 20.f * u, Colour(0xffcfefff), (0.4f - r.age) * 2.f * al);
            }
            break;
        }
        case B::Volcanic: {          // a lava bubble swells and bursts
            const float swell = 0.35f;
            if (r.age < swell) {
                const float rad = (3.f + 14.f * r.strength) * u * (r.age / swell);
                g.setColour(Colour(0xffffa040).withAlpha(jmin(1.f, al * 0.9f))); g.fillEllipse(r.x - rad, r.y - rad * 0.9f, rad * 2.f, rad * 1.2f);
                g.setColour(Colour(0xffffe0a0).withAlpha(jmin(1.f, al * 0.6f))); g.drawEllipse(r.x - rad, r.y - rad * 0.9f, rad * 2.f, rad * 1.2f, 1.f);
                light.splat(r.x, r.y, rad * 2.5f, Colour(0xffff6a1a), al * 0.8f);
            } else {
                const float at = r.age - swell, k = jmax(0.f, 1.f - at / 1.2f);
                for (int i = 0; i < 12; ++i) {
                    const float ang = (rr.nextFloat() - 0.5f) * 2.2f, v = (60.f + 110.f * rr.nextFloat()) * u * r.strength;
                    const float x = r.x + std::sin(ang) * v * at, y = r.y - std::cos(ang) * v * at + 260.f * u * at * at;
                    if (y > r.y + 3.f * u) continue;
                    g.setColour(Colour(0xffffb050).withAlpha(jmin(1.f, al * k))); g.fillEllipse(x - 1.4f * u, y - 1.4f * u, 2.8f * u, 2.8f * u);
                    light.splat(x, y, 5.f * u, Colour(0xffff6a1a), al * k * 0.4f);
                }
                rings(r, Colour(0xffffa040), 0.25f);
            }
            break;
        }
        case B::Crystal: {           // a crystalline ping: star glint + expanding hexagon
            const float rad = (8.f + 90.f * uu) * u;
            Path hx; hx.addPolygon({ r.x, r.y }, 6, rad, 0.f);
            g.setColour(Colour(0xffe0c8ff).withAlpha(jmin(1.f, al * 0.6f * std::pow(1.f - uu, 1.5f))));
            g.strokePath(hx, PathStrokeType(1.f), AffineTransform::scale(1.f, 0.3f, r.x, r.y));
            if (r.age < 0.5f) {
                Path st; st.addStar({ r.x, r.y - 6.f * u }, 4, 1.5f * u, (8.f + 30.f * (0.5f - r.age)) * u, r.age * 2.f);
                g.setColour(Colours::white.withAlpha(jmin(1.f, al * (0.5f - r.age) * 2.f))); g.fillPath(st);
                light.splat(r.x, r.y - 6.f * u, 26.f * u, Colour(0xffc8a8ff), (0.5f - r.age) * 1.8f * al);
            }
            break;
        }
        case B::Abyss: {             // a burst of bubbles rising, a flash of bioluminescence
            for (int i = 0; i < 12; ++i) {
                const float bt = r.age - (float) i * 0.05f; if (bt < 0.f) continue;
                const float s = (1.5f + 3.5f * rr.nextFloat()) * u;
                const float x = r.x + (rr.nextFloat() - 0.5f) * 30.f * u + 4.f * u * std::sin(bt * 6.f + (float) i);
                const float y = r.y - bt * (50.f + 50.f * rr.nextFloat()) * u;
                g.setColour(Colour(0xffb0ffff).withAlpha(jmin(1.f, al * (1.f - uu) * 0.8f))); g.drawEllipse(x - s, y - s, s * 2.f, s * 2.f, 0.9f);
            }
            if (r.age < 0.6f) light.splat(r.x, r.y, 36.f * u, Colour(0xff3affd0), (0.6f - r.age) * 1.2f * al);
            break;
        }

        case B::City: {              // a puddle splash + a flash of headlights
            puff(Colour(0xff8070a0));
            Path spray;
            for (int i = 0; i < 10; ++i) {
                const float ang = -0.2f + 0.4f * rr.nextFloat() + (rr.nextFloat() - 0.5f);
                const float v = (40.f + 50.f * rr.nextFloat()) * u;
                const float x = r.x + std::sin(ang) * v * r.age, y = r.y - std::cos(ang) * v * r.age + 80.f * u * r.age * r.age;
                const float s = (1.2f + 1.6f * rr.nextFloat()) * u * (1.f - uu);
                spray.addEllipse(x - s, y - s * 0.6f, s * 2.f, s * 1.2f);
            }
            g.setColour(Colours::white.withAlpha(jmin(1.f, al * (1.f - uu) * 0.7f))); g.fillPath(spray);
            if (r.age < 0.35f) light.splat(r.x, r.y, 40.f * u, Colour(0xffffe0a0), (0.35f - r.age) * 1.6f * al, 2.2f);
            break;
        }
        case B::Factory: {           // a steam puff and a burst of sparks
            puff(Colour(0xffc8b8a8));
            for (int i = 0; i < 10; ++i) {
                const float ang = (rr.nextFloat() - 0.5f) * 2.2f, v = (50.f + 80.f * rr.nextFloat()) * u;
                const float x = r.x + std::sin(ang) * v * r.age, y = r.y - std::cos(ang) * v * r.age + 200.f * u * r.age * r.age;
                g.setColour(Colour(0xffff8a30).withAlpha(jmin(1.f, al * (1.f - uu))));
                g.fillEllipse(x - 1.2f * u, y - 1.2f * u, 2.4f * u, 2.4f * u);
            }
            if (r.age < 0.4f) light.splat(r.x, r.y, 28.f * u, Colour(0xffff6a20), (0.4f - r.age) * 1.5f * al);
            break;
        }
        case B::Signal: {            // a square glitch flash + expanding scan ring
            const float rad = (8.f + 70.f * std::sqrt(jmin(1.f, r.age * 2.f))) * u;
            Path sq; sq.addRectangle(r.x - rad, r.y - rad * 0.35f, rad * 2.f, rad * 0.7f);
            g.setColour(Colour(0xff40ff90).withAlpha(jmin(1.f, al * (1.f - uu) * 0.7f)));
            g.strokePath(sq, PathStrokeType((1.2f + 1.5f * (1.f - uu)) * u));
            if (r.age < 0.35f) {
                g.setColour(Colours::white.withAlpha(jmin(1.f, al * (0.35f - r.age) * 2.5f)));
                g.fillRect(r.x - 18.f * u, r.y - 1.f, 36.f * u, 2.f);
                light.splat(r.x, r.y, 30.f * u, Colour(0xff80ffc0), (0.35f - r.age) * 2.f * al);
            }
            break;
        }
        case B::DayCity: {           // a puff of dust and a brief sun glint
            puff(Colour(0xffd0c8b8));
            drops(8, Colour(0xfffff0d0), 50.f, 1.8f, 280.f, 1.5f);
            if (r.age < 0.4f) light.splat(r.x, r.y, 36.f * u, Colour(0xfffff0c0), (0.4f - r.age) * 1.4f * al, 2.0f);
            break;
        }
        case B::Park: {              // kicked-up leaves
            puff(Colour(0xff6a8a40));
            for (int i = 0; i < 8; ++i) {
                const float ang = (rr.nextFloat() - 0.5f) * 2.f, v = (40.f + 55.f * rr.nextFloat()) * u;
                const float x = r.x + std::sin(ang) * v * r.age, y = r.y - std::cos(ang) * v * r.age + 90.f * u * r.age * r.age;
                Path lf; lf.addEllipse(-2.2f * u, -1.f * u, 4.4f * u, 2.f * u);
                g.setColour((i % 2 ? Colour(0xffc8782a) : Colour(0xff88c060)).withAlpha(jmin(1.f, al * (1.f - uu))));
                g.fillPath(lf, AffineTransform::rotation(r.age * 7.f + (float) i).translated(x, y));
            }
            break;
        }
        case B::Radio: {             // expanding transmission rings, warm not green
            const float rad = (8.f + 80.f * std::sqrt(jmin(1.f, r.age * 2.f))) * u;
            g.setColour(Colour(0xffffc070).withAlpha(jmin(1.f, al * (1.f - uu) * 0.75f)));
            g.drawEllipse(r.x - rad, r.y - rad * 0.45f, rad * 2.f, rad * 0.9f, (1.2f + 1.4f * (1.f - uu)) * u);
            g.drawEllipse(r.x - rad * 0.65f, r.y - rad * 0.28f, rad * 1.3f, rad * 0.56f, 1.0f * u);
            if (r.age < 0.35f) light.splat(r.x, r.y, 28.f * u, Colour(0xffff9040), (0.35f - r.age) * 1.8f * al);
            break;
        }
        case B::Tape: {              // a groove skip: dust puff and a wobbling ring
            puff(Colour(0xffc8a080));
            const float rad = (6.f + 70.f * std::sqrt(jmin(1.f, r.age * 2.2f))) * u;
            const float wob = 1.f + 0.08f * std::sin(r.age * 18.f);
            g.setColour(Colour(0xffffc060).withAlpha(jmin(1.f, al * (1.f - uu) * 0.7f)));
            g.drawEllipse(r.x - rad * wob, r.y - rad * 0.22f * wob, rad * 2.f * wob, rad * 0.44f * wob, 1.3f * u);
            if (r.age < 0.35f) light.splat(r.x, r.y, 24.f * u, Colour(0xffffa050), (0.35f - r.age) * 1.6f * al, 0.5f);
            break;
        }
        case B::Grain: {             // a colour bloom and a burst of grain
            const Colour c = S.spectrum(std::fmod(r.seed, 1.f));
            const float rad = (12.f + 90.f * std::sqrt(jmin(1.f, r.age * 1.8f))) * u;
            g.setColour(c.withAlpha(jmin(1.f, al * 0.45f * std::pow(1.f - uu, 1.4f))));
            g.fillEllipse(r.x - rad, r.y - rad * 0.7f, rad * 2.f, rad * 1.4f);
            for (int i = 0; i < 16; ++i) {
                const float ang = rr.nextFloat() * 6.283f, v = (20.f + 70.f * rr.nextFloat()) * u;
                const float x = r.x + std::cos(ang) * v * r.age, y = r.y + std::sin(ang) * v * r.age * 0.7f;
                const float s = (0.8f + 1.8f * rr.nextFloat()) * u;
                g.setColour(Colours::white.withAlpha(jmin(1.f, al * (1.f - uu))));
                g.fillEllipse(x, y, s, s);
            }
            if (r.age < 0.4f) light.splat(r.x, r.y, 34.f * u, c, (0.4f - r.age) * 1.5f * al);
            break;
        }

        }
    }
}

// ------------------------------------------------------------------------------------------------ foreground framing
void MeadowView::paintFront(Graphics& g, int style, float a, float grow)
{
    if (a <= 0.003f) return;
    const auto& S = biome::get(style);
    const float W = (float) getWidth(), H = (float) getHeight(), u = H / 430.f, tt = (float) t;
    const float lo = tex[4], mid = tex[20];
    auto sil = [&](Colour c) { return mulA(c, a); };

    auto reedsFg = [&](Colour col, float heads) {
        for (auto& b : reeds) {
            float s = b.lean + 0.03f * std::sin(tt * 0.7f + b.phase) + env * 0.10f * std::sin(windPhase * 0.8f + b.phase) + shiver * 0.03f * std::sin(tt * 19.f + b.phase);
            s /= b.stiff;
            const float len = b.len * grow;
            const float rx = b.x * W;
            const Point<float> tip { rx + std::sin(s) * len, b.base - std::cos(s) * len };
            g.setColour(sil(col)); g.fillPath(bladeShape(rx, b.base, tip, b.w, 1.f));
            if (b.head && heads > 0.05f && len > 10.f) {
                const Point<float> dir = (tip - Point<float>(rx, b.base)) / len;
                const Point<float> hc = tip - dir * (len * 0.12f);
                Path head; head.addRoundedRectangle(-3.2f, -len * 0.075f, 6.4f, len * 0.15f, 3.2f);
                head.applyTransform(AffineTransform::rotation(std::atan2(dir.x, -dir.y)).translated(hc));
                g.setColour(sil(col.brighter(0.05f))); g.fillPath(head);
                g.setColour(S.spectrum(0.5f).withAlpha((0.07f + 0.10f * texLvl) * heads * a)); g.strokePath(head, PathStrokeType(0.8f));
            }
        }
    };
    auto bigLeaf = [&](Point<float> base, float ang, float len, Colour c, float wid) {
        Path p; addLeaf(p, len, len * wid, AffineTransform::rotation(ang).translated(base));
        g.setColour(sil(c)); g.fillPath(p);
        Path rib; rib.startNewSubPath(base); rib.lineTo(base + Point<float>(std::sin(ang), -std::cos(ang)) * len * 0.92f);
        g.setColour(sil(c.brighter(0.5f).withMultipliedAlpha(0.35f))); g.strokePath(rib, PathStrokeType(1.f));
    };
    auto ribbon = [&](float bx, float h, float wBase, float phase, Colour c) {   // kelp-like ribbon from the bottom edge
        const int n = 16; Array<Point<float>> lft, rgt;
        for (int i = 0; i <= n; ++i) {
            const float s = (float) i / (float) n;
            const float dx = 14.f * u * std::sin(tt * 0.7f + s * 3.5f + phase) * s + env * 20.f * u * s * s;
            const float w = (wBase - 3.f * s) * u * (1.f + 0.3f * std::sin(s * 11.f + tt + phase));
            const Point<float> c0 { bx + dx, H + 4.f - h * s };
            lft.add(c0 - Point<float>(w, 0.f)); rgt.add(c0 + Point<float>(w, 0.f));
        }
        Path p; p.startNewSubPath(lft[0]);
        for (int i = 1; i <= n; ++i) p.lineTo(lft[i]);
        for (int i = n; i >= 0; --i) p.lineTo(rgt[i]);
        p.closeSubPath();
        g.setColour(sil(c)); g.fillPath(p);
    };

    switch (style) {
    default:
    case B::Meadow:  reedsFg(S.fgCol, 1.f); break;
    case B::Swamp: {
        reedsFg(Colour(0xff030603), 0.6f);
        // a cypress trunk on the right with hanging moss
        const float x = W - 34.f * u;
        Path tr; tr.startNewSubPath(x - 34.f * u, H); tr.quadraticTo(x - 12.f * u, H - 40.f * u, x - 11.f * u, H * 0.4f); tr.lineTo(x - 9.f * u, -10.f);
        tr.lineTo(x + 14.f * u, -10.f); tr.lineTo(x + 13.f * u, H * 0.4f); tr.quadraticTo(x + 14.f * u, H - 40.f * u, x + 40.f * u, H); tr.closeSubPath();
        g.setColour(sil(Colour(0xff050803))); g.fillPath(tr);
        Path moss;
        for (int k = 0; k < 9; ++k) {
            const float mx = x - 60.f * u + (float) k * 12.f * u, my = 8.f * u + (float) (k % 3) * 18.f * u, ml = (40.f + 30.f * std::sin((float) k * 2.3f)) * u * grow;
            const float sw = (4.f + 6.f * env) * u * std::sin(tt * 0.8f + (float) k);
            moss.startNewSubPath(mx, my); moss.quadraticTo(mx + sw * 0.5f, my + ml * 0.5f, mx + sw, my + ml);
        }
        g.setColour(sil(Colour(0xff5a6a4a).withMultipliedAlpha(0.6f))); g.strokePath(moss, PathStrokeType(1.6f * u));
        for (int k = 0; k < 3; ++k) {          // low mist drifting over the water
            const float y = groundY - 10.f * u + (float) k * 14.f * u, xo = std::fmod(tt * (8.f + 4.f * (float) k), W);
            ColourGradient mg(Colour(0x00b0c8a0), 0.f, y - 10.f * u, Colour(0x00b0c8a0), 0.f, y + 10.f * u, false);
            mg.addColour(0.5, Colour(0xffb0c8a0).withAlpha((0.07f + 0.05f * texLvl) * a));
            g.setGradientFill(mg);
            g.fillRect(-W + xo, y - 10.f * u, W * 2.f, 20.f * u);
        }
        break;
    }
    case B::Dunes: {                  // a big saguaro on the right, a dead branch on the left
        const float x = W - 52.f * u, h = 0.62f * H * grow, w = 22.f * u;
        Path c;
        c.addRoundedRectangle(x - w * 0.5f, H - h, w, h + 10.f, w * 0.5f);
        c.addRoundedRectangle(x - w * 2.f, H - h * 0.5f, w * 2.f, w * 0.8f, w * 0.4f); c.addRoundedRectangle(x - w * 2.f, H - h * 0.82f, w * 0.85f, h * 0.36f, w * 0.42f);
        c.addRoundedRectangle(x, H - h * 0.62f, w * 1.6f, w * 0.8f, w * 0.4f); c.addRoundedRectangle(x + w * 0.8f, H - h * 0.9f, w * 0.85f, h * 0.32f, w * 0.42f);
        g.setColour(sil(Colour(0xff0e0604))); g.fillPath(c);
        g.setColour(sil(Colour(0xffffa060).withMultipliedAlpha(0.25f + 0.3f * mid))); g.strokePath(c, PathStrokeType(1.2f * u));
        Path br; br.startNewSubPath(-5.f, H - 40.f * u); br.quadraticTo(40.f * u, H - 70.f * u, 70.f * u, H - 120.f * u * grow);
        br.startNewSubPath(30.f * u, H - 64.f * u); br.lineTo(56.f * u, H - 60.f * u - 30.f * u * grow);
        g.setColour(sil(Colour(0xff0e0604))); g.strokePath(br, PathStrokeType(4.f * u, PathStrokeType::curved, PathStrokeType::rounded));
        break;
    }
    case B::Tundra: {                 // a snow-laden spruce on the right
        const float x = W - 56.f * u, h = 0.75f * H * grow, base = H + 4.f;
        Path tree, snow;
        for (int k = 0; k < 6; ++k) {
            const float top = base - h * (0.3f + 0.14f * (float) k) - h * 0.12f, bot = base - h * (0.12f * (float) k), ww = (70.f - 9.f * (float) k) * u * grow;
            const float sw = (env * 3.f + shiver * 2.f) * u * std::sin(tt * 1.3f + (float) k);
            tree.addTriangle(x - ww + sw, bot, x + ww + sw, bot, x + sw * 0.5f, top);
            snow.startNewSubPath(x - ww * 0.9f + sw, bot - 2.f * u); snow.quadraticTo(x - ww * 0.35f + sw, bot - (bot - top) * 0.45f, x + sw * 0.5f, top + 4.f * u);
            snow.quadraticTo(x + ww * 0.35f + sw, bot - (bot - top) * 0.45f, x + ww * 0.9f + sw, bot - 2.f * u);
        }
        g.setColour(sil(Colour(0xff02060a))); g.fillPath(tree);
        g.setColour(sil(Colour(0xffe8f4ff).withMultipliedAlpha(0.55f))); g.strokePath(snow, PathStrokeType(2.4f * u, PathStrokeType::curved, PathStrokeType::rounded));
        break;
    }
    case B::Coast: {                  // driftwood on the left, a marram bunch on the right
        Path log; log.addRoundedRectangle(-30.f * u, -7.f * u, 150.f * u, 14.f * u, 7.f * u);
        g.setColour(sil(Colour(0xff0a0c10))); g.fillPath(log, AffineTransform::rotation(-0.12f).translated(10.f * u, H - 22.f * u));
        Path tuft;
        for (int k = 0; k < 16; ++k) {
            const float bx = W - 70.f * u + (float) k * 4.f * u, len = (60.f + 50.f * std::abs(std::sin((float) k * 1.9f))) * u * grow;
            const float ang = -0.5f + 0.06f * (float) k + 0.35f + env * 0.25f * std::sin(windPhase * 0.8f + (float) k * 0.4f);
            tuft.addPath(bladeShape(bx, H + 4.f, { bx + std::sin(ang) * len, H + 4.f - std::cos(ang) * len }, 3.f * u, 1.2f));
        }
        g.setColour(sil(Colour(0xff06080a))); g.fillPath(tuft);
        break;
    }
    case B::Forest: {                 // fern fronds framing both sides + a trunk on the right edge
        g.setColour(sil(Colour(0xff030604))); g.fillRect(W - 22.f * u, 0.f, 24.f * u, H);
        for (int side = 0; side < 2; ++side) {
            const float bx = side == 0 ? 10.f * u : W - 40.f * u;
            for (int f = 0; f < 3; ++f) {
                const float ang = (side == 0 ? 0.5f : -0.5f) + (float) (f - 1) * 0.45f + 0.04f * std::sin(tt * 0.8f + (float) f) + env * 0.06f * std::sin(windPhase + (float) f);
                const float len = (110.f + 30.f * (float) f) * u * grow;
                const Point<float> dir { std::sin(ang), -std::cos(ang) }, nrm { -dir.y, dir.x };
                Path fern; Point<float> prev { bx, H + 4.f };
                for (int k = 1; k <= 14; ++k) {
                    const float s = (float) k / 14.f;
                    const Point<float> q = Point<float>(bx, H + 4.f) + dir * (len * s) + Point<float>(0.f, sq(s) * len * 0.5f * std::abs(dir.x));
                    const float ls = len * 0.16f * (1.f - s * 0.85f);
                    fern.addTriangle(q.x, q.y, prev.x, prev.y, q.x + nrm.x * ls - dir.x * ls * 0.5f, q.y + nrm.y * ls - dir.y * ls * 0.5f);
                    fern.addTriangle(q.x, q.y, prev.x, prev.y, q.x - nrm.x * ls - dir.x * ls * 0.5f, q.y - nrm.y * ls - dir.y * ls * 0.5f);
                    prev = q;
                }
                g.setColour(sil(Colour(0xff030805))); g.fillPath(fern);
            }
        }
        break;
    }
    case B::Alpine: {                 // a big boulder with edelweiss on the right
        Path rk; rk.startNewSubPath(W - 150.f * u, H + 2.f); rk.lineTo(W - 130.f * u, H - 50.f * u * grow); rk.lineTo(W - 80.f * u, H - 86.f * u * grow);
        rk.lineTo(W - 20.f * u, H - 70.f * u * grow); rk.lineTo(W + 4.f, H - 40.f * u * grow); rk.lineTo(W + 4.f, H + 2.f); rk.closeSubPath();
        g.setColour(sil(Colour(0xff06080f))); g.fillPath(rk);
        g.setColour(sil(Colour(0xffffb0c0).withMultipliedAlpha(0.3f))); g.strokePath(rk, PathStrokeType(1.f * u));
        for (int k = 0; k < 5; ++k) {
            const float l = tex[(size_t) (30 + k * 3)];
            const Point<float> c { W - 120.f * u + (float) k * 22.f * u, H - (58.f + 10.f * std::sin((float) k * 1.7f)) * u * grow - 8.f * u };
            g.setColour(sil(Colour(0xff0a1410))); g.drawLine(c.x, c.y, c.x + 2.f * u, c.y + 14.f * u, 1.4f * u);
            Path st; st.addStar(c, 6, 2.f * u, (4.f + 3.f * l) * u, (float) k);
            g.setColour(sil(Colour(0xfff0ece4))); g.fillPath(st);
            light.splat(c.x, c.y, 8.f * u, Colour(0xfffff0e8), (0.05f + 0.3f * l) * a);
        }
        break;
    }
    case B::Volcanic: {               // obsidian shards on both sides, rims lit by the lava
        for (int k = 0; k < 7; ++k) {
            const bool right = k >= 3;
            const float bx = right ? W - (20.f + 34.f * (float) (k - 3)) * u : (14.f + 40.f * (float) k) * u;
            const float h = (90.f + 60.f * std::abs(std::sin((float) k * 2.7f))) * u * grow * (0.9f + 0.2f * lo), w = (14.f + 6.f * (float) (k % 2)) * u;
            Path s; s.startNewSubPath(bx - w, H + 2.f); s.lineTo(bx + (right ? -1.f : 1.f) * w * 0.6f, H - h); s.lineTo(bx + w, H + 2.f); s.closeSubPath();
            g.setColour(sil(Colour(0xff030101))); g.fillPath(s);
            g.setColour(sil(Colour(0xffff5a1a).withMultipliedAlpha(0.3f + 0.5f * texLvl))); g.strokePath(s, PathStrokeType(1.2f * u));
        }
        break;
    }
    case B::Crystal: {                // stalactites from the cave ceiling + big crystal clusters
        Path st;
        for (int k = 0; k < 13; ++k) {
            const float x = W * (0.22f + 0.033f * (float) k) + 6.f * std::sin((float) k * 3.1f) * u;
            const float len = (24.f + 50.f * std::abs(std::sin((float) k * 1.7f + 0.4f))) * u * grow, w = (6.f + 5.f * std::abs(std::sin((float) k * 2.3f))) * u;
            st.addTriangle(x - w, -2.f, x + w, -2.f, x + w * 0.1f, len);
            const int band = jmin(nb - 1, 6 + k * 3);
            const float l = tex[(size_t) band];
            const Colour dc = S.spectrum((float) band / (float) (nb - 1));
            light.splat(x + w * 0.1f, len, (4.f + 6.f * l) * u, dc, (0.08f + 0.5f * l) * a);
            const float dt = std::fmod(tt * 0.5f + (float) k * 0.37f, 1.f);
            const float dy = len + dt * dt * 220.f * u;
            if (dy < groundY) { g.setColour(dc.withAlpha(0.6f * a * (1.f - dt))); g.fillEllipse(x + w * 0.1f - 1.f, dy, 2.f, 3.5f * u); }
        }
        g.setColour(sil(Colour(0xff05030c))); g.fillPath(st);
        g.setColour(sil(Colour(0xffc8a8ff).withMultipliedAlpha(0.2f))); g.strokePath(st, PathStrokeType(0.8f));
        for (int side = 0; side < 2; ++side) {
            const float bx = side == 0 ? 30.f * u : W - 60.f * u;
            for (int k = 0; k < 4; ++k) {
                const float h = (70.f + 50.f * std::abs(std::sin((float) (k + side * 4) * 1.3f))) * u * grow * (side == 0 ? 0.8f : 1.f), w = h * 0.22f;
                const float ang = ((float) k - 1.5f) * 0.3f;
                Path s; s.startNewSubPath(-w * 0.5f, 0.f); s.lineTo(-w * 0.5f, -h * 0.82f); s.lineTo(0.f, -h); s.lineTo(w * 0.5f, -h * 0.82f); s.lineTo(w * 0.5f, 0.f); s.closeSubPath();
                const auto tr = AffineTransform::rotation(ang).translated(bx + (float) k * 12.f * u, H + 6.f);
                const int band = jmin(nb - 1, 10 + k * 8 + side * 4);
                const float l = tex[(size_t) band];
                g.setColour(sil(Colour(0xff0c0618))); g.fillPath(s, tr);
                g.setColour(sil(S.spectrum((float) band / (float) (nb - 1)).withMultipliedAlpha(0.35f + 0.5f * l))); g.strokePath(s, PathStrokeType(1.2f * u), tr);
            }
        }
        break;
    }
    case B::Savanna: {                // tall dry grass silhouettes on both sides
        Path tuft;
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < 14; ++k) {
                const float bx = side == 0 ? (float) k * 6.f * u : W - (float) k * 6.f * u;
                const float len = (70.f + 70.f * std::abs(std::sin((float) k * 2.1f + (float) side))) * u * grow;
                const float ang = (side == 0 ? 0.15f : -0.15f) + 0.03f * std::sin(tt * 0.7f + (float) k) + env * 0.12f * std::sin(windPhase * 0.8f + (float) k * 0.3f);
                const Point<float> tip { bx + std::sin(ang) * len, H + 4.f - std::cos(ang) * len };
                tuft.addPath(bladeShape(bx, H + 4.f, tip, 2.6f * u, 1.f));
                if (k % 3 == 0) tuft.addEllipse(tip.x - 2.f * u, tip.y - 4.f * u, 4.f * u, 12.f * u);
            }
        g.setColour(sil(Colour(0xff100502))); g.fillPath(tuft);
        break;
    }
    case B::Rainforest: {             // huge leaves in the corners, vines hanging from the canopy
        const Colour lc = Colour(0xff020a05);
        bigLeaf({ -10.f, H + 10.f }, 0.9f + 0.05f * std::sin(tt * 0.9f) + 0.08f * shiver, 170.f * u * grow, lc, 0.42f);
        bigLeaf({ 30.f * u, H + 10.f }, 0.35f + 0.04f * std::sin(tt * 1.1f + 1.f), 140.f * u * grow, lc, 0.4f);
        bigLeaf({ W + 10.f, H + 10.f }, -0.85f + 0.05f * std::sin(tt * 0.8f + 2.f) - 0.08f * shiver, 180.f * u * grow, lc, 0.42f);
        bigLeaf({ W - 40.f * u, H + 10.f }, -0.3f + 0.04f * std::sin(tt * 1.2f), 130.f * u * grow, lc, 0.38f);
        Path vines, vleaves;
        const float xs[6] = { 0.20f, 0.27f, 0.41f, 0.53f, 0.60f, 0.97f };
        for (int k = 0; k < 6; ++k) {
            const float x = xs[k] * W, len = (60.f + 90.f * std::abs(std::sin((float) k * 1.9f))) * u * grow;
            const float sw = (5.f + 10.f * env) * u * std::sin(tt * 0.7f + (float) k);
            vines.startNewSubPath(x, -2.f); vines.quadraticTo(x + sw * 0.4f, len * 0.5f, x + sw, len);
            for (int j = 1; j < 6; ++j) {
                const float s = (float) j / 6.f;
                addLeaf(vleaves, 9.f * u, 3.5f * u, AffineTransform::rotation(j % 2 ? 2.3f : -2.3f).translated(x + sw * s * s, len * s));
            }
        }
        g.setColour(sil(Colour(0xff020805))); g.strokePath(vines, PathStrokeType(1.6f * u)); g.fillPath(vleaves);
        break;
    }
    case B::Abyss: {                  // kelp fronds rising at both sides
        for (int k = 0; k < 6; ++k) {
            const bool right = k >= 3;
            const float bx = right ? W - (16.f + 24.f * (float) (k - 3)) * u : (10.f + 26.f * (float) k) * u;
            ribbon(bx, (220.f + 80.f * std::abs(std::sin((float) k * 1.7f))) * u * grow, 7.f, (float) k, Colour(0xff011410));
        }
        break;
    }

    case B::City: {                  // a fire escape and a traffic light on the right, a shopfront edge on the left
        Path esc;
        const float x0 = W - 70.f * u;
        for (int k = 0; k < 4; ++k) {
            const float y = (float) getHeight() * 0.35f + (float) k * 28.f * u * grow;
            esc.addRectangle(x0, y, 50.f * u, 2.f * u);
            esc.addRectangle(x0, y, 2.f * u, 28.f * u * grow);
            esc.addRectangle(x0 + 48.f * u, y, 2.f * u, 28.f * u * grow);
            Path step; step.startNewSubPath(x0, y + 14.f * u); step.lineTo(x0 + 50.f * u, y + 14.f * u);
            esc.addPath(step);
        }
        g.setColour(mulA(Colour(0xff0a0810), a * 0.92f)); g.fillPath(esc); g.strokePath(esc, PathStrokeType(1.2f * u));
        // traffic light
        const float lx = W - 28.f * u, ly = (float) getHeight() * 0.42f;
        g.setColour(mulA(Colour(0xff0c0a10), a)); g.fillRoundedRectangle(lx - 6.f * u, ly, 12.f * u, 28.f * u * grow, 2.f * u);
        const Colour lamps[3] = { Colour(0xffff3a3a), Colour(0xffffc030), Colour(0xff40ff70) };
        const int lit = (int) std::fmod(tt * 0.35f, 3.f);
        for (int k = 0; k < 3; ++k) {
            const float y = ly + 5.f * u + (float) k * 8.f * u * grow;
            const bool on = k == lit;
            g.setColour(mulA(lamps[k], a * (on ? 0.95f : 0.18f))); g.fillEllipse(lx - 3.2f * u, y - 3.2f * u, 6.4f * u, 6.4f * u);
            if (on) light.splat(lx, y, 14.f * u, lamps[k], 0.4f * a);
        }
        Path left; left.addRectangle(0.f, (float) getHeight() * 0.55f, 22.f * u, (float) getHeight());
        g.setColour(mulA(Colour(0xff08060c), a * 0.9f)); g.fillPath(left);
        break;
    }
    case B::Factory: {               // a thick pipe crossing the right, a girder on the left
        Path pipe;
        const float y = (float) getHeight() * 0.62f;
        pipe.addRoundedRectangle(W - 160.f * u * grow, y, 180.f * u, 16.f * u, 7.f * u);
        g.setColour(mulA(Colour(0xff1a100c), a)); g.fillPath(pipe);
        g.setColour(mulA(Colour(0xffff6a20), a * (0.2f + 0.5f * mid))); g.drawLine(W - 150.f * u, y + 8.f * u, W, y + 8.f * u, 1.5f * u);
        Path girder;
        girder.startNewSubPath(4.f * u, (float) getHeight() * 0.35f); girder.lineTo(4.f * u, (float) getHeight());
        girder.startNewSubPath(22.f * u, (float) getHeight() * 0.35f); girder.lineTo(22.f * u, (float) getHeight());
        for (int k = 0; k < 6; ++k) {
            const float gy = (float) getHeight() * 0.40f + (float) k * 22.f * u * grow;
            girder.startNewSubPath(4.f * u, gy); girder.lineTo(22.f * u, gy + 12.f * u);
            girder.startNewSubPath(22.f * u, gy); girder.lineTo(4.f * u, gy + 12.f * u);
        }
        g.setColour(mulA(Colour(0xff120c0a), a * 0.92f)); g.strokePath(girder, PathStrokeType(2.2f * u));
        break;
    }
    case B::Signal: {                // hanging cables and a close dish on the right, a CRT bezel hint on the left
        Path cables;
        for (int k = 0; k < 5; ++k) {
            const float x0 = W * (0.15f + 0.15f * (float) k);
            cables.startNewSubPath(x0, -2.f);
            const float sag = (20.f + 18.f * std::sin((float) k + 1.f)) * u + 6.f * u * env * std::sin(tt * 1.3f + (float) k);
            cables.quadraticTo(x0 + 30.f * u, sag, x0 + 70.f * u, -2.f);
        }
        g.setColour(mulA(Colour(0xff0a1014), a * 0.85f)); g.strokePath(cables, PathStrokeType(1.4f * u));
        const float dx = W - 40.f * u, dy = (float) getHeight() * 0.55f, r = 28.f * u * grow;
        Path dish; dish.addEllipse(dx - r, dy - r * 0.45f, r * 2.f, r * 0.9f);
        g.setColour(mulA(Colour(0xff0c1018), a)); g.fillPath(dish, AffineTransform::rotation(-0.4f, dx, dy));
        g.setColour(mulA(Colour(0xff40ff90), a * (0.2f + 0.5f * mid)));
        g.strokePath(dish, PathStrokeType(1.4f * u), AffineTransform::rotation(-0.4f, dx, dy));
        Path bezel; bezel.addRectangle(0.f, (float) getHeight() * 0.38f, 16.f * u, (float) getHeight());
        g.setColour(mulA(Colour(0xff06080c), a * 0.9f)); g.fillPath(bezel);
        break;
    }
    case B::DayCity: {               // a sunlit facade edge on the right, a shop awning on the left
        Path facade;
        const float x0 = W - 64.f * u;
        facade.addRectangle(x0, H * 0.28f, 80.f * u, H);
        g.setColour(mulA(Colour(0xffc8c0b4), a * 0.92f)); g.fillPath(facade);
        g.setColour(mulA(Colour(0xfffff4e0), a * 0.28f)); g.fillRect(x0 + 28.f * u, H * 0.28f, 36.f * u, H);
        Path rail;
        for (int k = 0; k < 3; ++k) {
            const float y = H * 0.40f + (float) k * 36.f * u * grow;
            rail.addRectangle(x0 + 8.f * u, y, 48.f * u, 1.6f * u);
            rail.addRectangle(x0 + 8.f * u, y, 1.5f * u, 10.f * u);
            rail.addRectangle(x0 + 54.5f * u, y, 1.5f * u, 10.f * u);
        }
        g.setColour(mulA(Colour(0xff5a5048), a * 0.85f)); g.fillPath(rail);
        // shop awning, left
        Path awn;
        const float ay = H * 0.52f;
        awn.startNewSubPath(0.f, ay); awn.lineTo(48.f * u * grow, ay + 10.f * u); awn.lineTo(48.f * u * grow, ay + 16.f * u); awn.lineTo(0.f, ay + 6.f * u); awn.closeSubPath();
        g.setColour(mulA(Colour(0xffc04030), a * 0.9f)); g.fillPath(awn);
        g.setColour(mulA(Colour(0xfff0e8d0), a * 0.7f));
        for (int k = 0; k < 5; ++k) g.fillRect((4.f + (float) k * 8.f) * u, ay + 2.f * u, 3.2f * u, 10.f * u);
        Path wall; wall.addRectangle(0.f, ay + 14.f * u, 22.f * u, H);
        g.setColour(mulA(Colour(0xff8a8478), a * 0.9f)); g.fillPath(wall);
        break;
    }
    case B::Park: {                  // a cafe awning and tables on the left, a big tree and hedge on the right
        const float ay = H * 0.48f;
        Path awn;
        awn.startNewSubPath(0.f, ay); awn.lineTo(70.f * u * grow, ay + 8.f * u); awn.lineTo(70.f * u * grow, ay + 18.f * u); awn.lineTo(0.f, ay + 10.f * u); awn.closeSubPath();
        g.setColour(mulA(Colour(0xff8a2020), a * 0.92f)); g.fillPath(awn);
        g.setColour(mulA(Colour(0xfff0e0c0), a * 0.75f));
        for (int k = 0; k < 6; ++k) g.fillRect((5.f + (float) k * 10.f) * u * grow, ay + 3.f * u, 4.5f * u, 12.f * u);
        // two tables and chair silhouettes
        for (int i = 0; i < 2; ++i) {
            const float tx = (16.f + (float) i * 28.f) * u, ty = ay + 28.f * u * grow;
            g.setColour(sil(Colour(0xff1a140e)));
            g.fillEllipse(tx - 8.f * u, ty, 16.f * u, 4.f * u);
            g.fillRect(tx - 1.f * u, ty + 3.f * u, 2.f * u, 10.f * u);
            g.fillRect(tx + 10.f * u, ty + 2.f * u, 1.5f * u, 11.f * u);
            g.fillRect(tx + 10.f * u, ty - 4.f * u, 1.5f * u, 6.f * u);
        }
        // standing silhouettes
        for (int i = 0; i < 3; ++i) {
            const float px = (18.f + (float) i * 16.f) * u, py = H * 0.72f;
            const float sw = 3.f * u * env * std::sin(tt * 1.1f + (float) i);
            g.setColour(sil(Colour(0xff0c0a08)));
            g.fillEllipse(px - 3.2f * u + sw, py - 28.f * u * grow, 6.4f * u, 6.4f * u);
            Path body; body.addRoundedRectangle(px - 3.8f * u + sw, py - 22.f * u * grow, 7.6f * u, 22.f * u * grow, 3.f * u);
            g.fillPath(body);
        }
        // tree on the right
        const float x = W - 48.f * u, h = 0.72f * H * grow;
        Path tr; tr.startNewSubPath(x - 16.f * u, H); tr.lineTo(x - 6.f * u, H - h * 0.55f); tr.lineTo(x - 5.f * u, H - h); tr.lineTo(x + 6.f * u, H - h); tr.lineTo(x + 8.f * u, H - h * 0.55f); tr.lineTo(x + 22.f * u, H); tr.closeSubPath();
        g.setColour(sil(Colour(0xff0c0a06))); g.fillPath(tr);
        g.setColour(sil(Colour(0xff0e160a)));
        g.fillEllipse(x - 48.f * u, H - h - 40.f * u, 96.f * u, 70.f * u);
        Path hedge; hedge.addRoundedRectangle(W - 130.f * u * grow, H * 0.78f, 140.f * u, H * 0.3f, 12.f * u);
        g.setColour(sil(Colour(0xff0a1208))); g.fillPath(hedge);
        break;
    }
    case B::Radio: {                 // a close lattice mast on the left, a large dish on the right
        Path mast;
        mast.startNewSubPath(8.f * u, H * 0.2f); mast.lineTo(8.f * u, H);
        mast.startNewSubPath(28.f * u, H * 0.2f); mast.lineTo(28.f * u, H);
        for (int k = 0; k < 8; ++k) {
            const float y = H * 0.22f + (float) k * 22.f * u * grow;
            mast.startNewSubPath(8.f * u, y); mast.lineTo(28.f * u, y + 12.f * u);
            mast.startNewSubPath(28.f * u, y); mast.lineTo(8.f * u, y + 12.f * u);
        }
        g.setColour(mulA(Colour(0xff101214), a * 0.92f)); g.strokePath(mast, PathStrokeType(2.0f * u));
        const float dx = W - 52.f * u, dy = H * 0.58f, r = 38.f * u * grow;
        Path dish; dish.addEllipse(dx - r, dy - r * 0.48f, r * 2.f, r * 0.96f);
        g.setColour(mulA(Colour(0xff141618), a)); g.fillPath(dish, AffineTransform::rotation(-0.55f, dx, dy));
        g.setColour(mulA(Colour(0xffffc070), a * (0.2f + 0.55f * mid)));
        g.strokePath(dish, PathStrokeType(1.6f * u), AffineTransform::rotation(-0.55f, dx, dy));
        Path stand; stand.startNewSubPath(dx, dy); stand.lineTo(dx - 8.f * u, H); stand.lineTo(dx + 10.f * u, H); stand.closeSubPath();
        g.setColour(mulA(Colour(0xff0c0e10), a)); g.fillPath(stand);
        break;
    }
    case B::Tape: {                  // a large reel on the left, a looping tape ribbon on the right
        const float cx = 36.f * u, cy = H * 0.62f, R = 42.f * u * grow;
        const float spin = tt * (0.5f + mid);
        g.setColour(sil(Colour(0xff120a08))); g.fillEllipse(cx - R, cy - R, R * 2.f, R * 2.f);
        g.setColour(mulA(Colour(0xff3a2018), a * 0.9f)); g.drawEllipse(cx - R, cy - R, R * 2.f, R * 2.f, 3.f * u);
        Path spokes;
        for (int k = 0; k < 6; ++k) {
            const float ang = spin + (float) k * MathConstants<float>::pi / 3.f;
            spokes.startNewSubPath(cx + std::cos(ang) * R * 0.2f, cy + std::sin(ang) * R * 0.2f);
            spokes.lineTo(cx + std::cos(ang) * R * 0.92f, cy + std::sin(ang) * R * 0.92f);
        }
        g.setColour(mulA(Colour(0xff5a3020), a * 0.85f)); g.strokePath(spokes, PathStrokeType(2.2f * u));
        g.setColour(mulA(Colour(0xffffc060), a * (0.25f + 0.5f * mid))); g.fillEllipse(cx - R * 0.16f, cy - R * 0.16f, R * 0.32f, R * 0.32f);
        // looping ribbon, right
        Path rib;
        const float bx = W - 10.f * u;
        for (int i = 0; i <= 14; ++i) {
            const float s = (float) i / 14.f;
            const float y = H * 0.25f + s * H * 0.8f;
            const float x = bx - (18.f + 22.f * std::sin(s * 5.f + tt * 1.1f + env * 2.f)) * u * grow;
            if (i == 0) rib.startNewSubPath(bx, y); else rib.lineTo(x, y);
        }
        rib.lineTo(W + 4.f, H); rib.lineTo(W + 4.f, H * 0.25f); rib.closeSubPath();
        g.setColour(sil(Colour(0xff1a0c0a))); g.fillPath(rib);
        break;
    }
    case B::Grain:
        break;

    }
}
