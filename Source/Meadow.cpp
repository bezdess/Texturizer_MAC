#include "Meadow.h"
#include "Theme.h"

using namespace juce;

double MeadowView::prof[16] {};
#define TXPROF(i) do { const auto now_ = Time::getHighResolutionTicks(); prof[i] += Time::highResolutionTicksToSeconds(now_ - profLast); profLast = now_; } while (0)

static inline float sq(float x) { return x * x; }
static inline float frameCoef(float c60, float dt) { return 1.f - std::pow(1.f - c60, dt * 60.f); }
static inline float smooth01(float x) { x = jlimit(0.f, 1.f, x); return x * x * (3.f - 2.f * x); }

MeadowView::MeadowView(TexturizerProcessor& p) : proc(p)
{
    setOpaque(true);
    window.resize((size_t) fftN);
    for (int i = 0; i < fftN; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos(MathConstants<float>::twoPi * (float) i / (float) fftN);
    fftBuf.assign((size_t) fftN * 2, 0.f);
    lastOnset = proc.vis.onsetCount.load();
    Random r(1234);
    for (int i = 0; i < 170; ++i) {
        Star s; s.x = r.nextFloat(); s.y = std::pow(r.nextFloat(), 1.4f) * 0.62f; s.size = 0.35f + std::pow(r.nextFloat(), 3.f) * 1.4f;
        s.phase = r.nextFloat() * 6.28f; s.speed = 0.6f + r.nextFloat() * 2.2f; stars.push_back(s);
    }
    cur = from = to = biome::get(biome::Meadow);
    startTimerHz(60);
}

MeadowView::~MeadowView() { stopTimer(); }

void MeadowView::setBiome(int id, bool instant)
{
    if (id == target && !instant) return;
    prevName = cur.name;
    fromId = target < 0 ? id : (morph >= 0.5f ? target : fromId);   // the scenery that dominates right now fades out
    target = id;
    from = cur; to = biome::get(id);
    morph = instant ? 1.f : 0.f;
    if (instant) { cur = to; prevName = {}; }
    staticDirty = true;
}

void MeadowView::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = lastMs > 0 ? (float) jlimit(0.001, 0.05, (now - lastMs) * 0.001) : 1.f / 60.f;
    lastMs = now;
    advance(dt);
    repaint();
    // keep the UI light: fall back to 30 fps if painting is expensive on this machine/renderer
    const int want = paintMs > 9.f ? 30 : (paintMs < 5.f ? 60 : hz);
    if (want != hz) { hz = want; startTimerHz(hz); }
}

void MeadowView::resized()
{
    const float W = (float) getWidth(), H = (float) getHeight();
    horizonY = H * 0.655f; groundY = H * 0.715f; waterY = H * 0.775f;
    moonR = H * 0.072f;

    Random r(0x5eed);
    blades.clear(); reeds.clear();
    auto addBlade = [&](int layer) {
        Blade b; b.layer = layer; b.x = r.nextFloat();
        b.band = jlimit(0, nb - 1, (int) (b.x * (float) nb));
        b.base = groundY + (layer == 0 ? -H * 0.012f : H * 0.004f) + r.nextFloat() * H * 0.02f;
        b.len = H * (layer == 0 ? 0.07f + 0.10f * r.nextFloat() : 0.11f + 0.19f * r.nextFloat());
        b.w = layer == 0 ? 1.8f + r.nextFloat() * 1.4f : 2.8f + r.nextFloat() * 2.8f;
        b.phase = r.nextFloat() * 6.283f; b.stiff = 0.8f + r.nextFloat() * 0.7f; b.lean = (r.nextFloat() - 0.45f) * 0.22f;
        b.tone = r.nextFloat(); b.keep = r.nextFloat(); b.head = r.nextFloat() < (layer == 0 ? 0.55f : 0.7f);
        blades.push_back(b);
    };
    for (int i = 0; i < 120; ++i) addBlade(0);
    for (int i = 0; i < 105; ++i) addBlade(1);
    std::stable_sort(blades.begin(), blades.end(), [](const Blade& a, const Blade& b) { return a.layer < b.layer; });
    tips.assign(blades.size(), {});
    auto addReed = [&](float x, bool leaf) {
        Blade b; b.layer = 2; b.x = x; b.band = 0; b.base = H + 6.f;
        b.len = H * (leaf ? 0.20f + 0.20f * r.nextFloat() : 0.30f + 0.26f * r.nextFloat());
        b.w = leaf ? 7.f + r.nextFloat() * 6.f : 3.f + r.nextFloat() * 2.f;
        b.phase = r.nextFloat() * 6.283f; b.stiff = leaf ? 1.2f + r.nextFloat() * 0.6f : 1.6f + r.nextFloat();
        b.lean = leaf ? (x < 0.5f ? 0.25f : -0.25f) + (r.nextFloat() - 0.5f) * 0.7f : (x < 0.5f ? 0.10f : -0.10f) + (r.nextFloat() - 0.5f) * 0.25f;
        b.tone = r.nextFloat(); b.keep = r.nextFloat(); b.head = !leaf && r.nextFloat() < 0.55f;
        reeds.push_back(b);
    };
    for (int i = 0; i < 4; ++i) addReed(-0.02f + 0.07f * r.nextFloat(), true);
    for (int i = 0; i < 4; ++i) addReed(-0.01f + 0.06f * r.nextFloat(), false);
    for (int i = 0; i < 7; ++i) addReed(0.89f + 0.12f * r.nextFloat(), true);
    for (int i = 0; i < 7; ++i) addReed(0.90f + 0.10f * r.nextFloat(), false);

    bank.clear();
    bank.startNewSubPath(0.f, H);
    for (float x = 0.f; x <= W + 8.f; x += 8.f)
        bank.lineTo(x, groundY + H * 0.018f + 3.f * std::sin(x * 0.021f) + 2.f * std::sin(x * 0.067f + 1.f));
    bank.lineTo(W, H); bank.closeSubPath();
    sky = {}; staticDirty = true;
    light.resize(getWidth(), getHeight(), 0.5f);
    aurora.resize(getWidth(), (int) horizonY, 1.f / 3.f);
    buildScenery();
}

