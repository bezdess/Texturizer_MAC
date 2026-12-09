#include "TextureBrowser.h"
#include "Biomes.h"
#include "TextureLibrary.h"
#include "SpecimenWheel.h"
using namespace juce;

TextureBrowser::TextureBrowser(TexturizerProcessor& p) : proc(p)
{
    setVisible(false);
    setWantsKeyboardFocus(true);
    search.setTextToShowWhenEmpty("search textures, biomes, folders...", th::dim);
    search.setFont(th::fonts::sans(15.f));
    search.setColour(TextEditor::backgroundColourId, Colour(0xff050b0d));
    search.setColour(TextEditor::outlineColourId, th::lume.withAlpha(0.18f));
    search.setColour(TextEditor::focusedOutlineColourId, th::lume.withAlpha(0.6f));
    search.setColour(TextEditor::textColourId, th::mist);
    search.setColour(CaretComponent::caretColourId, th::lume);
    search.setColour(TextEditor::highlightColourId, th::lume.withAlpha(0.25f));
    search.setIndents(12, 7);
    search.addListener(this);
    addAndMakeVisible(search);
    view.setViewedComponent(&list, false);
    view.setScrollBarsShown(true, false);
    view.setScrollBarThickness(6);
    view.getVerticalScrollBar().setColour(ScrollBar::thumbColourId, th::lume.withAlpha(0.35f));
    view.setSingleStepSizes(rowH, rowH);
    addAndMakeVisible(view);
}

TextureBrowser::~TextureBrowser() { search.removeListener(this); }

int TextureBrowser::selectedIndex() const
{
    return (int) std::lround(proc.apvts.getRawParameterValue(ids::texture)->load());
}

void TextureBrowser::open(std::vector<TextureInfo> v, Rectangle<float> p)
{
    infos = std::move(v);
    panel = p;
    search.setText({}, dontSendNotification);
    setVisible(true);
    toFront(true);
    resized();
    rebuild();
    // scroll the current texture into view
    const int sel = selectedIndex();
    int y = 0, headerY = 0;
    for (auto& r : rows) { if (r.header) headerY = y; if (!r.header && r.idx == sel) break; y += r.header ? headerH : rowH; }
    view.setViewPosition(0, y - headerY < view.getHeight() * 2 / 3 ? headerY : jmax(0, y - view.getHeight() / 3));   // show its group header when it fits
    if (isShowing()) search.grabKeyboardFocus();
}

void TextureBrowser::close() { setVisible(false); }

void TextureBrowser::resized()
{
    auto p = panel.toNearestInt();
    search.setBounds(p.getX() + 20, p.getY() + 58, p.getWidth() - 40, 34);
    view.setBounds(p.getX() + 12, p.getY() + 104, p.getWidth() - 20, p.getHeight() - 116);
    tabBiome  = { panel.getRight() - 172.f, panel.getY() + 20.f, 72.f, 22.f };
    tabFolder = { panel.getRight() - 96.f,  panel.getY() + 20.f, 76.f, 22.f };
    list.setSize(view.getMaximumVisibleWidth(), list.getHeight());
}

