#include "Controls.h"
#include "Meadow.h"

using namespace juce;

static constexpr float kA0 = MathConstants<float>::pi * 1.25f, kA1 = MathConstants<float>::pi * 2.75f;

// ------------------------------------------------------------------------------------------------ PebbleKnob
PebbleKnob::PebbleKnob(TexturizerProcessor& p, const char* id, const String& l, Colour a, Style s, float md)
    : label(l), accent(a), style(s), maxD(md), param(p.apvts.getParameter(id))
{
    seed = (float) (String(id).hashCode() % 1000) * 0.0063f;
    slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters(kA0, kA1, true);
    slider.setMouseDragSensitivity(240);
    slider.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible(slider);
    att = std::make_unique<SliderParameterAttachment>(*param, slider, nullptr);
    setRepaintsOnMouseActivity(true);
}

void PebbleKnob::resized()
{
    const float d = jmin((float) getWidth(), (float) getHeight() - 40.f, maxD * 1.35f);
    slider.setBounds(Rectangle<int>((int) d, (int) d).withCentre({ getWidth() / 2, (int) (d * 0.5f) + 2 }));
}

void PebbleKnob::paint(Graphics& g)
{
    const auto kb = slider.getBounds().toFloat();
    const Point<float> c = kb.getCentre();
    const float R = kb.getWidth() * 0.5f / 1.35f;          // pebble radius; seeds ring sits at 1.24 R
    const bool hot = isMouseOverOrDragging(true);
    const float prop = (float) slider.valueToProportionOfLength(slider.getValue());
    const float ang = kA0 + prop * (kA1 - kA0);

    // ring of seeds
    const int nDots = jlimit(19, 41, (int) (R * 0.55f) | 1);
    const float ringR = R * 1.24f;
    for (int i = 0; i < nDots; ++i) {
        const float u = (float) i / (float) (nDots - 1);
        const float a = kA0 + u * (kA1 - kA0);
        const Point<float> p { c.x + std::sin(a) * ringR, c.y - std::cos(a) * ringR };
        bool lit; Colour col = accent;
        if (style == Bipolar) lit = (u >= 0.5f && u <= prop + 1e-4f) || (u <= 0.5f && u >= prop - 1e-4f);
        else lit = u <= prop + 1e-4f;
        if (style == Balance) { lit = true; col = u <= prop + 1e-4f ? th::rose.interpolatedWith(accent, u) : th::faint.brighter(0.6f); if (u > prop + 1e-4f) lit = false; }
        const float near = jmax(0.f, 1.f - std::abs(u - prop) * (float) (nDots - 1) * 0.5f);
        if (lit) {
            th::glow(g, p, 4.5f + 3.f * near, col, 0.30f + 0.4f * near);
            const float r = 1.5f + 0.9f * near;
            g.setColour(col.interpolatedWith(Colours::white, 0.25f + 0.4f * near)); g.fillEllipse(p.x - r, p.y - r, 2.f * r, 2.f * r);
        } else {
            g.setColour(th::faint.withAlpha(0.9f)); g.fillEllipse(p.x - 1.1f, p.y - 1.1f, 2.2f, 2.2f);
        }
    }
    if (style == Bipolar) {
        const Point<float> p { c.x, c.y - ringR - 7.f };
        g.setColour(th::dim); g.fillEllipse(p.x - 1.2f, p.y - 1.2f, 2.4f, 2.4f);
    }

    // pebble: soft shadow, irregular body, lit from the moon (top right)
    th::glow(g, c.translated(0.f, R * 0.18f), R * 1.25f, Colours::black, 0.75f);
    Path body;
    for (int i = 0; i <= 72; ++i) {
        const float a = MathConstants<float>::twoPi * (float) i / 72.f;
        const float r = R * (1.f + 0.018f * std::sin(3.f * a + seed) + 0.011f * std::sin(5.f * a + 2.f * seed) + 0.006f * std::sin(7.f * a + seed * 3.f));
        const Point<float> p { c.x + std::sin(a) * r, c.y - std::cos(a) * r * 0.97f };
        if (i == 0) body.startNewSubPath(p); else body.lineTo(p);
    }
    body.closeSubPath();
    ColourGradient bg(Colour(0xff34413f), c.x + R * 0.30f, c.y - R * 0.50f, Colour(0xff080c0c), c.x - R * 0.8f, c.y + R * 0.95f, true);
    bg.addColour(0.40, Colour(0xff1a2322));
    g.setGradientFill(bg); g.fillPath(body);
    g.setColour(Colours::black.withAlpha(0.5f)); g.strokePath(body, PathStrokeType(1.f));
    if (hot) { g.setColour(th::lume.withAlpha(0.18f)); g.strokePath(body, PathStrokeType(1.f)); }
    // gentle mineral speckle
    Random r((int64) (seed * 1000));
    for (int i = 0; i < 18; ++i) {
        const float a = r.nextFloat() * 6.283f, d = std::sqrt(r.nextFloat()) * R * 0.8f;
        g.setColour(th::mist.withAlpha(0.025f + 0.03f * r.nextFloat()));
        const float s = 0.8f + r.nextFloat() * 1.4f;
        g.fillEllipse(c.x + std::sin(a) * d, c.y - std::cos(a) * d, s, s);
    }
    // highlight + moonlit rim (clipped to the stone)
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(body);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.09f), c.x + R * 0.25f, c.y - R * 0.6f, Colours::white.withAlpha(0.f), c.x + R * 0.25f, c.y + R * 0.1f, true));
        g.fillRect(kb);
        Path rim; rim.addCentredArc(c.x, c.y, R * 0.985f, R * 0.955f, 0.f, -0.5f, 1.9f, true);
        ColourGradient rg(th::ice.withAlpha(0.0f), c.x - R * 0.45f, c.y - R * 0.9f, th::ice.withAlpha(0.0f), c.x + R * 0.95f, c.y + R * 0.4f, false);
        rg.addColour(0.45, th::ice.withAlpha(0.35f));
        g.setGradientFill(rg);
        g.strokePath(rim, PathStrokeType(1.4f));
    }
    // the glowing seed-indicator
    const Point<float> ip { c.x + std::sin(ang) * R * 0.70f, c.y - std::cos(ang) * R * 0.70f };
    const Colour ic = style == Balance ? th::rose.interpolatedWith(accent, prop) : accent;
    th::glow(g, ip, R * 0.32f, ic, hot ? 0.75f : 0.55f);
    g.setColour(ic.interpolatedWith(Colours::white, 0.55f)); g.fillEllipse(ip.x - 3.f, ip.y - 3.f, 6.f, 6.f);

    // text
    const float ty = kb.getBottom() - 4.f;
    g.setColour(hot ? th::mist : th::dim);
    th::drawSpaced(g, label.toUpperCase(), { 0.f, ty, (float) getWidth(), 14.f }, th::fonts::sans(10.5f, true), 2.2f);
    g.setColour(hot ? Colours::white : accent.interpolatedWith(th::mist, 0.55f));
    g.setFont(th::fonts::mono(12.5f));
    g.drawText(param->getCurrentValueAsText(), Rectangle<float>(0.f, ty + 15.f, (float) getWidth(), 16.f), Justification::centred);
    if (style == Balance) {
        g.setColour(th::rose.withAlpha(0.85f));
        th::drawSpaced(g, "DRY", { c.x - ringR - 34.f, c.y + ringR * 0.72f, 40.f, 12.f }, th::fonts::sans(10.f, true), 1.6f, Justification::centredRight);
        g.setColour(accent.withAlpha(0.9f));
        th::drawSpaced(g, "WET", { c.x + ringR - 6.f, c.y + ringR * 0.72f, 40.f, 12.f }, th::fonts::sans(10.f, true), 1.6f, Justification::centredLeft);
    }
}

