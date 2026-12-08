#pragma once
#include <map>
// Scattered - deep-space look: near-black sky, violet Nebula, solar-orange Corona, cyan Pulsar.

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
const juce::Colour sky      { 0xff05060f };
const juce::Colour panel    { 0xc00c1028 };
const juce::Colour panelHi  { 0xff151a3c };
const juce::Colour line     { 0x30a0b0ff };
const juce::Colour text     { 0xffe9ebff };
const juce::Colour dim      { 0xff9aa0d0 };
const juce::Colour nebula   { 0xffb18cff };
const juce::Colour corona   { 0xffff8a3d };
const juce::Colour pulsar   { 0xff3de0ff };
const juce::Colour global   { 0xffe9ebff };
const juce::Colour danger   { 0xffff6a8a };
const juce::Colour good     { 0xff7dffb0 };

inline juce::Colour forSection (int s)
{
    switch (s) { case 1: return nebula; case 2: return corona; case 3: return pulsar; default: return global; }
}

inline juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }

// ---------------------------------------------------------------------------------------------- surfaces
// Fine speckle texture, tiled over panels so they read as a material rather than flat colour.
// Held in a SharedResourcePointer, so it is created with the first open window and freed with the last one: no static
// juce::Image lives past the plugin being removed (a static image destroyed at DLL unload crashed hosts).
struct NoiseTextureHolder
{
    juce::Image img;
    NoiseTextureHolder() : img (juce::Image::ARGB, 128, 128, true, juce::SoftwareImageType())
    {
        juce::Random rng (42);
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
            {
                const float v = rng.nextFloat();
                if (v < 0.5f) img.setPixelAt (x, y, juce::Colours::white.withAlpha (rng.nextFloat() * 0.035f));
                else          img.setPixelAt (x, y, juce::Colours::black.withAlpha (rng.nextFloat() * 0.06f));
            }
    }
};
inline juce::Image noiseTexture()
{
    juce::SharedResourcePointer<NoiseTextureHolder> holder;
    return holder->img;
}

// Cheap two-layer offset shadow for widgets that repaint often (DropShadow blurs on every paint, which is slow).
inline void softShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float alpha = 0.5f)
{
    g.setColour (juce::Colours::black.withAlpha (alpha * 0.45f)); g.fillRoundedRectangle (r.translated (0, 2.5f).expanded (2.0f), radius + 2.0f);
    g.setColour (juce::Colours::black.withAlpha (alpha * 0.7f));  g.fillRoundedRectangle (r.translated (0, 1.5f).expanded (0.5f), radius + 0.5f);
}

// Deep-space background: navy gradient, coloured nebula clouds, a starfield with a few bright flared stars, and a vignette.
inline void paintSky (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0f2a), r.getX(), r.getY(), juce::Colour (0xff03040b), r.getX(), r.getBottom(), false));
    g.fillRect (r);
    auto cloud = [&] (float fx, float fy, float rad, juce::Colour c)
    {
        juce::ColourGradient gr (c, r.getX() + r.getWidth() * fx, r.getY() + r.getHeight() * fy,
                                 c.withAlpha (0.0f), r.getX() + r.getWidth() * fx + rad, r.getY() + r.getHeight() * fy, true);
        g.setGradientFill (gr); g.fillRect (r);
    };
    cloud (0.18f, 0.25f, r.getWidth() * 0.35f, juce::Colour (0x307a4cff));
    cloud (0.82f, 0.15f, r.getWidth() * 0.30f, juce::Colour (0x2622b8e0));
    cloud (0.62f, 0.85f, r.getWidth() * 0.35f, juce::Colour (0x1cff7a3c));
    cloud (0.50f, 0.45f, r.getWidth() * 0.50f, juce::Colour (0x1a3b2a8a));
    juce::Random rng (1977);
    for (int i = 0; i < 520; ++i)
    {
        const float x = r.getX() + rng.nextFloat() * r.getWidth(), y = r.getY() + rng.nextFloat() * r.getHeight();
        const float s = 0.4f + rng.nextFloat() * 1.2f;
        g.setColour (juce::Colour (0xffdfe5ff).withAlpha (0.06f + rng.nextFloat() * 0.3f));
        g.fillEllipse (x, y, s, s);
    }
    for (int i = 0; i < 14; ++i)   // bright stars with a soft halo and a cross flare
    {
        const float x = r.getX() + rng.nextFloat() * r.getWidth(), y = r.getY() + rng.nextFloat() * r.getHeight();
        const float s = 2.0f + rng.nextFloat() * 2.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), x, y, juce::Colours::white.withAlpha (0.0f), x + s * 4, y, true));
        g.fillEllipse (x - s * 4, y - s * 4, s * 8, s * 8);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillRect (x - s * 3, y - 0.4f, s * 6, 0.8f); g.fillRect (x - 0.4f, y - s * 3, 0.8f, s * 6);
        g.setColour (juce::Colours::white); g.fillEllipse (x - s * 0.35f, y - s * 0.35f, s * 0.7f, s * 0.7f);
    }
    juce::ColourGradient vig (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(), juce::Colours::black.withAlpha (0.55f), r.getX(), r.getY(), true);
    g.setGradientFill (vig); g.fillRect (r);
}

