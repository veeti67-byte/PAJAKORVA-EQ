#include "MemeCharacters.h"
#include "Assets.h"

using namespace juce;

namespace
{
const Colour ink (0xff1a0d2e);

void memeText (Graphics& g, const String& text, Rectangle<float> r, float h, Colour fill = Colours::white,
               Justification j = Justification::centred)
{
    g.setFont (Font ("Impact", h, Font::plain));
    g.setColour (Colours::black);
    const float o = jmax (1.0f, h * 0.07f);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            if (dx != 0 || dy != 0)
                g.drawText (text, r.translated ((float) dx * o, (float) dy * o), j, false);
    g.setColour (fill);
    g.drawText (text, r, j, false);
}

void sweatDrop (Graphics& g, float x, float y, float size)
{
    Path d;
    d.startNewSubPath (x, y - size);
    d.quadraticTo (x + size * 0.9f, y + size * 0.2f, x, y + size);
    d.quadraticTo (x - size * 0.9f, y + size * 0.2f, x, y - size);
    g.setColour (Colour (0xff7fdcff));
    g.fillPath (d);
    g.setColour (ink);
    g.strokePath (d, PathStrokeType (1.6f));
}


// One head, stretched / sheared by the caller. tint > 0 flushes it red (chaos).
void drawHead (Graphics& g, float sx, float sy, float skew, float tint)
{
    const auto& img = Assets::head();
    if (! img.isValid())
        return;

    const float h = 170.0f, w = h * (float) img.getWidth() / (float) img.getHeight();
    const Rectangle<float> r (-w * 0.5f, -h * 0.5f, w, h);

    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::scale (sx, sy).sheared (skew, 0.0f));
    g.setOpacity (1.0f);
    g.drawImage (img, r);
    if (tint > 0.0f)
    {
        g.setColour (Colour (0xffff1f4b).withAlpha (tint));
        g.drawImage (img, r, RectanglePlacement::stretchToFit, true);   // red silhouette over the head
    }
}

float chaosTint (float chaos) { return chaos > 0.3f ? jmin (0.5f, (chaos - 0.3f) * 0.6f) : 0.0f; }
} // namespace

//==============================================================================
void MemeWorld::update (const MemeInputs& in, float dt)
{
    time += dt;

    auto smooth = [] (float& s, float target, float up, float down) { s += (target - s) * (target > s ? up : down); };
    smooth (bassE, in.bassEnergy, 0.6f, 0.15f);
    smooth (midE,  in.midEnergy,  0.6f, 0.15f);
    smooth (highE, in.highEnergy, 0.6f, 0.15f);

    // "drive": how excited a character is. Audio energy + EQ boost/cut in its region.
    auto drive = [] (float e, float db) { return jlimit (0.0f, 1.6f, 0.3f + 0.55f * e + 0.5f * (db / 18.0f)); };
    puff.step    (drive (bassE, in.bassDb), dt);
    stretch.step (drive (midE,  in.midDb),  dt);
    eyes.step    (drive (highE, in.highDb), dt);

    const float targetChaos = jlimit (0.0f, 1.5f, (in.maxBoostDb - 5.0f) / 13.0f) * in.chaosSetting;
    smooth (chaos, targetChaos, 0.2f, 0.08f);
    disturb += (in.disturbance - disturb) * 0.3f;

    hasLook = in.hasLook;
    look = in.look;

    captionTimer -= dt;
    if (captionTimer <= 0.0f)
    {
        captionTimer = 1.0f + rng.nextFloat() * 0.8f;
        captionIdx++;
        captionPos = { 0.15f + rng.nextFloat() * 0.7f, 0.15f + rng.nextFloat() * 0.6f };
        captionAngle = (rng.nextFloat() - 0.5f) * 0.35f;
    }
}

//==============================================================================
void MemeWorld::draw (Graphics& g, Rectangle<float> plot, float alpha)
{
    const float unit = jmin (plot.getHeight() * 0.5f, plot.getWidth() * 0.22f);
    const float s = unit / 130.0f;
    const float cy = plot.getCentreY() + plot.getHeight() * 0.04f;

    Graphics::ScopedSaveState ss (g);

    // whole-world screen shake at high chaos
    const float shake = chaos * unit * 0.03f;
    g.addTransform (AffineTransform::translation (std::sin (time * 53.0f) * shake, std::cos (time * 61.0f) * shake));

    drawBorbo    (g, { plot.getX() + plot.getWidth() * 0.15f, cy }, s, alpha);
    drawStretcho (g, { plot.getX() + plot.getWidth() * 0.52f, cy }, s, alpha);
    drawGogga    (g, { plot.getX() + plot.getWidth() * 0.87f, cy }, s, alpha);

    if (chaos > 0.25f)
    {
        // red panic vignette
        ColourGradient vg (Colours::transparentBlack, plot.getCentreX(), plot.getCentreY(),
                           Colour (0xffff1f4b).withAlpha (jmin (0.45f, chaos * 0.5f)), plot.getX(), plot.getY(), true);
        g.setGradientFill (vg);
        g.fillRect (plot);
        drawCaptions (g, plot, unit);
    }
}

void MemeWorld::drawCaptions (Graphics& g, Rectangle<float> plot, float unit)
{
    static const char* lines[] = { "MY EARS", "SKILL ISSUE", "TOO MUCH BASS", "BRUH", "MIX IS COOKED",
                                   "AAAAAAAA", "NOT STONKS", "DELETE THIS", "WHY", "SIR PLEASE" };
    const int n = (int) (sizeof (lines) / sizeof (lines[0]));
    const float a = jlimit (0.0f, 1.0f, (chaos - 0.25f) * 2.0f) * 0.85f;

    Graphics::ScopedSaveState ss (g);
    const auto p = Point<float> (plot.getX() + plot.getWidth() * captionPos.x, plot.getY() + plot.getHeight() * captionPos.y);
    g.addTransform (AffineTransform::rotation (captionAngle, p.x, p.y));
    g.beginTransparencyLayer (a);
    memeText (g, lines[captionIdx % n], Rectangle<float> (300.0f, unit * 0.3f).withCentre (p), unit * 0.24f);
    g.endTransparencyLayer();
}