void TextureBrowser::rebuild()
{
    rows.clear();
    const auto q = search.getText().trim().toLowerCase();
    auto groupOf = [this](const TextureInfo& t) -> String {
        if (!byFolder) return biome::name(t.biome);
        if (t.procedural) return "Built-in";
        return t.group.isNotEmpty() ? t.group : String("Texture folder");
    };
    auto matches = [&](const TextureInfo& t) {
        if (q.isEmpty()) return true;
        return t.name.toLowerCase().contains(q) || String(biome::name(t.biome)).toLowerCase().contains(q)
            || t.group.toLowerCase().contains(q) || t.tag.toLowerCase().contains(q);
    };
    // group order: biome order (or first appearance for folders); texture order inside each group
    std::vector<String> groups; std::vector<int> groupBiome;
    if (!byFolder) for (int b = 0; b < biome::Count; ++b) { groups.push_back(biome::name(b)); groupBiome.push_back(b); }
    else {
        for (int i = 0; i < textureCats::count; ++i) { groups.push_back(textureCats::order[i]); groupBiome.push_back(0); }
        for (auto& t : infos) { const auto gname = groupOf(t); if (std::find(groups.begin(), groups.end(), gname) == groups.end()) { groups.push_back(gname); groupBiome.push_back(t.biome); } }
        for (size_t gi = 0; gi < groups.size(); ++gi)
            for (auto& t : infos) if (groupOf(t) == groups[gi]) { groupBiome[gi] = t.biome; break; }
    }
    for (size_t gi = 0; gi < groups.size(); ++gi) {
        std::vector<int> members;
        for (int i = 0; i < (int) infos.size(); ++i)
            if (groupOf(infos[(size_t) i]) == groups[gi] && matches(infos[(size_t) i])) members.push_back(i);
        if (members.empty()) continue;
        rows.push_back({ -1, true, groups[gi], groupBiome[gi], (int) members.size() });
        for (int i : members) rows.push_back({ i, false, {}, infos[(size_t) i].biome, 0 });
    }
    int h = 0; for (auto& r : rows) h += r.header ? headerH : rowH;
    list.setSize(view.getMaximumVisibleWidth(), jmax(h + 8, 10));
    list.hover = -1;
    list.repaint();
    repaint();
}

void TextureBrowser::pick(int idx)
{
    if (idx < 0) return;
    if (auto* prm = proc.apvts.getParameter(ids::texture)) {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(prm->convertTo0to1((float) idx));
        prm->endChangeGesture();
    }
    close();
}

void TextureBrowser::textEditorReturnKeyPressed(TextEditor&)
{
    for (auto& r : rows) if (!r.header) { pick(r.idx); return; }
}

bool TextureBrowser::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { close(); return true; }
    return false;
}

void TextureBrowser::mouseDown(const MouseEvent& e)
{
    if (tabBiome.contains(e.position))  { if (byFolder)  { byFolder = false; rebuild(); } return; }
    if (tabFolder.contains(e.position)) { if (!byFolder) { byFolder = true;  rebuild(); } return; }
    if (!panel.contains(e.position)) close();
}

void TextureBrowser::paint(Graphics& g)
{
    g.fillAll(Colour(0x99020507));                                    // scrim over the editor
    th::glow(g, panel.getCentre(), panel.getWidth() * 0.8f, Colours::black, 0.6f);
    g.setGradientFill(ColourGradient(Colour(0xf20b1a20), panel.getX(), panel.getY(), Colour(0xf505090b), panel.getX(), panel.getBottom(), false));
    g.fillRoundedRectangle(panel, 18.f);
    g.setColour(th::lume.withAlpha(0.22f)); g.drawRoundedRectangle(panel.reduced(0.5f), 18.f, 1.f);
    g.setColour(th::mist);
    g.setFont(th::fonts::serifItalic(28.f));
    g.drawText("Textures", panel.getX() + 22.f, panel.getY() + 12.f, 160.f, 34.f, Justification::centredLeft);
    int shown = 0; for (auto& r : rows) if (!r.header) ++shown;
    g.setColour(th::dim);
    th::drawSpaced(g, String(shown) + (shown == (int) infos.size() ? "" : " OF " + String((int) infos.size())) + " TEXTURES",
                   { panel.getX() + 130.f, panel.getY() + 20.f, 160.f, 22.f }, th::fonts::sans(10.f, true), 2.f, Justification::centredLeft);
    for (int t = 0; t < 2; ++t) {
        const auto r = t == 0 ? tabBiome : tabFolder;
        const bool on = (t == 1) == byFolder;
        g.setColour(on ? th::lume.withAlpha(0.16f) : Colours::transparentBlack); g.fillRoundedRectangle(r, 11.f);
        g.setColour(th::lume.withAlpha(on ? 0.7f : 0.2f)); g.drawRoundedRectangle(r.reduced(0.5f), 11.f, 1.f);
        g.setColour(on ? th::lume : th::dim);
        th::drawSpaced(g, t == 0 ? "BIOME" : "CATEGORY", r.translated(0.f, 1.f), th::fonts::sans(10.f, true), 2.f);
    }
    if (rows.empty()) {
        g.setColour(th::dim); g.setFont(th::fonts::serifItalic(20.f));
        g.drawText("nothing grows here", view.getBounds().toFloat().withHeight(80.f), Justification::centred);
    }
}

