// Engine / processor checks: latency, silence, NaN safety, block-size independence, filter shapes (24 dB Butterworth,
// resonant SVF), envelope following, spectral following, pitch, state round-trip. Exit code 0 = all passed.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Biomes.h"
#include "TestSignals.h"

static int failures = 0;
static void expect(bool ok, const juce::String& what) { std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (!ok) ++failures; }

static void setParam(TexturizerProcessor& p, const char* id, float v) { auto* prm = p.apvts.getParameter(id); prm->setValueNotifyingHost(prm->convertTo0to1(v)); }

static std::vector<float> run(TexturizerProcessor& p, const std::vector<float>& in, int bs, std::vector<float>* outR = nullptr)
{
    std::vector<float> out(in.size());
    if (outR) outR->assign(in.size(), 0.f);
    juce::AudioBuffer<float> buf(2, bs); juce::MidiBuffer mb;
    for (size_t i = 0; i < in.size(); i += (size_t) bs) {
        const int n = (int) std::min<size_t>((size_t) bs, in.size() - i);
        for (int k = 0; k < n; ++k) { buf.setSample(0, k, in[i + (size_t) k]); buf.setSample(1, k, in[i + (size_t) k] * 0.5f); }
        juce::AudioBuffer<float> view(buf.getArrayOfWritePointers(), 2, n);
        p.processBlock(view, mb);
        for (int k = 0; k < n; ++k) { out[i + (size_t) k] = view.getSample(0, k); if (outR) (*outR)[i + (size_t) k] = view.getSample(1, k); }
    }
    return out;
}

static std::unique_ptr<TexturizerProcessor> make(double sr = 48000.0, int bs = 512)
{
    auto p = std::make_unique<TexturizerProcessor>();
    p->setPlayConfigDetails(2, 2, sr, bs);
    p->prepareToPlay(sr, bs);
    return p;
}