// ------------------------------------------------------------------------------------------------ StemSlider
StemSlider::StemSlider(TexturizerProcessor& p, const char* id, const String& l, Colour a, bool bi)
    : label(l), accent(a), bipolar(bi), param(p.apvts.getParameter(id))
{
    slider.setSliderStyle(Slider::LinearHorizontal);
    slider.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
    slider.setSliderSnapsToMousePosition(false);
    slider.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible(slider);
    att = std::make_unique<SliderParameterAttachment>(*param, slider, nullptr);
    setRepaintsOnMouseActivity(true);
}

void StemSlider::resized() { slider.setBounds(getLocalBounds().withTrimmedLeft(64).withTrimmedRight(52)); }

void StemSlider::paint(Graphics& g)
{
    const float al = active ? 1.f : 0.35f;
    const bool hot = isMouseOverOrDragging(true) && active;
    const auto b = getLocalBounds().toFloat();
    const auto tr = slider.getBounds().toFloat().reduced(4.f, 0.f);
    const float y = b.getCentreY();
    const float prop = (float) slider.valueToProportionOfLength(slider.getValue());
    const float x = tr.getX() + prop * tr.getWidth();
    const float x0 = bipolar ? tr.getCentreX() : tr.getX();

    g.setColour((hot ? th::mist : th::dim).withAlpha(al));
    th::drawSpaced(g, label.toUpperCase(), b.withWidth(62.f), th::fonts::sans(9.5f, true), 1.4f, Justification::centredLeft);
    g.setColour(th::faint.withAlpha(al)); g.fillRoundedRectangle(tr.getX(), y - 0.75f, tr.getWidth(), 1.5f, 0.75f);
    if (bipolar) { g.setColour(th::dim.withAlpha(0.6f * al)); g.fillRect(tr.getCentreX() - 0.5f, y - 3.f, 1.f, 6.f); }
    g.setGradientFill(ColourGradient(accent.withAlpha(0.15f * al), jmin(x0, x), y, accent.withAlpha(al), jmax(x0, x), y, false));
    g.fillRoundedRectangle(jmin(x0, x), y - 1.f, std::abs(x - x0), 2.f, 1.f);
    th::glow(g, { x, y }, hot ? 9.f : 7.f, accent, 0.5f * al);
    g.setColour(accent.interpolatedWith(Colours::white, 0.5f).withAlpha(al)); g.fillEllipse(x - 2.6f, y - 2.6f, 5.2f, 5.2f);
    g.setColour((hot ? Colours::white : th::mist.withAlpha(0.8f)).withMultipliedAlpha(al));
    g.setFont(th::fonts::mono(10.5f));
    g.drawText(param->getCurrentValueAsText(), b.withTrimmedLeft(b.getWidth() - 52.f), Justification::centredRight);
}

