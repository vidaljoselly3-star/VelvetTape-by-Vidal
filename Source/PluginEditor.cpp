#include "PluginEditor.h"

using juce::Colour;
namespace Colours = juce::Colours;

namespace
{
const Colour kInk (0xff3a342b), kMuted (0xff6b6254), kOrange (0xffe8832a), kOrange2 (0xfff5a255);
constexpr int kW = 820, kH = 500;

struct KnobSpec { const char* id; const char* caption; float cx, cy, size; };
const KnobSpec kKnobs[6] = {
    { "drive", "INPUT / DRIVE",  289.0f,  63.0f, 56.0f },
    { "bias",  "BIAS",           422.0f,  68.0f, 46.0f },
    { "mix",   "MIX",            543.0f,  68.0f, 46.0f },
    { "wow",   "WOW & FLUTTER",   68.0f, 404.0f, 58.0f },
    { "low",   "LOW TRIM",       160.0f, 404.0f, 58.0f },
    { "high",  "HIGH TRIM",      240.0f, 404.0f, 58.0f }
};


juce::ColourGradient grad (Colour c1, float x1, float y1, Colour c2, float x2, float y2, bool radial)
{
    return juce::ColourGradient (c1, juce::Point<float> (x1, y1), c2, juce::Point<float> (x2, y2), radial);
}

//==============================================================================
juce::Font makeFont (float h, bool bold = false, float kern = 0.0f, bool mono = false, const char* name = nullptr)
{
    juce::FontOptions o;
    o = o.withHeight (h);
    if (name != nullptr)  o = o.withName (name);
    else if (mono)        o = o.withName (juce::Font::getDefaultMonospacedFontName());
    if (bold)             o = o.withStyle ("Bold");
    juce::Font f (o);
    if (kern != 0.0f)     f.setExtraKerningFactor (kern);
    return f;
}

void drawTxt (juce::Graphics& g, const juce::String& s, float x, float y, float w, float h,
              const juce::Font& f, Colour c, juce::Justification j = juce::Justification::centred)
{
    g.setFont (f);
    g.setColour (c);
    g.drawText (s, juce::Rectangle<float> (x, y, w, h), j, false);
}

void drawEngraved (juce::Graphics& g, const juce::String& s, float x, float y, float w, float h,
                   const juce::Font& f, Colour c, juce::Justification j = juce::Justification::centred)
{
    drawTxt (g, s, x, y + 1.0f, w, h, f, Colours::white.withAlpha (0.65f), j);
    drawTxt (g, s, x, y, w, h, f, c, j);
}

juce::Point<float> polar (float r, float deg)
{
    const float t = juce::degreesToRadians (deg);
    return { r * std::cos (t), r * std::sin (t) };
}

// Recorte en abanico/trapecio del carrete
juce::Path fanPath (float aDeg, float r1, float r2, float inner, float outer)
{
    juce::Path p;
    const int steps = 12;
    for (int i = 0; i <= steps; ++i)
    {
        const float a = aDeg - outer + 2.0f * outer * (float) i / (float) steps;
        const auto q = polar (r2, a);
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    for (int i = steps; i >= 0; --i)
    {
        const float a = aDeg - inner + 2.0f * inner * (float) i / (float) steps;
        p.lineTo (polar (r1, a));
    }
    p.closeSubPath();
    return p;
}

juce::ColourGradient chromeGrad (float y0, float y1)
{
    juce::ColourGradient cg = grad (Colour (0xfff7f7f7), 0.0f, y0, Colour (0xff6c6c6c), 0.0f, y1, false);
    cg.addColour (0.35, Colour (0xffa9a9a9));
    cg.addColour (0.55, Colour (0xffdcdcdc));
    return cg;
}

void drawScrew (juce::Graphics& g, float x, float y)
{
    juce::ColourGradient cg = grad (Colours::white, x + 3.0f, y + 2.5f, Colour (0xff7d7769), x + 9.0f, y + 8.0f, true);
    cg.addColour (0.55, Colour (0xffb9b4a6));
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (x, y + 1.0f, 9.0f, 9.0f);
    g.setGradientFill (cg);
    g.fillEllipse (x, y, 9.0f, 9.0f);
    g.setColour (Colour (0xff4a4538));
    const float cx = x + 4.5f, cy = y + 4.5f, dx = 3.4f * std::cos (0.61f), dy = 3.4f * std::sin (0.61f);
    g.drawLine (cx - dx, cy - dy, cx + dx, cy + dy, 1.3f);
}

void paintMetal (juce::Graphics& g, juce::Rectangle<int> r)
{
    juce::ColourGradient base = grad (Colour (0xffede8da), 0.0f, (float) r.getY(), Colour (0xffe4dece), 0.0f, (float) r.getBottom(), false);
    base.addColour (0.55, Colour (0xffd6d0bf));
    g.setGradientFill (base);
    g.fillRect (r);

    // vetas del cepillado
    for (int y = r.getY(); y < r.getBottom(); y += 4)
    {
        g.setColour (Colours::white.withAlpha (0.10f));        g.fillRect (r.getX(), y, r.getWidth(), 1);
        g.setColour (Colours::black.withAlpha (0.035f));       g.fillRect (r.getX(), y + 1, r.getWidth(), 1);
        g.setColour (Colours::white.withAlpha (0.04f));        g.fillRect (r.getX(), y + 2, r.getWidth(), 2);
    }
    juce::Random rnd (77);
    for (int i = 0; i < 260; ++i)
    {
        const float y = (float) r.getY() + rnd.nextFloat() * (float) r.getHeight();
        const float x = rnd.nextFloat() * (float) r.getWidth();
        const float len = 60.0f + rnd.nextFloat() * 240.0f;
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.03f + rnd.nextFloat() * 0.05f));
        g.fillRect (x, y, len, 0.7f);
    }

