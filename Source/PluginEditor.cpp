#include "PluginEditor.h"
#include "PackPath.h"

using namespace juce;

TexturizerEditor::Content::Content(TexturizerProcessor& p)
    : proc(p), meadow(p), wheel(p),
      volume(p, ids::volume, "Volume", th::lume, PebbleKnob::Normal, 74.f),
      pitch(p, ids::pitch, "Pitch", th::gold, PebbleKnob::Bipolar, 74.f),
      mix(p, ids::mix, "Dry / Wet", th::lume, PebbleKnob::Balance, 96.f),
      stereoWidth(p, ids::texWidth, "Stereo", th::lume, true),
      pad(p, meadow),
      ftype(p, ids::ftype, { "LP", "HP", "BP" }, th::gold),
      resOn(p, ids::resOn, "RES", th::gold),
      bpWidth(p, ids::bpWidth, "Width", th::gold),
      filterEnv(p, ids::filterEnv, "Env>Cut", th::gold, true),
      follow(p, ids::follow, "Follow", th::rose),
      spectral(p, ids::spectral, "Spectral", th::rose),
      attack(p, ids::attack, "Attack", th::rose),
      release(p, ids::release, "Release", th::rose),
      dry(p, ids::dry, "Dry lvl", th::ice),
      output(p, ids::output, "Output", th::ice, true),
      tide(p), browser(p)
{
    for (Component* c : std::initializer_list<Component*> { &meadow, &volume, &pitch, &mix, &stereoWidth, &pad, &ftype, &resOn, &bpWidth, &filterEnv,
                                                            &follow, &spectral, &attack, &release, &dry, &output, &tide, &wheel })
        addAndMakeVisible(c);
    pad.setTooltip("Drag: cutoff (x) and resonance (y). Double-click resets.");
    resOn.setTooltip("Resonant 12 dB SVF (Burier-style) instead of the clean 24 dB Butterworth");
    mix.slider.setTooltip("50 %: dry and texture both at full level. Left: dry only. Right: texture only.");
    stereoWidth.slider.setTooltip("Texture stereo width. Centre 100 % is the original image (bit-transparent). Left: narrow to mono, L=R=(L+R)/2 (REAPER / bx_solo). Right: Vitalizer-style widening of mids and highs; lows stay mono-compatible.");
    wheel.setTooltip("Drag to spin (it keeps turning), scroll or click a specimen. Click the name for the full list.");
    addChildComponent(browser);
    addAndMakeVisible(packPrompt);
    packPrompt.setVisible(false);
}

void TexturizerEditor::Content::resized()
{
    meadow.setBounds(0, 0, getWidth(), 430);
    browser.setBounds(getLocalBounds());
    packPrompt.setBounds(getLocalBounds());
    wheel.setBounds(30, 360, 330, 372);
    rTexture  = { 372.f, 456.f, 352.f, 268.f };
    rFilter   = { 740.f, 456.f, 206.f, 268.f };
    rDynamics = { 958.f, 456.f, 186.f, 268.f };
    // texture block: volume + pitch stacked, the big dry/wet pebble beside them
    volume.setBounds(386, 484, 118, 116);
    pitch.setBounds(386, 604, 118, 116);
    mix.setBounds(516, 478, 200, 188);
    stereoWidth.setBounds(522, 668, 188, 26);
    // filter module
    resOn.setBounds((int) rFilter.getRight() - 66, 466, 56, 22);
    ftype.setBounds((int) rFilter.getX() + 10, 494, (int) rFilter.getWidth() - 20, 26);
    pad.setBounds((int) rFilter.getX() + 10, 526, (int) rFilter.getWidth() - 20, 128);
    bpWidth.setBounds((int) rFilter.getX() + 12, 662, (int) rFilter.getWidth() - 24, 24);
    filterEnv.setBounds((int) rFilter.getX() + 12, 690, (int) rFilter.getWidth() - 24, 24);
    // dynamics module
    const int dx = (int) rDynamics.getX() + 12, dw = (int) rDynamics.getWidth() - 24;
    tide.setBounds(dx, 492, dw, 34);
    follow.setBounds(dx, 532, dw, 24);
    spectral.setBounds(dx, 556, dw, 24);
    attack.setBounds(dx, 580, dw, 24);
    release.setBounds(dx, 604, dw, 24);
    dry.setBounds(dx, 662, dw, 24);
    output.setBounds(dx, 690, dw, 24);
    deck = {};
}

static void moduleTitle(Graphics& g, const String& t, Rectangle<float> r, Colour accent)
{
    g.setColour(accent.withAlpha(0.9f));
    th::glow(g, { r.getX() + 4.f, r.getCentreY() }, 7.f, accent, 0.5f);
    g.fillEllipse(r.getX() + 2.f, r.getCentreY() - 2.f, 4.f, 4.f);
    g.setColour(th::mist.withAlpha(0.85f));
    th::drawSpaced(g, t, r.withTrimmedLeft(14.f), th::fonts::sans(11.f, true), 3.f, Justification::centredLeft);
}

