// Builds a "Glinki Audio Textures Pack" from the source WAVs and pack-catalog.json.
//   TexturizerPack <wav-dir> <catalog.json> <out-dir>
#include <juce_events/juce_events.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Gatx.h"
#include "Dsp.h"

using namespace juce;

static void finalise(tx::Texture& t)
{
    int len = t.length();
    if (len < 64) return;
    const int xf = std::min((int) (0.030 * t.srcRate), len / 4);
    if (len > 4 * xf && xf > 16) {
        const int newLen = len - xf;
        for (int c = 0; c < 2; ++c) {
            float* d = t.ch[c].data();
            for (int i = 0; i < xf; ++i) {
                const float a = (float) i / (float) xf;
                d[i] = d[i] * std::sin(0.5f * (float) tx::kPi * a) + d[newLen + i] * std::cos(0.5f * (float) tx::kPi * a);
            }
            t.ch[c].resize((size_t) newLen);
        }
        len = newLen;
    }
    for (auto& c : t.ch) for (auto& v : c) if (!std::isfinite(v)) v = 0.f;
    for (auto& c : t.ch) { double m = 0; for (float v : c) m += v; m /= (double) c.size(); for (auto& v : c) v -= (float) m; }
    tx::normaliseTexture(t);       // same level the plug-in plays at (analysis = glyphs)
    tx::analyseTexture(t);
    // v7: store with headroom. v6 wrote the RMS-1.0 samples straight into 24-bit FLAC, which hard-clipped
    // 14-36 % of all samples at +-1.0. The plug-in re-applies normaliseTexture() after decoding (scale-invariant).
    tx::scaleToPeak(t, 0.966f);    // -0.3 dBFS
}

static bool toFlac(const tx::Texture& t, MemoryBlock& out)
{
    FlacAudioFormat fmt;
    auto* mos = new MemoryOutputStream(out, false);
    const int bits = 24;
    std::unique_ptr<AudioFormatWriter> w(fmt.createWriterFor(mos, t.srcRate, 2, bits, {}, 0));
    if (w == nullptr) { delete mos; return false; }
    AudioBuffer<float> buf(2, t.length());
    for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, t.ch[c].data(), t.length());
    return w->writeFromAudioSampleBuffer(buf, 0, t.length());
}

static int biomeId(const String& s)
{
    static const char* n[] = { "Meadow","Dunes","Tundra","Coast","Forest","Alpine","Volcanic","Crystal","Swamp","Savanna","Rainforest","Abyss","City","Factory","Signal" };
    for (int i = 0; i < 15; ++i) if (s == n[i]) return i;
    return 0;
}

int main(int argc, char** argv)
{
    if (argc < 4) { std::fprintf(stderr, "usage: TexturizerPack <wav-dir> <catalog.json> <out-dir>\n"); return 2; }
    ScopedJuceInitialiser_GUI init;          // audio formats want a message loop on some platforms
    const File wavDir(argv[1]), catFile(argv[2]), outDir(argv[3]);
    auto cat = JSON::parse(catFile);
    if (!cat.isObject()) { std::fprintf(stderr, "bad catalog\n"); return 1; }
    auto* items = cat.getProperty("items", var()).getArray();
    if (items == nullptr) { std::fprintf(stderr, "no items\n"); return 1; }

    AudioFormatManager fm; fm.registerBasicFormats();
    outDir.createDirectory();
    int ok = 0, fail = 0;
    for (auto& it : *items) {
        auto* o = it.getDynamicObject(); if (o == nullptr) continue;
        const String file = o->getProperty("file").toString();
        const String name = o->getProperty("name").toString();
        const String category = o->getProperty("category").toString();
        const String biome = o->getProperty("biome").toString();
        const File src = wavDir.getChildFile(file);
        std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(src));
        if (rd == nullptr) { std::printf("FAIL read %s\n", file.toRawUTF8()); ++fail; continue; }
        const int len = (int) std::min<int64>(rd->lengthInSamples, (int64) (rd->sampleRate * 90.0));
        AudioBuffer<float> buf(2, len); buf.clear();
        if (!rd->read(&buf, 0, len, 0, true, rd->numChannels > 1)) { std::printf("FAIL data %s\n", file.toRawUTF8()); ++fail; continue; }
        if (rd->numChannels == 1) buf.copyFrom(1, 0, buf, 0, 0, len);
        tx::Texture t; t.name = name.toStdString(); t.group = category.toStdString(); t.srcRate = rd->sampleRate; t.procedural = false;
        for (int c = 0; c < 2; ++c) t.ch[c].assign(buf.getReadPointer(c), buf.getReadPointer(c) + len);
        finalise(t);
        { float pk = 0.f; for (auto& c : t.ch) for (float v : c) pk = std::max(pk, std::fabs(v));
          if (pk >= 1.f) { std::printf("FAIL headroom %s (peak %.3f)\n", name.toRawUTF8(), pk); ++fail; continue; } }
        MemoryBlock flac;
        if (!toFlac(t, flac)) { std::printf("FAIL flac %s\n", name.toRawUTF8()); ++fail; continue; }
        gatx::Meta m; m.name = name; m.category = category; m.biome = biomeId(biome);
        m.srcRate = t.srcRate; m.channels = 2; m.nframes = t.length();
        std::copy(std::begin(t.profile), std::end(t.profile), m.profile);
        m.centroid = t.centroid; m.rough = t.rough;
        const File dest = outDir.getChildFile(category).getChildFile(name + gatx::kExtension);
        String err;
        if (!gatx::writeFile(dest, m, flac.getData(), (size_t) flac.getSize(), &err)) {
            std::printf("FAIL gatx %s (%s)\n", name.toRawUTF8(), err.toRawUTF8()); ++fail; continue;
        }
        ++ok;
        std::printf("ok  %3d  %s / %s  (%d smp, %.1f kB)\n", ok, category.toRawUTF8(), name.toRawUTF8(),
                    t.length(), (double) dest.getSize() / 1024.0);
    }
    outDir.getChildFile("README.txt").replaceWithText(
        "Glinki Audio Textures Pack\n"
        "==========================\n\n"
        "These .gatx files are textures for the Texturizer plug-in. They are not standalone "
        "audio files and will not open in a DAW or a media player.\n\n"
        "Keep this folder next to Texturizer.vst3 (the default name is \"Glinki Audio Textures Pack\"), "
        "or choose its location from the folder button in the plug-in.\n");
    std::printf("\n%d written, %d failed -> %s\n", ok, fail, outDir.getFullPathName().toRawUTF8());
    return fail == 0 && ok > 0 ? 0 : 1;
}