    // brillo diagonal
    juce::ColourGradient sheen = grad (Colours::transparentWhite, 0.30f * (float) r.getWidth(), 0.0f,
                                Colours::transparentWhite, 0.64f * (float) r.getWidth(), 0.0f, false);
    sheen.addColour (0.53, Colours::white.withAlpha (0.33f));
    g.setGradientFill (sheen);
    g.fillRect (r);
}

//==============================================================================
void renderReel (juce::Image& img, int rp, int seed)
{
    img = juce::Image (juce::Image::ARGB, 400, 400, true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::translation (100.0f, 100.0f).scaled (2.0f));
    juce::Random rnd (seed);
    const float frp = (float) rp;

    // rollo de cinta magnética (visible a través de los recortes)
    {
        juce::ColourGradient pk = grad (Colour (0xff241810), 0.0f, 0.0f, Colour (0xff5a4333), frp, 0.0f, true);
        pk.addColour (0.8, Colour (0xff3b2a1e));
        g.setGradientFill (pk);
        g.fillEllipse (-frp, -frp, 2.0f * frp, 2.0f * frp);
        int n = 0;
        for (float r = 38.0f; r < frp; r += 2.6f, ++n)
        {
            g.setColour (n % 2 ? Colours::black.withAlpha (0.30f) : Colour (0xff6b4f3a).withAlpha (0.14f));
            g.drawEllipse (-r, -r, 2.0f * r, 2.0f * r, 1.0f);
        }
        g.setColour (Colour (0xff6b4f3a).withAlpha (0.5f));
        g.drawEllipse (-frp, -frp, 2.0f * frp, 2.0f * frp, 1.2f);
    }

    // disco de aluminio con 3 recortes
    juce::Path cuts;
    for (float a : { -90.0f, 30.0f, 150.0f })
        cuts.addPath (fanPath (a, 40.0f, 86.0f, 26.0f, 34.0f));

    juce::Path flange;
    flange.setUsingNonZeroWinding (false);
    flange.addEllipse (-98.0f, -98.0f, 196.0f, 196.0f);
    flange.addPath (cuts);

    {
        juce::ColourGradient al = grad (Colour (0xfff1f1ed), -29.4f, -39.2f, Colour (0xff8b8b86), 146.6f, -39.2f, true);
        al.addColour (0.5, Colour (0xffc3c3be));
        g.setGradientFill (al);
        g.fillPath (flange);
    }

    // aluminio cepillado (anillos concéntricos)
    g.saveState();
    g.reduceClipRegion (flange, juce::AffineTransform());
    for (float r = 42.0f; r < 98.0f; r += 1.7f)
    {
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.02f + rnd.nextFloat() * 0.09f));
        g.drawEllipse (-r, -r, 2.0f * r, 2.0f * r, 1.0f);
    }
    g.restoreState();

    // bordes biselados de los recortes
    g.setColour (Colour (0xff161616));
    g.strokePath (cuts, juce::PathStrokeType (2.0f));
    g.setColour (Colours::white.withAlpha (0.6f));
    g.strokePath (cuts, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (-1.2f, -1.2f));

    // hub NAB
    {
        juce::ColourGradient hb = grad (Colour (0xff8a8a86), -11.0f, -13.0f, Colour (0xff1e1e1c), 40.0f, -13.0f, true);
        hb.addColour (0.6, Colour (0xff4a4a47));
        g.setGradientFill (hb);
        g.fillEllipse (-33.0f, -33.0f, 66.0f, 66.0f);
        g.setColour (Colour (0xff0d0d0d));
        g.drawEllipse (-33.0f, -33.0f, 66.0f, 66.0f, 1.5f);
        g.setColour (Colours::white.withAlpha (0.28f));
        g.drawEllipse (-27.0f, -27.0f, 54.0f, 54.0f, 1.2f);

        juce::ColourGradient al2 = grad (Colour (0xfff1f1ed), -7.0f, -9.0f, Colour (0xff8b8b86), 38.0f, -9.0f, true);
        al2.addColour (0.5, Colour (0xffc3c3be));
        g.setGradientFill (al2);
        g.fillEllipse (-21.0f, -21.0f, 42.0f, 42.0f);
        g.setColour (Colour (0xff333333));
        g.drawEllipse (-21.0f, -21.0f, 42.0f, 42.0f, 1.0f);

        // muescas de bloqueo
        for (float a : { 0.0f, 120.0f, 240.0f })
        {
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (a)));
            g.setColour (Colour (0xff141414));
            g.fillRoundedRectangle (-3.0f, -34.0f, 6.0f, 7.0f, 1.0f);
            g.restoreState();
        }
        // pernos con ranura
        for (float a : { -90.0f, 30.0f, 150.0f })
        {
            const auto p = polar (27.0f, a);
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (a + 40.0f)).translated (p.x, p.y));
            g.setColour (Colour (0xff7b7b77));
            g.fillEllipse (-3.3f, -3.3f, 6.6f, 6.6f);
            g.setColour (Colour (0xff1b1b1b));
            g.drawEllipse (-3.3f, -3.3f, 6.6f, 6.6f, 0.8f);
            g.setColour (Colour (0xff222222));
            g.drawLine (-2.5f, 0.0f, 2.5f, 0.0f, 1.1f);
            g.restoreState();
        }
        // perilla central de bloqueo
        g.setGradientFill (al2);
        g.fillEllipse (-10.0f, -10.0f, 20.0f, 20.0f);
        g.setColour (Colour (0xff2c2c2c));
        g.drawEllipse (-10.0f, -10.0f, 20.0f, 20.0f, 1.0f);
        g.setColour (Colour (0xff1e1e1e));
        g.fillEllipse (-6.0f, -6.0f, 12.0f, 12.0f);
        g.setColour (Colour (0xffb5b5b0));
        g.drawLine (-5.0f, 0.0f, 5.0f, 0.0f, 1.6f);
    }
}

