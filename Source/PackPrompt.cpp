#include "PackPrompt.h"
#include "PackPath.h"
using namespace juce;

PackPrompt::PackPrompt()
{
    setOpaque(false);
    setAlwaysOnTop(true);
    setVisible(false);
}

void PackPrompt::setLookedFor(const File& f) { lookedFor = f.getFullPathName(); repaint(); }

void PackPrompt::resized()
{
    const float w = 560.f, h = 280.f;
    panel = Rectangle<float>(((float) getWidth() - w) * 0.5f, ((float) getHeight() - h) * 0.42f, w, h);
    const float by = panel.getBottom() - 58.f, bh = 32.f, gap = 10.f, bw = 150.f;
    const float x0 = panel.getCentreX() - (3.f * bw + 2.f * gap) * 0.5f;
    bChoose = { x0, by, bw, bh };
    bRetry  = { x0 + bw + gap, by, bw, bh };
    bDismiss = { x0 + 2.f * (bw + gap), by, bw, bh };
}

void PackPrompt::paint(Graphics& g)
{
    g.fillAll(Colour(0x99020507));
    th::glow(g, panel.getCentre(), panel.getWidth() * 0.85f, Colours::black, 0.65f);
    g.setGradientFill(ColourGradient(Colour(0xf20b1a20), panel.getX(), panel.getY(), Colour(0xf505090b), panel.getX(), panel.getBottom(), false));
    g.fillRoundedRectangle(panel, 18.f);
    g.setColour(th::lume.withAlpha(0.22f)); g.drawRoundedRectangle(panel.reduced(0.5f), 18.f, 1.f);

    g.setColour(th::mist);
    g.setFont(th::fonts::serifItalic(28.f));
    g.drawText("Texture folder not found", panel.getX() + 28.f, panel.getY() + 22.f, panel.getWidth() - 56.f, 36.f, Justification::centredLeft);

    g.setColour(th::mist.withAlpha(0.9f));
    g.setFont(th::fonts::sans(15.f));
    const String msg = "The default directory is called Glinki Audio Textures Pack. Place it near the plugin or choose your own path now.";
    g.drawFittedText(msg, Rectangle<int>((int) panel.getX() + 28, (int) panel.getY() + 72, (int) panel.getWidth() - 56, 80), Justification::centredLeft, 4);

    if (lookedFor.isNotEmpty()) {
        g.setColour(th::dim);
        g.setFont(th::fonts::mono(11.f));
        g.drawText(lookedFor, Rectangle<float>(panel.getX() + 28.f, panel.getY() + 160.f, panel.getWidth() - 56.f, 22.f), Justification::centredLeft, true);
    }

    auto pill = [&](Rectangle<float> r, const char* label, bool primary) {
        g.setColour(primary ? th::lume.withAlpha(0.20f) : th::lume.withAlpha(0.08f));
        g.fillRoundedRectangle(r, 11.f);
        g.setColour(th::lume.withAlpha(primary ? 0.75f : 0.28f));
        g.drawRoundedRectangle(r.reduced(0.5f), 11.f, 1.f);
        g.setColour(primary ? th::lume : th::mist.withAlpha(0.85f));
        th::drawSpaced(g, label, r.translated(0.f, 1.f), th::fonts::sans(11.f, true), 2.f);
    };
    pill(bChoose, "CHOOSE FOLDER", true);
    pill(bRetry, "RETRY", false);
    pill(bDismiss, "DISMISS", false);
}

void PackPrompt::mouseUp(const MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown()) return;
    if (bChoose.contains(e.position) && onChoose) onChoose();
    else if (bRetry.contains(e.position) && onRetry) onRetry();
    else if (bDismiss.contains(e.position) && onDismiss) onDismiss();
}
