#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Biomes.h"
#include "PackPath.h"

using namespace juce;

namespace {
class ResonanceParameter final : public AudioParameterInt {
public:
    explicit ResonanceParameter(const ParameterID& id)
        : AudioParameterInt(id, "Resonance", 0, 1, 0, AudioParameterIntAttributes()
            .withStringFromValueFunction([](int value, int) { return value != 0 ? TRANS("On") : TRANS("Off"); })
            .withValueFromStringFunction([](const String& text) {
                const auto value = text.toLowerCase();
                if (value == TRANS("on") || value == TRANS("yes") || value == TRANS("true")) return 1;
                if (value == TRANS("off") || value == TRANS("no") || value == TRANS("false")) return 0;
                return value.getIntValue() != 0 ? 1 : 0;
            }))
    {
    }

    bool isBoolean() const override { return true; }
};
}

static String dbText(float v, int dec = 1) { return v <= -59.9f ? String("-inf dB") : String(v, dec) + " dB"; }

AudioProcessorValueTreeState::ParameterLayout TexturizerProcessor::createLayout(TexturizerProcessor* self)
{
    using P = AudioParameterFloat; using A = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    const int ver = 1;

    v.push_back(std::make_unique<AudioParameterInt>(ParameterID { ids::texture, 5 }, "Texture", 0, 4095, 0,
        AudioParameterIntAttributes()
            .withStringFromValueFunction([self](int i, int) { auto n = self->getTextureNames(); return i >= 0 && i < n.size() ? n[i] : String("-"); })
            .withValueFromStringFunction([self](const String& s) { auto n = self->getTextureNames(); int i = n.indexOf(s); return i >= 0 ? i : s.getIntValue(); })));
    v.push_back(std::make_unique<P>(ParameterID { ids::volume, ver }, "Texture Volume", NormalisableRange<float>(-60.f, 12.f, 0.01f, 1.4f), 6.f,
        A().withStringFromValueFunction([](float x, int) { return dbText(x); }).withValueFromStringFunction([](const String& s) { return s.containsIgnoreCase("inf") ? -60.f : s.getFloatValue(); })));
    v.push_back(std::make_unique<P>(ParameterID { ids::pitch, ver }, "Texture Pitch", NormalisableRange<float>(-24.f, 24.f, 0.01f), 0.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 2) + " st"; })));
    v.push_back(std::make_unique<AudioParameterChoice>(ParameterID { ids::ftype, ver }, "Filter Type", StringArray { "LP", "HP", "BP" }, 0));
    v.push_back(std::make_unique<P>(ParameterID { ids::cutoff, ver }, "Cutoff", NormalisableRange<float>(20.f, 20000.f, 0.f, 0.25f), 8000.f,
        A().withStringFromValueFunction([](float x, int) { return x >= 1000.f ? String(x * 0.001f, 2) + " kHz" : String(x, 1) + " Hz"; })
           .withValueFromStringFunction([](const String& s) { float f = s.getFloatValue(); return s.containsIgnoreCase("k") ? f * 1000.f : f; })));
    v.push_back(std::make_unique<ResonanceParameter>(ParameterID { ids::resOn, ver }));
    v.push_back(std::make_unique<P>(ParameterID { ids::resAmt, ver }, "Resonance Amount", NormalisableRange<float>(0.f, 100.f, 0.1f), 30.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 0) + " %"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::bpWidth, ver }, "BP Width", NormalisableRange<float>(0.5f, 6.f, 0.01f), 2.5f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 1) + " oct"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::filterEnv, ver }, "Filter Env", NormalisableRange<float>(-100.f, 100.f, 0.1f), 0.f,
        A().withStringFromValueFunction([](float x, int) { return (x > 0 ? "+" : "") + String(x, 0) + " %"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::follow, ver }, "Follow", NormalisableRange<float>(0.f, 100.f, 0.1f), 100.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 0) + " %"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::spectral, ver }, "Spectral", NormalisableRange<float>(0.f, 100.f, 0.1f), 60.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 0) + " %"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::attack, ver }, "Attack", NormalisableRange<float>(0.1f, 100.f, 0.01f, 0.4f), 1.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, x < 10.f ? 2 : 1) + " ms"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::release, ver }, "Release", NormalisableRange<float>(5.f, 1500.f, 0.1f, 0.4f), 120.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 0) + " ms"; })));
    v.push_back(std::make_unique<P>(ParameterID { ids::dry, ver }, "Dry Level", NormalisableRange<float>(-60.f, 6.f, 0.01f, 1.8f), 0.f,
        A().withStringFromValueFunction([](float x, int) { return dbText(x); }).withValueFromStringFunction([](const String& s) { return s.containsIgnoreCase("inf") ? -60.f : s.getFloatValue(); })));
    v.push_back(std::make_unique<P>(ParameterID { ids::output, ver }, "Output", NormalisableRange<float>(-24.f, 12.f, 0.01f), 0.f,
        A().withStringFromValueFunction([](float x, int) { return dbText(x); })));
    // v2: dry/wet balance. 50 % = dry and texture both at full level (the v1 sound), 0 % = dry only, 100 % = texture only.
    v.push_back(std::make_unique<P>(ParameterID { ids::mix, 2 }, "Mix", NormalisableRange<float>(0.f, 100.f, 0.1f), 50.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 0) + " %"; })));
    // v5: texture stereo width. 100 % is bit-transparent (centre of the slider). Old sessions load at 100 %.
    v.push_back(std::make_unique<P>(ParameterID { ids::texWidth, 1 }, "Stereo Width", NormalisableRange<float>(0.f, 200.f, 0.1f), 100.f,
        A().withStringFromValueFunction([](float x, int) { return String(x, 0) + " %"; })));
    return { v.begin(), v.end() };
}