// Bisel exterior y brillos fijos (la luz no gira con el carrete)
void renderReelOverlay (juce::Image& img)
{
    img = juce::Image (juce::Image::ARGB, 400, 400, true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::translation (100.0f, 100.0f).scaled (2.0f));

    juce::ColourGradient bv = grad (Colours::white, -68.0f, -68.0f, Colour (0xff3c3c3a), 68.0f, 68.0f, false);
    bv.addColour (0.5, Colour (0xffa8a8a4));
    g.setGradientFill (bv);
    g.drawEllipse (-97.0f, -97.0f, 194.0f, 194.0f, 3.5f);
    g.setColour (Colours::black.withAlpha (0.22f));
    g.drawEllipse (-90.0f, -90.0f, 180.0f, 180.0f, 1.0f);

    juce::Path wedges;
    for (float a0 : { 200.0f, 20.0f })
    {
        wedges.startNewSubPath (0.0f, 0.0f);
        for (int i = 0; i <= 8; ++i)
            wedges.lineTo (polar (96.0f, a0 + 36.0f * (float) i / 8.0f));
        wedges.closeSubPath();
    }
    juce::ColourGradient wg = grad (Colours::white.withAlpha (0.0f), 0.0f, 0.0f, Colours::white.withAlpha (0.24f), 98.0f, 0.0f, true);
    g.setGradientFill (wg);
    g.fillPath (wedges);
}

//==============================================================================
void renderVUFace (juce::Image& img, const juce::String& label)
{
    img = juce::Image (juce::Image::ARGB, 376, 208, true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    const float cx = 94.0f, cy = 98.0f, R = 70.0f, A = 48.0f;
    auto X = [&] (float r, float a) { return cx + r * std::sin (a); };
    auto Y = [&] (float r, float a) { return cy - r * std::cos (a); };

    // bisel metálico oscuro
    g.setGradientFill (grad (Colour (0xff454545), 0.0f, 0.0f, Colour (0xff0b0b0b), 0.0f, 104.0f, false));
    g.fillRoundedRectangle (0.0f, 0.0f, 188.0f, 104.0f, 9.0f);
    g.setColour (Colour (0xff888888).withAlpha (0.4f));
    g.drawRoundedRectangle (1.0f, 1.0f, 186.0f, 102.0f, 8.0f, 1.0f);

    // cara retroiluminada ámbar/crema
    juce::Path face;
    face.addRoundedRectangle (5.0f, 5.0f, 178.0f, 94.0f, 4.0f);
    g.saveState();
    g.reduceClipRegion (face, juce::AffineTransform());
    {
        juce::ColourGradient vf = grad (Colour (0xfffff2bf), 94.0f, 99.0f, Colour (0xffc98a35), 94.0f + 178.0f, 99.0f, true);
        vf.addColour (0.55, Colour (0xfff1c56d));
        g.setGradientFill (vf);
        g.fillRect (5.0f, 5.0f, 178.0f, 94.0f);
        juce::ColourGradient vv = grad (Colours::transparentBlack, 94.0f, 99.0f, Colours::black.withAlpha (0.38f), 94.0f + 178.0f, 99.0f, true);
        vv.addColour (0.7, Colours::transparentBlack);
        g.setGradientFill (vv);
        g.fillRect (5.0f, 5.0f, 178.0f, 94.0f);
    }

    // escala de dB: 20 10 7 5 3 2 1 0 1 2 3
    const int dbs[11] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    for (int d : dbs)
    {
        const float a = juce::degreesToRadians (-A + std::pow (10.0f, (float) d / 20.0f) / 1.4125f * 2.0f * A);
        const bool major = (d == -20 || d == -10 || d == -5 || d == 0 || d == 3);
        const Colour c = d > 0 ? Colour (0xffb3261e) : Colour (0xff2a2118);
        const float r2 = R + (major ? 8.0f : 5.0f);
        g.setColour (c);
        g.drawLine (X (R, a), Y (R, a), X (r2, a), Y (r2, a), major ? 1.5f : 1.0f);
        drawTxt (g, juce::String (std::abs (d)), X (R + 14.0f, a) - 6.0f, Y (R + 14.0f, a) - 4.0f, 12.0f, 8.0f, makeFont (6.5f), c);
    }
    {
        juce::Path arc, red;
        const float a0 = juce::degreesToRadians (-A + 0.708f * 2.0f * A);
        for (int i = 0; i <= 96; ++i)
        {
            const float a = juce::degreesToRadians (-A + (float) i);
            if (i == 0) arc.startNewSubPath (X (R, a), Y (R, a)); else arc.lineTo (X (R, a), Y (R, a));
        }
        const int iRed = juce::roundToInt (-A + 0.708f * 2.0f * A + A);
        for (int i = iRed; i <= 96; ++i)
        {
            const float a = juce::degreesToRadians (-A + (float) i);
            if (i == iRed) red.startNewSubPath (X (R, a), Y (R, a)); else red.lineTo (X (R, a), Y (R, a));
        }
        juce::ignoreUnused (a0);
        g.setColour (Colour (0xff2a2118));
        g.strokePath (arc, juce::PathStrokeType (1.2f));
        g.setColour (Colour (0xffb3261e));
        g.strokePath (red, juce::PathStrokeType (3.5f));
    }

    drawTxt (g, "VU", 64.0f, 44.0f, 60.0f, 16.0f, makeFont (13.0f, true, 0.0f, false, "Georgia"), Colour (0xff2a2118).withAlpha (0.8f));
    drawTxt (g, label, 44.0f, 70.0f, 100.0f, 9.0f, makeFont (6.5f, false, 0.35f), Colour (0xff2a2118).withAlpha (0.8f));
    drawTxt (g, "PEAK", 150.0f, 21.0f, 30.0f, 7.0f, makeFont (5.0f, false, 0.2f), Colour (0xff7a2a1a).withAlpha (0.7f));
    g.setColour (Colour (0xff7a2a1a).withAlpha (0.6f));
    g.drawEllipse (163.4f, 13.4f, 5.2f, 5.2f, 0.8f);
    g.restoreState();
}

// Cristal, carcasa inferior y eje de la aguja (se dibuja sobre la aguja)
void renderVUOverlay (juce::Image& img)
{
    img = juce::Image (juce::Image::ARGB, 376, 208, true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    juce::Path face;
    face.addRoundedRectangle (5.0f, 5.0f, 178.0f, 94.0f, 4.0f);
    g.saveState();
    g.reduceClipRegion (face, juce::AffineTransform());
    juce::Path glass;
    glass.startNewSubPath (5.0f, 5.0f);
    glass.lineTo (183.0f, 5.0f);
    glass.lineTo (183.0f, 32.0f);
    glass.quadraticTo (94.0f, 54.0f, 5.0f, 40.0f);
    glass.closeSubPath();
    g.setGradientFill (grad (Colours::white.withAlpha (0.40f), 0.0f, 5.0f, Colours::white.withAlpha (0.0f), 0.0f, 52.0f, false));
    g.fillPath (glass);
    g.restoreState();

    g.setColour (Colour (0xff14110d));
    g.fillRect (5.0f, 90.0f, 178.0f, 9.0f);

    juce::ColourGradient kb = grad (Colour (0xff6e6a63), 90.0f, 93.0f, Colour (0xff121110), 120.0f, 93.0f, true);
    kb.addColour (0.45, Colour (0xff2b2926));
    g.setGradientFill (kb);
    g.fillEllipse (85.0f, 89.0f, 18.0f, 18.0f);
    g.setColour (Colours::black);
    g.drawEllipse (85.0f, 89.0f, 18.0f, 18.0f, 1.0f);
}
} // namespace

//==============================================================================
VelvetLNF::VelvetLNF()
{
    setColour (juce::ComboBox::backgroundColourId, Colour (0xfff6f2e5));
    setColour (juce::ComboBox::textColourId, kInk);
    setColour (juce::ComboBox::outlineColourId, Colour (0xffbdb5a2));
    setColour (juce::ComboBox::arrowColourId, kInk);
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xfff6f2e5));
    setColour (juce::PopupMenu::textColourId, kInk);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kOrange);
    setColour (juce::PopupMenu::highlightedTextColourId, Colours::white);
}