void MeadowView::buildStatic()
{
    // sky (opaque) and terrain (transparent above the ridges) for the current Look. Rebuilt only while a biome morphs.
    const float W = (float) getWidth(), H = (float) getHeight();
    const float s = (float) sky.getWidth() / W;
    const auto& L = cur;
    {
        Graphics g(sky);
        g.addTransform(AffineTransform::scale(s));
        ColourGradient grad(L.skyTop, 0.f, 0.f, L.skyHorizon, 0.f, horizonY, false);
        grad.addColour(0.5, L.skyMid);
        g.setGradientFill(grad); g.fillRect(0.f, 0.f, W, H);
        const Point<float> cel = celCentre();
        g.setGradientFill(ColourGradient(L.skyGlow, cel.x, cel.y, L.skyGlow.withAlpha(0.f), cel.x + W * 0.55f, cel.y, true));
        g.fillRect(0.f, 0.f, W, horizonY + H * 0.05f);
        ColourGradient haze(L.mist.withAlpha(0.f), 0.f, horizonY - H * 0.20f, L.mist, 0.f, horizonY, false);
        g.setGradientFill(haze); g.fillRect(0.f, horizonY - H * 0.20f, W, H * 0.20f);
        if (L.farAmp + L.nearAmp > 0.002f)
            { g.setColour(L.skyHorizon); g.fillRect(0.f, horizonY, W, H - horizonY); }
    }
    terrain.clear(terrain.getBounds());
    {
        Graphics g(terrain);
        g.addTransform(AffineTransform::scale(s));
        auto ridge = [&](float baseY, float amp, float jag, float f1, float f2, float ph, Colour top, Colour bottom) {
            Path p; p.startNewSubPath(0.f, H);
            for (float x = 0.f; x <= W + 4.f; x += 4.f) {
                const float u = x / W;
                const float rolling = 0.55f * std::sin(u * f1 + ph) + 0.30f * std::sin(u * f2 + ph * 2.3f) + 0.15f * std::sin(u * 23.f + ph);
                const float sharp = 1.6f * sq(1.f - std::abs(std::sin(u * f1 * 0.8f + ph))) + 0.6f * sq(1.f - std::abs(std::sin(u * f2 * 0.9f + ph * 2.f)))
                                  + 0.12f * std::sin(u * 61.f + ph) - 0.9f;
                p.lineTo(x, baseY - amp * (rolling + (sharp - rolling) * jag));
            }
            p.lineTo(W, H); p.closeSubPath();
            g.setGradientFill(ColourGradient(top, 0.f, baseY - amp, bottom, 0.f, groundY, false));
            g.fillPath(p);
            g.setColour(L.rim);
            g.strokePath(p, PathStrokeType(1.2f + 0.8f * jag));
        };
        if (L.farAmp + L.nearAmp > 0.002f) {
            ridge(horizonY - H * 0.035f, H * L.farAmp, L.farJag, 5.1f, 11.3f, 0.7f, L.farTop, L.farBottom);
            ridge(horizonY + H * 0.005f, H * L.nearAmp, L.nearJag, 7.7f, 15.1f, 2.1f, L.nearTop, L.nearBottom);
        }
        ColourGradient mist(L.mist.withAlpha(0.f), 0.f, horizonY - H * 0.03f, L.mist.withAlpha(0.f), 0.f, groundY + H * 0.02f, false);
        mist.addColour(0.55, L.mist);
        g.setGradientFill(mist); g.fillRect(0.f, horizonY - H * 0.03f, W, groundY - horizonY + H * 0.05f);
    }
}