TexturizerProcessor::TexturizerProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true).withOutput("Output", AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout(this))
{
    rescanTextures();
}

TexturizerProcessor::~TexturizerProcessor() {}

bool TexturizerProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
}

void TexturizerProcessor::rescanTextures()
{
    auto bank = library.scan(hostRate);
    {
        std::lock_guard<std::mutex> lk(bankMutex);
        banks.push_back(bank);
        bankPtr.store(bank.get(), std::memory_order_release);
    }
    // keep the selected texture by name if the list order changed
    if (pendingTextureName.isNotEmpty()) {
        auto names = getTextureNames();
        const int idx = names.indexOf(pendingTextureName);
        if (idx >= 0)
            if (auto* p = apvts.getParameter(ids::texture)) p->setValueNotifyingHost(p->convertTo0to1((float) idx));
    }
    ++textureGen;
    ensureTextureLoaded((int) *apvts.getRawParameterValue(ids::texture), 30000);
}

StringArray TexturizerProcessor::getTextureNames() const
{
    StringArray n;
    if (auto* b = bankPtr.load(std::memory_order_acquire))
        for (auto& t : b->items) n.add(String(t->name));
    return n;
}

std::vector<TextureInfo> TexturizerProcessor::getTextureInfos() const
{
    std::vector<TextureInfo> out;
    if (auto* b = bankPtr.load(std::memory_order_acquire))
        for (auto& t : b->items) {
            TextureInfo i; i.name = String(t->name);
            std::copy(std::begin(t->profile), std::end(t->profile), i.profile);
            i.centroid = t->centroid; i.rough = t->rough; i.procedural = t->procedural;
            i.group = String(t->group); i.tag = String(t->tag);
            if (const int cat = biome::fromCategory(i.group); cat >= 0) i.biome = cat;
            else i.biome = t->biomeHint >= 0 ? t->biomeHint : biome::resolve(i.name, i.tag, i.group, i.procedural);
            out.push_back(i);
        }
    return out;
}

File TexturizerProcessor::getUserTextureFolder() const { return library.currentFolder(); }
bool TexturizerProcessor::isTextureFolderMissing() const { return library.folderMissing(); }
void TexturizerProcessor::setTextureFolder(const File& dir)
{
    packpath::saveFolder(dir);
    pendingTextureName = [&] { auto n = getTextureNames(); int i = (int) *apvts.getRawParameterValue(ids::texture); return i >= 0 && i < n.size() ? n[i] : pendingTextureName; }();
    rescanTextures();
}
void TexturizerProcessor::retryTextureFolder()
{
    pendingTextureName = [&] { auto n = getTextureNames(); int i = (int) *apvts.getRawParameterValue(ids::texture); return i >= 0 && i < n.size() ? n[i] : pendingTextureName; }();
    rescanTextures();
}
void TexturizerProcessor::ensureTextureLoaded(int index, int timeoutMs)
{
    auto* b = bankPtr.load(std::memory_order_acquire);
    if (b == nullptr || b->items.empty()) return;
    if (index < 0) index = (int) *apvts.getRawParameterValue(ids::texture);
    index = jlimit(0, b->size() - 1, index);
    library.waitLoaded(b->items[(size_t) index], timeoutMs);
    // also nudge the neighbours so a flick of the wheel is ready
    for (int d : { -1, 1, -2, 2 }) {
        const int j = (index + d + b->size()) % b->size();
        library.requestLoad(b->items[(size_t) j]);
    }
}