void TexturizerEditor::Content::paint(Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const float scale = jlimit(1.f, 4.f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (deck.isNull() || std::abs((float) deck.getWidth() - W * scale) > 1.f) {
        deck = Image(Image::RGB, (int) std::round(W * scale), (int) std::round(H * scale), false);
        Graphics dg(deck); dg.addTransform(AffineTransform::scale(scale));
        dg.setGradientFill(ColourGradient(Colour(0xff05090b), 0.f, 430.f, Colour(0xff030507), 0.f, H, false));
        dg.fillAll();
        // faint topographic contour lines: the pond's depth map
        Random r(77);
        for (int k = 0; k < 18; ++k) {
            Path p; const float base = 450.f + (float) k * 17.f;
            const float f1 = 0.004f + r.nextFloat() * 0.004f, f2 = 0.011f + r.nextFloat() * 0.01f, p1 = r.nextFloat() * 6.f, p2 = r.nextFloat() * 6.f;
            for (float x = 0.f; x <= W; x += 6.f) {
                const float y = base + 10.f * std::sin(x * f1 + p1) + 4.f * std::sin(x * f2 + p2);
                if (x == 0.f) p.startNewSubPath(x, y); else p.lineTo(x, y);
            }
            dg.setColour(th::lume.withAlpha(0.022f));
            dg.strokePath(p, PathStrokeType(1.f));
        }
        th::panel(dg, rFilter);
        th::panel(dg, rDynamics);
        // texture block: no box, just a soft pool of light behind the pebbles
        th::glow(dg, { rTexture.getCentreX(), rTexture.getCentreY() + 10.f }, 230.f, th::lumeDeep, 0.05f);
    }
    g.drawImage(deck, Rectangle<float>(0.f, 0.f, W, H));
    moduleTitle(g, "TEXTURE", { rTexture.getX() + 14.f, 462.f, 200.f, 16.f }, th::lume);
    g.setColour(th::line); g.fillRect(rTexture.getX() + 120.f, 470.f, rTexture.getWidth() - 134.f, 1.f);
    moduleTitle(g, "FILTER", { rFilter.getX() + 12.f, 468.f, 120.f, 18.f }, th::gold);
    moduleTitle(g, "DYNAMICS", { rDynamics.getX() + 12.f, 468.f, 160.f, 18.f }, th::rose);
    moduleTitle(g, "OUTPUT", { rDynamics.getX() + 12.f, 638.f, 160.f, 18.f }, th::ice);
}

// ------------------------------------------------------------------------------------------------ editor
TexturizerEditor::TexturizerEditor(TexturizerProcessor& p) : AudioProcessorEditor(p), proc(p), content(p)
{
    setLookAndFeel(&lnf);
    content.setLookAndFeel(&lnf);
    addAndMakeVisible(content);
    content.setBounds(0, 0, baseW, baseH);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double) baseW / baseH);
    setResizeLimits(baseW * 3 / 5, baseH * 3 / 5, baseW * 2, baseH * 2);
    setSize(baseW, baseH);
    content.wheel.onNameClicked = [this] { openBrowser(); };
    content.wheel.onFolderClicked = [this] { chooseTextureFolder(); };
    content.packPrompt.onChoose = [this] { chooseTextureFolder(); };
    content.packPrompt.onRetry = [this] { proc.retryTextureFolder(); refreshTextureList(); syncPackPrompt(); };
    content.packPrompt.onDismiss = [this] { content.packPrompt.setVisible(false); };
    refreshTextureList();
    timerCallback();
    startTimerHz(20);
}

void TexturizerEditor::openBrowser()
{
    content.browser.open(infos, { 24.f, 56.f, 560.f, 668.f });
}

TexturizerEditor::~TexturizerEditor()
{
    stopTimer();
    content.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void TexturizerEditor::setRealtime(bool on)
{
    content.meadow.setRealtime(on); content.wheel.setRealtime(on);
    if (on) startTimerHz(20); else stopTimer();
}

void TexturizerEditor::resized()
{
    const double s = (double) getWidth() / baseW;
    content.setTransform(AffineTransform::scale((float) s));
}

void TexturizerEditor::refreshTextureList()
{
    lastGen = proc.getTextureGeneration();
    infos = proc.getTextureInfos();
    content.wheel.setInfos(infos);
    syncPackPrompt();
}

void TexturizerEditor::timerCallback()
{
    if (proc.getTextureGeneration() != lastGen) refreshTextureList();
    const auto prm = proc.readParams();
    // every texture lives in its own biome: the meadow morphs whenever the texture changes
    int b = biomeOverride;
    if (b < 0 && ! infos.empty()) b = infos[(size_t) juce::jlimit(0, (int) infos.size() - 1, (int) std::lround(proc.apvts.getRawParameterValue(ids::texture)->load()))].biome;
    if (b >= 0) { content.meadow.setBiome(b, ! biomeShown); biomeShown = true; }
    content.bpWidth.setActive(prm.filterType == (int) tx::FilterType::BP);
    content.pad.repaint();
    content.tide.repaint();
}

void TexturizerEditor::syncPackPrompt()
{
    const bool miss = proc.isTextureFolderMissing();
    content.packPrompt.setLookedFor(proc.getTextureFolder());
    content.packPrompt.setVisible(miss);
    if (miss) content.packPrompt.toFront(false);
}

void TexturizerEditor::chooseTextureFolder()
{
    fileChooser = std::make_unique<juce::FileChooser>("Choose the texture folder", proc.getTextureFolder(), "*", true);
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [this](const juce::FileChooser& fc) {
            auto dir = fc.getResult();
            if (dir.isDirectory()) { proc.setTextureFolder(dir); refreshTextureList(); }
            syncPackPrompt();
        });
}