void MeadowView::LightBuffer::resize(int fw, int fh, float sc)
{
    scale = sc; w = jmax(1, (int) std::ceil((float) fw * sc)); h = jmax(1, (int) std::ceil((float) fh * sc));
    r.assign((size_t) (w * h), 0.f); g = r; b = r;
    img = Image(Image::ARGB, w, h, true);
}

void MeadowView::LightBuffer::clear() { std::fill(r.begin(), r.end(), 0.f); std::fill(g.begin(), g.end(), 0.f); std::fill(b.begin(), b.end(), 0.f); }

void MeadowView::LightBuffer::splat(float x, float y, float radius, Colour col, float intensity, float aspectY)
{
    if (intensity <= 0.003f || radius <= 0.f || w <= 1) return;
    const float cx = x * scale, cy = y * scale, rx = jmax(0.75f, radius * scale), ry = jmax(0.75f, rx * aspectY);
    const int x0 = jmax(0, (int) (cx - rx)), x1 = jmin(w - 1, (int) (cx + rx) + 1);
    const int y0 = jmax(0, (int) (cy - ry)), y1 = jmin(h - 1, (int) (cy + ry) + 1);
    const float cr = col.getFloatRed() * intensity, cg = col.getFloatGreen() * intensity, cb = col.getFloatBlue() * intensity;
    const float irx = 1.f / rx, iry = 1.f / ry;
    for (int yy = y0; yy <= y1; ++yy) {
        const float dy = ((float) yy + 0.5f - cy) * iry, dy2 = dy * dy;
        if (dy2 >= 1.f) continue;
        float* pr = &r[(size_t) (yy * w)]; float* pg = &g[(size_t) (yy * w)]; float* pb = &b[(size_t) (yy * w)];
        for (int xx = x0; xx <= x1; ++xx) {
            const float dx = ((float) xx + 0.5f - cx) * irx;
            const float d2 = dx * dx + dy2;
            if (d2 >= 1.f) continue;
            const float k = (1.f - d2) * (1.f - d2) * (1.f - d2);
            pr[xx] += cr * k; pg[xx] += cg * k; pb[xx] += cb * k;
        }
    }
}

void MeadowView::LightBuffer::draw(Graphics& gr, Rectangle<float> dest)
{
    {
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y) {
            auto* px = bd.getLinePointer(y);
            const size_t row = (size_t) (y * w);
            for (int x = 0; x < w; ++x) {
                const float fr = jmin(1.f, r[row + (size_t) x]), fg = jmin(1.f, g[row + (size_t) x]), fb = jmin(1.f, b[row + (size_t) x]);
                const float a = jmax(fr, fg, fb);
                auto* p = reinterpret_cast<PixelARGB*>(px + x * bd.pixelStride);
                p->setARGB((uint8) (a * 255.f), (uint8) (fr * 255.f), (uint8) (fg * 255.f), (uint8) (fb * 255.f));   // premultiplied
            }
        }
    }
    gr.setOpacity(1.f);
    gr.drawImage(img, dest);
}