// ------------------------------------------------------------------------------------------------ SegmentedChoice
SegmentedChoice::SegmentedChoice(TexturizerProcessor& p, const char* id, StringArray l, Colour a)
    : param(p.apvts.getParameter(id)), labels(l), accent(a), att(*param, [this](float v) { selected = (int) std::lround(v); repaint(); })
{ att.sendInitialUpdate(); setRepaintsOnMouseActivity(true); }

void SegmentedChoice::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float w = b.getWidth() / (float) labels.size();
    g.setColour(th::faint.withAlpha(0.7f)); g.fillRect(b.getX() + 6.f, b.getBottom() - 4.5f, b.getWidth() - 12.f, 1.f);
    for (int i = 0; i < labels.size(); ++i) {
        auto s = Rectangle<float>(b.getX() + w * (float) i, b.getY(), w, b.getHeight() - 6.f);
        const bool sel = i == selected;
        g.setColour(sel ? accent.interpolatedWith(Colours::white, 0.3f) : th::dim);
        th::drawSpaced(g, labels[i], s, th::fonts::sans(12.f, true), 2.f);
        if (sel) {
            const Point<float> p { s.getCentreX(), b.getBottom() - 4.f };
            th::glow(g, p, 9.f, accent, 0.6f);
            g.setColour(accent); g.fillRoundedRectangle(p.x - 9.f, p.y - 1.f, 18.f, 2.f, 1.f);
        }
    }
}
void SegmentedChoice::mouseUp(const MouseEvent& e)
{
    if (!getLocalBounds().contains(e.getPosition())) return;
    const int i = jlimit(0, labels.size() - 1, (int) ((float) e.x / ((float) getWidth() / (float) labels.size())));
    att.setValueAsCompleteGesture((float) i);
}