void VelvetLNF::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float a0, float a1, juce::Slider&)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float u = std::min (b.getWidth(), b.getHeight()) / 64.0f;
    const auto c = b.getCentre();
    const float rArc = 28.0f * u;
    const float aVal = a0 + pos * (a1 - a0);

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, a0, a1, true);
    val.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, a0, aVal, true);
    const juce::PathStrokeType st (4.5f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (Colour (0x473c3223));
    g.strokePath (track, st);
    if (pos > 0.002f)
    {
        g.setColour (kOrange);
        g.strokePath (val, st);
    }

    // sombra proyectada
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        const float e = (float) i * 1.2f * u;
        g.fillEllipse (c.x - 20.0f * u - e + 1.5f * u, c.y - 20.0f * u - e + 3.0f * u, 40.0f * u + 2.0f * e, 40.0f * u + 2.0f * e);
    }

    // cuerpo táctil
    juce::ColourGradient kb = grad (Colour (0xff6e6a63), c.x - 6.0f * u, c.y - 8.0f * u, Colour (0xff121110), c.x + 24.0f * u, c.y - 8.0f * u, true);
    kb.addColour (0.45, Colour (0xff2b2926));
    g.setGradientFill (kb);
    g.fillEllipse (c.x - 20.0f * u, c.y - 20.0f * u, 40.0f * u, 40.0f * u);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - 20.0f * u, c.y - 20.0f * u, 40.0f * u, 40.0f * u, 0.9f);
    g.setColour (Colours::white.withAlpha (0.18f));
    g.drawEllipse (c.x - 18.0f * u, c.y - 18.0f * u, 36.0f * u, 36.0f * u, 0.9f);

    // indicador
    const juce::Point<float> dir (std::sin (aVal), -std::cos (aVal));
    juce::Path ptr;
    ptr.startNewSubPath (c + dir * (15.0f * u));
    ptr.lineTo (c + dir * (7.0f * u));
    g.setColour (Colour (0xfff4efe3));
    g.strokePath (ptr, juce::PathStrokeType (3.0f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void SegButton::paintButton (juce::Graphics& g, bool, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    juce::Path p;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 9.0f, 9.0f,
                           position == 0, position == 2, position == 0, position == 2);
    Colour fill = on ? Colour (0xff2b2926) : Colour (0xffe4dece);
    if (down) fill = fill.brighter (0.1f);
    g.setColour (fill);
    g.fillPath (p);
    g.setColour (Colour (0xffbdb5a2));
    g.strokePath (p, juce::PathStrokeType (1.0f));
    drawTxt (g, getButtonText(), r.getX(), r.getY(), r.getWidth(), r.getHeight(), makeFont (11.0f, true),
             on ? Colour (0xfff4efe3) : kInk);
}

void PillButton::paintButton (juce::Graphics& g, bool, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (6.0f);
    const bool on = getToggleState();
    const float rad = r.getHeight() * 0.5f;

    if (on)
        for (int i = 6; i >= 1; --i)
        {
            g.setColour (kOrange.withAlpha (0.07f));
            g.fillRoundedRectangle (r.expanded ((float) i), rad + (float) i);
        }
    g.setColour (Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (r.translated (0.0f, down ? 1.0f : 2.0f), rad);

    if (on)
        g.setGradientFill (grad (kOrange2, 0.0f, r.getY(), kOrange, 0.0f, r.getBottom(), false));
    else
        g.setGradientFill (grad (Colour (0xfffbf8ee), 0.0f, r.getY(), Colour (0xffe2dccb), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? Colours::white.withAlpha (0.35f) : Colour (0xffbdb5a2));
    g.drawRoundedRectangle (r, rad, 1.0f);
    drawTxt (g, getButtonText(), r.getX(), r.getY(), r.getWidth(), r.getHeight(), makeFont (11.0f, true, 0.15f),
             on ? Colours::white : kMuted);
}

//==============================================================================
VelvetTapeAudioProcessorEditor::VelvetTapeAudioProcessorEditor (VelvetTapeAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (kW, kH);
    setResizable (false, false);
    setOpaque (true);

    buildBackground();
    buildPlates();
    buildReels();
    buildVU (vuFace[0], "INPUT");
    buildVU (vuFace[1], "OUTPUT");
    buildVUOverlay();

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        const auto& sp = kKnobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setRotaryParameters (1.25f * juce::MathConstants<float>::pi, 2.75f * juce::MathConstants<float>::pi, true);
        k.slider.setMouseDragSensitivity (160);
        addAndMakeVisible (k.slider);
        k.att = std::make_unique<SliderAttachment> (proc.apvts, sp.id, k.slider);

        if (auto* prm = proc.apvts.getParameter (sp.id))
            k.slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));

        k.value.setFont (makeFont (10.5f, false, 0.0f, true));
        k.value.setColour (juce::Label::textColourId, kInk);
        k.value.setJustificationType (juce::Justification::centred);
        k.value.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (k.value);

        auto* kp = &k;
        k.slider.onValueChange = [kp]
        {
            kp->value.setText (kp->slider.getTextFromValue (kp->slider.getValue()), juce::dontSendNotification);
        };
        k.slider.onValueChange();
    }

    makeSeg (speedSeg, "speed", juce::StringArray { "15 IPS", "30 IPS" }, 372, 378, 66);
    makeSeg (headSeg, "headroom", juce::StringArray { "+4 dB", "+6 dB", "+9 dB" }, 372, 432, 66);

    const char* pillNames[3] = { "AUTO-CAL", "HQ MODE", "BYPASS" };
    const char* pillIds[3] = { "autocal", "hq", "bypass" };
    for (size_t i = 0; i < 3; ++i)
    {
        pills[i] = std::make_unique<PillButton> (pillNames[i]);
        addAndMakeVisible (*pills[i]);
        pillAtt[i] = std::make_unique<ButtonAttachment> (proc.apvts, pillIds[i], *pills[i]);
    }

    const auto& presets = vt::getPresets();
    for (size_t i = 0; i < presets.size(); ++i)
        presetBox.addItem (presets[i].name, (int) i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentPreset(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyPreset (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    resized();
    startTimerHz (60);
}

VelvetTapeAudioProcessorEditor::~VelvetTapeAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetTapeAudioProcessorEditor::makeSeg (SegGroup& group, const char* paramId, const juce::StringArray& labels,
                                              int x, int y, int w)
{
    auto* prm = proc.apvts.getParameter (paramId);
    const int n = labels.size();
    for (int i = 0; i < n; ++i)
    {
        auto b = std::make_unique<SegButton> (labels[i], i == 0 ? 0 : (i == n - 1 ? 2 : 1));
        b->setBounds (x + i * w, y, w, 30);
        b->onClick = [prm, i]
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
            prm->endChangeGesture();
        };
        addAndMakeVisible (*b);
        group.btns.push_back (std::move (b));
    }
    SegGroup* gp = &group;
    group.att = std::make_unique<juce::ParameterAttachment> (*prm, [gp] (float v)
    {
        const int idx = (int) std::lround (v);
        for (int i = 0; i < (int) gp->btns.size(); ++i)
            gp->btns[(size_t) i]->setToggleState (i == idx, juce::dontSendNotification);
    });
    group.att->sendInitialUpdate();
}

void VelvetTapeAudioProcessorEditor::resized()
{
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const auto& sp = kKnobs[i];
        knobs[i].slider.setBounds (juce::Rectangle<float> (sp.cx - sp.size * 0.5f, sp.cy - sp.size * 0.5f, sp.size, sp.size).toNearestInt());
        knobs[i].value.setBounds ((int) sp.cx - 35, (int) (sp.cy + sp.size * 0.5f + 14.0f), 70, 14);
    }
    presetBox.setBounds (474, 7, 130, 28);
    for (size_t i = 0; i < pills.size(); ++i)
        if (pills[i] != nullptr)
            pills[i]->setBounds (juce::Rectangle<int> (646, 359 + 42 * (int) i, 148, 34).expanded (6));
}

//==============================================================================
void VelvetTapeAudioProcessorEditor::buildBackground()
{
    bgImg = juce::Image (juce::Image::ARGB, kW * 2, kH * 2, true);
    juce::Graphics g (bgImg);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    g.fillAll (Colour (0xff1c1b19));

    // chasis oscuro texturizado
    g.setColour (Colours::white.withAlpha (0.07f));
    for (int y = 132; y < 338; y += 4)
        for (int x = 0; x < kW; x += 4)
            g.fillRect ((float) x + 0.5f, (float) y + 0.5f, 1.4f, 1.4f);
    {
        juce::ColourGradient vg = grad (Colours::transparentBlack, 410.0f, 235.0f, Colours::black.withAlpha (0.6f), 410.0f + 480.0f, 235.0f, true);
        vg.addColour (0.55, Colours::transparentBlack);
        g.setGradientFill (vg);
        g.fillRect (0, 132, kW, 206);
    }

    // ruta de cinta
    juce::Path tp;
    tp.startNewSubPath (219.0f, 257.0f);
    tp.lineTo (318.0f, 293.0f);
    tp.lineTo (350.0f, 300.0f);
    tp.lineTo (470.0f, 300.0f);
    tp.lineTo (502.0f, 293.0f);
    tp.lineTo (611.0f, 251.0f);
    g.setColour (Colour (0xff2a1d14));
    g.strokePath (tp, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (Colours::white.withAlpha (0.2f));
    g.strokePath (tp, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0.0f, -1.5f));

    // rodillos guía cromados
    for (float rx : { 318.0f, 502.0f })
    {
        g.setColour (Colours::black.withAlpha (0.30f));
        g.fillEllipse (rx - 13.0f + 2.0f, 306.0f - 13.0f + 5.0f, 26.0f, 26.0f);
        juce::ColourGradient rl = grad (Colours::white, rx - 4.5f, 300.5f, Colour (0xff4f4f4f), rx + 19.0f, 300.5f, true);
        rl.addColour (0.5, Colour (0xffb8b8b8));
        g.setGradientFill (rl);
        g.fillEllipse (rx - 13.0f, 293.0f, 26.0f, 26.0f);
        g.setColour (Colour (0xff333333));
        g.drawEllipse (rx - 13.0f, 293.0f, 26.0f, 26.0f, 1.0f);
        g.setColour (Colour (0xff222222));
        g.fillEllipse (rx - 4.0f, 302.0f, 8.0f, 8.0f);
    }

    // bloque de cabezales cromado
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (348.0f, 305.0f, 128.0f, 30.0f, 4.0f);
    g.setGradientFill (chromeGrad (299.0f, 329.0f));
    g.fillRoundedRectangle (346.0f, 299.0f, 128.0f, 30.0f, 4.0f);
    g.setColour (Colour (0xff444444));
    g.drawRoundedRectangle (346.0f, 299.0f, 128.0f, 30.0f, 4.0f, 1.0f);
    for (float hx : { 354.0f, 395.0f, 436.0f })
    {
        g.setGradientFill (chromeGrad (303.0f, 325.0f));
        g.fillRoundedRectangle (hx, 303.0f, 30.0f, 22.0f, 3.0f);
        g.setColour (Colour (0xff555555));
        g.drawRoundedRectangle (hx, 303.0f, 30.0f, 22.0f, 3.0f, 1.0f);
        g.setColour (Colour (0xff222222));
        g.drawLine (hx + 15.0f, 303.0f, hx + 15.0f, 311.0f, 1.6f);
    }
    const juce::Font lf = makeFont (6.5f, false, 0.15f);
    drawTxt (g, "ERASE", 349.0f, 330.0f, 40.0f, 8.0f, lf, Colour (0xff8a8271));
    drawTxt (g, "RECORD", 390.0f, 330.0f, 40.0f, 8.0f, lf, Colour (0xff8a8271));
    drawTxt (g, "REPRO", 431.0f, 330.0f, 40.0f, 8.0f, lf, Colour (0xff8a8271));

    // sombra y grosor de los carretes
    for (float rc : { 160.0f, 660.0f })
    {
        juce::ColourGradient sh = grad (Colours::black.withAlpha (0.65f), rc + 4.0f, 236.0f, Colours::transparentBlack, rc + 4.0f + 116.0f, 236.0f, true);
        sh.addColour (0.84, Colours::black.withAlpha (0.6f));
        g.setGradientFill (sh);
        g.fillEllipse (rc + 4.0f - 116.0f, 236.0f - 116.0f, 232.0f, 232.0f);
        g.setColour (Colour (0xff6d6d69));
        g.fillEllipse (rc + 2.5f - 98.0f, 222.0f + 3.5f - 98.0f, 196.0f, 196.0f);
    }

    // placa de identificación
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (330.0f, 150.0f, 160.0f, 22.0f, 3.0f);
    g.setGradientFill (grad (Colour (0xfff6f1e2), 0.0f, 148.0f, Colour (0xffd9d2bf), 0.0f, 170.0f, false));
    g.fillRoundedRectangle (330.0f, 148.0f, 160.0f, 22.0f, 3.0f);
    g.setColour (kOrange);
    g.fillRect (330.0f, 148.0f, 7.0f, 22.0f);
    drawTxt (g, "VELVET TAPE", 337.0f, 148.0f, 153.0f, 22.0f, makeFont (10.0f, true, 0.3f), kInk);
}

void VelvetTapeAudioProcessorEditor::buildPlates()
{
    plateImg = juce::Image (juce::Image::ARGB, kW * 2, kH * 2, true);
    juce::Graphics g (plateImg);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    // sombras proyectadas sobre el chasis
    g.setGradientFill (grad (Colours::black.withAlpha (0.6f), 0.0f, 132.0f, Colours::transparentBlack, 0.0f, 148.0f, false));
    g.fillRect (0, 132, kW, 16);
    g.setGradientFill (grad (Colours::black.withAlpha (0.6f), 0.0f, 338.0f, Colours::transparentBlack, 0.0f, 322.0f, false));
    g.fillRect (0, 322, kW, 16);

    paintMetal (g, { 0, 0, kW, 132 });
    paintMetal (g, { 0, 338, kW, 162 });
    g.setColour (Colours::white.withAlpha (0.75f));
    g.fillRect (0, 0, kW, 2);
    g.fillRect (0, 338, kW, 2);
    g.setColour (Colours::black.withAlpha (0.30f));
    g.fillRect (0, 130, kW, 2);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (0, 498, kW, 2);

    drawScrew (g, 6.0f, 6.0f);   drawScrew (g, 805.0f, 6.0f);
    drawScrew (g, 6.0f, 485.0f); drawScrew (g, 805.0f, 485.0f);

    // título
    drawEngraved (g, "VelvetTape", 216.0f, 5.0f, 200.0f, 26.0f, makeFont (21.0f, true, 0.02f), kInk, juce::Justification::centredLeft);
    drawTxt (g, "VELVET SUITE  |  by Vidal", 216.0f, 31.0f, 240.0f, 12.0f, makeFont (9.0f, false, 0.2f), kMuted, juce::Justification::centredLeft);

    // rótulos de las perillas
    for (const auto& k : kKnobs)
        drawEngraved (g, k.caption, k.cx - 50.0f, k.cy + k.size * 0.5f + 2.0f, 100.0f, 11.0f, makeFont (8.5f, true, 0.15f), kMuted);

    drawEngraved (g, "TAPE SPEED", 372.0f, 364.0f, 120.0f, 11.0f, makeFont (8.5f, true, 0.15f), kMuted, juce::Justification::centredLeft);
    drawEngraved (g, "HEADROOM", 372.0f, 418.0f, 120.0f, 11.0f, makeFont (8.5f, true, 0.15f), kMuted, juce::Justification::centredLeft);
    drawTxt (g, "ARRASTRA / RUEDA / DOBLE CLIC = RESET", 0.0f, 486.0f, (float) kW, 10.0f, makeFont (8.0f, false, 0.15f), kMuted);
}

void VelvetTapeAudioProcessorEditor::buildReels()
{
    renderReel (reelImg[0], 70, 11);   // carrete de suministro (más cinta)
    renderReel (reelImg[1], 58, 23);   // carrete receptor
    renderReelOverlay (reelOver);
}

void VelvetTapeAudioProcessorEditor::buildVU (juce::Image& img, const juce::String& label) { renderVUFace (img, label); }
void VelvetTapeAudioProcessorEditor::buildVUOverlay() { renderVUOverlay (vuOver); }

//==============================================================================
void VelvetTapeAudioProcessorEditor::drawReel (juce::Graphics& g, float cx, float cy, float angleRad, const juce::Image& img)
{
    const auto t = juce::AffineTransform::scale (0.5f).translated (-100.0f, -100.0f).rotated (angleRad).translated (cx, cy);
    g.drawImageTransformed (img, t, false);
    g.drawImage (reelOver, (int) cx - 100, (int) cy - 100, 200, 200, 0, 0, reelOver.getWidth(), reelOver.getHeight());
}

void VelvetTapeAudioProcessorEditor::drawVU (juce::Graphics& g, int idx, int vx, int vy)
{
    g.drawImage (vuFace[idx], vx, vy, 188, 104, 0, 0, vuFace[idx].getWidth(), vuFace[idx].getHeight());

    g.saveState();
    g.setOrigin (vx, vy);
    g.reduceClipRegion (juce::Rectangle<int> (5, 5, 178, 94));

    const float a = vuAngle[idx];
    const float la = lampAlpha[idx];
    if (la > 0.01f)
    {
        g.setColour (Colour (0xffff3b1f).withAlpha (la * 0.30f));
        g.fillEllipse (158.0f, 8.0f, 16.0f, 16.0f);
        g.setColour (Colour (0xffff3b1f).withAlpha (la));
        g.fillEllipse (162.0f, 12.0f, 8.0f, 8.0f);
    }

    juce::Path needle;
    needle.startNewSubPath (94.0f, 98.0f);
    needle.lineTo (94.0f, 28.0f);
    const auto rot = juce::AffineTransform::rotation (juce::degreesToRadians (a), 94.0f, 98.0f);
    const auto sh = rot.followedBy (juce::AffineTransform::translation (3.0f + a * 0.05f, 3.0f));
    g.setColour (Colours::black.withAlpha (0.12f));
    g.strokePath (needle, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), sh);
    g.setColour (Colours::black.withAlpha (0.28f));
    g.strokePath (needle, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), sh);
    g.setColour (Colour (0xff1a1410));
    g.strokePath (needle, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), rot);
    g.restoreState();

    g.drawImage (vuOver, vx, vy, 188, 104, 0, 0, vuOver.getWidth(), vuOver.getHeight());
}