void MeadowView::analyse(float dt)
{
    auto& v = proc.vis;
    const uint32_t w = v.wpos.load(std::memory_order_acquire);
    const float sr = jmax(v.sampleRate.load(), 8000.f);
    const float lo = 45.f, hi = jmin(15000.f, 0.45f * sr);
    for (int b = 0; b <= nb; ++b) {
        const float f = lo * std::pow(hi / lo, (float) b / (float) nb);
        edges[(size_t) b] = jlimit(1, fftN / 2 - 1, (int) std::round(f * (float) fftN / sr));
        if (b > 0 && edges[(size_t) b] <= edges[(size_t) b - 1]) edges[(size_t) b] = edges[(size_t) b - 1] + 1;
    }
    const float up = frameCoef(0.55f, dt), down = frameCoef(0.11f, dt);
    auto bands = [&](const float* ring, std::array<float, nb>& out, float& centroid) {
        for (int i = 0; i < fftN; ++i) fftBuf[(size_t) i] = ring[(w - (uint32_t) fftN + (uint32_t) i) & (uint32_t) (tx::VisBridge::ringN - 1)] * window[(size_t) i];
        std::fill(fftBuf.begin() + fftN, fftBuf.end(), 0.f);
        fft.performFrequencyOnlyForwardTransform(fftBuf.data());
        const float norm = 1.f / (0.25f * (float) fftN);
        float num = 0.f, den = 0.f;
        for (int b = 0; b < nb; ++b) {
            float p = 0.f;
            for (int k = edges[(size_t) b]; k < edges[(size_t) b + 1]; ++k) { const float m = fftBuf[(size_t) k] * norm; p += m * m; }
            const float db = 10.f * std::log10(p + 1e-14f);
            const float lvl = jlimit(0.f, 1.f, (db + 66.f) / 50.f);
            float& o = out[(size_t) b];
            o += (lvl > o ? up : down) * (lvl - o);
            const float wgt = o * o;
            num += (float) b * wgt; den += wgt;
        }
        const float c = den > 1e-6f ? num / den / (float) (nb - 1) : centroid;
        centroid += frameCoef(0.08f, dt) * (c - centroid);
    };
    bands(v.texRing, tex, texCentroid);
    bands(v.inRing, inp, inCentroid);

    envDbShown = v.envDb.load(); texDbShown = v.texDb.load();
    const float en = jlimit(0.f, 1.f, (envDbShown + 60.f) / 54.f);
    env += (en > env ? frameCoef(0.5f, dt) : frameCoef(0.09f, dt)) * (en - env);
    envSlow += frameCoef(0.03f, dt) * (env - envSlow);
    const float tl = jlimit(0.f, 1.f, (texDbShown + 60.f) / 54.f);
    texLvl += (tl > texLvl ? frameCoef(0.4f, dt) : frameCoef(0.08f, dt)) * (tl - texLvl);
}