// ------------------------------------------------------------------------------------------------ PillToggle
PillToggle::PillToggle(TexturizerProcessor& p, const char* id, String t, Colour a)
    : param(p.apvts.getParameter(id)), text(t), accent(a), att(*param, [this](float v) { on = v > 0.5f; repaint(); })
{ att.sendInitialUpdate(); setRepaintsOnMouseActivity(true); }

void PillToggle::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(0.5f);
    const float rad = b.getHeight() * 0.5f;
    if (on) { th::glow(g, b.getCentre(), b.getWidth() * 0.6f, accent, 0.18f); g.setColour(accent.withAlpha(0.16f)); g.fillRoundedRectangle(b, rad); }
    g.setColour(on ? accent.withAlpha(0.9f) : (isMouseOver() ? th::dim : th::faint.brighter(0.3f))); g.drawRoundedRectangle(b, rad, 1.f);
    // leaf-shaped LED
    const Point<float> lc { b.getX() + rad + 2.f, b.getCentreY() };
    Path leaf; leaf.startNewSubPath(lc.x - 4.f, lc.y + 3.f); leaf.quadraticTo(lc.x - 4.f, lc.y - 4.f, lc.x + 4.f, lc.y - 3.f); leaf.quadraticTo(lc.x + 4.f, lc.y + 4.f, lc.x - 4.f, lc.y + 3.f);
    if (on) th::glow(g, lc, 9.f, accent, 0.8f);
    g.setColour(on ? accent.interpolatedWith(Colours::white, 0.3f) : th::faint.brighter(0.4f)); g.fillPath(leaf);
    g.setColour(on ? Colours::white : (isMouseOver() ? th::mist : th::dim));
    th::drawSpaced(g, text, b.withTrimmedLeft(rad + 9.f), th::fonts::sans(10.5f, true), 1.8f);
}
void PillToggle::mouseUp(const MouseEvent& e) { if (getLocalBounds().contains(e.getPosition())) att.setValueAsCompleteGesture(on ? 0.f : 1.f); }

