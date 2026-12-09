// Distortion diagnostics: pack decode null test, clip counts, and engine stage measurements.
//   TexturizerDiag decode <pack-dir> <wav-dir> [n]
#include <juce_audio_processors/juce_audio_processors.h>
#include "Gatx.h"
#include "Dsp.h"
#include "TextureLibrary.h"
#include "TestSignals.h"
using namespace juce;

static void stats(const char* label, const std::vector<float>& a, const std::vector<float>& b)
{
    double pk = 0, rms = 0; size_t clip = 0, n = a.size() + b.size();
    for (auto* v : { &a, &b }) for (float x : *v) { pk = std::max(pk, (double) std::fabs(x)); rms += (double) x * x; if (std::fabs(x) >= 0.99999f) ++clip; }
    rms = std::sqrt(rms / (double) std::max<size_t>(1, n));
    std::printf("  %-10s peak %7.3f (%+6.1f dBFS)  rms %.3f  crest %5.1f dB  |x|>=1: %zu of %zu (%.2f %%)\n", label, pk, 20 * std::log10(pk + 1e-12), rms,
                20 * std::log10(pk / (rms + 1e-12)), clip, n, 100.0 * (double) clip / (double) n);
}


// ---- engine stage measurements ----------------------------------------------------------------
static tx::TexturePtr loadClean(const File& wav, AudioFormatManager& fm)
{
    std::unique_ptr<AudioFormatReader> sr(fm.createReaderFor(wav));
    if (!sr) return nullptr;
    AudioBuffer<float> sb(2, (int) sr->lengthInSamples); sb.clear();
    sr->read(&sb, 0, (int) sr->lengthInSamples, 0, true, sr->numChannels > 1);
    if (sr->numChannels == 1) sb.copyFrom(1, 0, sb, 0, 0, sb.getNumSamples());
    auto t = std::make_shared<tx::Texture>(); t->srcRate = sr->sampleRate; t->name = wav.getFileNameWithoutExtension().toStdString();
    t->ch[0].assign(sb.getReadPointer(0), sb.getReadPointer(0) + sb.getNumSamples());
    t->ch[1].assign(sb.getReadPointer(1), sb.getReadPointer(1) + sb.getNumSamples());
    TextureLibrary::finalise(*t);
    t->ready.store(true);
    return t;
}
static tx::TexturePtr loadPack(const File& f)
{
    gatx::Meta m; MemoryBlock flac; String err;
    if (!gatx::readFile(f, m, flac, &err)) return nullptr;
    FlacAudioFormat ff;
    std::unique_ptr<AudioFormatReader> rd(ff.createReaderFor(new MemoryInputStream(flac, false), true));
    const int len = (int) rd->lengthInSamples;
    AudioBuffer<float> buf(2, len); rd->read(&buf, 0, len, 0, true, true);
    auto t = std::make_shared<tx::Texture>(); t->srcRate = rd->sampleRate; t->name = m.name.toStdString();
    t->ch[0].assign(buf.getReadPointer(0), buf.getReadPointer(0) + len);
    t->ch[1].assign(buf.getReadPointer(1), buf.getReadPointer(1) + len);
#if 1
    tx::normaliseTexture(*t);
#endif
    t->ready.store(true);
    return t;
}
static tx::TexturePtr constTex(double sr, float v)
{
    auto t = std::make_shared<tx::Texture>(); t->srcRate = sr; t->name = "DC";
    t->ch[0].assign((size_t) sr * 4, v); t->ch[1] = t->ch[0]; t->ready.store(true); return t;
}