void MeadowView::advance(float dt)
{
    analyse(dt);
    t += dt;
    if (morph < 1.f) {
        morph = jmin(1.f, morph + dt / 1.6f);
        cur = biome::lerp(from, to, smooth01(morph));
        staticDirty = true;
    }
    const auto& L = cur;
    const float W = (float) getWidth(), H = (float) getHeight();
    if (W <= 0 || H <= 0) return;
    windPhase += dt * (0.7f + 3.2f * env);
    gustPos += dt * (0.16f + 0.55f * envSlow);
    if (gustPos > 1.5f) gustPos = -0.5f;
    gustAmp += jmin(1.f, dt * 1.5f) * (envSlow - gustAmp);
    shiver *= std::exp(-dt * 3.2f);

    const float tt = (float) t;
    const float sway = (0.6f + 0.4f * L.bladeCurve) * (1.f - 0.8f * L.shard);
    for (size_t i = 0; i < blades.size(); ++i) {
        const auto& b = blades[i];
        float s = b.lean + 0.045f * std::sin(tt * 0.9f + b.phase) + env * 0.30f * std::sin(windPhase + b.x * 7.f + b.phase * 0.5f)
                + gustAmp * 0.5f * std::exp(-sq((b.x - gustPos) * 5.f)) + shiver * 0.11f * std::sin(tt * 23.f + b.phase * 9.f);
        s = s * sway / b.stiff;
        const float len = b.len * L.bladeLen * (0.70f + 0.55f * tex[(size_t) b.band]);
        tips[i] = { b.x * W + std::sin(s) * len, b.base - std::cos(s) * len };
    }

    auto anchor = [&](int& band) -> Point<float> {
        if (! emit.empty()) { const auto& e = emit[(size_t) rng.nextInt((int) emit.size())]; band = e.band; return e.p; }
        const size_t bi = (size_t) rng.nextInt((int) blades.size()); band = blades[bi].band; return tips[bi];
    };
    auto spawnAt = [&](Point<float> at, int band, float boost) {
        if (flies.size() >= 480) return;
        Fly f;
        const bool fromSky = rng.nextFloat() < L.pSky;
        f.x = fromSky ? rng.nextFloat() * W : at.x;
        f.y = fromSky ? (L.pRise > 0.f ? -4.f - rng.nextFloat() * 20.f : horizonY * (0.2f + 0.8f * rng.nextFloat())) : at.y;
        f.vx = (rng.nextFloat() - 0.5f) * 16.f; f.vy = (L.pRise > 0.f ? 20.f : -(8.f + rng.nextFloat() * 22.f)) * (1.f + boost);
        f.age = 0.f; f.life = 1.6f + rng.nextFloat() * 2.8f; f.size = (0.8f + rng.nextFloat() * 1.3f) * (0.75f + 0.6f * tex[(size_t) band]);
        if (L.pRise > 0.3f) f.life = 6.f;            // falling things live until they land
        f.hue = (float) band / (float) (nb - 1); f.seed = rng.nextFloat();
        flies.push_back(f);
    };
    const uint32_t oc = proc.vis.onsetCount.load(std::memory_order_acquire);
    if (oc != lastOnset) {
        const float strength = jlimit(0.35f, 1.f, proc.vis.onsetLevel.load() * 1.6f);
        const float xr = jlimit(0.06f, 0.94f, 0.08f + 0.86f * inCentroid + (rng.nextFloat() - 0.5f) * 0.12f);
        if (ripples.size() < 14) ripples.push_back({ xr * W, waterY + (H - waterY) * (0.22f + 0.33f * rng.nextFloat()), 0.f, 2.4f, strength, rng.nextFloat() });
        shiver = jmax(shiver, strength);
        const int burst = (int) (4.f + 14.f * strength * jmax(0.25f, texLvl));
        for (int k = 0; k < burst; ++k) {
            int band = 0; const auto at = anchor(band);
            if (std::abs(at.x / W - xr) < 0.22f || rng.nextFloat() < 0.25f) spawnAt(at, band, 0.6f);
        }
        lastOnset = oc;
    }
    spawnAcc += dt * (texLvl > 0.03f ? 4.f + 130.f * std::pow(texLvl, 1.3f) : 0.f) * (L.pRise > 1.f ? 1.8f : 1.f);
    while (spawnAcc >= 1.f) {
        spawnAcc -= 1.f;
        for (int tries = 0; tries < 5; ++tries) {
            int band = 0; const auto at = anchor(band);
            const float l = tex[(size_t) band];
            if (rng.nextFloat() < 0.08f + std::pow(l, 1.5f)) { spawnAt(at, band, 0.f); break; }
        }
    }
    const float fallSpeed = L.pRise > 0.f ? 25.f * std::pow(L.pRise, 1.5f) : 0.f;
    for (auto& f : flies) {
        f.age += dt;
        const float wind = (9.f + env * 50.f * std::sin(windPhase * 0.6f + f.seed * 5.f) + gustAmp * 30.f) * L.pDrift;
        f.vx += (wind - f.vx) * jmin(1.f, dt * 0.9f);
        const float targetVy = L.pRise <= 0.f ? -(10.f + 16.f * f.seed) * std::abs(L.pRise) : fallSpeed * (1.f + 1.4f * f.seed);
        f.vy += (targetVy - f.vy) * jmin(1.f, dt * (L.pRise > 1.f ? 4.f : 0.4f)) + std::sin(tt * 2.1f + f.seed * 40.f) * dt * 22.f * (1.f - L.pStreak);
        f.x += f.vx * dt; f.y += f.vy * dt;
        if (f.x > W + 10.f) f.x -= W + 20.f; else if (f.x < -10.f) f.x += W + 20.f;
        if (L.pRise > 1.f && f.y > waterY + (H - waterY) * f.seed && f.age < f.life) {      // rain drops land: tiny rings
            f.age = f.life;
            if (ripples.size() < 40 && rng.nextFloat() < 0.35f) ripples.push_back({ f.x, f.y, 0.f, 0.8f, 0.25f, -1.f });
        }
    }
    flies.erase(std::remove_if(flies.begin(), flies.end(), [&](const Fly& f) { return f.age >= f.life || f.y < -30.f || f.y > H + 10.f; }), flies.end());
    for (auto& r : ripples) r.age += dt;
    ripples.erase(std::remove_if(ripples.begin(), ripples.end(), [](const Ripple& r) { return r.age >= r.life; }), ripples.end());
}

