// Before/after render: texture solo through the engine, from a pack (.gatx). Built twice: with Source/Dsp.cpp (v7)
// and with tests/v6ref/Dsp.cpp + -DTX_V6 (v6 engine, v6 pack decode without load-time normalisation).
//   TexturizerCompare <out.wav> <pack-dir> <sr> <bs> <texture name>...
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include "Gatx.h"
#include "Dsp.h"
#include "TestSignals.h"
using namespace juce;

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
#ifndef TX_V6
    tx::normaliseTexture(*t);
#endif
    t->ready.store(true);
    return t;
}

int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 6) return 2;
    const File packDir(argv[2]);
    const int sr = std::atoi(argv[3]), bs = std::atoi(argv[4]);
    std::vector<float> L, R; ts::drumsAndPluck(L, R, sr);
    std::vector<float> oL, oR;
    for (int a = 5; a < argc; ++a) {
        File pf; for (auto& f : packDir.findChildFiles(File::findFiles, true, String(argv[a]) + ".gatx")) pf = f;
        auto t = loadPack(pf);
        if (!t) { std::printf("missing %s\n", argv[a]); return 1; }
        tx::TextureBank bank; bank.items.push_back(t); bank.hostRate = sr;
        tx::Params p; p.mix = 1.f;                     // plugin defaults, Dry/Wet 100 % = texture solo
        if (const char* v = std::getenv("TX_VOL")) p.volumeDb = (float) std::atof(v);
        if (std::getenv("TX_RES")) p.resOn = true;
        tx::Engine e; e.prepare(sr); e.setBank(&bank); e.setParams(p); e.snapSmoothers();
        std::vector<float> l = L, r = R;
        double pk = 0; size_t over = 0;
        for (size_t i = 0; i < l.size(); i += (size_t) bs) {
            const int n = (int) std::min<size_t>((size_t) bs, l.size() - i);
            float* io[2] = { l.data() + i, r.data() + i };
            e.setParams(p); e.process(io, 2, n);
        }
        for (size_t i = 0; i < l.size(); ++i) for (float x : { l[i], r[i] }) { pk = std::max(pk, (double) std::fabs(x)); if (std::fabs(x) > 1.f) ++over; }
        std::printf("%-20s peak %+6.1f dBFS  samples >0 dBFS %zu\n", argv[a], 20 * std::log10(pk + 1e-12), over);
        oL.insert(oL.end(), l.begin(), l.end()); oR.insert(oR.end(), r.begin(), r.end());
        oL.insert(oL.end(), (size_t) sr / 2, 0.f); oR.insert(oR.end(), (size_t) sr / 2, 0.f);
    }
    ts::writeWav(argv[1], oL, oR, sr);
    return 0;
}