// average power spectrum (dB) of x, Hann, 4096 points
static std::vector<double> psd(const std::vector<float>& x, size_t start = 0)
{
    const int N = 4096; juce::dsp::FFT fft(12);
    std::vector<double> acc(N / 2, 0.0); int cnt = 0;
    std::vector<float> buf(2 * N);
    for (size_t s = start; s + N <= x.size(); s += N / 2) {
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[s + (size_t) i] * (0.5f - 0.5f * std::cos(2 * 3.14159265f * (float) i / N));
        std::fill(buf.begin() + N, buf.end(), 0.f);
        fft.performFrequencyOnlyForwardTransform(buf.data());
        for (int i = 0; i < N / 2; ++i) acc[(size_t) i] += (double) buf[(size_t) i] * buf[(size_t) i];
        ++cnt;
    }
    for (auto& v : acc) v /= std::max(cnt, 1);
    return acc;
}
static double bandDb(const std::vector<double>& P, double f0, double f1, double sr)
{
    double a = 0; int n = 0;
    for (size_t i = 0; i < P.size(); ++i) { double f = (double) i * sr / 4096.0; if (f >= f0 && f < f1) { a += P[i]; ++n; } }
    return 10 * std::log10(std::max(a / std::max(n, 1), 1e-20));
}
static double rms(const std::vector<float>& x, size_t a, size_t b)
{ double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += (double) x[i] * x[i]; return std::sqrt(s / std::max<size_t>(b - a, 1)); }
static double centroid(const std::vector<float>& x, double sr)
{
    auto P = psd(x, 4096); double num = 0, den = 0;
    for (size_t i = 1; i < P.size(); ++i) { double f = (double) i * sr / 4096.0; num += f * P[i]; den += P[i]; }
    return num / std::max(den, 1e-30);
}
static std::vector<float> sine(double f, double amp, size_t n, int sr = 48000) { std::vector<float> v(n); for (size_t i = 0; i < n; ++i) v[i] = (float) (amp * std::sin(2 * M_PI * f * (double) i / sr)); return v; }

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::ScopedNoDenormals nd;
    const int sr = 48000;
    // isolate default tests from a leftover pack path in settings
    auto isolated = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("tx-empty-textures");
    isolated.createDirectory();
    if (std::getenv("TEXTURIZER_TEXTURE_DIR") == nullptr)
        setenv("TEXTURIZER_TEXTURE_DIR", isolated.getFullPathName().toRawUTF8(), 0);


    std::printf("[latency / transparency]\n");
    {
        auto p = make();
        expect(p->getLatencySamples() == 0, "reported latency = 0 samples");
        setParam(*p, "volume", -60.f);   // texture off -> must be a bit-exact pass-through at 0 dB dry/out
        run(*p, std::vector<float>(48000, 0.f), 512);   // let the smoothers settle
        std::vector<float> x(4800, 0.f); x[100] = 1.f;
        auto y = run(*p, x, 512);
        expect(y[100] == 1.f && y[99] == 0.f && y[101] == 0.f, "impulse at sample 100 comes out at sample 100 (no delay), texture off");
        double d = 0; auto s = sine(440, 0.5, 48000); auto o = run(*p, s, 128);
        for (size_t i = 0; i < s.size(); ++i) d = std::max(d, (double) std::abs(o[i] - s[i]));
        expect(d == 0.0, "texture off: output == input exactly (max diff " + juce::String(d) + ")");
    }

    std::printf("[silence / NaN / denormals]\n");
    {
        auto p = make();
        std::vector<float> z(48000, 0.f); auto y = run(*p, z, 256);
        double m = 0; for (float v : y) m = std::max(m, (double) std::abs(v));
        expect(m == 0.0, "silence in -> exact silence out (no noise floor from the texture)");
        std::vector<float> bad = sine(220, 0.5, 20000);
        for (size_t i = 1000; i < 1100; ++i) bad[i] = std::nanf("");
        for (size_t i = 5000; i < 5010; ++i) bad[i] = INFINITY;
        for (size_t i = 6000; i < 6010; ++i) bad[i] = -INFINITY;
        setParam(*p, "resOn", 1.f); setParam(*p, "resAmt", 100.f);
        auto o = run(*p, bad, 256); bool fin = true; double pk = 0;
        for (float v : o) { fin &= std::isfinite(v); pk = std::max(pk, (double) std::abs(v)); }
        expect(fin, "NaN / +-inf in the input never reach the output (resonance at max)");
        expect(pk < 10.0, "peak stays sane after NaN burst (" + juce::String(pk, 2) + ")");
        // denormals: decay to silence with tiny values must not blow CPU; check finite + zero tail
        std::vector<float> tail(96000, 0.f); for (size_t i = 0; i < 100; ++i) tail[i] = 1e-30f;
        auto t = run(*p, tail, 512); bool tf = true; for (float v : t) tf &= std::isfinite(v);
        expect(tf, "denormal-range input handled");
    }

    std::printf("[block-size independence]\n");
    {
        std::vector<float> L, R; ts::drumsAndPluck(L, R, sr, 3.0);
        auto a = make(); auto b = make(); auto c = make();
        for (auto* q : { a.get(), b.get(), c.get() }) { setParam(*q, "resOn", 1.f); setParam(*q, "ftype", 2.f); setParam(*q, "filterEnv", 40.f); }
        auto ya = run(*a, L, 512), yb = run(*b, L, 37), yc = run(*c, L, 1);
        double d1 = 0, d2 = 0; for (size_t i = 0; i < L.size(); ++i) { d1 = std::max(d1, (double) std::abs(ya[i] - yb[i])); d2 = std::max(d2, (double) std::abs(ya[i] - yc[i])); }
        expect(d1 < 1e-5 && d2 < 1e-5, "blocks of 512 / 37 / 1 give the same audio (max diff " + juce::String(std::max(d1, d2), 9) + ")");
    }

    std::printf("[Butterworth 24 dB/oct filter, texture only]\n");
    {
        // steady loud 100 Hz tone keeps the envelope constant; look at the texture spectrum (dry = -inf, spectral = 0)
        auto ref = [&](int type, float cutoff, bool res, float amt, float width) {
            auto p = make(); setParam(*p, "dry", -60.f); setParam(*p, "volume", 0.f); setParam(*p, "spectral", 0.f); setParam(*p, "attack", 5.f);
            setParam(*p, "ftype", (float) type); setParam(*p, "cutoff", cutoff); setParam(*p, "resOn", res ? 1.f : 0.f); setParam(*p, "resAmt", amt); setParam(*p, "bpWidth", width);
            auto x = sine(100.0, 0.5, (size_t) sr * 6);
            return psd(run(*p, x, 512), 48000);
        };
        auto flat = ref(0, 20000.f, false, 0.f, 2.5f);                       // LP at 20 kHz ~ unfiltered
        auto lp = ref(0, 2000.f, false, 0.f, 2.5f);
        auto rel = [&](const std::vector<double>& P, double f) { return bandDb(P, f * 0.97, f * 1.03, sr) - bandDb(flat, f * 0.97, f * 1.03, sr); };
        const double att4 = rel(lp, 4000.0), att8 = rel(lp, 8000.0), pass = rel(lp, 500.0), atFc = rel(lp, 2000.0);
        std::printf("    LP 2 kHz: 500 Hz %.2f dB, at fc %.2f dB, 4 kHz %.2f dB, 8 kHz %.2f dB\n", pass, atFc, att4, att8);
        expect(std::abs(pass) < 0.4, "LP passband flat");
        expect(std::abs(atFc + 3.0) < 0.8, "LP -3 dB at the cutoff (24 dB Butterworth)");
        expect(att4 < -22.0 && att4 > -27.0 && att8 - att4 < -22.0 && att8 - att4 > -27.0, "LP slope ~ 24 dB/oct");
        auto hp = ref(1, 2000.f, false, 0.f, 2.5f);
        std::printf("    HP 2 kHz: 1 kHz %.2f dB, at fc %.2f dB, 4 kHz %.2f dB\n", rel(hp, 1000.0), rel(hp, 2000.0), rel(hp, 4000.0));
        expect(rel(hp, 1000.0) < -22.0 && rel(hp, 1000.0) > -27.0 && std::abs(rel(hp, 2000.0) + 3.0) < 0.8 && std::abs(rel(hp, 6000.0)) < 0.5, "HP: -24 dB/oct below, -3 dB at fc, flat above");
        auto bp = ref(2, 2000.f, false, 0.f, 2.0f);
        std::printf("    BP 2 kHz, 2 oct: 2 kHz %.2f dB, 1 kHz %.2f dB, 4 kHz %.2f dB, 250 Hz %.2f dB, 16 kHz %.2f dB\n", rel(bp, 2000.0), rel(bp, 1000.0), rel(bp, 4000.0), rel(bp, 250.0), rel(bp, 16000.0));
        expect(std::abs(rel(bp, 2000.0)) < 0.7 && std::abs(rel(bp, 1000.0) + 3.0) < 1.0 && std::abs(rel(bp, 4000.0) + 3.0) < 1.0 && rel(bp, 250.0) < -45.0, "BP: flat centre, -3 dB at +-1 octave (width 2 oct), steep skirts");
        // Resonant mode
        auto r0 = ref(0, 2000.f, true, 0.f, 2.5f), r30 = ref(0, 2000.f, true, 30.f, 2.5f), r100 = ref(0, 2000.f, true, 100.f, 2.5f);
        std::printf("    resonant LP 2 kHz: amount 0 -> fc %.2f dB (slope %.1f dB/oct), 30 %% -> peak %.2f dB, 100 %% -> peak %.2f dB\n",
                    rel(r0, 2000.0), rel(r0, 8000.0) - rel(r0, 4000.0), bandDb(r30, 1700, 2300, sr) - bandDb(flat, 1700, 2300, sr), bandDb(r100, 1700, 2300, sr) - bandDb(flat, 1700, 2300, sr));
        expect(std::abs(rel(r0, 2000.0) + 3.0) < 0.8, "resonance 0 %: -3 dB at fc (Butterworth-like 2-pole)");
        const double s12 = rel(r0, 8000.0) - rel(r0, 4000.0);
        expect(s12 < -10.5 && s12 > -13.5, "resonant mode slope ~ 12 dB/oct (Burier SVF)");
        double pk30 = -99, pk100 = -99;
        for (double f = 1500; f < 2600; f += 25) { pk30 = std::max(pk30, bandDb(r30, f, f + 30, sr) - bandDb(flat, f, f + 30, sr)); pk100 = std::max(pk100, bandDb(r100, f, f + 30, sr) - bandDb(flat, f, f + 30, sr)); }
        expect(pk30 > 1.0 && pk30 < 6.0, "resonance 30 % (default): gentle peak at cutoff (" + juce::String(pk30, 1) + " dB)");
        expect(pk100 > 12.0, "resonance 100 %: strong peak at cutoff (" + juce::String(pk100, 1) + " dB)");
    }

    std::printf("[dynamics]\n");
    {
        auto p = make(); setParam(*p, "dry", -60.f); setParam(*p, "volume", 0.f); setParam(*p, "release", 60.f); setParam(*p, "attack", 0.5f);
        std::vector<float> x(sr * 2, 0.f); auto burst = sine(300, 0.5, 4800);
        for (size_t i = 0; i < burst.size(); ++i) x[sr / 2 + i] = burst[i];
        auto y = run(*p, x, 512);
        const double before = rms(y, 0, sr / 2 - 10), onset = rms(y, sr / 2 + 48, sr / 2 + 480), after = rms(y, sr / 2 + 4800 + 24000, sr * 2);
        std::printf("    texture rms: before %.2e  during burst %.3f  1 s later %.2e\n", before, onset, after);
        expect(before == 0.0, "texture silent before the burst");
        const double steady = rms(y, sr / 2 + 960, sr / 2 + 4800);   // 20..100 ms into the burst
        std::printf("    onset (1..10 ms) %.3f vs steady (20..100 ms) %.3f\n", onset, steady);
        // v7: textures are stored at -12 dBFS RMS (no overload), so the check is relative to the burst's own level
        expect(onset > 0.5 * steady && steady > 0.02, "texture appears with the burst, no look-ahead (within 10 ms)");
        expect(after < 1e-3, "texture released after the burst");
        // level tracks input level (follow 100 %): -12 dB input -> about -12 dB texture
        auto lvl = [&](double a) { auto q = make(); setParam(*q, "dry", -60.f); setParam(*q, "volume", 0.f); setParam(*q, "spectral", 0.f); auto o = run(*q, sine(300, a, sr), 512); return rms(o, sr / 2, sr); };
        const double a1 = lvl(0.5), a2 = lvl(0.125);
        expect(std::abs(20 * std::log10(a1 / a2) - 12.04) < 1.0, "Follow 100 %: texture level follows input level 1:1 (" + juce::String(20 * std::log10(a1 / a2), 2) + " dB for 12.04 dB)");
        std::printf("    texture rms / input rms at 0 dB volume, spectral 0: %.2f dB\n", 20 * std::log10(a1 / (0.5 / std::sqrt(2.0))));
        // follow 0 % compresses the contour
        auto lvl0 = [&](double a) { auto q = make(); setParam(*q, "dry", -60.f); setParam(*q, "volume", 0.f); setParam(*q, "spectral", 0.f); setParam(*q, "follow", 0.f); auto o = run(*q, sine(300, a, sr), 512); return rms(o, sr / 2, sr); };
        expect(20 * std::log10(lvl0(0.5) / lvl0(0.125)) < 6.5, "Follow 0 %: contour compressed (12 dB -> " + juce::String(20 * std::log10(lvl0(0.5) / lvl0(0.125)), 1) + " dB)");
    }

    std::printf("[spectral follower]\n");
    {
        std::mt19937 rng(7); std::normal_distribution<float> n(0.f, 0.2f);
        std::vector<float> w(sr * 3); for (auto& v : w) v = n(rng);
        auto dark = w, bright = w; float a = 0, b = 0;
        for (size_t i = 0; i < w.size(); ++i) { a += 0.1f * (w[i] - a); dark[i] = a * 2.0f; b = 0.9f * (b + w[i] - 0.f) ; bright[i] = w[i] - a * 1.0f; }
        auto cen = [&](const std::vector<float>& in, float spec) { auto p = make(); setParam(*p, "dry", -60.f); setParam(*p, "volume", 0.f); setParam(*p, "spectral", spec); setParam(*p, "cutoff", 20000.f);
                                                                   auto o = run(*p, in, 512); return std::make_pair(centroid(o, sr), rms(o, sr, sr * 3)); };
        auto d0 = cen(dark, 0.f), b0 = cen(bright, 0.f), d1 = cen(dark, 100.f), b1 = cen(bright, 100.f);
        std::printf("    centroid Hz  spectral 0%%: dark in %.0f / bright in %.0f   spectral 100%%: dark in %.0f / bright in %.0f\n", d0.first, b0.first, d1.first, b1.first);
        expect(std::abs(d0.first - b0.first) < 0.1 * d0.first, "spectral 0 %: texture colour independent of the input colour");
        expect(b1.first > 2.0 * d1.first, "spectral 100 %: texture takes the input's spectral shape (bright input -> brighter texture)");
        std::printf("    texture rms  broadband %.3f / %.3f   spectral %.3f / %.3f\n", d0.second, b0.second, d1.second, b1.second);
        // level consistency broadband vs spectral on music, white and pink-ish noise
        std::vector<float> L, R; ts::drumsAndPluck(L, R, sr, 6.0);
        std::vector<float> pinkIn(sr * 6); { float b0 = 0, b1 = 0, b2 = 0; for (auto& v : pinkIn) { float x = n(rng); b0 = 0.99765f * b0 + x * 0.0990460f; b1 = 0.96300f * b1 + x * 0.2965164f; b2 = 0.57000f * b2 + x * 1.0526913f; v = (b0 + b1 + b2 + x * 0.1848f) * 0.5f; } }
        std::vector<float> whiteIn(sr * 6); for (auto& v : whiteIn) v = n(rng);
        auto lv = [&](const std::vector<float>& in, float spec) { auto p = make(); setParam(*p, "dry", -60.f); setParam(*p, "volume", 0.f); setParam(*p, "spectral", spec); setParam(*p, "cutoff", 20000.f); auto o = run(*p, in, 512); return rms(o, sr, sr * 6); };
        const char* nm[3] = { "drums+pluck", "pink noise", "white noise" };
        const std::vector<float>* ins[3] = { &L, &pinkIn, &whiteIn };
        for (int k = 0; k < 3; ++k) {
            const double l0 = lv(*ins[k], 0.f), l1 = lv(*ins[k], 100.f);
            std::printf("    %-12s texture level: spectral 0 %% %.3f, 100 %% %.3f (%+.1f dB)\n", nm[k], l0, l1, 20 * std::log10(l1 / l0));
            expect(std::abs(20 * std::log10(l1 / l0)) < 3.0, juce::String(nm[k]) + ": broadband and spectral path levels within 3 dB");
        }
    }

    std::printf("[pitch]\n");
    {
        std::vector<float> in = sine(100, 0.5, sr * 4);
        auto cen = [&](float st) { auto p = make(); setParam(*p, "dry", -60.f); setParam(*p, "volume", 0.f); setParam(*p, "spectral", 0.f); setParam(*p, "cutoff", 20000.f); setParam(*p, "pitch", st);
                                   auto o = run(*p, in, 512); return centroid(o, sr); };
        const double c0 = cen(0.f), cm12 = cen(-12.f), cm24 = cen(-24.f);
        std::printf("    white-noise centroid: 0 st %.0f Hz, -12 st %.0f Hz, -24 st %.0f Hz\n", c0, cm12, cm24);
        expect(cm12 < 0.65 * c0 && cm24 < 0.65 * cm12, "pitch down darkens the texture (resampling)");
    }

    std::printf("[state / parameters]\n");
    {
        auto p = make();
        setParam(*p, "cutoff", 1234.f); setParam(*p, "resOn", 1.f); setParam(*p, "texture", 2.f);
        juce::MemoryBlock mb; p->getStateInformation(mb);
        auto q = make(); q->setStateInformation(mb.getData(), (int) mb.getSize());
        expect(std::abs(*q->apvts.getRawParameterValue("cutoff") - 1234.f) < 1.f && *q->apvts.getRawParameterValue("resOn") > 0.5f && (int) *q->apvts.getRawParameterValue("texture") == 2, "state round-trip");
        auto names = q->getTextureNames();
        std::printf("    textures: %s\n", names.joinIntoString(" | ").toRawUTF8());
        expect(names.size() >= 1, "texture list is never empty (got " + juce::String(names.size()) + ")");
        if (names.size() == 1) expect(names[0] == "White Noise", "fallback texture is White Noise when no folder is found");
        std::printf("    parameters (%d):", (int) p->getParameters().size());
        for (auto* prm : p->getParameters()) std::printf(" [%s = %s]", prm->getName(32).toRawUTF8(), prm->getText(prm->getDefaultValue(), 24).toRawUTF8());
        std::printf("\n");
    }

    std::printf("[dry/wet mix]\n");
    {
        auto p = make();
        setParam(*p, "mix", 0.f);
        auto s = sine(330, 0.4, 48000);
        run(*p, s, 512);
        auto o = run(*p, s, 512);
        double d = 0; for (size_t i = 0; i < s.size(); ++i) d = std::max(d, (double) std::abs(o[i] - s[i]));
        expect(d == 0.0, "mix 0 %: output == dry input exactly (max diff " + juce::String(d) + ")");
        setParam(*p, "mix", 100.f); setParam(*p, "volume", -60.f);
        run(*p, s, 512); o = run(*p, s, 512);
        expect(rms(o, 0, o.size()) < 1e-6, "mix 100 % with texture off: silent (rms " + juce::String(rms(o, 0, o.size())) + ")");
        setParam(*p, "volume", -8.f);
        run(*p, s, 512); o = run(*p, s, 512);
        const double wet = rms(o, 0, o.size());
        setParam(*p, "mix", 50.f); run(*p, s, 512); auto o50 = run(*p, s, 512);
        // v7: textures are stored at -12 dBFS RMS, so "texture present" is checked at 0.005 (was 0.02 for the RMS 1.0 textures)
        expect(wet > 0.005 && wet < rms(o50, 0, o50.size()), "mix 100 %: texture only (rms " + juce::String(wet, 4) + " < full mix " + juce::String(rms(o50, 0, o50.size()), 4) + ")");
        // a v1 session (no "mix" in the state) must load as 50 % = the v1 sound
        juce::MemoryBlock mb; p->getStateInformation(mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary(mb.getData(), (int) mb.getSize());
        for (auto* c = xml->getFirstChildElement(); c != nullptr; c = c->getNextElement())
            if (c->getStringAttribute("id") == "mix") { xml->removeChildElement(c, true); break; }
        juce::MemoryBlock v1; juce::AudioProcessor::copyXmlToBinary(*xml, v1);
        auto q = make(); setParam(*q, "mix", 90.f);
        q->setStateInformation(v1.getData(), (int) v1.getSize());
        expect(std::abs(*q->apvts.getRawParameterValue("mix") - 50.f) < 0.01f, "v1 state without mix loads as 50 % (got " + juce::String(*q->apvts.getRawParameterValue("mix")) + ")");
        for (auto& ti : p->getTextureInfos()) {
            juce::String prof; for (float v : ti.profile) prof << juce::String(v, 2) << " ";
            std::printf("    %-14s centroid %7.0f Hz  rough %.2f  profile %s\n", ti.name.toRawUTF8(), ti.centroid, ti.rough, prof.toRawUTF8());
        }
    }

    std::printf("[stereo width]\n");
    {
        auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("tx-width-test");
        tmp.deleteRecursively(); tmp.createDirectory();
        const int sr = 48000, n = sr * 2;
        std::vector<float> tL((size_t) n), tR((size_t) n);
        for (int i = 0; i < n; ++i) {
            const double t = (double) i / sr;
            tL[(size_t) i] = 0.35f * (float) std::sin(2 * M_PI * 80.0 * t)
                           + 0.35f * (float) std::sin(2 * M_PI * 4000.0 * t);
            tR[(size_t) i] = 0.35f * (float) std::sin(2 * M_PI * 80.0 * t + 1.2)
                           + 0.35f * (float) std::sin(2 * M_PI * 4000.0 * t + 0.7);
        }
        ts::writeWav(tmp.getChildFile("Stereo Bed.wav").getFullPathName().toStdString(), tL, tR, sr);
        setenv("TEXTURIZER_TEXTURE_DIR", tmp.getFullPathName().toRawUTF8(), 1);
        auto in = sine(300, 0.3, (size_t) sr);   // 1 s of steady input; envelope is constant after the attack
        // feed identical L/R input so the envelope does not invent its own Side (run() uses R = 0.5 L)
        auto render = [&](float width) {
            auto q = make();
            setParam(*q, "mix", 100.f); setParam(*q, "volume", 0.f); setParam(*q, "spectral", 0.f);
            setParam(*q, "follow", 100.f); setParam(*q, "cutoff", 20000.f); setParam(*q, "pitch", 0.f);
            setParam(*q, "texWidth", width);
            q->ensureTextureLoaded(0);
            std::vector<float> oL(in.size()), oR(in.size());
            juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer mb;
            for (size_t i = 0; i < in.size(); i += 512) {
                const int n = (int) std::min<size_t>(512, in.size() - i);
                for (int k = 0; k < n; ++k) { buf.setSample(0, k, in[i + (size_t) k]); buf.setSample(1, k, in[i + (size_t) k]); }
                juce::AudioBuffer<float> view(buf.getArrayOfWritePointers(), 2, n);
                q->processBlock(view, mb);
                for (int k = 0; k < n; ++k) { oL[i + (size_t) k] = view.getSample(0, k); oR[i + (size_t) k] = view.getSample(1, k); }
            }
            return std::make_pair(std::move(oL), std::move(oR));
        };
        auto [l100, r100] = render(100.f);
        auto [l0, r0]     = render(0.f);
        auto [l200, r200] = render(200.f);
        const size_t a = 20000, b = 40000;   // skip envelope/filter startup
        auto sum = [](const std::vector<float>& x, const std::vector<float>& y, size_t i) { return x[i] + y[i]; };
        auto dif = [](const std::vector<float>& x, const std::vector<float>& y, size_t i) { return x[i] - y[i]; };
        double maxLR0 = 0, maxMid = 0, side100 = 0, side200 = 0, mid0err = 0;
        auto goertzel = [](const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b, double freq, int sr) {
            double re = 0, im = 0;
            for (size_t i = a; i < b; ++i) {
                const double s = 0.5 * ((double) L[i] - (double) R[i]);
                const double ph = 2 * M_PI * freq * (double) (i - a) / sr;
                re += s * std::cos(ph); im += s * std::sin(ph);
            }
            return re * re + im * im;
        };
        for (size_t i = a; i < b; ++i) {
            maxLR0 = std::max(maxLR0, (double) std::abs(l0[i] - r0[i]));
            maxMid = std::max(maxMid, std::abs((double) sum(l200, r200, i) - (double) sum(l100, r100, i)));
            mid0err = std::max(mid0err, std::abs((double) l0[i] - 0.5 * (double) sum(l100, r100, i)));
            const double s100 = 0.5 * ((double) l100[i] - (double) r100[i]);
            const double s200 = 0.5 * ((double) l200[i] - (double) r200[i]);
            side100 += s100 * s100; side200 += s200 * s200;
        }
        expect(maxLR0 < 1e-6, "width 0 %: L == R (max |L-R| " + juce::String(maxLR0, 8) + ")");
        expect(mid0err < 1e-5, "width 0 %: L = R = (L+R)/2 of the 100 % image (max err " + juce::String(mid0err, 8) + ", REAPER / bx_solo -6 dB sum)");
        expect(maxMid < 1e-5, "width 200 %: mid is unchanged (mono-compatible, max mid err " + juce::String(maxMid, 8) + ")");
        expect(side200 > 1.5 * side100, "width 200 %: overall side energy increases (ratio " + juce::String(side200 / std::max(side100, 1e-12), 2) + ")");
        const double lowR = goertzel(l200, r200, a, b, 80.0, sr) / std::max(goertzel(l100, r100, a, b, 80.0, sr), 1e-18);
        const double hiR  = goertzel(l200, r200, a, b, 4000.0, sr) / std::max(goertzel(l100, r100, a, b, 4000.0, sr), 1e-18);
        expect(lowR > 0.55 && lowR < 1.15, "width 200 %: side lows (80 Hz) stay at or below 100 % (ratio " + juce::String(lowR, 2) + ", not widened)");
        expect(hiR > 3.0 && hiR < 4.6, "width 200 %: side highs (4 kHz) roughly double in amplitude (energy ratio " + juce::String(hiR, 2) + ")");
        // identity at 100 %: mid ± side reconstructs L/R exactly by definition; also old sessions without the param load at 100
        expect(std::abs(*make()->apvts.getRawParameterValue("texWidth") - 100.f) < 0.01f, "default stereo width is 100 %");
        juce::MemoryBlock cur; auto p0 = make(); setParam(*p0, "texWidth", 160.f); p0->getStateInformation(cur);
        auto xml = juce::AudioProcessor::getXmlFromBinary(cur.getData(), (int) cur.getSize());
        expect(xml != nullptr, "state xml");
        if (xml) {
            std::function<void(juce::XmlElement*)> strip = [&](juce::XmlElement* e) {
                for (int i = e->getNumChildElements(); --i >= 0; ) {
                    auto* c = e->getChildElement(i);
                    if (c->getStringAttribute("id") == "texWidth") e->removeChildElement(c, true);
                    else strip(c);
                }
            };
            strip(xml.get());
            juce::MemoryBlock v4; juce::AudioProcessor::copyXmlToBinary(*xml, v4);
            auto q = make(); setParam(*q, "texWidth", 25.f);
            q->setStateInformation(v4.getData(), (int) v4.getSize());
            expect(std::abs(*q->apvts.getRawParameterValue("texWidth") - 100.f) < 0.01f,
                   "old state without texWidth loads at 100 % (got " + juce::String(*q->apvts.getRawParameterValue("texWidth")) + ")");
        }
        tmp.deleteRecursively();
    }

    std::printf("[biomes]\n");
    {
        using namespace biome;
        expect(resolve("White Noise", {}, {}, true) == Tundra && resolve("Pink Noise", {}, {}, true) == Meadow
               && resolve("Vinyl Crackle", {}, {}, true) == Volcanic, "built-ins: White -> Tundra, Pink -> Meadow, Vinyl -> Volcanic");
        expect(resolve("Rain on Leaves", {}, {}, false) == Rainforest, "keyword: Rain on Leaves -> Rainforest (earliest word wins)");
        expect(resolve("Surf", {}, {}, false) == Coast && resolve("Campfire", {}, {}, false) == Volcanic
               && resolve("Tape Hiss", {}, {}, false) == Tape && resolve("Night Wind", {}, {}, false) == Meadow, "keywords: Surf, Campfire, Tape Hiss, Night Wind");
        expect(resolve("Voice Rain", {}, {}, false) == Rainforest, "word-start matching: 'voice' does not hit 'ice'");
        expect(resolve("Anything", "desert", {}, false) == Dunes && resolve("Anything", "Abyssal Reef", {}, false) == Abyss, "[tag] override (keyword or biome name)");
        expect(resolve("Rain", "snow", {}, false) == Tundra, "tag beats keyword");
        expect(resolve("Mystery 7", {}, "Forest", false) == Forest, "sub-folder name selects the biome");
        const int h1 = resolve("Qwzx Blorp", {}, {}, false), h2 = resolve("Qwzx Blorp", {}, {}, false);
        expect(h1 == h2 && h1 >= 0 && h1 < Count, "hash fallback is deterministic and in range");
        int used[Count] = {}; for (int i = 0; i < 500; ++i) used[resolve("zq" + juce::String(i), {}, {}, false)]++;
        int distinct = 0; for (int u : used) distinct += u > 0;
        expect(distinct == Count, "hash fallback spreads over all " + juce::String((int) Count) + " biomes");
        expect(fromCategory("City Day") == DayCity && fromCategory("People & Places") == Park
               && fromCategory("Radio & Transmission") == Radio && fromCategory("Tape & Vinyl") == Tape
               && fromCategory("Noise") == Grain && fromCategory("Electric & Digital") == Signal
               && fromCategory("City Night & Traffic") == City && fromCategory("Machines") == Factory
               && fromCategory("Birds") < 0, "factory category -> biome override (Birds stays per-file)");
        expect(resolve("Cafe Terrace", {}, {}, false) == Park && resolve("Shortwave Antenna", {}, {}, false) == Radio
               && resolve("Bicycle Path", {}, {}, false) == Park && resolve("Midday Boulevard", {}, {}, false) == DayCity
               && resolve("Vinyl Flutter", {}, {}, false) == Tape, "new keyword / folder-style names");
        expect(resolve("Anything", {}, "People & Places", false) == Park
               && resolve("Anything", {}, "Radio & Transmission", false) == Radio, "user-folder category names select the new biomes");
        auto a = get(Meadow), b = get(Volcanic), m = lerp(a, b, 0.5f);
        expect(std::abs(m.farAmp - 0.5f * (a.farAmp + b.farAmp)) < 1e-5f && lerp(a, b, 1.f).skyTop == b.skyTop, "Look lerp (morph) is continuous and ends on the target");
    }

    std::printf("[100 textures]\n");
    {
        const auto dir = juce::File(__FILE__).getParentDirectory().getSiblingFile("test-textures-100");
        if (dir.isDirectory()) {
            setenv("TEXTURIZER_TEXTURE_DIR", dir.getFullPathName().toRawUTF8(), 1);
            auto p = make();
            auto infos = p->getTextureInfos();
            unsetenv("TEXTURIZER_TEXTURE_DIR");
            int tagged = 0, dunes = 0, folders = 0; bool clean = true, inRange = true;
            int per[biome::Count] = {};
            for (auto& t : infos) {
                clean &= ! t.name.containsChar('[');
                inRange &= t.biome >= 0 && t.biome < biome::Count;
                if (t.tag.isNotEmpty()) { ++tagged; dunes += t.biome == biome::Dunes; }
                folders += t.group.isNotEmpty();
                if (t.biome >= 0 && t.biome < biome::Count) per[t.biome]++;
            }
            expect(infos.size() >= 100, juce::String((int) infos.size()) + " textures loaded from the test folder");
            expect(clean && inRange, "names are clean of [tags]; every texture has a biome");
            expect(tagged > 0 && dunes == tagged, juce::String(tagged) + " [dunes]-tagged WAVs map to Desert Dunes");
            expect(folders > 0, juce::String(folders) + " WAVs carry their sub-folder as group");
            juce::String dist; for (int b = 0; b < biome::Count; ++b) dist << biome::name(b) << " " << per[b] << (b + 1 < biome::Count ? ", " : "");
            std::printf("    biome spread: %s\n", dist.toRawUTF8());
            auto* prm = p->apvts.getParameter("texture");
            prm->setValueNotifyingHost(prm->convertTo0to1((float) (infos.size() - 1)));
            p->ensureTextureLoaded((int) infos.size() - 1);
            auto y = run(*p, sine(200, 0.5, 48000), 512);
            bool fin = true; for (float v : y) fin &= std::isfinite(v);
            expect(fin && rms(y, 24000, 48000) > 0.05, "last of " + juce::String((int) infos.size()) + " textures plays");
        } else std::printf("    (test-textures-100 not found, skipped)\n");
    }


    std::printf("[pack 143]\n");
    {
        const auto dir = juce::File("/workspace/pack-build/Glinki Audio Textures Pack");
        if (dir.isDirectory()) {
            setenv("TEXTURIZER_TEXTURE_DIR", dir.getFullPathName().toRawUTF8(), 1);
            auto p = make();
            unsetenv("TEXTURIZER_TEXTURE_DIR");
            auto infos = p->getTextureInfos();
            expect((int) infos.size() == 143, "pack loads 143 textures (got " + juce::String((int) infos.size()) + ")");
            int missingGlyph = 0, badBiome = 0;
            juce::StringArray catNames;
            for (auto& t : infos) {
                if (t.centroid <= 0.f || t.profile[0] + t.profile[8] + t.profile[15] <= 0.f) ++missingGlyph;
                if (t.biome < 0 || t.biome >= biome::Count) ++badBiome;
                if (t.group.isNotEmpty() && !catNames.contains(t.group)) catNames.add(t.group);
            }
            expect(missingGlyph == 0, "every pack texture has precomputed glyph data");
            expect(badBiome == 0, "every pack texture has a valid biome");
            expect(catNames.size() == 13, juce::String(catNames.size()) + " categories: " + catNames.joinIntoString(", "));
            expect(infos[0].name == "City Morning Birds" && infos[0].group == "Birds", "first item is Birds / City Morning Birds");
            auto allIn = [&](const juce::String& cat, int bio) {
                int n = 0, bad = 0;
                for (auto& t : infos) if (t.group == cat) { ++n; if (t.biome != bio) ++bad; }
                expect(n > 0 && bad == 0, cat + " -> " + biome::name(bio) + " (" + juce::String(n) + " files, " + juce::String(bad) + " mismatch)");
            };
            allIn("City Day", biome::DayCity);
            allIn("People & Places", biome::Park);
            allIn("Radio & Transmission", biome::Radio);
            allIn("Tape & Vinyl", biome::Tape);
            allIn("Noise", biome::Grain);
            allIn("Electric & Digital", biome::Signal);
            allIn("City Night & Traffic", biome::City);
            allIn("Machines", biome::Factory);
            int failed = 0, played = 0;
            auto* prm = p->apvts.getParameter("texture");
            auto sig = sine(220, 0.4, 24000);
            for (int i = 0; i < (int) infos.size(); ++i) {
                prm->setValueNotifyingHost(prm->convertTo0to1((float) i));
                p->ensureTextureLoaded(i, 20000);
                auto y = run(*p, sig, 512);
                bool fin = true; double e = 0; for (float v : y) { fin &= std::isfinite(v); e += (double) v * v; }
                if (!fin || e < 1e-8) ++failed; else ++played;
            }
            expect(failed == 0, juce::String(played) + " pack textures decode and play (" + juce::String(failed) + " failed)");
        } else std::printf("    (pack not found, skipped)\n");
    }

    std::printf("[user formats]\n");
    {
        auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("tx-fmt-test");
        tmp.deleteRecursively(); tmp.createDirectory();
        const auto seed = tmp.getChildFile("seed.wav");
        std::vector<float> L(48000), R(48000);
        for (int i = 0; i < 48000; ++i) { L[(size_t) i] = 0.2f * std::sin(2 * M_PI * 440.0 * i / 48000.0); R[(size_t) i] = 0.2f * std::sin(2 * M_PI * 550.0 * i / 48000.0); }
        ts::writeWav(seed.getFullPathName().toStdString(), L, R, 48000);
        auto ff = [&](const juce::StringArray& cmd) {
            juce::ChildProcess pr; return pr.start(cmd) && pr.waitForProcessToFinish(30000) && pr.getExitCode() == 0;
        };
        const auto webm = tmp.getChildFile("Opus Loop.webm");
        const auto m4a  = tmp.getChildFile("Aac Loop.m4a");
        const auto ogg  = tmp.getChildFile("Vorbis Loop.ogg");
        const bool gotWebm = ff({ "ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", seed.getFullPathName(), "-c:a", "libopus", "-b:a", "64k", webm.getFullPathName() });
        const bool gotM4a  = ff({ "ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", seed.getFullPathName(), "-c:a", "aac", "-b:a", "96k", m4a.getFullPathName() });
        const bool gotOgg  = ff({ "ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", seed.getFullPathName(), "-c:a", "libvorbis", ogg.getFullPathName() });
        if (gotWebm || gotM4a || gotOgg) {
            setenv("TEXTURIZER_TEXTURE_DIR", tmp.getFullPathName().toRawUTF8(), 1);
            auto p = make();
            unsetenv("TEXTURIZER_TEXTURE_DIR");
            auto names = p->getTextureNames();
            auto check = [&](const juce::String& n, bool present) {
                if (!present) { std::printf("    (skipped %s, encoder missing)\n", n.toRawUTF8()); return; }
                const int i = names.indexOf(n);
                expect(i >= 0, n + " appears in the texture list (have: " + names.joinIntoString(", ") + ")");
                if (i >= 0) {
                    p->apvts.getParameter("texture")->setValueNotifyingHost(p->apvts.getParameter("texture")->convertTo0to1((float) i));
                    p->ensureTextureLoaded(i);
                    auto y = run(*p, sine(200, 0.5, 24000), 512);
                    bool fin = true; for (float v : y) fin &= std::isfinite(v);
                    expect(fin && rms(y, 8000, 24000) > 0.01, n + " decodes and plays (rms " + juce::String(rms(y, 8000, 24000), 4) + ")");
                }
            };
            check("Opus Loop", gotWebm);
            check("Aac Loop", gotM4a);
            check("Vorbis Loop", gotOgg);
        } else std::printf("    (ffmpeg encoders missing, skipped)\n");
    }

    std::printf("[sample rates]\n");
    for (int r : { 44100, 96000 }) {
        auto p = make(r, 256); std::vector<float> x = sine(200, 0.5, (size_t) r, r); auto y = run(*p, x, 256);
        bool fin = true; for (float v : y) fin &= std::isfinite(v);
        expect(fin && rms(y, r / 2, r) > 0.1, juce::String(r) + " Hz renders");
    }

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