void TexturizerProcessor::prepareToPlay(double sr, int)
{
    if (std::abs(sr - hostRate) > 0.5 || bankPtr.load() == nullptr) {
        hostRate = sr;
        const String keep = [&] { auto n = getTextureNames(); int i = (int) *apvts.getRawParameterValue(ids::texture); return i >= 0 && i < n.size() ? n[i] : String(); }();
        if (keep.isNotEmpty()) pendingTextureName = keep;
        rescanTextures();
    }
    engine.prepare(sr);
    engine.setBank(bankPtr.load());
    engine.setParams(readParams());
    engine.snapSmoothers();
    setLatencySamples(0);   // no look-ahead anywhere in the chain
}

tx::Params TexturizerProcessor::readParams() const
{
    auto g = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    tx::Params p;
    p.texture = (int) g(ids::texture);
    p.volumeDb = g(ids::volume);
    p.pitchSemi = g(ids::pitch);
    p.filterType = (int) g(ids::ftype);
    p.cutoffHz = g(ids::cutoff);
    p.resOn = g(ids::resOn) > 0.5f;
    p.resAmount = g(ids::resAmt) * 0.01f;
    p.bpWidthOct = g(ids::bpWidth);
    p.filterEnv = g(ids::filterEnv) * 0.01f;
    p.follow = g(ids::follow) * 0.01f;
    p.spectral = g(ids::spectral) * 0.01f;
    p.attackMs = g(ids::attack);
    p.releaseMs = g(ids::release);
    p.dryDb = g(ids::dry);
    p.outDb = g(ids::output);
    p.mix = g(ids::mix) * 0.01f;
    p.texWidth = g(ids::texWidth) * 0.01f;
    return p;
}

void TexturizerProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nch = std::min(buffer.getNumChannels(), (int) tx::kMaxCh);
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);
    if (auto* b = bankPtr.load(std::memory_order_acquire)) {
        const int idx = jlimit(0, b->size() - 1, (int) *apvts.getRawParameterValue(ids::texture));
        library.requestLoad(b->items[(size_t) idx]);
        engine.setBank(b);
    }
    engine.setParams(readParams());
    engine.process(buffer.getArrayOfWritePointers(), nch, n, &vis);
}

AudioProcessorEditor* TexturizerProcessor::createEditor() { return new TexturizerEditor(*this); }

void TexturizerProcessor::getStateInformation(MemoryBlock& dest)
{
    auto state = apvts.copyState();
    auto names = getTextureNames();
    const int i = (int) *apvts.getRawParameterValue(ids::texture);
    state.setProperty("textureName", i >= 0 && i < names.size() ? names[i] : String(), nullptr);
    if (auto f = library.currentFolder(); f.getFullPathName().isNotEmpty())
        state.setProperty("textureFolder", f.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void TexturizerProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) {
            auto tree = ValueTree::fromXml(*xml);
            apvts.replaceState(tree);
            const String folder = tree.getProperty("textureFolder").toString();
            if (folder.isNotEmpty()) {
                const File dir(folder);
                if (dir.isDirectory()) packpath::saveFolder(dir);
            }
            const String name = tree.getProperty("textureName").toString();
            pendingTextureName = name;
            rescanTextures();
            if (name.isNotEmpty()) {
                const int idx = getTextureNames().indexOf(name);
                if (idx >= 0)
                    if (auto* p = apvts.getParameter(ids::texture)) p->setValueNotifyingHost(p->convertTo0to1((float) idx));
            }
        }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TexturizerProcessor(); }