struct RunOut { std::vector<float> L, R; };
static RunOut runEngine(const tx::TexturePtr& t, const tx::Params& p, const std::vector<float>& inL, const std::vector<float>& inR, int sr, int bs)
{
    tx::TextureBank bank; bank.items.push_back(t); bank.hostRate = sr;
    tx::Engine e; e.prepare(sr); e.setBank(&bank); e.setParams(p); e.snapSmoothers();
    RunOut o; o.L = inL; o.R = inR;
    for (size_t i = 0; i < inL.size(); i += (size_t) bs) {
        const int n = (int) std::min<size_t>((size_t) bs, inL.size() - i);
        float* io[2] = { o.L.data() + i, o.R.data() + i };
        e.setParams(p);
        e.process(io, 2, n);
    }
    return o;
}
static void level(const char* label, const RunOut& o, size_t from = 0)
{
    double pk = 0, rms = 0; size_t clip = 0, n = 0;
    for (auto* v : { &o.L, &o.R }) for (size_t i = from; i < v->size(); ++i) { const float x = (*v)[i]; pk = std::max(pk, (double) std::fabs(x)); rms += (double) x * x; ++n; if (std::fabs(x) > 1.f) ++clip; }
    rms = std::sqrt(rms / (double) std::max<size_t>(1, n));
    std::printf("    %-34s peak %+6.1f dBFS  rms %+6.1f dBFS  samples >0 dBFS: %zu (%.3f %%)\n", label, 20 * std::log10(pk + 1e-12), 20 * std::log10(rms + 1e-12), clip, 100.0 * clip / std::max<size_t>(1, n));
}
// fraction of gain-signal energy above fcut (audio-rate AM), via a 4th-order Butterworth HP on g(t)
static double amAbove(const std::vector<float>& g, int sr, float fcut, size_t from)
{
    tx::Svf a, b; const float w = tx::warp(fcut, sr); a.setCoefs(w, 1.84776f); b.setCoefs(w, 0.76537f);
    double eh = 0, et = 0;
    for (size_t i = 0; i < g.size(); ++i) { const float h = b.tick(a.tick(g[i]).high).high; if (i >= from) { eh += (double) h * h; et += (double) g[i] * g[i]; } }
    return 10 * std::log10(eh / (et + 1e-30) + 1e-30);
}

static int engineMain(const File& packDir, const File& wavDir)
{
    AudioFormatManager fm; fm.registerBasicFormats();
    const char* names[] = { "Vinyl Crackle 1", "Electric Static 1", "Night Crickets", "Ocean Waves 1", "Electric Hum 1", "Pink Noise" };
    for (int sr : { 48000, 44100 }) {
        std::vector<float> L, R; ts::drumsAndPluck(L, R, sr);
        std::printf("=== %d Hz, test loop in (peak %+.1f dBFS) ===\n", sr, 20 * std::log10(std::max(*std::max_element(L.begin(), L.end()), -*std::min_element(L.begin(), L.end()))));
        // 1. gain signal smoothness: DC texture, filter open, spectral 0, texture solo
        for (int bs : { 64, 512, 37 }) {
            tx::Params p; p.volumeDb = 0.f; p.mix = 1.f; p.spectral = 0.f; p.cutoffHz = 22000.f; p.dryDb = -60.f;
            auto o = runEngine(constTex(sr, 1.f), p, L, R, sr, bs);
            std::printf("  [gain g(t), DC texture, bs %3d] AM energy above 100 Hz: %.1f dB, above 1 kHz: %.1f dB\n", bs, amAbove(o.L, sr, 100.f, sr / 2), amAbove(o.L, sr, 1000.f, sr / 2));
        }
        if (sr != 48000) continue;
        for (auto* nm : names) {
            const File wav = wavDir.getChildFile(String("Glinki Audio Texturizer ") + nm + ".wav");
            auto clean = loadClean(wav, fm);
            File pf; for (auto& f : packDir.findChildFiles(File::findFiles, true, String(nm) + ".gatx")) pf = f;
            auto packed = loadPack(pf);
            if (!clean || !packed) { std::printf("  (missing %s)\n", nm); continue; }
            std::printf("  %s\n", nm);
            tx::Params def;                                   // plugin defaults (mix 50 %, -8 dB, LP 8k, spectral 60 %)
            tx::Params solo; solo.mix = 1.f; solo.volumeDb = 0.f; solo.dryDb = -60.f; solo.spectral = 0.f; solo.cutoffHz = 20000.f;
            tx::Params res = def; res.resOn = true;            // Resonance on, default 30 %
            tx::Params soloRes = solo; soloRes.resOn = true; soloRes.cutoffHz = 3000.f; soloRes.resAmount = 0.5f;
            level("v6 pack, defaults", runEngine(packed, def, L, R, sr, 512));
            level("clean,   defaults", runEngine(clean, def, L, R, sr, 512));
            level("v6 pack, texture solo 0 dB", runEngine(packed, solo, L, R, sr, 512));
            level("clean,   texture solo 0 dB", runEngine(clean, solo, L, R, sr, 512));
            level("clean,   RES on (default 30 %)", runEngine(clean, res, L, R, sr, 512));
            // tanh ceiling check: RES solo, compare with a linearised copy (huge ceiling) via the internal path
            auto a = runEngine(clean, soloRes, L, R, sr, 512);
            level("clean,   RES 50 % solo LP 3k", a);
        }
    }
    return 0;
}