//==============================================================================
// The three characters are all the same head. What differs is how each one reacts:
//   bass  - the head inflates sideways
//   mids  - the head stretches and wobbles
//   highs - the head swells, and droops asleep when the highs are cut
//==============================================================================
void MemeWorld::drawBorbo (Graphics& g, Point<float> c, float s, float alpha)
{
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::scale (s).translated (c.x, c.y));

    const float pf = jmax (0.0f, puff.x);
    const float jit = chaos * 3.0f;
    g.addTransform (AffineTransform::rotation (chaos * 0.12f * std::sin (time * 13.0f))
                        .scaled (1.0f + chaos * 0.08f * std::sin (time * 18.0f))
                        .translated (std::sin (time * 37.0f) * jit, std::cos (time * 43.0f) * jit));

    g.beginTransparencyLayer (alpha);

    // bass shock rings
    for (int k = 0; k < 3; ++k)
    {
        const float ph = std::fmod (time * 1.6f + (float) k / 3.0f, 1.0f);
        g.setColour (Colour (0xffff5ec4).withAlpha ((1.0f - ph) * 0.45f * jlimit (0.0f, 1.0f, bassE + 0.2f)));
        const float r = 60.0f + ph * 90.0f * (0.4f + bassE);
        g.drawEllipse (-r, 6.0f - r * 0.85f, r * 2.0f, r * 1.7f, 4.0f);
    }

    drawHead (g, 0.85f + pf * 0.28f, 1.0f - pf * 0.07f, 0.0f, chaosTint (chaos));

    if (chaos > 0.3f)
    {
        const float wob = std::fmod (time * 2.0f, 1.0f);
        sweatDrop (g, -62.0f, -40.0f + wob * 24.0f, 7.0f);
        sweatDrop (g,  64.0f, -30.0f + std::fmod (wob + 0.5f, 1.0f) * 24.0f, 6.0f);
    }

    g.endTransparencyLayer();
}

void MemeWorld::drawStretcho (Graphics& g, Point<float> c, float s, float alpha)
{
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::scale (s).translated (c.x, c.y));

    const float st = jmax (0.0f, stretch.x);
    const float wob = 0.25f + disturb * 1.2f + st * 0.3f + chaos;
    const float jit = chaos * 3.0f;
    g.addTransform (AffineTransform::rotation (chaos * 0.1f * std::sin (time * 11.0f))
                        .translated (std::sin (time * 41.0f) * jit, std::cos (time * 39.0f) * jit));

    const float sy = 0.8f + 0.7f * st;
    const float sx = 1.1f - 0.3f * jmin (st, 1.5f);
    const float skew = std::sin (time * 7.5f) * 0.10f * wob;

    g.beginTransparencyLayer (alpha);
    drawHead (g, sx, sy, skew, chaosTint (chaos));

    if (chaos > 0.3f)
        sweatDrop (g, 0.0f, -100.0f + std::fmod (time * 2.0f, 1.0f) * 30.0f, 6.0f);

    g.endTransparencyLayer();
}

void MemeWorld::drawGogga (Graphics& g, Point<float> c, float s, float alpha)
{
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::scale (s).translated (c.x, c.y));

    const float e = jmax (0.0f, eyes.x);
    const float jit = chaos * 3.0f;
    g.addTransform (AffineTransform::rotation (chaos * 0.12f * std::sin (time * 15.0f))
                        .scaled (1.0f + chaos * 0.08f * std::sin (time * 16.0f))
                        .translated (std::sin (time * 47.0f) * jit, std::cos (time * 35.0f) * jit));

    const float sleepy = jlimit (0.0f, 1.0f, (0.45f - e) / 0.45f);
    const float k = 0.9f + jmin (e, 1.4f) * 0.22f;

    g.beginTransparencyLayer (alpha);

    {
        // sleepy: the head droops and nods
        Graphics::ScopedSaveState nod (g);
        g.addTransform (AffineTransform::rotation (sleepy * 0.35f * std::sin (time * 1.2f) + sleepy * 0.25f)
                            .translated (0.0f, sleepy * 14.0f));
        drawHead (g, k, k, 0.0f, chaosTint (chaos));
    }

    if (sleepy > 0.5f)
    {
        for (int i = 0; i < 3; ++i)
        {
            const float ph = std::fmod (time * 0.6f + (float) i / 3.0f, 1.0f);
            memeText (g, i == 1 ? "Z" : "z", Rectangle<float> (30.0f, 30.0f).withCentre ({ 62.0f + ph * 16.0f, -34.0f - ph * 40.0f }),
                      14.0f + (float) i * 4.0f);
        }
    }
    else if (e > 1.1f)
    {
        // sparkles
        g.setColour (Colours::white.withAlpha (0.5f + 0.5f * std::sin (time * 20.0f)));
        for (int side = -1; side <= 1; side += 2)
        {
            const float sx = (float) side * 60.0f, sy = -60.0f;
            g.drawLine (sx - 8.0f, sy, sx + 8.0f, sy, 2.5f);
            g.drawLine (sx, sy - 8.0f, sx, sy + 8.0f, 2.5f);
        }
    }

    g.endTransparencyLayer();
}
