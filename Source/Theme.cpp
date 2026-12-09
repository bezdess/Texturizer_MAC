#include "Theme.h"
#include "BinaryData.h"

using namespace juce;

namespace th {

Colour spectrumColour(float p)
{
    p = jlimit(0.f, 1.f, p);
    static const Colour stops[] = { ember, gold, lume, ice, violet };
    const float x = p * 4.f; const int i = jmin(3, (int) x);
    return stops[i].interpolatedWith(stops[i + 1], x - (float) i);
}

namespace fonts {
static Typeface::Ptr tf(const char* data, int size) { return Typeface::createSystemTypefaceFor(data, (size_t) size); }
static Typeface::Ptr& get(int which)
{
    static Typeface::Ptr t[6];
    if (t[0] == nullptr) {
        t[0] = tf(BinaryData::CormorantGaramondSemiBold_ttf, BinaryData::CormorantGaramondSemiBold_ttfSize);
        t[1] = tf(BinaryData::CormorantGaramondMediumItalic_ttf, BinaryData::CormorantGaramondMediumItalic_ttfSize);
        t[2] = tf(BinaryData::JosefinSansRegular_ttf, BinaryData::JosefinSansRegular_ttfSize);
        t[3] = tf(BinaryData::JosefinSansSemiBold_ttf, BinaryData::JosefinSansSemiBold_ttfSize);
        t[4] = tf(BinaryData::DMMonoRegular_ttf, BinaryData::DMMonoRegular_ttfSize);
        t[5] = tf(BinaryData::DMMonoMedium_ttf, BinaryData::DMMonoMedium_ttfSize);
    }
    return t[which];
}
static Font make(int which, float h) { return Font(FontOptions(get(which)).withHeight(h)); }
Font serif(float h) { return make(0, h); }
Font serifItalic(float h) { return make(1, h); }
Font sans(float h, bool bold) { return make(bold ? 3 : 2, h); }
Font mono(float h, bool medium) { return make(medium ? 5 : 4, h); }
}

float spacedWidth(const String& s, const Font& f, float tracking)
{
    GlyphArrangement ga; ga.addLineOfText(f, s, 0.f, 0.f);
    const int n = ga.getNumGlyphs();
    return n == 0 ? 0.f : ga.getBoundingBox(0, n, true).getRight() + tracking * (float) (n - 1);
}

void drawSpaced(Graphics& g, const String& s, Rectangle<float> a, const Font& f, float tracking, Justification j)
{
    GlyphArrangement ga; ga.addLineOfText(f, s, 0.f, 0.f);
    const int n = ga.getNumGlyphs();
    if (n == 0) return;
    for (int i = 1; i < n; ++i) ga.moveRangeOfGlyphs(i, 1, tracking * (float) i, 0.f);
    const float w = ga.getBoundingBox(0, n, true).getRight();
    float x = a.getX();
    if (j.testFlags(Justification::horizontallyCentred)) x = a.getCentreX() - w * 0.5f;
    else if (j.testFlags(Justification::right)) x = a.getRight() - w;
    const float y = a.getCentreY() + (f.getAscent() - f.getDescent()) * 0.5f;
    ga.moveRangeOfGlyphs(0, n, x, y);
    ga.draw(g);
}

void glow(Graphics& g, Point<float> c, float r, Colour col, float alpha)
{
    if (alpha <= 0.003f || r <= 0.2f) return;
    ColourGradient gr(col.withAlpha(jmin(1.f, alpha)), c, col.withAlpha(0.f), c.translated(r, 0.f), true);
    gr.addColour(0.35, col.withAlpha(jmin(1.f, alpha) * 0.35f));
    g.setGradientFill(gr);
    g.fillEllipse(c.x - r, c.y - r, 2.f * r, 2.f * r);
}

void panel(Graphics& g, Rectangle<float> r, float corner)
{
    g.setGradientFill(ColourGradient(Colour(0x10dcfff0), r.getX(), r.getY(), Colour(0x05dcfff0), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, corner);
    g.setColour(Colour(0x16dcfff0));
    g.drawRoundedRectangle(r.reduced(0.5f), corner, 1.f);
    // top hairline highlight
    ColourGradient hl(Colour(0x00dcfff0), r.getX() + corner, 0.f, Colour(0x00dcfff0), r.getRight() - corner, 0.f, false);
    hl.addColour(0.5, Colour(0x30dcfff0));
    g.setGradientFill(hl);
    g.fillRect(r.getX() + corner, r.getY() + 0.5f, r.getWidth() - 2.f * corner, 1.f);
}

LookAndFeel::LookAndFeel()
{
    setColour(PopupMenu::backgroundColourId, night);
    setColour(PopupMenu::textColourId, mist);
    setColour(PopupMenu::highlightedBackgroundColourId, teal);
    setColour(PopupMenu::highlightedTextColourId, lume);
    setColour(TooltipWindow::backgroundColourId, night);
    setColour(TooltipWindow::textColourId, mist);
}

void LookAndFeel::drawPopupMenuBackground(Graphics& g, int w, int h)
{
    g.fillAll(night);
    g.setColour(lume.withAlpha(0.18f)); g.drawRect(0, 0, w, h, 1);
}

void LookAndFeel::drawPopupMenuItem(Graphics& g, const Rectangle<int>& area, bool sep, bool, bool hi, bool ticked, bool, const String& text,
                                     const String&, const Drawable*, const Colour*)
{
    if (sep) { g.setColour(faint); g.fillRect(area.reduced(10, 0).withHeight(1).withY(area.getCentreY())); return; }
    auto r = area.toFloat();
    if (hi) { g.setColour(teal.withAlpha(0.8f)); g.fillRect(r); }
    if (ticked) glow(g, { r.getX() + 14.f, r.getCentreY() }, 7.f, lume, 0.9f);
    g.setColour(ticked ? lume : (hi ? mist : mist.withAlpha(0.8f)));
    g.setFont(fonts::serifItalic(18.f));
    g.drawText(text, r.withTrimmedLeft(28.f), Justification::centredLeft);
}

void LookAndFeel::drawCornerResizer(Graphics& g, int w, int h, bool over, bool drag)
{
    const float a = drag ? 0.9f : over ? 0.6f : 0.28f;
    g.setColour(lume.withAlpha(a));
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j <= i; ++j) {
            const float x = (float) w - 4.f - (float) (i - j) * 4.5f, y = (float) h - 4.f - (float) j * 4.5f;
            g.fillEllipse(x - 1.1f, y - 1.1f, 2.2f, 2.2f);
        }
}

void LookAndFeel::drawTooltip(Graphics& g, const String& text, int w, int h)
{
    g.fillAll(night);
    g.setColour(lume.withAlpha(0.25f)); g.drawRect(0, 0, w, h, 1);
    g.setColour(mist); g.setFont(fonts::sans(13.f));
    g.drawText(text, Rectangle<int>(0, 0, w, h).reduced(8, 2), Justification::centredLeft);
}

Rectangle<int> LookAndFeel::getTooltipBounds(const String& tip, Point<int> p, Rectangle<int> parent)
{
    const int w = (int) GlyphArrangement::getStringWidth(fonts::sans(13.f), tip) + 20, h = 24;
    return Rectangle<int>(p.x > parent.getCentreX() ? p.x - (w + 12) : p.x + 24, p.y > parent.getCentreY() ? p.y - (h + 6) : p.y + 6, w, h).constrainedWithin(parent);
}

} // namespace th