void VelvetTapeAudioProcessorEditor::drawReadout (juce::Graphics& g)
{
    const bool byp = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const float alpha = byp ? 0.35f : 1.0f;
    const auto f = makeFont (11.0f, false, 0.0f, true);
    for (int i = 0; i < 4; ++i)
    {
        const float y = 184.0f + 15.0f * (float) i;
        for (auto o : { juce::Point<float> (-1.0f, 0.0f), juce::Point<float> (1.0f, 0.0f), juce::Point<float> (0.0f, -1.0f), juce::Point<float> (0.0f, 1.0f) })
            drawTxt (g, rd[i], 270.0f + o.x, y + o.y, 280.0f, 15.0f, f, kOrange2.withAlpha (0.18f * alpha));
        drawTxt (g, rd[i], 270.0f, y, 280.0f, 15.0f, f, kOrange2.withAlpha (alpha));
    }
}

void VelvetTapeAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (bgImg, 0, 0, kW, kH, 0, 0, bgImg.getWidth(), bgImg.getHeight());
    drawReel (g, 160.0f, 222.0f, rotL, reelImg[0]);
    drawReel (g, 660.0f, 222.0f, rotR, reelImg[1]);
    g.drawImage (plateImg, 0, 0, kW, kH, 0, 0, plateImg.getWidth(), plateImg.getHeight());
    drawVU (g, 0, 14, 11);
    drawVU (g, 1, 618, 11);
    drawReadout (g);
}