// ------------------------------------------------------------------------------------------------ IconButton
void IconButton::paintButton(Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced(1.f);
    const auto c = b.getCentre();
    const float r = jmin(b.getWidth(), b.getHeight()) * 0.5f;
    const Colour col = down ? Colours::white : over ? th::lume : th::lume.withAlpha(0.7f);
    if (kind == Refresh || kind == Folder) {
        g.setColour(th::night.withAlpha(0.85f)); g.fillEllipse(c.x - r, c.y - r, 2.f * r, 2.f * r);
        g.setColour(over ? th::lume.withAlpha(0.6f) : th::lume.withAlpha(0.18f)); g.drawEllipse(c.x - r, c.y - r, 2.f * r, 2.f * r, 1.f);
    }
    if (over) th::glow(g, c, r * 1.3f, th::lume, 0.18f);
    g.setColour(col);
    const float s = r * 0.48f;
    if (kind == Refresh) {
        Path p; p.addCentredArc(c.x, c.y, s, s, 0.f, 0.7f, 5.6f, true);
        g.strokePath(p, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        const Point<float> e { c.x + s * std::sin(0.7f), c.y - s * std::cos(0.7f) };
        Path t; t.addTriangle(e.x - 3.2f, e.y - 3.0f, e.x + 3.4f, e.y - 0.6f, e.x - 0.2f, e.y + 3.4f); g.fillPath(t);
    } else if (kind == Folder) {
        Path p; p.startNewSubPath(c.x - s, c.y - s * 0.65f); p.lineTo(c.x - s * 0.25f, c.y - s * 0.65f); p.lineTo(c.x, c.y - s * 0.35f); p.lineTo(c.x + s, c.y - s * 0.35f);
        p.lineTo(c.x + s, c.y + s * 0.7f); p.lineTo(c.x - s, c.y + s * 0.7f); p.closeSubPath();
        g.strokePath(p, PathStrokeType(1.3f, PathStrokeType::curved, PathStrokeType::rounded));
    } else {
        const float d = kind == Prev ? -1.f : 1.f;
        Path p; p.startNewSubPath(c.x - d * 3.f, c.y - 6.f); p.lineTo(c.x + d * 3.f, c.y); p.lineTo(c.x - d * 3.f, c.y + 6.f);
        g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

// ------------------------------------------------------------------------------------------------ FilterPad
FilterPad::FilterPad(TexturizerProcessor& p, const MeadowView& m)
    : proc(p), meadow(m), cutP(p.apvts.getParameter(ids::cutoff)), resP(p.apvts.getParameter(ids::resAmt)),
      cutAtt(*cutP, [this](float) { repaint(); }), resAtt(*resP, [this](float) { repaint(); })
{
    setMouseCursor(MouseCursor::CrosshairCursor);
    setRepaintsOnMouseActivity(true);
}

static float padX(float hz, Rectangle<float> a) { return a.getX() + a.getWidth() * std::log10(jmax(hz, 20.f) / 20.f) / 3.f; }
static float padHz(float x, Rectangle<float> a) { return 20.f * std::pow(10.f, 3.f * jlimit(0.f, 1.f, (x - a.getX()) / a.getWidth())); }

void FilterPad::paint(Graphics& g)
{
    const auto a = area();
    const auto prm = proc.readParams();
    g.setColour(Colour(0xff050b0b)); g.fillRoundedRectangle(a, 10.f);
    g.saveState();
    Path clip; clip.addRoundedRectangle(a, 10.f); g.reduceClipRegion(clip);
    // decade lines
    for (float f : { 100.f, 1000.f, 10000.f }) { g.setColour(th::line); g.fillRect(padX(f, a), a.getY(), 1.f, a.getHeight()); }
    // the texture spectrum growing from the bottom like grass
    for (float x = a.getX() + 2.f; x < a.getRight(); x += 3.f) {
        const float hz = padHz(x, a);
        const float pos = std::log(hz / 45.f) / std::log(15000.f / 45.f);
        const int band = jlimit(0, MeadowView::nb - 1, (int) (pos * (float) MeadowView::nb));
        const float l = meadow.bandLevel(band);
        const float h = a.getHeight() * 0.55f * l;
        g.setColour(th::spectrumColour(pos).withAlpha(0.18f + 0.3f * l));
        g.fillRect(x, a.getBottom() - h, 1.2f, h);
    }
    // response curve
    Path curve, fill;
    const float top = a.getY() + a.getHeight() * 0.28f;
    for (float x = a.getX(); x <= a.getRight(); x += 2.f) {
        const float db = tx::filterResponseDb(prm, padHz(x, a));
        const float y = jlimit(a.getY() + 2.f, a.getBottom() + 2.f, top - db * (a.getHeight() * 0.72f / 48.f));
        if (x == a.getX()) { curve.startNewSubPath(x, y); fill.startNewSubPath(x, a.getBottom()); }
        curve.lineTo(x, y); fill.lineTo(x, y);
    }
    fill.lineTo(a.getRight(), a.getBottom()); fill.closeSubPath();
    g.setGradientFill(ColourGradient(th::gold.withAlpha(0.20f), 0.f, a.getY(), th::gold.withAlpha(0.0f), 0.f, a.getBottom(), false));
    g.fillPath(fill);
    g.setColour(th::gold.withAlpha(0.25f)); g.strokePath(curve, PathStrokeType(4.f, PathStrokeType::curved));
    g.setColour(th::gold.interpolatedWith(Colours::white, 0.2f)); g.strokePath(curve, PathStrokeType(1.4f, PathStrokeType::curved));
    // handle at (cutoff, resonance)
    const float hx = padX(prm.cutoffHz, a);
    const float hy = a.getBottom() - 8.f - (a.getHeight() - 16.f) * prm.resAmount;
    g.setColour(th::gold.withAlpha(0.18f)); g.fillRect(hx - 0.5f, a.getY(), 1.f, a.getHeight());
    const bool hot = isMouseOverOrDragging() || dragging;
    th::glow(g, { hx, hy }, hot ? 16.f : 12.f, th::gold, prm.resOn ? 0.8f : 0.35f);
    g.setColour(prm.resOn ? Colours::white : th::gold.withAlpha(0.7f)); g.fillEllipse(hx - 4.f, hy - 4.f, 8.f, 8.f);
    if (!prm.resOn) { g.setColour(th::gold.withAlpha(0.6f)); g.drawEllipse(hx - 6.5f, hy - 6.5f, 13.f, 13.f, 0.8f); }
    g.restoreState();
    g.setColour(th::lume.withAlpha(0.10f)); g.drawRoundedRectangle(a, 10.f, 1.f);
    // read-outs
    g.setFont(th::fonts::mono(10.5f));
    g.setColour(th::mist.withAlpha(0.85f));
    g.drawText(cutP->getCurrentValueAsText(), a.reduced(8.f, 5.f), Justification::topLeft);
    g.setColour(prm.resOn ? th::gold : th::dim);
    g.drawText(prm.resOn ? "Q " + resP->getCurrentValueAsText() : "BUTTERWORTH", a.reduced(8.f, 5.f), Justification::topRight);
}

void FilterPad::setFromPoint(Point<float> p)
{
    const auto a = area();
    cutAtt.setValueAsPartOfGesture(jlimit(20.f, 20000.f, padHz(p.x, a)));
    resAtt.setValueAsPartOfGesture(jlimit(0.f, 100.f, 100.f * (a.getBottom() - 8.f - p.y) / (a.getHeight() - 16.f)));
}
void FilterPad::mouseDown(const MouseEvent& e) { dragging = true; cutAtt.beginGesture(); resAtt.beginGesture(); setFromPoint(e.position); }
void FilterPad::mouseDrag(const MouseEvent& e) { setFromPoint(e.position); }
void FilterPad::mouseUp(const MouseEvent&) { if (dragging) { cutAtt.endGesture(); resAtt.endGesture(); dragging = false; repaint(); } }
void FilterPad::mouseDoubleClick(const MouseEvent&)
{
    cutAtt.setValueAsCompleteGesture(cutP->convertFrom0to1(cutP->getDefaultValue()));
    resAtt.setValueAsCompleteGesture(resP->convertFrom0to1(resP->getDefaultValue()));
}
void FilterPad::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w)
{
    const float v = resP->convertFrom0to1(resP->getValue());
    resAtt.setValueAsCompleteGesture(jlimit(0.f, 100.f, v + w.deltaY * 25.f));
}

// ------------------------------------------------------------------------------------------------ TideTrace
void TideTrace::paint(Graphics& g)
{
    const auto a = getLocalBounds().toFloat();
    auto& v = proc.vis;
    const uint32_t hp = v.hpos.load(std::memory_order_acquire);
    const int pts = 160, per = tx::VisBridge::histN / pts;          // ~2.7 s of history, max-pooled
    Path p, top; p.startNewSubPath(a.getX(), a.getBottom());
    for (int i = 0; i < pts; ++i) {
        float e = 0.f;
        for (int k = 0; k < per; ++k) e = jmax(e, v.histIn[(hp - (uint32_t) (pts * per) + (uint32_t) (i * per + k)) & (uint32_t) (tx::VisBridge::histN - 1)]);
        const float db = 20.f * std::log10(jmax(e, 1e-5f));
        const float y = a.getBottom() - a.getHeight() * jlimit(0.f, 1.f, (db + 60.f) / 60.f);
        const float x = a.getX() + a.getWidth() * (float) i / (float) (pts - 1);
        p.lineTo(x, y);
        if (i == 0) top.startNewSubPath(x, y); else top.lineTo(x, y);
    }
    p.lineTo(a.getRight(), a.getBottom()); p.closeSubPath();
    g.setGradientFill(ColourGradient(th::rose.withAlpha(0.35f), 0.f, a.getY(), th::rose.withAlpha(0.02f), 0.f, a.getBottom(), false));
    g.fillPath(p);
    g.setColour(th::rose.withAlpha(0.8f)); g.strokePath(top, PathStrokeType(1.f));
    g.setColour(th::line); g.fillRect(a.getX(), a.getBottom() - 0.5f, a.getWidth(), 1.f);
}