int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 4) return 2;
    if (String(argv[1]) == "engine") return engineMain(File(argv[2]), File(argv[3]));
    const File packDir(argv[2]), wavDir(argv[3]);
    const int nMax = argc > 4 ? std::atoi(argv[4]) : 8;
    AudioFormatManager fm; fm.registerBasicFormats();
    int done = 0; double worstNull = -1000;
    for (auto& f : packDir.findChildFiles(File::findFiles, true, "*.gatx")) {
        if (done >= nMax) break;
        gatx::Meta m; MemoryBlock flac; String err;
        if (!gatx::readFile(f, m, flac, &err)) { std::printf("%s: %s\n", f.getFileName().toRawUTF8(), err.toRawUTF8()); continue; }
        tx::Texture dec;
        FlacAudioFormat ff;
        std::unique_ptr<AudioFormatReader> rd(ff.createReaderFor(new MemoryInputStream(flac, false), true));
        const int len = (int) rd->lengthInSamples;
        AudioBuffer<float> buf(2, len); rd->read(&buf, 0, len, 0, true, true);
        dec.ch[0].assign(buf.getReadPointer(0), buf.getReadPointer(0) + len);
        dec.ch[1].assign(buf.getReadPointer(1), buf.getReadPointer(1) + len);
        // reference: the source WAV through the same finalise() in float (no integer stage)
        const File src = wavDir.getChildFile("Glinki Audio Texturizer " + m.name + ".wav");
        std::unique_ptr<AudioFormatReader> sr(fm.createReaderFor(src));
        if (!sr) { std::printf("%s: no source\n", m.name.toRawUTF8()); continue; }
        AudioBuffer<float> sb(2, (int) sr->lengthInSamples); sb.clear();
        sr->read(&sb, 0, (int) sr->lengthInSamples, 0, true, sr->numChannels > 1);
        if (sr->numChannels == 1) sb.copyFrom(1, 0, sb, 0, 0, sb.getNumSamples());
        tx::Texture srcRaw; srcRaw.srcRate = sr->sampleRate;
        srcRaw.ch[0].assign(sb.getReadPointer(0), sb.getReadPointer(0) + sb.getNumSamples());
        srcRaw.ch[1].assign(sb.getReadPointer(1), sb.getReadPointer(1) + sb.getNumSamples());
        std::printf("%s  (%d bit src, %d ch, %.0f Hz, rd bits %d)\n", m.name.toRawUTF8(), (int) sr->bitsPerSample, (int) sr->numChannels, sr->sampleRate, (int) rd->bitsPerSample);
        stats("source", srcRaw.ch[0], srcRaw.ch[1]);
        tx::Texture ref; ref.srcRate = srcRaw.srcRate; ref.ch[0] = srcRaw.ch[0]; ref.ch[1] = srcRaw.ch[1];
        TextureLibrary::finalise(ref);
        stats("float ref", ref.ch[0], ref.ch[1]);
        stats("pack raw", dec.ch[0], dec.ch[1]);
        tx::normaliseTexture(dec);
        stats("pack play", dec.ch[0], dec.ch[1]);
        // null test pack vs float ref
        const size_t n = std::min(ref.ch[0].size(), dec.ch[0].size());
        double e = 0, r = 0;
        for (int c = 0; c < 2; ++c) for (size_t i = 0; i < n; ++i) { const double d = (double) dec.ch[c][i] - ref.ch[c][i]; e += d * d; r += (double) ref.ch[c][i] * ref.ch[c][i]; }
        const double nul = 10 * std::log10(e / (r + 1e-30) + 1e-30);
        std::printf("  null pack vs float ref: %.1f dB   (len ref %zu dec %zu)\n", nul, ref.ch[0].size(), dec.ch[0].size());
        worstNull = std::max(worstNull, nul);
        ++done;
    }
    std::printf("SUMMARY %d files, worst null %.1f dB\n", done, worstNull);
    return 0;
}