//==============================================================================
void VelvetTapeAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    float dt = lastMs > 0.0 ? (float) ((now - lastMs) * 0.001) : (1.0f / 60.0f);
    lastMs = now;
    dt = juce::jlimit (0.001f, 0.05f, dt);
    tAnim += dt;

    auto prm = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool is30 = prm ("speed") > 0.5f;
    const float wowAmt = prm ("wow") * 0.01f;

    // carretes: 15 IPS ~ 95 grados/s, 30 IPS ~ 190 grados/s, con inestabilidad de wow & flutter
    speedCur += ((is30 ? 1.0f : 0.0f) - speedCur) * juce::jmin (1.0f, dt * 3.0f);
    const float wv = 1.0f + wowAmt * (0.35f * std::sin (tAnim * 7.0f) + 0.15f * std::sin (tAnim * 23.0f + 1.0f));
    runCur += ((proc.isHostPlaying() ? 1.0f : 0.0f) - runCur) * juce::jmin (1.0f, dt * 2.5f);   // arranque/frenado suave
    if (runCur < 0.002f) runCur = 0.0f;
    const float dps = (95.0f + 95.0f * speedCur) * wv * runCur;
    rotL = std::fmod (rotL - juce::degreesToRadians (dps * dt), juce::MathConstants<float>::twoPi);
    rotR = std::fmod (rotR - juce::degreesToRadians (dps * dt * 1.2f), juce::MathConstants<float>::twoPi);

    // vúmetros balísticos (resorte amortiguado, ligero sobreimpulso)
    auto& d = proc.getDSP();
    const float ms[2] = { d.vuIn.load(), d.vuOut.load() };
    for (int i = 0; i < 2; ++i)
    {
        const float db = juce::Decibels::gainToDecibels (std::sqrt (ms[i]), -120.0f) + 14.0f;   // 0 VU = -14 dBFS RMS
        const float target = juce::jlimit (0.0f, 1.06f, std::pow (10.0f, db / 20.0f) / 1.4125f);
        const float w0 = 11.0f, z = 0.85f, h = dt * 0.5f;
        for (int s = 0; s < 2; ++s)
        {
            const float acc = w0 * w0 * (target - vuPos[i]) - 2.0f * z * w0 * vuVel[i];
            vuVel[i] += acc * h;
            vuPos[i] += vuVel[i] * h;
        }
        vuPos[i] = juce::jlimit (0.0f, 1.08f, vuPos[i]);
        vuAngle[i] = -48.0f + vuPos[i] * 96.0f;
    }
    const float lampT0 = juce::jlimit (0.0f, 1.0f, (d.peakIn.load() - 0.7f) * 5.0f);
    const float lampT1 = juce::jlimit (0.0f, 1.0f, (d.satAmt.load() - 0.12f) * 5.0f);
    lampAlpha[0] += (lampT0 - lampAlpha[0]) * 0.25f;
    lampAlpha[1] += (lampT1 - lampAlpha[1]) * 0.25f;

    // lectura central
    auto sgn = [] (float v, int dp) { return (v >= 0.0f ? juce::String ("+") : juce::String()) + juce::String (v, dp); };
    auto dbs = [] (float m)
    {
        const float v = juce::Decibels::gainToDecibels (std::sqrt (m), -100.0f);
        return v <= -99.0f ? juce::String ("-inf") : juce::String (v, 1);
    };
    const int head = (int) std::lround (prm ("headroom"));
    const float s = is30 ? 1.0f : 0.0f;
    const float lf = 2.5f + (0.5f - 2.5f) * s + prm ("low");
    const float hf = prm ("bias") * 0.01f * 2.0f * 3.0f + (-1.5f + (0.4f + 1.5f) * s) + prm ("high");
    const bool hq = prm ("hq") > 0.5f, byp = prm ("bypass") > 0.5f, autoCal = prm ("autocal") > 0.5f;
    const juce::String osTxt = proc.getSampleRate() >= 88200.0 ? "2x" : "4x";

    rd[0] = juce::String (is30 ? 30 : 15) + " IPS  |  HEADROOM +" + juce::String (head == 0 ? 4 : (head == 1 ? 6 : 9)) + " dB";
    rd[1] = "SAT " + juce::String (juce::roundToInt (d.satAmt.load() * 100.0f)) + "%  |  LF " + sgn (lf, 1) + "  HF " + sgn (hf, 1) + " dB";
    rd[2] = byp ? juce::String ("BYPASS")
                : juce::String (autoCal ? "AUTO-CAL ON" : "AUTO-CAL OFF") + (hq ? "  |  HQ " + osTxt + " OS" : juce::String());
    rd[3] = "IN " + dbs (ms[0]) + "  |  OUT " + dbs (ms[1]) + " dBFS";

    repaint (60, 122, 200, 200);
    repaint (560, 122, 200, 200);
    repaint (14, 11, 188, 104);
    repaint (618, 11, 188, 104);
    repaint (270, 184, 280, 62);
}