// Raised module panel: soft drop shadow, lit-from-above gradient body, speckle texture, glossy top edge,
// and a header band with a glowing accent bar.
inline void paintPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, const juce::String& title)
{
    const float rad = 10.0f;
    juce::Path body; body.addRoundedRectangle (r, rad);
    juce::DropShadow (juce::Colours::black.withAlpha (0.65f), 18, { 0, 6 }).drawForPath (g, body);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xf0141a40), r.getX(), r.getY(), juce::Colour (0xf0070918), r.getX(), r.getBottom(), false));
    g.fillPath (body);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (body);
        g.setTiledImageFill (noiseTexture(), 0, 0, 1.0f);
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY() + 60.0f, false));
        g.fillRect (r.withHeight (60.0f));
    }
    if (title.isNotEmpty())
    {
        auto band = r.withHeight (28.0f);
        juce::Path p; p.addRoundedRectangle (band.getX(), band.getY(), band.getWidth(), band.getHeight(), rad, rad, true, true, false, false);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff222a5c), band.getX(), band.getY(), juce::Colour (0xff111536), band.getX(), band.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawHorizontalLine ((int) band.getY() + 1, band.getX() + rad, band.getRight() - rad);
        // glowing accent bar
        auto bar = juce::Rectangle<float> (band.getX() + 10.0f, band.getCentreY() - 6.0f, 3.5f, 12.0f);
        g.setColour (accent.withAlpha (0.35f)); g.fillRoundedRectangle (bar.expanded (3.0f), 4.0f);
        g.setColour (accent); g.fillRoundedRectangle (bar, 1.75f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.setFont (font (12.5f, true));
        g.drawText (title.toUpperCase(), band.withTrimmedLeft (22.0f).translated (0, 1), juce::Justification::centredLeft);
        g.setColour (text);
        g.drawText (title.toUpperCase(), band.withTrimmedLeft (22.0f), juce::Justification::centredLeft);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawHorizontalLine ((int) band.getBottom(), band.getX(), band.getRight());
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a4486), r.getX(), r.getY(), juce::Colour (0xff12163a), r.getX(), r.getBottom(), false));
    g.strokePath (body, juce::PathStrokeType (1.0f));
}

// Recessed glass "screen" for displays (envelopes, scopes, XY, readouts): dark inset with inner shadow and a faint reflection.
inline void paintScreen (juce::Graphics& g, juce::Rectangle<float> r, float rad = 8.0f, bool round = false)
{
    juce::Path p;
    if (round) p.addEllipse (r); else p.addRoundedRectangle (r, rad);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff020309), r.getX(), r.getY(), juce::Colour (0xff0b0f28), r.getX(), r.getBottom(), false));
    g.fillPath (p);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (p);
        for (int i = 0; i < 4; ++i)   // inner shadow from the top
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f - i * 0.05f));
            if (round) g.drawEllipse (r.reduced ((float) i), 2.0f); else g.drawRoundedRectangle (r.reduced ((float) i).translated (0, 1.0f), rad, 2.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.45f, false));
        g.fillRect (r.withHeight (r.getHeight() * 0.45f));
    }
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    if (round) g.drawEllipse (r.expanded (1.0f), 1.0f); else g.drawRoundedRectangle (r.expanded (1.0f), rad + 1.0f, 1.0f);
}

