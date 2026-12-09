#include "SpecimenWheel.h"

using namespace juce;

static float wrapPi(float a) { while (a > MathConstants<float>::pi) a -= MathConstants<float>::twoPi; while (a <= -MathConstants<float>::pi) a += MathConstants<float>::twoPi; return a; }

namespace specimen {

Colour colourFor(const TextureInfo& t)
{
    const float pos = std::log(jlimit(120.f, 9000.f, t.centroid) / 120.f) / std::log(9000.f / 120.f);
    return th::spectrumColour(0.12f + 0.80f * pos);
}

static float profileAt(const TextureInfo& t, float u)       // u 0..1 across the 16 bands, smooth
{
    const float x = jlimit(0.f, 15.f, u * 15.f); const int i = jmin(14, (int) x); const float f = x - (float) i;
    const float s = f * f * (3.f - 2.f * f);
    return t.profile[i] + (t.profile[i + 1] - t.profile[i]) * s;
}

void draw(Graphics& g, Point<float> c, float R, const TextureInfo& t, float time, float alpha, float detail, float energy)
{
    if (alpha <= 0.01f) return;
    const Colour col = colourFor(t);
    const uint32 h = (uint32) t.name.hashCode();
    const float ph = (float) (h % 997) * 0.0063f;
    const float rough = jlimit(0.f, 1.f, t.rough);
    const int spikes = 5 + (int) std::round(rough * 13.f) + (int) (h % 3);
    const float spikeAmt = 0.05f + 0.34f * rough;
    const float rot = time * (0.08f + 0.03f * (float) (h % 5)) + ph;
    const int K = detail > 0.5f ? 200 : 64;
    const float breathe = 1.f + 0.06f * energy * detail;

    auto radiusAt = [&](float a, float rotOff) {
        const float u = a <= MathConstants<float>::pi ? a / MathConstants<float>::pi : 2.f - a / MathConstants<float>::pi;   // bilateral symmetry
        float r = 0.52f + 0.38f * profileAt(t, u);
        r *= 1.f + spikeAmt * std::pow(0.5f + 0.5f * std::cos((float) spikes * a + rotOff), 5.f);
        r += 0.02f * std::sin(3.f * a + time * 0.9f + ph) * detail;
        return r * R * breathe;
    };
    auto outline = [&](float scale, float rotOff, float spin) {
        Path p;
        for (int i = 0; i <= K; ++i) {
            const float a = MathConstants<float>::twoPi * (float) i / (float) K;
            const float r = radiusAt(a, rotOff) * scale;
            const float aa = a + spin;
            const Point<float> q { c.x + std::sin(aa) * r, c.y - std::cos(aa) * r };
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        p.closeSubPath();
        return p;
    };

    const Path outer = outline(1.f, 0.f, rot);
    if (detail > 0.5f) th::glow(g, c, R * 1.25f, col, (0.10f + 0.20f * energy) * alpha);
    g.setGradientFill(ColourGradient(col.withAlpha(0.30f * alpha), c.x, c.y, col.withAlpha(0.05f * alpha), c.x + R, c.y, true));
    g.fillPath(outer);
    g.setColour(col.withAlpha(0.9f * alpha));
    g.strokePath(outer, PathStrokeType(detail > 0.5f ? 1.4f : 1.0f, PathStrokeType::curved));

    if (detail > 0.5f) {
        // veins out to every spine
        for (int s = 0; s < spikes; ++s) {
            const float a = MathConstants<float>::twoPi * (float) s / (float) spikes;
            const float r = radiusAt(a, 0.f) * 0.92f;
            const float aa = a + rot;
            Path v; v.startNewSubPath(c.x + std::sin(aa) * R * 0.18f, c.y - std::cos(aa) * R * 0.18f);
            v.quadraticTo(c.x + std::sin(aa + 0.25f) * r * 0.55f, c.y - std::cos(aa + 0.25f) * r * 0.55f, c.x + std::sin(aa) * r, c.y - std::cos(aa) * r);
            g.setColour(col.withAlpha(0.20f * alpha)); g.strokePath(v, PathStrokeType(0.8f));
        }
        // inner membrane, counter-rotating
        const Path inner = outline(0.60f, MathConstants<float>::pi / (float) spikes, -rot * 1.3f);
        g.setColour(col.withAlpha(0.40f * alpha)); g.strokePath(inner, PathStrokeType(0.9f, PathStrokeType::curved));
        // spores in a sunflower spiral; sizes follow the band profile
        const int n = 46;
        for (int i = 1; i < n; ++i) {
            const float u = (float) i / (float) n;
            const float rr = R * 0.46f * std::sqrt(u);
            const float a = (float) i * 2.39996f + time * 0.12f + ph;
            const float pr = profileAt(t, u);
            const float s = (0.5f + 1.7f * pr) * (1.f + 0.4f * energy * std::sin(time * 3.f + (float) i));
            const Point<float> q { c.x + std::sin(a) * rr, c.y - std::cos(a) * rr };
            g.setColour(col.interpolatedWith(Colours::white, 0.35f).withAlpha((0.25f + 0.6f * pr) * alpha));
            g.fillEllipse(q.x - s * 0.5f, q.y - s * 0.5f, s, s);
        }
    }
    // nucleus
    const float nr = R * (detail > 0.5f ? 0.10f : 0.16f) * (1.f + 0.25f * energy);
    th::glow(g, c, nr * 3.f, col, 0.7f * alpha);
    g.setColour(col.interpolatedWith(Colours::white, 0.6f).withAlpha(alpha)); g.fillEllipse(c.x - nr, c.y - nr, 2.f * nr, 2.f * nr);
}
}

// ------------------------------------------------------------------------------------------------ wheel
SpecimenWheel::SpecimenWheel(TexturizerProcessor& p)
    : proc(p), att(*p.apvts.getParameter(ids::texture), [this](float v) {
          const int s = jlimit(0, count() - 1, (int) std::lround(v));
          if (s != selected) {
              selected = s; flash = 1.f;
              if (!dragging && !spinning) {          // external change: travel the short way round
                  float d = (float) (s - wrap((int) std::lround(targetPos)));
                  const float n = (float) count();
                  while (d > n * 0.5f) d -= n; while (d < -n * 0.5f) d += n;
                  targetPos = std::round(targetPos) + d;
              }
          }
          repaint();
      })
{
    for (auto* b : { &rescan, &folder, &prev, &next }) addAndMakeVisible(b);
    rescan.setTooltip("Rescan the texture folder"); folder.setTooltip("Choose the texture folder (the pack, or any folder of audio files)");
    prev.setTooltip("Previous texture"); next.setTooltip("Next texture");
    prev.onClick = [this] { step(-1); }; next.onClick = [this] { step(1); };
    rescan.onClick = [this] { proc.rescanTextures(); };
    folder.onClick = [this] { if (onFolderClicked) onFolderClicked(); };
    setInfos(proc.getTextureInfos());
    att.sendInitialUpdate();
    pos = targetPos = (float) selected;
    startTimerHz(60);
}

SpecimenWheel::~SpecimenWheel() { stopTimer(); }

void SpecimenWheel::setInfos(std::vector<TextureInfo> v)
{
    infos = std::move(v);
    selected = jlimit(0, count() - 1, (int) std::lround(proc.apvts.getRawParameterValue(ids::texture)->load()));
    pos = targetPos = (float) selected;
    repaint();
}

Rectangle<float> SpecimenWheel::discArea() const
{
    const float size = jmin((float) getWidth() - 30.f, (float) getHeight() - 66.f);
    return Rectangle<float>(size, size).withCentre({ getWidth() * 0.5f, size * 0.5f });
}

Rectangle<float> SpecimenWheel::nameArea() const
{
    const float ny = discArea().getBottom() + 8.f;
    return { 40.f, ny, (float) getWidth() - 80.f, 32.f };
}

void SpecimenWheel::resized()
{
    const auto d = discArea();
    const auto c = d.getCentre(); const float R = d.getWidth() * 0.5f;
    rescan.setBounds(Rectangle<int>(28, 28).withCentre({ (int) (c.x + R * 0.86f), (int) (c.y - R * 0.86f) }));
    folder.setBounds(Rectangle<int>(28, 28).withCentre({ (int) (c.x + R * 1.04f), (int) (c.y - R * 0.50f) }));
    const int ny = (int) d.getBottom() + 8;
    prev.setBounds(8, ny + 4, 26, 30);
    next.setBounds(getWidth() - 34, ny + 4, 26, 30);
}

float SpecimenWheel::stepAngle() const
{
    return small() ? MathConstants<float>::twoPi / (float) count() : degreesToRadians(26.f);
}

std::vector<SpecimenWheel::Slot> SpecimenWheel::slots() const
{
    std::vector<Slot> out;
    if (infos.empty()) return out;
    const float st = stepAngle();
    if (small()) {
        for (int i = 0; i < count(); ++i) {
            float a = std::fmod(((float) i - pos) * st, MathConstants<float>::twoPi);
            if (a > MathConstants<float>::pi) a -= MathConstants<float>::twoPi;
            if (a <= -MathConstants<float>::pi) a += MathConstants<float>::twoPi;
            out.push_back({ i, pos + a / st, a });
        }
    } else {
        const int base = (int) std::floor(pos);
        for (int k = -7; k <= 8; ++k) {
            const float rel = (float) (base + k);
            const float a = (rel - pos) * st;
            if (std::abs(a) > degreesToRadians(168.f)) continue;
            out.push_back({ wrap(base + k), rel, a });
        }
    }
    return out;
}

void SpecimenWheel::advance(float dt)
{
    time += dt;
    flash *= std::exp(-dt * 3.f);
    const float e = jlimit(0.f, 1.f, (proc.vis.texDb.load() + 60.f) / 54.f);
    energy += (e > energy ? 0.35f : 0.06f) * (e - energy);
    if (infos.empty() || dragging) return;
    if (spinning) {
        pos += vel * dt;
        vel *= std::exp(-dt * 2.6f);                 // friction
        if (std::abs(vel) < 1.2f) {                  // settle on the nearest specimen
            spinning = false;
            const float land = std::round(pos + vel * 0.15f);
            select(wrap((int) land), land);
        }
    } else {
        pos += (targetPos - pos) * (1.f - std::exp(-dt * 11.f));
    }
    // keep the unbounded positions small
    const float n = (float) count();
    if (std::abs(pos) > 50.f * n) { const float k = std::floor(pos / n) * n; pos -= k; targetPos -= k; }
}

void SpecimenWheel::select(int idx, float viaPos)
{
    if (infos.empty()) return;
    targetPos = viaPos;
    selected = wrap(idx);
    flash = 1.f;
    att.setValueAsCompleteGesture((float) selected);
}

void SpecimenWheel::step(int d)
{
    spinning = false;
    const float base = std::round(targetPos);
    select(wrap(selected + d), base + (float) d);
}

int SpecimenWheel::hitEntry(Point<float> p, float* rel) const
{
    const auto d = discArea(); const auto c = d.getCentre(); const float R = d.getWidth() * 0.5f;
    for (auto& s : slots()) {
        const Point<float> q { c.x + std::sin(s.angle) * R * 0.855f, c.y - std::cos(s.angle) * R * 0.855f };
        if (p.getDistanceFrom(q) < R * 0.12f) { if (rel) *rel = s.rel; return s.idx; }
    }
    return -1;
}

void SpecimenWheel::mouseMove(const MouseEvent& e)
{
    const int h = hitEntry(e.position);
    const bool hn = nameArea().contains(e.position);
    if (h != hoverIdx || hn != hoverName) {
        hoverIdx = h; hoverName = hn;
        setMouseCursor(h >= 0 || hn ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void SpecimenWheel::mouseDown(const MouseEvent& e)
{
    const auto c = discArea().getCentre();
    dragAng0 = std::atan2(e.position.x - c.x, -(e.position.y - c.y));
    dragging = false; spinning = false; vel = 0.f;
    lastDragMs = Time::getMillisecondCounterHiRes();
}

void SpecimenWheel::mouseDrag(const MouseEvent& e)
{
    if (infos.empty() || nameArea().contains(e.mouseDownPosition)) return;
    if (!dragging && e.getDistanceFromDragStart() < 4) return;
    dragging = true;
    const auto c = discArea().getCentre();
    const float a = std::atan2(e.position.x - c.x, -(e.position.y - c.y));
    float delta = a - dragAng0;
    while (delta > MathConstants<float>::pi) delta -= MathConstants<float>::twoPi;
    while (delta < -MathConstants<float>::pi) delta += MathConstants<float>::twoPi;
    dragAng0 = a;
    const float dp = -delta / stepAngle();
    pos += dp;
    const double now = Time::getMillisecondCounterHiRes();
    const float dts = (float) jmax(1.0, now - lastDragMs) * 0.001f;
    lastDragMs = now;
    vel += 0.35f * (dp / dts - vel);               // smoothed angular velocity for the fling
    repaint();
}

void SpecimenWheel::mouseUp(const MouseEvent& e)
{
    if (dragging) {
        dragging = false;
        if (Time::getMillisecondCounterHiRes() - lastDragMs > 80.0) vel = 0.f;    // held still before release: no fling
        if (std::abs(vel) > 2.f) { spinning = true; vel = jlimit(-60.f, 60.f, vel); return; }
        const float land = std::round(pos);
        select(wrap((int) land), land);
        return;
    }
    if (nameArea().contains(e.position)) { if (onNameClicked) onNameClicked(); return; }
    float rel = 0.f;
    const int h = hitEntry(e.position, &rel);
    if (h >= 0) { select(h, rel); return; }
    if (discArea().getCentre().getDistanceFrom(e.position) < discArea().getWidth() * 0.3f) step(e.mods.isRightButtonDown() ? -1 : 1);
}

void SpecimenWheel::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w)
{
    const float d = std::abs(w.deltaY) > std::abs(w.deltaX) ? w.deltaY : -w.deltaX;
    if (d != 0.f) step(d < 0.f ? 1 : -1);
}

void SpecimenWheel::paint(Graphics& g)
{
    const auto d = discArea();
    const auto c = d.getCentre(); const float R = d.getWidth() * 0.5f - 3.f;
    const int n = (int) infos.size();
    const int shown = n > 0 ? wrap((int) std::lround(pos)) : 0;     // what is at the notch right now (live while spinning)

    th::glow(g, c, R * 1.25f, th::lume, 0.05f + 0.06f * energy);
    th::glow(g, c.translated(0.f, R * 0.08f), R * 1.12f, Colours::black, 0.8f);
    g.setGradientFill(ColourGradient(Colour(0xff11262a), c.x, c.y - R * 0.2f, Colour(0xff050b0c), c.x, c.y + R, true));
    g.fillEllipse(c.x - R, c.y - R, 2.f * R, 2.f * R);
    const float r0 = R * 0.72f, r1 = R * 0.985f;
    {
        Path ring; ring.addEllipse(c.x - r1, c.y - r1, 2.f * r1, 2.f * r1); ring.addEllipse(c.x - r0, c.y - r0, 2.f * r0, 2.f * r0);
        ring.setUsingNonZeroWinding(false);
        g.setColour(Colour(0xff071012)); g.fillPath(ring);
        g.setColour(th::lume.withAlpha(0.13f)); g.drawEllipse(c.x - r0, c.y - r0, 2.f * r0, 2.f * r0, 1.f);
        g.setColour(th::lume.withAlpha(0.20f)); g.drawEllipse(c.x - r1, c.y - r1, 2.f * r1, 2.f * r1, 1.f);
        const float st = stepAngle() / 4.f;
        const float off = std::fmod(-pos * stepAngle(), st);
        for (float a = off - MathConstants<float>::pi; a < MathConstants<float>::pi; a += st) {
            const float fade = 0.5f + 0.5f * std::cos(a);
            const Point<float> u { std::sin(a), -std::cos(a) };
            g.setColour(th::mist.withAlpha(0.05f + 0.12f * fade));
            g.drawLine(c.x + u.x * (r1 - 1.f), c.y + u.y * (r1 - 1.f), c.x + u.x * (r1 - 5.f), c.y + u.y * (r1 - 5.f), 0.8f);
        }
    }
    // specimens on the ring, with their offset from the current one (-n .. +n)
    const float centreRel = std::round(pos);
    for (auto& s : slots()) {
        const float aa = std::abs(s.angle);
        const float near = 1.f - aa / MathConstants<float>::pi;
        float alpha = 0.30f + 0.70f * near * near;
        if (!small() && aa > degreesToRadians(125.f)) alpha *= (degreesToRadians(168.f) - aa) / degreesToRadians(43.f);
        const Point<float> q { c.x + std::sin(s.angle) * R * 0.855f, c.y - std::cos(s.angle) * R * 0.855f };
        const bool sel = s.idx == shown;
        const float rr = R * (sel ? 0.105f : 0.085f) * (s.idx == hoverIdx ? 1.15f : 1.f);
        if (sel) th::glow(g, q, rr * 2.4f, specimen::colourFor(infos[(size_t) s.idx]), 0.35f + 0.3f * flash);
        specimen::draw(g, q, rr, infos[(size_t) s.idx], time, alpha, 0.f, sel ? energy : 0.f);
        // relative position, engraved just inside the ring
        int off = (int) std::lround(s.rel - centreRel);
        if (small()) { off = s.idx - shown; if (off > n / 2) off -= n; if (off < -(n - 1) / 2) off += n; }
        if (off != 0 && std::abs(off) <= 6) {
            const Point<float> tq { c.x + std::sin(s.angle) * R * 0.655f, c.y - std::cos(s.angle) * R * 0.655f };
            g.setColour(th::dim.withAlpha(alpha * 0.8f));
            g.setFont(th::fonts::mono(9.5f));
            g.drawText((off > 0 ? "+" : "") + String(off), Rectangle<float>(28.f, 12.f).withCentre(tq), Justification::centred);
        }
    }
    {
        const float y = c.y - R - 2.f;
        Path tri; tri.addTriangle(c.x - 6.f, y - 7.f, c.x + 6.f, y - 7.f, c.x, y + 1.f);
        th::glow(g, { c.x, y - 2.f }, 14.f, th::lume, 0.5f);
        g.setColour(th::lume); g.fillPath(tri);
    }
    if (n > 0) {
        th::glow(g, c, r0 * 0.95f, Colours::black, 0.5f);
        specimen::draw(g, c, R * 0.47f, infos[(size_t) shown], time, 1.f, 1.f, energy);
    }

    // name (click = browser) + index
    const auto na = nameArea();
    const String name = n > 0 ? infos[(size_t) shown].name : String("no textures");
    if (hoverName) { g.setColour(th::lume.withAlpha(0.07f)); g.fillRoundedRectangle(na.expanded(4.f, 0.f), 10.f); }
    g.setColour(hoverName ? Colours::white : th::mist);
    auto f = th::fonts::serifItalic(27.f);
    g.setFont(f);
    const float tw = jmin(na.getWidth() - 24.f, GlyphArrangement::getStringWidth(f, name));
    g.drawFittedText(name, na.withSizeKeepingCentre(tw + 2.f, na.getHeight()).toNearestInt(), Justification::centred, 1, 0.7f);
    {   // chevron: there is a menu here
        const float x = na.getCentreX() + tw * 0.5f + 10.f, y = na.getCentreY() + 2.f;
        Path ch; ch.startNewSubPath(x - 4.f, y - 2.f); ch.lineTo(x, y + 2.f); ch.lineTo(x + 4.f, y - 2.f);
        g.setColour(th::lume.withAlpha(hoverName ? 1.f : 0.6f)); g.strokePath(ch, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    const String sub = n > 0 ? String(shown + 1).paddedLeft('0', n >= 100 ? 3 : 2) + " / " + String(n).paddedLeft('0', 2) + "   " + (infos[(size_t) shown].procedural ? "BUILT-IN" : "SAMPLE")
                             : String("ADD WAV FILES");
    g.setColour(th::lume.withAlpha(0.6f));
    th::drawSpaced(g, sub, { 0.f, na.getBottom(), (float) getWidth(), 14.f }, th::fonts::sans(10.f, true), 2.2f);
}