void MeadowView::paint(Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const float tt = (float) t;
    const auto& L = cur;
    const float scale = jlimit(1.f, 4.f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (sky.isNull() || std::abs((float) sky.getWidth() - W * scale) > 1.f) {
        sky = Image(Image::RGB, jmax(1, (int) std::round(W * scale)), jmax(1, (int) std::round(H * scale)), false);
        terrain = Image(Image::ARGB, sky.getWidth(), sky.getHeight(), true);
        overlay = Image(Image::ARGB, sky.getWidth(), sky.getHeight(), true);
        Graphics og(overlay);
        og.addTransform(AffineTransform::scale((float) overlay.getWidth() / W));
        ColourGradient vg(Colour(0x00000000), W * 0.5f, H * 0.45f, Colour(0x99000000), 0.f, -H * 0.15f, true);
        og.setGradientFill(vg); og.fillRect(0.f, 0.f, W, H);
        og.setGradientFill(ColourGradient(Colour(0x0005090b), 0.f, H - 26.f, Colour(0xff05090b), 0.f, H, false));
        og.fillRect(0.f, H - 26.f, W, 26.f);
        th::glow(og, { W - 130.f, 38.f }, 200.f, Colours::black, 0.42f);   // soft shade: read-outs stay legible over any sky / halo
        og.setColour(th::mist.withAlpha(0.94f));
        og.setFont(th::fonts::serifItalic(46.f));
        og.drawText("Texturizer", Rectangle<float>(30.f, 16.f, 400.f, 54.f), Justification::centredLeft);
        og.setColour(th::dim.withAlpha(0.7f));
        th::drawSpaced(og, String(CharPointer_UTF8("GLINKI AUDIO  \xc2\xb7  ZERO LATENCY")), { W - 330.f, 42.f, 304.f, 12.f }, th::fonts::sans(9.5f), 1.8f, Justification::centredRight);
        staticDirty = true;
    }
    if (staticDirty) {   // while morphing, the static layers are rebuilt on every other frame (half the cost, still smooth)
        const bool last = morph >= 1.f;
        if (last || sky.isNull() || (morphTick++ & 1) == 0) { buildStatic(); staticDirty = ! last; }
    }
    const auto paintStart = Time::getHighResolutionTicks();
    auto profLast = paintStart;
    g.drawImage(sky, Rectangle<float>(0.f, 0.f, W, H));
    TXPROF(1);

    // stars
    if (L.stars > 0.01f)
        for (auto& s : stars) {
            const float tw = 0.5f + 0.5f * std::sin(tt * s.speed + s.phase);
            const float a = (0.18f + 0.55f * tw) * jmin(1.f, s.size) * L.stars;
            const Point<float> c { s.x * W, s.y * H };
            if (s.size > 1.1f) { g.setColour(th::ice.withAlpha(a * 0.12f)); g.fillEllipse(c.x - s.size * 1.8f, c.y - s.size * 1.8f, s.size * 3.6f, s.size * 3.6f); }
            g.setColour(th::mist.withAlpha(a));
            g.fillEllipse(c.x - s.size * 0.5f, c.y - s.size * 0.5f, s.size, s.size);
        }
    TXPROF(2);

    // aurora: brightness = texture level, hue = texture centroid (tinted by the biome), curtain length = band level
    aurora.clear();
    if (L.aurora > 0.01f) {
        for (int k = 0; k < 3; ++k) {
            const float baseY = H * (0.10f + 0.075f * (float) k), amp = H * 0.05f;
            const Colour col = L.spectrum(jlimit(0.f, 1.f, texCentroid + 0.18f * (float) (k - 1))).interpolatedWith(L.auroraTint, L.auroraTintMix);
            const float bright = (0.10f + 0.75f * texLvl) * (0.72f + 0.28f * std::sin(tt * 0.37f + (float) k * 2.1f)) * (k == 1 ? 1.f : 0.7f) * L.aurora;
            auto edgeY = [&](float x) {
                return baseY + amp * std::sin(x * 0.0055f + tt * 0.13f * (float) (k + 1) + (float) k)
                             + amp * 0.45f * std::sin(x * 0.0167f - tt * 0.21f + (float) k * 3.f);
            };
            const float x0 = W * (0.05f + 0.08f * (float) k), x1 = W * (0.98f - 0.1f * (float) (2 - k));
            const float cr = col.getFloatRed(), cgc = col.getFloatGreen(), cb = col.getFloatBlue();
            const float sc = aurora.scale;
            for (int ax = (int) (x0 * sc); ax < (int) (x1 * sc) && ax < aurora.w; ++ax) {
                const float x = ((float) ax + 0.5f) / sc;
                const float u = (x - x0) / (x1 - x0);
                const float fade = std::sin(u * MathConstants<float>::pi);
                const int band = jlimit(0, nb - 1, (int) (x / W * (float) nb));
                const float l = tex[(size_t) band];
                const float len = H * (0.10f + 0.26f * l) * (0.75f + 0.25f * std::sin(x * 0.043f + tt * 0.7f + (float) k));
                const float a = bright * fade * (0.30f + 0.70f * l) * 1.1f;
                if (a < 0.004f) continue;
                const float y0 = edgeY(x) - len * 0.04f;
                const float wt = l > 0.6f ? (l - 0.6f) * 0.5f : 0.f;
                const int ay0 = jmax(0, (int) (y0 * sc)), ay1 = jmin(aurora.h - 1, (int) ((y0 + len) * sc));
                for (int ay = ay0; ay <= ay1; ++ay) {
                    const float v = (((float) ay + 0.5f) / sc - y0) / len;
                    if (v <= 0.f || v >= 1.f) continue;
                    const float k2 = a * jmin(1.f, v / 0.06f) * (1.f - v) * (1.f - v);
                    aurora.addPixel(ax, ay, (cr + (1.f - cr) * wt) * k2, (cgc + (1.f - cgc) * wt) * k2, (cb + (1.f - cb) * wt) * k2);
                }
            }
        }
        aurora.draw(g, { 0.f, 0.f, (float) aurora.w / aurora.scale, (float) aurora.h / aurora.scale });
    }
    TXPROF(3);

    // the moon / sun with its spectral corona (behind the terrain)
    light.clear();
    if (L.celSize > 0.02f)
    {
        const Point<float> c = celCentre();
        const float R = moonR * L.celSize;
        th::glow(g, c, (R * 4.2f + 26.f * env) * L.haloSize, L.halo, 0.10f + 0.20f * texLvl + 0.15f * L.sun);
        if (L.sun > 0.01f) th::glow(g, c, R * 9.f * L.haloSize, L.halo, 0.12f * L.sun);
        const int N = 112;
        for (int i = 0; i < N; ++i) {
            const float ang = -MathConstants<float>::halfPi + MathConstants<float>::twoPi * (float) i / (float) N;
            const int half = N / 2; const int m = i <= half ? i : N - i;
            const int band = jlimit(0, nb - 1, (int) std::round((float) m / (float) half * (float) (nb - 1)));
            const float l = tex[(size_t) band];
            const float r0 = R + 7.f, r1 = r0 + 3.f + 64.f * std::pow(l, 1.25f);
            const Point<float> d { std::cos(ang), std::sin(ang) };
            const Colour col = L.spectrum((float) band / (float) (nb - 1)).interpolatedWith(L.halo, L.coronaTint);
            g.setColour(col.withAlpha(0.06f + 0.30f * l));
            g.drawLine(c.x + d.x * r0, c.y + d.y * r0, c.x + d.x * r1, c.y + d.y * r1, 2.6f);
            g.setColour(col.withAlpha(0.10f + 0.75f * l));
            g.drawLine(c.x + d.x * r0, c.y + d.y * r0, c.x + d.x * r1, c.y + d.y * r1, 0.9f);
            if (l > 0.25f) { const auto e = c + d * r1; light.splat(e.x, e.y, 4.f + 6.f * l, col, (l - 0.25f) * 1.1f); }
        }
        Path aura;
        for (int i = 0; i <= N; ++i) {
            const int ii = i % N;
            const float ang = -MathConstants<float>::halfPi + MathConstants<float>::twoPi * (float) ii / (float) N;
            const int half = N / 2; const int m = ii <= half ? ii : N - ii;
            const int band = jlimit(0, nb - 1, (int) std::round((float) m / (float) half * (float) (nb - 1)));
            const float r = R + 1.5f + 9.f * inp[(size_t) band];
            const Point<float> p = c + Point<float>(std::cos(ang), std::sin(ang)) * r;
            if (i == 0) aura.startNewSubPath(p); else aura.lineTo(p);
        }
        aura.closeSubPath();
        g.setColour(L.aura.withAlpha(0.10f + 0.12f * env)); g.fillPath(aura);
        g.setColour(L.aura.withAlpha(0.35f + 0.5f * env)); g.strokePath(aura, PathStrokeType(1.0f));
        g.setGradientFill(ColourGradient(L.discA, c.x - R * 0.35f, c.y - R * 0.4f, L.discB, c.x + R, c.y + R, true));
        g.fillEllipse(c.x - R, c.y - R, R * 2.f, R * 2.f);
        if (L.craters > 0.01f) {
            g.setColour(L.discB.darker(0.4f).withAlpha(0.22f * L.craters));
            g.fillEllipse(c.x - R * 0.45f, c.y - R * 0.1f, R * 0.42f, R * 0.34f);
            g.fillEllipse(c.x + R * 0.15f, c.y + R * 0.25f, R * 0.28f, R * 0.22f);
            g.fillEllipse(c.x + R * 0.05f, c.y - R * 0.55f, R * 0.20f, R * 0.16f);
        }
    }
    g.drawImage(terrain, Rectangle<float>(0.f, 0.f, W, H));
    TXPROF(4);

    // scenery: each biome has its own flora, ground and floor. During a morph the old one fades and sinks while
    // the new one fades in and grows.
    const float mm = smooth01(morph);
    const int toId = jmax(0, target);
    const bool two = morph < 1.f && fromId != toId;
    emit.clear();
    if (two) paintFlora(g, fromId, 1.f - mm, 1.f - 0.6f * mm, 1.f, mm < 0.5f);
    paintFlora(g, toId, two ? mm : 1.f, two ? 0.4f + 0.6f * mm : 1.f, two ? mm : 1.f, ! two || mm >= 0.5f);
    TXPROF(5);
    paintFloor(g, two ? fromId : toId, two ? (1.f - mm) : 1.f);
    if (two) paintFloor(g, toId, mm);
    if (two) paintImpacts(g, fromId, 1.f - mm);
    paintImpacts(g, toId, two ? mm : 1.f);
    TXPROF(6);

    // particles
    for (auto& f : flies) {
        const float u = f.age / f.life;
        const float bl = jmin(1.f, L.pBlink) * 0.35f;
        const float blink = (1.f - bl) + bl * std::sin(tt * (3.f + 4.f * f.seed) * jmax(1.f, L.pBlink) + f.seed * 30.f);
        const float a = (L.pRise > 0.3f ? jmin(1.f, f.age * 3.f) : std::pow(std::sin(MathConstants<float>::pi * u), 0.7f)) * blink;
        const Colour col = L.spectrum(f.hue).interpolatedWith(L.pCol, L.pTint);
        const float sz = f.size * L.pSize;
        if (L.pStreak > 0.05f) {
            const float k = 0.035f * L.pStreak;
            g.setColour(col.withAlpha(a * 0.55f));
            g.drawLine(f.x, f.y, f.x - f.vx * k, f.y - f.vy * k, jmax(0.6f, sz * 0.6f));
        }
        light.splat(f.x, f.y, sz * 4.5f, col, a * 0.38f * (1.f - 0.6f * L.pStreak));
        g.setColour(col.brighter(0.6f).withAlpha(a));
        g.fillEllipse(f.x - sz * 0.5f, f.y - sz * 0.5f, sz, sz);
    }
    light.draw(g, { 0.f, 0.f, (float) light.w / light.scale, (float) light.h / light.scale });
    TXPROF(7);

    // foreground framing elements
    if (two) paintFront(g, fromId, 1.f - mm, 1.f - 0.5f * mm);
    paintFront(g, toId, two ? mm : 1.f, two ? 0.5f + 0.5f * mm : 1.f);
    TXPROF(8);
    g.drawImage(overlay, Rectangle<float>(0.f, 0.f, W, H));
    TXPROF(9);
    // biome name (cross-fades during a morph)
    {
        const auto f = th::fonts::sans(10.5f, true);
        const Rectangle<float> r { 33.f, 68.f, 420.f, 14.f };
        const float m = smooth01(morph);
        if (prevName.isNotEmpty() && m < 1.f) { g.setColour(th::lume.withAlpha(0.65f * (1.f - m))); th::drawSpaced(g, prevName.toUpperCase(), r, f, 2.6f, Justification::centredLeft); }
        g.setColour(L.spectrum(0.55f).interpolatedWith(th::mist, 0.35f).withAlpha(0.75f * (prevName.isNotEmpty() ? m : 1.f)));
        th::drawSpaced(g, to.name.toUpperCase(), r, f, 2.6f, Justification::centredLeft);
    }
    auto dbStr = [](float db) { return db <= -90.f ? String("-inf") : String(db, 1); };
    g.setFont(th::fonts::mono(11.f));
    g.setColour(th::rose.withAlpha(0.75f));
    g.drawText("IN  " + dbStr(envDbShown) + " dB", Rectangle<float>(W - 240.f, 24.f, 100.f, 14.f), Justification::centredRight);
    g.setColour(th::lume.withAlpha(0.75f));
    g.drawText("TEXTURE  " + dbStr(texDbShown) + " dB", Rectangle<float>(W - 150.f, 24.f, 124.f, 14.f), Justification::centredRight);
    TXPROF(10);
    const float ms = (float) Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks() - paintStart) * 1000.f;
    paintMs += 0.1f * (ms - paintMs);
}