// Soft glow behind a shape (bloom), drawn as stacked strokes.
inline void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float width)
{
    for (int k = 4; k >= 1; --k)
    {
        g.setColour (c.withAlpha (0.045f * (float) (5 - k)));
        g.strokePath (p, juce::PathStrokeType (width + (float) k * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, sky);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, panelHi);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::outlineColourId, line);
        setColour (juce::ComboBox::arrowColourId, dim);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0d1030));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2a2f66));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, panelHi);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, sky);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d1030));
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, line);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff0d1030));
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::AlertWindow::outlineColourId, line);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0d1030));
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff070917));
    }

    // Glossy 3D knob: glowing value ring, tick marks, drop shadow, knurled metal skirt, domed cap with a specular highlight.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override
    {
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
        const bool on = s.isEnabled();
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float size = juce::jmin (r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre (size, size);
        const auto c = r.getCentre();
        const float R = size * 0.5f - 1.0f;
        const float t = juce::jlimit (2.5f, 5.0f, size * 0.065f);
        const float ang = start + pos * (end - start);

        // ring groove
        juce::Path track; track.addCentredArc (c.x, c.y, R - t * 0.5f, R - t * 0.5f, 0, start, end, true);
        g.setColour (juce::Colour (0xff04050d));
        g.strokePath (track, juce::PathStrokeType (t + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xff1a1f45));
        g.strokePath (track, juce::PathStrokeType (t - 0.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value ring with bloom
        const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
        const float from = bipolar ? (start + end) * 0.5f : start;
        if (std::abs (ang - from) > 0.01f)
        {
            juce::Path val; val.addCentredArc (c.x, c.y, R - t * 0.5f, R - t * 0.5f, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
            glowStroke (g, val, on ? accent : accent.withAlpha (0.3f), t - 0.5f);
            g.setColour (juce::Colours::white.withAlpha (on ? 0.35f : 0.1f));
            g.strokePath (val, juce::PathStrokeType (juce::jmax (0.8f, t * 0.25f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // body + cap: static artwork, rendered once per size and screen scale, then blitted (was the main GUI CPU cost)
        const float Rb = R - t - 3.0f;
        const float Rc = Rb * 0.76f;
        {
            const float px = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            const float pad = Rb * 0.5f + 4.0f;
            const auto& img = knobBody (size, Rb, pad, px);
            g.drawImage (img, juce::Rectangle<float> (c.x - Rb - pad, c.y - Rb - pad, (Rb + pad) * 2.0f, (Rb + pad) * 2.0f));
        }

        // glowing pointer
        juce::Path ptr; ptr.startNewSubPath (c.getPointOnCircumference (Rc * 0.30f, ang)); ptr.lineTo (c.getPointOnCircumference (Rc * 0.86f, ang));
        glowStroke (g, ptr, on ? accent.brighter (0.4f) : dim, juce::jmax (1.6f, size * 0.03f));
        const auto tip = c.getPointOnCircumference (Rc * 0.86f, ang);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.4f)); g.fillEllipse (tip.x - 1.3f, tip.y - 1.3f, 2.6f, 2.6f);
    }

    // Cache of rendered knob bodies, owned by this LookAndFeel (one per editor), so nothing outlives the plugin window.
    std::map<int, juce::Image> knobCache;
    const juce::Image& knobBody (float size, float Rb, float pad, float px)
    {
        const int key = juce::roundToInt (size * 4.0f) * 64 + juce::jlimit (0, 63, juce::roundToInt (px * 8.0f));
        if (auto it = knobCache.find (key); it != knobCache.end()) return it->second;
        if (knobCache.size() > 48) knobCache.clear();
        const int pxDim = juce::jmax (4, juce::roundToInt ((Rb + pad) * 2.0f * px));
        juce::Image im (juce::Image::ARGB, pxDim, pxDim, true);
        {
            juce::Graphics g (im);
            g.addTransform (juce::AffineTransform::scale ((float) pxDim / ((Rb + pad) * 2.0f)));
            const juce::Point<float> c (Rb + pad, Rb + pad);
            const float Rc = Rb * 0.76f;
            // body: drop shadow + knurled metal skirt
            juce::Path bodyP; bodyP.addEllipse (c.x - Rb, c.y - Rb, Rb * 2, Rb * 2);
            juce::DropShadow (juce::Colours::black.withAlpha (0.85f), juce::jmax (4, (int) (size * 0.14f)), { 0, juce::jmax (2, (int) (size * 0.05f)) }).drawForPath (g, bodyP);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a6299), c.x, c.y - Rb, juce::Colour (0xff10132c), c.x, c.y + Rb, false));
            g.fillPath (bodyP);
            const int ridges = juce::jlimit (24, 60, (int) (Rb * 1.6f));
            for (int i = 0; i < ridges; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / (float) ridges;
                const float lit = 0.5f + 0.5f * -std::cos (a);          // top of the knob catches the light
                g.setColour ((i % 2 ? juce::Colours::black.withAlpha (0.35f) : juce::Colours::white.withAlpha (0.05f + 0.12f * lit)));
                g.drawLine (juce::Line<float> (c.getPointOnCircumference (Rb * 0.80f, a), c.getPointOnCircumference (Rb - 0.5f, a)), 1.0f);
            }
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.strokePath (bodyP, juce::PathStrokeType (1.0f));

            // domed cap with specular highlight
            juce::ColourGradient cap (juce::Colour (0xff353d78), c.x - Rc * 0.3f, c.y - Rc * 0.8f, juce::Colour (0xff0a0d24), c.x + Rc * 0.3f, c.y + Rc, false);
            g.setGradientFill (cap); g.fillEllipse (c.x - Rc, c.y - Rc, Rc * 2, Rc * 2);
            g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (c.x - Rc, c.y - Rc, Rc * 2, Rc * 2, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawEllipse (c.x - Rc + 0.8f, c.y - Rc + 0.8f, Rc * 2 - 1.6f, Rc * 2 - 1.6f, 0.8f);
            juce::ColourGradient spec (juce::Colours::white.withAlpha (0.28f), c.x, c.y - Rc, juce::Colours::white.withAlpha (0.0f), c.x, c.y, false);
            g.setGradientFill (spec); g.fillEllipse (c.x - Rc * 0.66f, c.y - Rc * 0.92f, Rc * 1.32f, Rc * 0.8f);

        }
        return knobCache[key] = im;
    }

    // Recessed glowing bar (ParamHSlider) and a 3D thumb for plain horizontal sliders.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const auto accent = s.findColour (juce::Slider::trackColourId).withAlpha (1.0f);
        if (style == juce::Slider::LinearBar)
        {
            paintScreen (g, r.reduced (0.5f), 5.0f);
            auto fill = r.reduced (2.0f).withRight (juce::jlimit (r.getX() + 2.0f, r.getRight() - 2.0f, pos));
            if (fill.getWidth() > 1.0f)
            {
                g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.25f), fill.getX(), 0, accent.withAlpha (0.75f), fill.getRight(), 0, false));
                g.fillRoundedRectangle (fill, 4.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), 0, fill.getY(), juce::Colours::white.withAlpha (0.0f), 0, fill.getCentreY(), false));
                g.fillRoundedRectangle (fill.withHeight (fill.getHeight() * 0.5f), 4.0f);
                juce::Path edge; edge.startNewSubPath (fill.getRight(), fill.getY() + 2); edge.lineTo (fill.getRight(), fill.getBottom() - 2);
                glowStroke (g, edge, accent.brighter (0.5f), 2.0f);
            }
            return;
        }
        const float cy = r.getCentreY();
        auto track = juce::Rectangle<float> (r.getX() + 6, cy - 3, r.getWidth() - 12, 6);
        paintScreen (g, track, 3.0f);
        g.setColour (accent.withAlpha (0.8f)); g.fillRoundedRectangle (track.withRight (pos), 3.0f);
        juce::Path knob; knob.addEllipse (pos - 7, cy - 7, 14, 14);
        softShadow (g, { pos - 7, cy - 7, 14, 14 }, 7.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8ddff), pos, cy - 7, juce::Colour (0xff4a5288), pos, cy + 7, false));
        g.fillPath (knob);
        g.setColour (accent); g.drawEllipse (pos - 7, cy - 7, 14, 14, 1.2f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
        const bool on = b.getToggleState();
        const float rr = juce::jmin (6.0f, r.getHeight() * 0.5f);
        juce::Path p; p.addRoundedRectangle (r, rr);
        if (! down) softShadow (g, r, rr);
        if (on)
        {
            g.setColour (accent.withAlpha (0.25f)); g.fillRoundedRectangle (r.expanded (2.0f), rr + 2.0f);   // outer glow
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.35f), 0, r.getY(), accent.darker (0.35f), 0, r.getBottom(), false));
        }
        else
        {
            const auto top = down ? juce::Colour (0xff161b3d) : over ? juce::Colour (0xff2e3670) : juce::Colour (0xff262d5e);
            const auto bot = down ? juce::Colour (0xff20275a) : juce::Colour (0xff0f1330);
            g.setGradientFill (juce::ColourGradient (top, 0, r.getY(), bot, 0, r.getBottom(), false));
        }
        g.fillPath (p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (on ? 0.30f : 0.10f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
        g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.5f).reduced (1.0f, 0.5f), rr);
        g.setColour (on ? accent.brighter (0.5f) : juce::Colour (0xff3a4486)); g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (14.0f, (float) h * 0.55f), true); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff262d5e), 0, r.getY(), juce::Colour (0xff0f1330), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
        g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.5f), 6.0f);
        g.setColour (juce::Colour (0xff3a4486)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
        juce::ignoreUnused (box);
        juce::Path arrow; const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (dim); g.fillPath (arrow);
    }
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (14.0f, (float) b.getHeight() * 0.55f)); }
    juce::Font getPopupMenuFont() override                   { return font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override        { return l.getFont(); }
};
} // namespace theme
