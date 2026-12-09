#include "Dsp.h"
#include <random>

namespace tx {

// ---------------------------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------------------------
void normaliseRms(Texture& t)
{
    double acc = 0.0; size_t n = 0;
    for (auto& c : t.ch) for (float v : c) { acc += (double) v * v; ++n; }
    if (n == 0) return;
    const double rms = std::sqrt(acc / (double) n);
    if (rms < 1e-12) return;
    const float g = (float) (1.0 / rms);
    for (auto& c : t.ch) for (auto& v : c) v *= g;
}

void normaliseTexture(Texture& t)
{
    double acc = 0.0; size_t n = 0; float pk = 0.f;
    for (auto& c : t.ch) for (float v : c) { acc += (double) v * v; ++n; pk = std::max(pk, std::fabs(v)); }
    if (n == 0 || pk < 1e-12f) return;
    const double rms = std::sqrt(acc / (double) n);
    if (rms < 1e-12) return;
    const float g = (float) std::min((double) kTexRmsRef / rms, (double) kTexPeakRef / (double) pk);
    for (auto& c : t.ch) for (auto& v : c) v *= g;
}

void scaleToPeak(Texture& t, float target)
{
    float pk = 0.f;
    for (auto& c : t.ch) for (float v : c) pk = std::max(pk, std::fabs(v));
    if (pk < 1e-12f) return;
    const float g = target / pk;
    for (auto& c : t.ch) for (auto& v : c) v *= g;
}

void analyseTexture(Texture& t)
{
    const int n = std::min(t.length(), (int) (3.0 * t.srcRate));
    if (n < 256) return;
    Svf bp[16]; float acc[16] = {}; float fr[16];
    for (int i = 0; i < 16; ++i) { fr[i] = 40.f * std::pow(2.f, 0.56f * (float) i); bp[i].setCoefs(warp(fr[i], t.srcRate), 1.f / 2.f); }
    const int blk = std::max(16, (int) (0.005 * t.srcRate));
    double bs = 0, s1 = 0, s2 = 0; int nb = 0, k = 0;
    for (int j = 0; j < n; ++j) {
        const float x = 0.5f * (t.ch[0][(size_t) j] + t.ch[1][(size_t) j]);
        for (int i = 0; i < 16; ++i) { const float y = 0.5f * bp[i].tick(x).band; acc[i] += y * y; }
        bs += (double) x * x;
        if (++k == blk) { const double r = std::sqrt(bs / blk); s1 += r; s2 += r * r; ++nb; bs = 0; k = 0; }
    }
    float mx = 1e-20f; for (float a : acc) mx = std::max(mx, a);
    double num = 0, den = 0;
    for (int i = 0; i < 16; ++i) {
        const float db = 10.f * std::log10(std::max(acc[i] / mx, 1e-9f));
        t.profile[i] = std::min(1.f, std::max(0.f, (db + 40.f) / 40.f));
        num += std::log2((double) fr[i]) * acc[i]; den += acc[i];
    }
    t.centroid = den > 0 ? (float) std::exp2(num / den) : 1000.f;
    if (nb > 1) { const double m = s1 / nb, v = std::max(0.0, s2 / nb - m * m); t.rough = std::min(1.f, (float) (std::sqrt(v) / std::max(m, 1e-12) / 1.2)); }
}

static std::shared_ptr<Texture> newProcedural(const char* name, double sr, double seconds)
{
    auto t = std::make_shared<Texture>();
    t->name = name; t->srcRate = sr; t->procedural = true;
    const size_t n = (size_t) (seconds * sr);
    t->ch[0].assign(n, 0.f); t->ch[1].assign(n, 0.f);
    return t;
}

TexturePtr makeWhiteNoise(double sr)
{
    auto t = newProcedural("White Noise", sr, 10.0);
    for (int c = 0; c < 2; ++c) {
        std::mt19937 rng(0xC0FFEEu + (unsigned) c * 7919u);
        std::normal_distribution<float> nd(0.f, 1.f);
        for (auto& v : t->ch[c]) v = nd(rng);
    }
    normaliseTexture(*t);
    analyseTexture(*t);
    t->ready.store(true, std::memory_order_release);
    return t;
}

TexturePtr makePinkNoise(double sr)
{
    auto t = newProcedural("Pink Noise", sr, 10.0);
    for (int c = 0; c < 2; ++c) {
        std::mt19937 rng(0xBADA55u + (unsigned) c * 104729u);
        std::normal_distribution<float> nd(0.f, 1.f);
        // Paul Kellet's refined pink filter (+-0.05 dB, 20 Hz..Nyquist at 44.1k) -- fine for a texture at any rate.
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        for (auto& v : t->ch[c]) {
            const float w = nd(rng);
            b0 = 0.99886f * b0 + w * 0.0555179f;  b1 = 0.99332f * b1 + w * 0.0750759f;
            b2 = 0.96900f * b2 + w * 0.1538520f;  b3 = 0.86650f * b3 + w * 0.3104856f;
            b4 = 0.55000f * b4 + w * 0.5329522f;  b5 = -0.7616f * b5 - w * 0.0168980f;
            v = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;  b6 = w * 0.115926f;
        }
    }
    normaliseTexture(*t);
    analyseTexture(*t);
    t->ready.store(true, std::memory_order_release);
    return t;
}

TexturePtr makeCrackle(double sr)
{
    auto t = newProcedural("Vinyl Crackle", sr, 10.0);
    for (int c = 0; c < 2; ++c) {
        std::mt19937 rng(0x51DE7u + (unsigned) c * 15485863u);
        std::uniform_real_distribution<float> u(0.f, 1.f);
        std::normal_distribution<float> nd(0.f, 1.f);
        auto& d = t->ch[c];
        const size_t n = d.size();
        const double pops = 38.0;                              // average pops per second
        const float pPop = (float) (pops / sr);
        float hiss = 0.f;
        for (size_t i = 0; i < n; ++i) {                       // faint dark hiss bed
            hiss += 0.15f * (nd(rng) * 0.01f - hiss);
            d[i] = hiss;
        }
        for (size_t i = 0; i < n; ++i) {
            if (u(rng) < pPop) {
                const float amp = std::pow(u(rng), 3.0f) * 2.0f + 0.05f;   // many small pops, a few big ones
                const float decay = 0.0004f + 0.0030f * u(rng);            // 0.4 .. 3.4 ms
                const size_t len = (size_t) (decay * 6.f * (float) sr);
                float lp = 0.f;
                for (size_t k = 0; k < len && i + k < n; ++k) {
                    const float e = std::exp(-(float) k / (decay * (float) sr));
                    lp += 0.6f * (nd(rng) - lp);
                    d[i + k] += amp * e * (k == 0 ? 2.f : lp);
                }
            }
        }
    }
    normaliseTexture(*t);
    analyseTexture(*t);
    t->ready.store(true, std::memory_order_release);
    return t;
}

// ---------------------------------------------------------------------------------------------
// Filter helpers
// ---------------------------------------------------------------------------------------------
float resonanceToQ(float a)
{
    a = std::min(std::max(a, 0.f), 1.f);
    return 0.70710678f * std::pow(42.43f, std::pow(a, 1.4f));
}

static float resCompensation(int type, float Q)
{
    // partial level compensation so a resonant sweep does not blast the output (noise power of a 2-pole SVF ~ Q)
    const float r = Q / 0.70710678f;
    return type == BP ? std::pow(r, 0.25f) : std::pow(r, -0.25f);
}

float filterResponseDb(const Params& p, float f)
{
    const float fc = std::max(p.cutoffHz, 1.f);
    auto mag2 = [](double x) { return x; };
    (void) mag2;
    double m2 = 1.0;
    if (!p.resOn) {
        auto lp4 = [](double r) { return 1.0 / (1.0 + std::pow(r, 8.0)); };           // |H|^2, Butterworth order 4
        auto hp4 = [](double r) { const double q = std::pow(r, 8.0); return q / (1.0 + q); };
        const double r = (double) f / fc;
        if (p.filterType == LP) m2 = lp4(r);
        else if (p.filterType == HP) m2 = hp4(r);
        else {
            const double half = std::pow(2.0, 0.5 * p.bpWidthOct);
            m2 = hp4((double) f / (fc / half)) * lp4((double) f / (fc * half));
        }
    } else {
        const double Q = resonanceToQ(p.resAmount);
        const double r = (double) f / fc;
        const double den = (1.0 - r * r) * (1.0 - r * r) + (r / Q) * (r / Q);
        double num = 1.0;
        if (p.filterType == HP) num = r * r * r * r;
        else if (p.filterType == BP) num = (r / Q) * (r / Q);
        const double c = resCompensation(p.filterType, (float) Q);
        m2 = num / den * (double) c * (double) c;
    }
    return (float) (10.0 * std::log10(std::max(m2, 1e-12)));
}

// ---------------------------------------------------------------------------------------------
// Texture reader (4-point cubic Hermite / Catmull-Rom, looped)
// ---------------------------------------------------------------------------------------------
float Engine::Reader::read(int ch, double step)
{
    if (tex == nullptr) return 0.f;
    const int n = tex->length();
    if (n < 8) return 0.f;
    const float* d = tex->ch[ch].data();
    double p = pos[ch];
    int i1 = (int) p;
    const float f = (float) (p - i1);
    int i0 = i1 - 1; if (i0 < 0) i0 += n;
    int i2 = i1 + 1; if (i2 >= n) i2 -= n;
    int i3 = i2 + 1; if (i3 >= n) i3 -= n;
    if (i1 >= n) i1 -= n;
    const float y0 = d[i0], y1 = d[i1], y2 = d[i2], y3 = d[i3];
    const float c0 = y1, c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    p += step;
    while (p >= n) p -= n;
    pos[ch] = p;
    return ((c3 * f + c2) * f + c1) * f + c0;
}

// ---------------------------------------------------------------------------------------------
// Engine
// ---------------------------------------------------------------------------------------------
void Engine::prepare(double sampleRate)
{
    sr = sampleRate;
    const double crate = sr / kChunk;
    for (Smooth* s : { &sCut, &sRes, &sWidth, &sSpectral, &sFollow, &sEnvMod }) s->setTime(25.0, crate);
    sPitch.setTime(35.0, crate);
    sResMix.setTime(18.0, crate);
    for (Smooth* s : { &sVol, &sDry, &sOut, &sMix, &sTexWidth }) s->setTime(20.0, sr);
    sideHp.setCoefs(warp(200.f, sr), 0.70710678f);   // Butterworth 2-pole, 200 Hz

    const float Q = 4.3f;
    bandKq = 1.f / Q;
    for (int i = 0; i < kBands; ++i) {
        bandFreq[i] = 60.f * std::pow(2.f, (float) i / 3.f);
        const float g = warp(bandFreq[i], sr);
        for (int c = 0; c < kMaxCh; ++c) { anaBand[c][i].setCoefs(g, bandKq); synBand[c][i].setCoefs(g, bandKq); }
        const float enbw = (float) (kPi * bandFreq[i] / (2.0 * Q));
        bandK[i] = std::sqrt((float) (sr * 0.5) / enbw);
    }
    reset();
    havePrev = false;
}

void Engine::reset()
{
    for (int c = 0; c < kMaxCh; ++c) {
        envIn[c] = envOut[c] = envRaw[c] = 0.f; specPwBB[c] = specPwSp[c] = 0.f; cutMod[c] = 0.f;
        for (auto& b : bw[c]) { b.s[0].reset(); b.s[1].reset(); }
        rs[c].reset();
        for (int i = 0; i < kBands; ++i) { anaBand[c][i].reset(); synBand[c][i].reset(); bandEnv[c][i] = 0.f; }
    }
    cur = Reader(); prev = Reader(); curIndex = -1; xfade = 1.f;
    resActive = false; bwActive = true; vocActive = false;
    sideHp.reset();
}

void Engine::setParams(const Params& np)
{
    p = np;
    sCut.t = std::log2(std::min(std::max(p.cutoffHz, 10.f), 22000.f));
    sRes.t = std::min(std::max(p.resAmount, 0.f), 1.f);
    sWidth.t = std::min(std::max(p.bpWidthOct, 0.25f), 8.f);
    sPitch.t = std::min(std::max(p.pitchSemi, -48.f), 48.f);
    sSpectral.t = std::min(std::max(p.spectral, 0.f), 1.f);
    sFollow.t = std::min(std::max(p.follow, 0.f), 1.f);
    sEnvMod.t = std::min(std::max(p.filterEnv, -1.f), 1.f);
    sResMix.t = p.resOn ? 1.f : 0.f;
    sVol.t = p.volumeDb <= -59.9f ? 0.f : dbToGain(p.volumeDb);
    sDry.t = p.dryDb <= -59.9f ? 0.f : dbToGain(p.dryDb);
    sMix.t = std::min(std::max(p.mix, 0.f), 1.f);
    sTexWidth.t = std::min(std::max(p.texWidth, 0.f), 2.f);
    sOut.t = dbToGain(std::min(std::max(p.outDb, -60.f), 24.f));

    const float atk = std::max(p.attackMs, 0.05f), rel = std::max(p.releaseMs, 1.f);
    attackCoef = std::exp(-1.f / (0.001f * atk * (float) sr));
    specMatchCoef = std::exp(-1.f / (0.3f * (float) sr));
    envSmoothCoef = std::exp(-1.f / (0.001f * std::max(1.5f, 0.5f * atk) * (float) sr));
    releaseCoef = std::exp(-1.f / (0.001f * rel * (float) sr));
    for (int i = 0; i < kBands; ++i) {   // a band envelope must not ripple at its own centre frequency
        const float ta = std::max(0.001f * atk, 0.7f / bandFreq[i]);
        const float tr = std::max(0.001f * rel, 2.0f / bandFreq[i]);
        bandAtk[i] = std::exp(-1.f / (ta * (float) sr));
        bandRel[i] = std::exp(-1.f / (tr * (float) sr));
    }
    if (!havePrev) snapSmoothers();
    havePrev = true;
}

void Engine::snapSmoothers()
{
    for (Smooth* s : { &sCut, &sRes, &sWidth, &sPitch, &sSpectral, &sFollow, &sEnvMod, &sResMix, &sVol, &sDry, &sOut, &sMix, &sTexWidth }) s->snap(s->t);
    resActive = sResMix.v > 1e-4f; bwActive = sResMix.v < 0.9999f;
    vocActive = sSpectral.v > 1e-3f;
}

void Engine::updateControl(int)
{
    curCutoff = std::exp2(sCut.step());
    curQ = resonanceToQ(sRes.step());
    curWidth = sWidth.step();
    curPitchRatio = std::exp2(sPitch.step() / 12.f);
    curSpec = sSpectral.step();
    curGamma = 0.4f + 0.6f * sFollow.step();
    curEnvMod = sEnvMod.step();
    curResMix = sResMix.step();

    const bool nowRes = curResMix > 1e-4f, nowBw = curResMix < 0.9999f;
    if (nowRes && !resActive) for (auto& r : rs) r.reset();
    if (nowBw && !bwActive) for (auto& c : bw) for (auto& b : c) { b.s[0].reset(); b.s[1].reset(); }
    resActive = nowRes; bwActive = nowBw;

    const bool nowVoc = curSpec > 1e-3f;
    if (nowVoc && !vocActive)
        for (int c = 0; c < kMaxCh; ++c) for (int i = 0; i < kBands; ++i) { anaBand[c][i].reset(); synBand[c][i].reset(); bandEnv[c][i] = 0.f; }
    vocActive = nowVoc;

    resCompGain = resCompensation(p.filterType, curQ);
}

void Engine::updateFilterCoefs(int numCh)
{
    const float kEnv = 0.75f;
    for (int c = 0; c < numCh; ++c) {
        // cutoff is modulated per channel by the input envelope (Filter Env)
        const float envDb = 20.f * std::log10(std::max(envIn[c] * kEnv, 1e-6f));
        const float en = std::min(std::max((envDb + 54.f) / 48.f, 0.f), 1.f);
        float fc = curCutoff * std::exp2(curEnvMod * 4.f * en);
        fc = std::min(std::max(fc, 10.f), (float) (0.45 * sr));
        if (bwActive) {
            const float k1 = 1.84776f, k2 = 0.76537f;      // 4th-order Butterworth section dampings (Q = 0.5412, 1.3066)
            if (p.filterType == BP) {
                const float half = std::exp2(0.5f * curWidth);
                const float gH = warp(fc / half, sr), gL = warp(std::min(fc * half, (float) (0.45 * sr)), sr);
                bw[c][0].s[0].setCoefs(gH, k1); bw[c][0].s[1].setCoefs(gH, k2);
                bw[c][1].s[0].setCoefs(gL, k1); bw[c][1].s[1].setCoefs(gL, k2);
            } else {
                const float g = warp(fc, sr);
                bw[c][0].s[0].setCoefs(g, k1); bw[c][0].s[1].setCoefs(g, k2);
            }
        }
        if (resActive) rs[c].setCoefs(warp(fc, sr), 1.f / curQ);
    }
}

float Engine::processFilters(int ch, float x)
{
    float yb = 0.f, yr = 0.f;
    if (bwActive) {
        auto& A = bw[ch][0]; auto& B = bw[ch][1];
        if (p.filterType == LP)      { yb = A.s[0].tick(x).low;  yb = A.s[1].tick(yb).low; }
        else if (p.filterType == HP) { yb = A.s[0].tick(x).high; yb = A.s[1].tick(yb).high; }
        else { yb = A.s[0].tick(x).high; yb = A.s[1].tick(yb).high; yb = B.s[0].tick(yb).low; yb = B.s[1].tick(yb).low; }
    }
    if (resActive) {
        auto o = rs[ch].tick(x);
        float y = p.filterType == LP ? o.low : p.filterType == HP ? o.high : rs[ch].k * o.band;
        y *= resCompGain;
        // runaway guard only: exactly linear up to |y| = 8 (+18 dBFS, far above any normalised texture), then a
        // soft knee towards 16. v6 used 4*tanh(y/4), which already bent texture peaks of 2..4 (audible distortion).
        const float ay = std::fabs(y);
        if (ay > 8.f) y = std::copysign(8.f + 8.f * std::tanh((ay - 8.f) * 0.125f), y);
        yr = y;
    }
    float y = bwActive && resActive ? yb + curResMix * (yr - yb) : (resActive ? yr : yb);
    if (!std::isfinite(y)) {                                   // NaN/inf safety: flush the filters and carry on
        for (auto& b : bw[ch]) { b.s[0].reset(); b.s[1].reset(); }
        rs[ch].reset(); y = 0.f;
    }
    return y;
}

void Engine::process(float* const* io, int numCh, int numSamples, VisBridge* vis)
{
    numCh = std::min(numCh, (int) kMaxCh);
    if (numCh <= 0 || numSamples <= 0) return;

    // texture selection (crossfades when it changes)
    if (bank != nullptr && bank->size() > 0) {
        const int idx = std::min(std::max(p.texture, 0), bank->size() - 1);
        const Texture* want = bank->items[(size_t) idx].get();
        if (cur.tex != want && want->isReady()) {
            if (cur.tex == nullptr) { cur.start(want); xfade = 1.f; }
            else { prev = cur; cur.start(want); xfade = 0.f; xfadeInc = 1.f / (0.025f * (float) sr); }
            curIndex = idx;
        }
    }

    const int hop = std::max(32, (int) (sr / 375.0));
    if (vis) { vis->hopSize.store(hop, std::memory_order_relaxed); vis->sampleRate.store((float) sr, std::memory_order_relaxed); }

    const float gammaRef = 0.1f, gateFloor = 5.6e-4f;
    const float kEnv = 0.75f;
    const float kVocTrim = 0.80f;   // band overlap makes the follower sum run ~2 dB hot on tonal material

    for (int s = 0; s < numSamples; ++s) {
        if (chunkLeft == 0) {                                   // control rate: independent of the host block size
            chunkLeft = kChunk;
            updateControl(kChunk);
            updateFilterCoefs(numCh);
        }
        --chunkLeft;
        {
            const float mixv = sMix.step();
            const float vol = sVol.step() * std::min(1.f, 2.f * mixv), dry = sDry.step() * std::min(1.f, 2.f * (1.f - mixv)), out = sOut.step();
            float tr = 1.f, tc = 1.f;                          // texture crossfade gains (equal power)
            if (xfade < 1.f) { xfade = std::min(1.f, xfade + xfadeInc); tr = std::sqrt(1.f - xfade); tc = std::sqrt(xfade); }
            const double step = (cur.tex ? cur.tex->srcRate / sr : 1.0) * (double) curPitchRatio;
            const double stepPrev = (prev.tex ? prev.tex->srcRate / sr : 1.0) * (double) curPitchRatio;

            float monoIn = 0.f, monoTex = 0.f, envMean = 0.f;
            float inC[kMaxCh] = {}, texC[kMaxCh] = {};
            for (int c = 0; c < numCh; ++c) {
                const float x = sanitize(io[c][s]);

                // input envelope: fast attack / musical release, no look-ahead
                const float ax = std::fabs(x);
                float r = envRaw[c];
                r = ax > r ? attackCoef * r + (1.f - attackCoef) * ax : releaseCoef * r + (1.f - releaseCoef) * ax;
                r = flushDenorm(r); envRaw[c] = r;
                // second stage: removes the per-cycle sawtooth ripple of the peak detector (it amplitude-modulated
                // the texture at 2x the input frequency, e.g. 100 Hz on a kick)
                float e = envSmoothCoef * envIn[c] + (1.f - envSmoothCoef) * r;
                e = flushDenorm(e); envIn[c] = e;
                const float eC = e * kEnv;
                envOut[c] = eC;

                // texture -> pitch (resampler) -> filter
                float t = cur.read(c, step);
                if (xfade < 1.f) t = tc * t + tr * prev.read(c, stepPrev);
                const float tf = processFilters(c, t);

                // dynamics law: texture level = ref * (env/ref)^gamma, gated below about -65 dB
                float gbb = 0.f, ratio = 0.f;
                if (eC > 1e-9f) {
                    const float shaped = gammaRef * std::exp(curGamma * std::log(eC / gammaRef));
                    const float gate = (eC * eC) / (eC * eC + gateFloor * gateFloor);
                    gbb = shaped * gate; ratio = gbb / eC;
                }
                float tex = tf * gbb;

                if (vocActive) {                                // spectral follower: the texture takes on the input's spectral shape
                    float sum = 0.f;
                    for (int b = 0; b < kBands; ++b) {
                        const float a = bandKq * anaBand[c][b].tick(x).band;
                        float be = bandEnv[c][b];
                        const float aa = std::fabs(a);
                        be = aa > be ? bandAtk[b] * be + (1.f - bandAtk[b]) * aa : bandRel[b] * be + (1.f - bandRel[b]) * aa;
                        be = flushDenorm(be); bandEnv[c][b] = be;
                        sum += bandKq * synBand[c][b].tick(tf).band * (be * kEnv * bandK[b] * kVocTrim);
                    }
                    // loudness match: the band sum ran +9..+16 dB hotter than the broadband law on bass-heavy input
                    // (pink noise, drums). A slow (~300 ms) power match keeps the spectral colour but the broadband
                    // level, so the spectral path can never push the texture into overload. Slow = no added AM.
                    const float sp = sum * ratio;
                    float pb = specPwBB[c], ps = specPwSp[c];
                    pb = flushDenorm(specMatchCoef * pb + (1.f - specMatchCoef) * tex * tex);
                    ps = flushDenorm(specMatchCoef * ps + (1.f - specMatchCoef) * sp * sp);
                    specPwBB[c] = pb; specPwSp[c] = ps;
                    const float m = std::min(1.41f, std::max(0.125f, std::sqrt((pb + 1e-12f) / (ps + 1e-12f))));
                    tex += curSpec * (sp * m - tex);
                }
                tex *= vol;
                inC[c] = x; texC[c] = tex;
                envMean += eC;
            }
            // Stereo width applies to the texture only (dry is untouched).  w=1 is an algebraic identity
            // (bit-transparent).  w<1 is REAPER / bx_solo M/S with L=R=(L+R)/2 at 0.  w>1 widens
            // mids/highs only (SPL Vitalizer-style opposite-channel inverted sides, lows stay at 100 %).
            const float wTex = sTexWidth.step();
            if (numCh >= 2) {
                const float mid = 0.5f * (texC[0] + texC[1]);
                const float side = 0.5f * (texC[0] - texC[1]);
                const float sideHigh = sideHp.tick(side).high;
                // w<=1: uniform M/S (REAPER / bx_solo). w>1: add extra Side only in the highs
                // so |S'(f)| stays near |S(f)| below ~200 Hz (a complementary low+w*high lift
                // would inflate bass because of IIR phase). At w=1, extra=0, bit-transparent.
                const float sideOut = (wTex <= 1.f) ? wTex * side : (side + (wTex - 1.f) * sideHigh);
                texC[0] = mid + sideOut;
                texC[1] = mid - sideOut;
            }
            for (int c = 0; c < numCh; ++c) {
                float y = (inC[c] * dry + texC[c]) * out;
                y = sanitize(y);
                io[c][s] = y;
                monoIn += inC[c]; monoTex += texC[c];
            }
            if (vis) {
                const float inv = 1.f / (float) numCh;
                monoIn *= inv; monoTex *= inv; envMean *= inv;
                const uint32_t w = vis->wpos.load(std::memory_order_relaxed);
                vis->inRing[w & (VisBridge::ringN - 1)] = monoIn;
                vis->texRing[w & (VisBridge::ringN - 1)] = monoTex;
                vis->wpos.store(w + 1, std::memory_order_release);
                // transient detector for the visualiser (input onsets -> ripples)
                const float am = std::fabs(monoIn);
                onFast = std::max(am, onFast * 0.9990f);
                onSlow += 0.0004f * (onFast - onSlow);
                if (onHold > 0) --onHold;
                else if (onFast > 2.2f * onSlow + 0.004f) {
                    vis->onsetLevel.store(onFast, std::memory_order_relaxed);
                    vis->onsetCount.fetch_add(1, std::memory_order_release);
                    onHold = (int) (0.09 * sr); onSlow = onFast;
                }
                hopIn = std::max(hopIn, envMean); hopMin = std::min(hopMin, monoTex); hopMax = std::max(hopMax, monoTex);
                if (++visHopCount >= hop) {
                    const uint32_t h = vis->hpos.load(std::memory_order_relaxed);
                    const int k = (int) (h & (VisBridge::histN - 1));
                    vis->histIn[k] = hopIn; vis->histTexMin[k] = hopMin; vis->histTexMax[k] = hopMax;
                    vis->hpos.store(h + 1, std::memory_order_release);
                    vis->envDb.store(20.f * std::log10(std::max(hopIn, 1e-6f)), std::memory_order_relaxed);
                    vis->texDb.store(20.f * std::log10(std::max(std::max(hopMax, -hopMin), 1e-6f)), std::memory_order_relaxed);
                    visHopCount = 0; hopIn = 0.f; hopMin = 0.f; hopMax = 0.f;
                }
            }
        }
    }
}

} // namespace tx
