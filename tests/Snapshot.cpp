// Renders the editor headlessly (run under xvfb-run). The processor is fed a drum/pluck loop so every display shows
// real data; the visuals are stepped at a fixed frame rate exactly as the live UI would see them.
//   TexturizerSnapshot <out.png> [scale] [preset: default|res|menu|biomes|newbiomes|spin] [frameDir] [seconds] [fps]
//   menu   : the texture browser (name menu) open over the editor
//   biomes : a contact sheet of every biome's scene (the meadow view only), 3 columns
//   newbiomes : a large sheet of the five v6 biomes only
//   spin   : flings the wheel and reports where it settles (inertia test)
// With frameDir, every frame is written as frameDir/f_00000.png plus the processed audio as frameDir/audio.wav.
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "TestSignals.h"
#include "Biomes.h"

static void setParam(TexturizerProcessor& p, const char* id, float v) { auto* prm = p.apvts.getParameter(id); prm->setValueNotifyingHost(prm->convertTo0to1(v)); }

static bool savePng(const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat png;
    return os.openedOk() && png.writeImageToStream(img, os);
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const char* out = argc > 1 ? argv[1] : "/tmp/texturizer-ui.png";
    const float scale = argc > 2 ? (float) std::atof(argv[2]) : 1.f;
    const juce::String preset = argc > 3 ? argv[3] : "res";
    const juce::String frameDir = argc > 4 ? argv[4] : "";
    const double seconds = argc > 5 ? std::atof(argv[5]) : 8.0;
    const int fps = argc > 6 ? std::atoi(argv[6]) : 30;
    const int sr = 48000, hop = sr / fps;

    TexturizerProcessor proc;
    proc.setPlayConfigDetails(2, 2, sr, hop);
    proc.prepareToPlay(sr, hop);
    auto names = proc.getTextureNames();
    std::printf("textures: %s\n", names.joinIntoString(" | ").toRawUTF8());
    auto pick = [&](const char* name, int fallback) { int i = names.indexOf(name); return i >= 0 ? i : fallback; };
    if (preset != "default") {
        setParam(proc, "volume", -4.f); setParam(proc, "ftype", 0.f); setParam(proc, "cutoff", 5200.f);
        setParam(proc, "resOn", 1.f); setParam(proc, "resAmt", 45.f); setParam(proc, "filterEnv", 30.f);
        setParam(proc, "spectral", 70.f); setParam(proc, "pitch", -2.f); setParam(proc, "mix", 58.f);
        setParam(proc, "texture", (float) pick("Rain on Leaves", 0));
    }
    if (auto* sel = std::getenv("TX_TEXTURE")) setParam(proc, "texture", (float) pick(sel, std::atoi(sel)));
    std::vector<float> L, R; ts::drumsAndPluck(L, R, sr, 8.0);
    std::unique_ptr<TexturizerEditor> ed(new TexturizerEditor(proc));
    ed->setRealtime(false);
    ed->setSize(TexturizerEditor::baseW, TexturizerEditor::baseH);
    proc.ensureTextureLoaded();
    ed->refreshNow();
    juce::AudioBuffer<float> buf(2, hop); juce::MidiBuffer mb;
    const size_t loopN = L.size();
    size_t rd = 0;
    auto feed = [&] {
        for (int k = 0; k < hop; ++k) { buf.setSample(0, k, L[rd % loopN]); buf.setSample(1, k, R[rd % loopN]); ++rd; }
        proc.processBlock(buf, mb);
        ed->advanceVisuals(1.f / (float) fps);
    };

    if (preset == "missing") {
        ed->syncPackPrompt();
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
        const bool ok = savePng(img, juce::File(out));
        std::printf("snapshot %s  %dx%d  %s\n", out, img.getWidth(), img.getHeight(), ok ? "OK" : "FAILED");
        ed = nullptr;
        return ok ? 0 : 1;
    }
    if (preset == "biomes") {
        const int cols = 3, n = biome::Count, rows = (n + cols - 1) / cols, gap = 10;
        auto& m = ed->getMeadow();
        const int tw = juce::roundToInt(m.getWidth() * scale), th_ = juce::roundToInt(m.getHeight() * scale);
        juce::Image sheet(juce::Image::RGB, cols * tw + (cols + 1) * gap, rows * th_ + (rows + 1) * gap, true);
        juce::Graphics g(sheet);
        g.fillAll(juce::Colour(0xff04070a));
        for (int b = 0; b < n; ++b) {
            ed->setBiomeOverride(b);
            m.setBiome(b, true);
            for (int i = 0; i < 2 * fps; ++i) feed();
            auto img = m.createComponentSnapshot(m.getLocalBounds(), true, scale);
            g.drawImageAt(img, gap + (b % cols) * (tw + gap), gap + (b / cols) * (th_ + gap));
            std::printf("biome %d %s\n", b, biome::name(b).toRawUTF8());
        }
        const bool ok = savePng(sheet, juce::File(out));
        std::printf("contact sheet %s  %dx%d  %s\n", out, sheet.getWidth(), sheet.getHeight(), ok ? "OK" : "FAILED");
        ed = nullptr;
        return ok ? 0 : 1;
    }
    if (preset == "newbiomes") {
        const int ids[] = { biome::DayCity, biome::Park, biome::Radio, biome::Tape, biome::Grain };
        const int n = 5, cols = 3, rows = 2, gap = 16;
        auto& m = ed->getMeadow();
        const int tw = juce::roundToInt(m.getWidth() * scale), th_ = juce::roundToInt(m.getHeight() * scale);
        juce::Image sheet(juce::Image::RGB, cols * tw + (cols + 1) * gap, rows * th_ + (rows + 1) * gap, true);
        juce::Graphics g(sheet);
        g.fillAll(juce::Colour(0xff04070a));
        for (int i = 0; i < n; ++i) {
            const int b = ids[i];
            ed->setBiomeOverride(b);
            m.setBiome(b, true);
            for (int k = 0; k < 2 * fps; ++k) feed();
            auto img = m.createComponentSnapshot(m.getLocalBounds(), true, scale);
            g.drawImageAt(img, gap + (i % cols) * (tw + gap), gap + (i / cols) * (th_ + gap));
            std::printf("biome %d %s\n", b, biome::name(b).toRawUTF8());
        }
        const bool ok = savePng(sheet, juce::File(out));
        std::printf("new biomes sheet %s  %dx%d  %s\n", out, sheet.getWidth(), sheet.getHeight(), ok ? "OK" : "FAILED");
        ed = nullptr;
        return ok ? 0 : 1;
    }
    if (preset == "spin") {
        for (int i = 0; i < fps; ++i) feed();
        auto cur = [&] { return (int) std::lround(proc.apvts.getRawParameterValue("texture")->load()); };
        const int n = names.size(), a = cur();
        ed->getWheel().spin(30.f);
        for (int i = 0; i < 6 * fps; ++i) feed();
        const int b = cur();
        ed->getWheel().spin(-30.f);
        for (int i = 0; i < 6 * fps; ++i) feed();
        const int c = cur();
        std::printf("spin: %d textures, start %d -> fling +30 settled at %d (moved %d) -> fling -30 settled at %d\n", n, a, b, ((b - a) % n + n) % n, c);
        ed = nullptr;
        return (b != a && c != b) ? 0 : 1;
    }

    if (frameDir.isEmpty()) {
        const size_t stopAt = (size_t) (5.6 * sr);
        while (rd + (size_t) hop <= stopAt) feed();
        if (std::getenv("TX_PROFILE")) {
            if (std::getenv("TX_MORPH")) { ed->setBiomeOverride((ed->getMeadow().getBiome() + 5) % biome::Count); for (int i = 0; i < fps / 3; ++i) feed(); }
            for (double& d : MeadowView::prof) d = 0;
            auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 10; ++i) ed->getMeadow().createComponentSnapshot(ed->getMeadow().getLocalBounds(), true, scale);
            auto t1 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 10; ++i) ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
            auto t2 = juce::Time::getMillisecondCounterHiRes();
            std::printf("meadow %.1f ms/frame, whole editor %.1f ms/frame\n", (t1 - t0) / 10, (t2 - t1) / 10);
            for (int i = 1; i <= 10; ++i) std::printf("  section %d: %.2f ms\n", i, MeadowView::prof[i] * 1000.0 / 20.0);
        }
        if (preset == "menu") {
            ed->openBrowser();
            if (auto* q = std::getenv("TX_SEARCH")) ed->getBrowser().setSearch(q);
        }
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
        const bool ok = savePng(img, juce::File(out));
        std::printf("snapshot %s  %dx%d  %s\n", out, img.getWidth(), img.getHeight(), ok ? "OK" : "FAILED");
        ed = nullptr;
        return ok ? 0 : 1;
    }

    // frame sequence: 1 s warm-up (not recorded), then `seconds` of frames + the matching processed audio
    juce::File dir(frameDir); dir.createDirectory();
    for (int i = 0; i < fps; ++i) feed();
    rd = 0;
    std::vector<float> outL, outR;
    const int frames = (int) (seconds * fps);
    const int texA = pick("Rain on Leaves", 0), texB = pick("Vinyl Crackle", names.size() > 2 ? 2 : 0), texC = pick("Pink Noise", 1);
    for (int f = 0; f < frames; ++f) {
        const double tsec = (double) f / fps;
        if (preset == "demo") {  // tour of the biomes: clicks, flings of the wheel, filter moves
            struct Ev { double t; const char* name; int mode; };   // mode 0 = click/step, 1 = fling
            static const Ev evs[] = {
                { 3.0, "Wide Desert Wind 48", 0 },       { 5.6, "Soft Arctic Ice 01", 1 },
                { 9.4, "Dense Ocean Surf 69", 0 },       { 12.6, "Wide Pine Forest Birds 56", 0 },
                { 15.0, "Soft Mountain Breath 46", 1 },  { 19.0, "Campfire", 0 },
                { 22.2, "Wide Glass Chime 58", 0 },      { 24.6, "Smooth Swamp Drip 08", 1 },
                { 28.6, "Wide Savanna Dust 33", 0 },     { 31.8, "Smooth Jungle Rain 25", 0 },
                { 34.2, "Close Deep Bubbles 70", 1 } };
            for (auto& e : evs) if (f == (int) (e.t * fps)) {
                const int idx = pick(e.name, 0);
                if (e.mode == 1) ed->getWheel().flingTo(idx, 1.f / (float) fps); else ed->getWheel().goTo(idx);
                proc.ensureTextureLoaded(idx, 20000);
                std::printf("t=%.1f %s -> %s\n", e.t, e.mode ? "fling" : "step", e.name);
            }
            static int lastBiome = -1;
            if (! ed->getWheel().isSpinning() && f % 6 == 0) {   // a fling that rounded off by one: nudge onto the target
                for (int i = (int) (sizeof(evs) / sizeof(evs[0])) - 1; i >= 0; --i)
                    if (tsec >= evs[i].t + 0.2) { const int idx = pick(evs[i].name, 0); if (ed->getWheel().current() != idx) ed->getWheel().goTo(idx); break; }
            }
            if (ed->getMeadow().getBiome() != lastBiome) { lastBiome = ed->getMeadow().getBiome(); std::printf("t=%.2f biome %s (%s)\n", tsec, biome::name(lastBiome).toRawUTF8(), names[(int) std::lround(proc.apvts.getRawParameterValue("texture")->load())].toRawUTF8()); }
            // filter: slow LP sweep, a band-pass passage, a high-pass lift, back to LP
            const int ft = tsec < 16.0 ? 0 : tsec < 22.0 ? 2 : tsec < 27.0 ? 1 : 0;
            setParam(proc, "ftype", (float) ft);
            const double base = ft == 1 ? 260.0 : ft == 2 ? 1400.0 : 5200.0;
            setParam(proc, "cutoff", (float) (base * std::pow(2.0, (ft == 0 ? 1.1 : 1.4) * std::sin(tsec * 0.55))));
            setParam(proc, "resAmt", (float) (40.0 + 25.0 * std::sin(tsec * 0.23)));
        }
        if (preset == "res") {   // a little performance: change textures and sweep the filter so every part of the UI moves
            if (f == (int) (3.0 * fps)) setParam(proc, "texture", (float) texB);
            if (f == (int) (6.0 * fps)) setParam(proc, "texture", (float) texC);
            if (f == (int) (9.0 * fps)) setParam(proc, "texture", (float) texA);
            setParam(proc, "cutoff", (float) (5200.0 * std::pow(2.0, 1.2 * std::sin(tsec * 0.6))));
        }
        feed();
        for (int k = 0; k < hop; ++k) { outL.push_back(buf.getSample(0, k)); outR.push_back(buf.getSample(1, k)); }
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
        savePng(img, dir.getChildFile(juce::String::formatted("f_%05d.png", f)));
        if (f % 30 == 0) std::printf("frame %d/%d\n", f, frames);
    }
    ts::writeWav(dir.getChildFile("audio.wav").getFullPathName().toStdString(), outL, outR, sr);
    std::printf("frames written to %s\n", frameDir.toRawUTF8());
    ed = nullptr;
    return 0;
}
