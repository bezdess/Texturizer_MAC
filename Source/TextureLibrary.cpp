#include "TextureLibrary.h"
#include "Gatx.h"
#include "PackPath.h"
#include "FfmpegDecode.h"
#include "Biomes.h"
using namespace juce;

int textureCats::indexOf(const String& name)
{
    for (int i = 0; i < count; ++i) if (name == order[i]) return i;
    return -1;
}

TextureLibrary::TextureLibrary()
{
    formats.registerBasicFormats();
#if JUCE_WINDOWS
    formats.registerFormat(new WindowsMediaAudioFormat(), false);
#endif
    loader = std::thread([this] { loaderLoop(); });
}

TextureLibrary::~TextureLibrary()
{
    { std::lock_guard<std::mutex> lk(qmu); stop.store(true); cv.notify_all(); }
    if (loader.joinable()) loader.join();
}

void TextureLibrary::finalise(tx::Texture& t)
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
    if (t.ch[1].size() != (size_t) len) {           // mono: decorrelate L/R by a 37% rotation so width has something to work with
        t.ch[1].resize((size_t) len);
        const int off = (int) (len * 0.37);
        for (int i = 0; i < len; ++i) t.ch[1][(size_t) i] = t.ch[0][(size_t) ((i + off) % len)];
    }
    for (auto& c : t.ch) for (auto& v : c) if (!std::isfinite(v)) v = 0.f;
    for (auto& c : t.ch) { double m = 0; for (float v : c) m += v; m /= (double) c.size(); for (auto& v : c) v -= (float) m; }
    tx::normaliseTexture(t);
    tx::analyseTexture(t);
}

void TextureLibrary::loaderLoop()
{
    for (;;) {
        tx::TexturePtr job;
        {
            std::unique_lock<std::mutex> lk(qmu);
            cv.wait(lk, [&] { return stop.load() || !queue.empty(); });
            if (stop.load() && queue.empty()) return;
            if (queue.empty()) continue;
            job = std::move(queue.front()); queue.erase(queue.begin());
        }
        if (job) loadOne(job);
    }
}

void TextureLibrary::requestLoad(const tx::TexturePtr& t)
{
    if (t == nullptr || t->isReady() || t->path.empty()) return;
    std::lock_guard<std::mutex> lk(qmu);
    if (std::find(queue.begin(), queue.end(), t) == queue.end()) { queue.push_back(t); cv.notify_one(); }
}

bool TextureLibrary::waitLoaded(const tx::TexturePtr& t, int timeoutMs)
{
    if (t == nullptr) return false;
    if (t->isReady()) return true;
    requestLoad(t);
    const auto deadline = Time::getMillisecondCounter() + (uint32) jmax(1, timeoutMs);
    while (!t->isReady() && Time::getMillisecondCounter() < deadline) Thread::sleep(5);
    return t->isReady();
}

bool TextureLibrary::decodeGatxAudio(const MemoryBlock& flac, tx::Texture& t)
{
    FlacAudioFormat fmt;
    auto* mis = new MemoryInputStream(flac, false);
    std::unique_ptr<AudioFormatReader> rd(fmt.createReaderFor(mis, true));
    if (rd == nullptr || rd->lengthInSamples < 8) return false;
    const int len = (int) rd->lengthInSamples;
    AudioBuffer<float> buf(2, len); buf.clear();
    if (!rd->read(&buf, 0, len, 0, true, rd->numChannels > 1)) return false;
    t.srcRate = rd->sampleRate;
    t.ch[0].assign(buf.getReadPointer(0), buf.getReadPointer(0) + len);
    t.ch[1].assign(buf.getReadPointer(rd->numChannels > 1 ? 1 : 0), buf.getReadPointer(rd->numChannels > 1 ? 1 : 0) + len);
    tx::normaliseTexture(t);   // pack audio is stored with headroom (peak -0.3 dBFS); the playback level is set here in float
    return true;
}

bool TextureLibrary::decodeFile(const File& f, AudioBuffer<float>& buf, double& sr, String* err)
{
    const auto ext = f.getFileExtension().toLowerCase();
    if (ext == ".gatx") return false;          // handled separately
    std::unique_ptr<AudioFormatReader> rd(formats.createReaderFor(f));
    if (rd != nullptr && rd->lengthInSamples >= 64 && rd->sampleRate >= 1000.0) {
        const int maxLen = (int) std::min<int64>(rd->lengthInSamples, (int64) (rd->sampleRate * 90.0));
        const int nch = (int) std::min<unsigned>(rd->numChannels, 2u);
        buf.setSize(2, maxLen); buf.clear();
        if (!rd->read(&buf, 0, maxLen, 0, true, nch > 1)) return false;
        if (nch == 1) buf.copyFrom(1, 0, buf, 0, 0, maxLen);
        sr = rd->sampleRate;
        return true;
    }
    return ffmpegx::decode(f, buf, sr, err);
}