void TextureBrowser::List::paint(Graphics& g)
{
    const auto clip = g.getClipBounds();
    const int sel = owner.selectedIndex();
    const float w = (float) getWidth();
    int y = 0;
    for (size_t i = 0; i < owner.rows.size(); ++i) {
        const auto& r = owner.rows[i];
        const int h = r.header ? headerH : rowH;
        if (y + h >= clip.getY() && y <= clip.getBottom()) {
            const auto L = biome::get(r.biome);
            if (r.header) {
                // biome swatch: sky -> celestial -> flora, the biome in three dots
                const Colour sw[3] = { L.skyHorizon.brighter(0.6f), L.halo.withAlpha(1.f), L.pal[1] };
                for (int k = 0; k < 3; ++k) { g.setColour(sw[k]); g.fillEllipse(12.f + k * 9.f, y + 15.f, 7.f, 7.f); }
                g.setColour(L.halo.withAlpha(1.f).interpolatedWith(th::mist, 0.45f));
                th::drawSpaced(g, r.title.toUpperCase(), { 48.f, (float) y + 8.f, w - 110.f, 20.f }, th::fonts::sans(11.f, true), 2.4f, Justification::centredLeft);
                g.setColour(th::dim);
                g.setFont(th::fonts::mono(10.f));
                g.drawText(String(r.count), Rectangle<float>(w - 60.f, (float) y + 8.f, 44.f, 20.f), Justification::centredRight);
                g.setColour(th::lume.withAlpha(0.08f)); g.fillRect(12.f, (float) y + h - 3.f, w - 28.f, 1.f);
            } else {
                const auto& t = owner.infos[(size_t) r.idx];
                const bool isSel = r.idx == sel, isHover = (int) i == hover;
                if (isSel || isHover) {
                    g.setColour(th::lume.withAlpha(isSel ? 0.14f : 0.06f));
                    g.fillRoundedRectangle(6.f, (float) y + 2.f, w - 18.f, h - 4.f, 8.f);
                }
                if (isSel) { g.setColour(th::lume); g.fillRoundedRectangle(6.f, (float) y + 8.f, 2.5f, h - 16.f, 1.f); }
                specimen::draw(g, { 30.f, y + h * 0.5f }, 9.f, t, 0.f, 1.f, 0.f, 0.f);
                g.setColour(isSel ? Colours::white : th::mist.withAlpha(0.9f));
                g.setFont(th::fonts::serifItalic(19.f));
                g.drawText(t.name, Rectangle<float>(50.f, (float) y, w - 190.f, (float) h), Justification::centredLeft, true);
                g.setColour(th::dim.withAlpha(0.85f));
                const String note = owner.byFolder ? String(biome::name(t.biome)) : (t.procedural ? String("built-in") : t.group);
                g.setFont(th::fonts::sans(10.f));
                g.drawText(note.toLowerCase(), Rectangle<float>(w - 170.f, (float) y, 110.f, (float) h), Justification::centredRight, true);
                g.setFont(th::fonts::mono(11.f));
                g.setColour(isSel ? th::lume : th::faint.brighter(0.6f));
                g.drawText(String(r.idx + 1).paddedLeft('0', 3), Rectangle<float>(w - 56.f, (float) y, 40.f, (float) h), Justification::centredRight);
            }
        }
        y += h;
    }
}

void TextureBrowser::List::mouseMove(const MouseEvent& e)
{
    int y = 0, hit = -1;
    for (size_t i = 0; i < owner.rows.size(); ++i) {
        const int h = owner.rows[i].header ? headerH : rowH;
        if (e.y >= y && e.y < y + h) { hit = owner.rows[i].header ? -1 : (int) i; break; }
        y += h;
    }
    if (hit != hover) { hover = hit; setMouseCursor(hit >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); repaint(); }
}

void TextureBrowser::List::mouseUp(const MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown()) return;
    mouseMove(e);
    if (hover >= 0) owner.pick(owner.rows[(size_t) hover].idx);
}