bool TextureLibrary::loadOne(const tx::TexturePtr& t)
{
    if (t == nullptr || t->isReady()) return true;
    const File f(t->path);
    if (!f.existsAsFile()) return false;
    if (t->fromPack || f.hasFileExtension(gatx::kExtension + 1)) {     // kExtension is ".gatx"
        gatx::Meta m; MemoryBlock flac; String err;
        if (!gatx::readFile(f, m, flac, &err) || !decodeGatxAudio(flac, *t)) return false;
        t->ready.store(true, std::memory_order_release);
        return true;
    }
    AudioBuffer<float> buf; double sr = 48000.0; String err;
    if (!decodeFile(f, buf, sr, &err) || buf.getNumSamples() < 64) return false;
    t->srcRate = sr;
    const int len = buf.getNumSamples();
    t->ch[0].assign(buf.getReadPointer(0), buf.getReadPointer(0) + len);
    t->ch[1].assign(buf.getReadPointer(1), buf.getReadPointer(1) + len);
    finalise(*t);
    t->ready.store(true, std::memory_order_release);
    return true;
}

static String stripPrefix(String nm)
{
    const char* pfx = "Glinki Audio Texturizer ";
    if (nm.startsWith(pfx)) nm = nm.substring((int) strlen(pfx));
    return nm.trim();
}

static bool isTextureFile(const File& f)
{
    static const char* exts[] = { ".gatx", ".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3", ".mp2",
        ".aac", ".m4a", ".mp4", ".wma", ".alac", ".caf", ".webm", ".opus", ".oga", ".mka", ".mkv",
        ".mov", ".ac3", ".aifc", ".w64", ".rf64", ".amb", ".au", ".snd", ".voc", ".wv", ".ape" };
    const auto e = f.getFileExtension().toLowerCase();
    for (auto* x : exts) if (e == x) return true;
    return false;
}

std::shared_ptr<tx::TextureBank> TextureLibrary::scan(double hostRate)
{
    missing = false;
    folder = packpath::resolve(&missing);
    // test hook: force the missing-folder path even if a pack/settings path exists
    if (auto* e = std::getenv("TX_FORCE_MISSING"); e != nullptr && String(e) == "1") {
        missing = true;
        folder = File();
    }

    struct Item { File f; String group; bool pack = false; };
    std::vector<Item> items;
    if (!missing && folder.isDirectory()) {
        Array<File> found;
        folder.findChildFiles(found, File::findFiles, true, "*");
        std::sort(found.begin(), found.end(), [&](const File& a, const File& b) {
            return a.getRelativePathFrom(folder).compareNatural(b.getRelativePathFrom(folder)) < 0;
        });
        StringArray seen;
        for (auto& f : found) {
            if (!isTextureFile(f) || seen.contains(f.getFullPathName())) continue;
            seen.add(f.getFullPathName());
            const String rel = f.getRelativePathFrom(folder).replaceCharacter('\\', '/');
            const String group = rel.containsChar('/') ? rel.upToFirstOccurrenceOf("/", false, false) : String();
            items.push_back({ f, group, f.hasFileExtension("gatx") });
        }
        // pack files: keep the catalog category order, then natural name
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
            const int ia = textureCats::indexOf(a.group), ib = textureCats::indexOf(b.group);
            if (ia >= 0 || ib >= 0) {
                if (ia != ib) return (ia < 0 ? 1000 : ia) < (ib < 0 ? 1000 : ib);
            } else if (a.group != b.group) return a.group.compareNatural(b.group) < 0;
            return a.f.getFileNameWithoutExtension().compareNatural(b.f.getFileNameWithoutExtension()) < 0;
        });
    }

    auto bank = std::make_shared<tx::TextureBank>();
    bank->hostRate = hostRate;
    constexpr size_t kMax = 4096;
    for (auto& it : items) {
        if (bank->items.size() >= kMax) break;
        auto t = std::make_shared<tx::Texture>();
        t->path = it.f.getFullPathName().toStdString();
        t->fromPack = it.pack;
        t->group = it.group.toStdString();
        t->procedural = false;
        t->srcRate = hostRate;
        if (it.pack) {
            gatx::Meta m;
            if (!gatx::readMeta(it.f, m, nullptr)) continue;
            t->name = m.name.toStdString();
            t->group = m.category.toStdString();
            t->biomeHint = m.biome;
            if (const int cat = biome::fromCategory(m.category); cat >= 0) t->biomeHint = cat;
            t->srcRate = m.srcRate;
            std::copy(std::begin(m.profile), std::end(m.profile), t->profile);
            t->centroid = m.centroid; t->rough = m.rough;
        } else {
            String nm = stripPrefix(it.f.getFileNameWithoutExtension().trim());
            if (nm.endsWithChar(']') && nm.containsChar('[')) {
                const int o = nm.lastIndexOfChar('[');
                t->tag = nm.substring(o + 1, nm.length() - 1).trim().toStdString();
                nm = nm.substring(0, o).trim();
            }
            t->name = nm.toStdString();
        }
        bank->items.push_back(t);
    }

    if (bank->items.empty()) {
        // no files, or the folder is missing: one procedural white noise so the plugin still makes sound
        auto w = tx::makeWhiteNoise(hostRate);
        w->group = "Noise";
        w->biomeHint = (int) biome::Tundra;
        bank->items.push_back(w);
    }
    return bank;
}
