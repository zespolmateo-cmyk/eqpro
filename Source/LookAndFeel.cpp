#include "LookAndFeel.h"
#include <cmath>

namespace meq::ui
{
using namespace juce;

Colour col::band (int i)       { return Colour::fromHSV (std::fmod ((float) i / 12.0f * 0.95f, 1.0f), 0.72f, 1.0f, 1.0f); }
Colour col::pitchClass (int p) { return Colour::fromHSV ((float) (((p % 12) + 12) % 12) / 12.0f, 0.75f, 1.0f, 1.0f); }
Colour col::rainbow (float t)  { return Colour::fromHSV (jlimit (0.0f, 1.0f, t) * 0.83f, 0.78f, 1.0f, 1.0f); }

Font font (float h, bool bold)  { return Font (FontOptions (h, bold ? Font::bold : Font::plain)); }

void drawPanel (Graphics& g, Rectangle<float> r, float corner)
{
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.5f), corner);
    ColourGradient grad (col::panelHi, r.getX(), r.getY(), col::panel, r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawLine (r.getX() + corner, r.getY() + 1.5f, r.getRight() - corner, r.getY() + 1.5f, 1.0f);
}

void drawGlow (Graphics& g, Rectangle<float> a, Colour c, float radius)
{
    const auto centre = a.getCentre();
    const float rx = a.getWidth() * 0.5f + radius;
    ColourGradient glow (c, centre.x, centre.y, c.withAlpha (0.0f), centre.x + rx, centre.y, true);
    g.setGradientFill (glow);
    g.fillEllipse (a.expanded (radius));
}

void drawMLogo (Graphics& g, Point<float> c, float r, float time)
{
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillEllipse (c.x - r + 1.0f, c.y - r + 2.5f, r * 2.0f, r * 2.0f);
    const int segs = 48;
    for (int i = 0; i < segs; ++i)
    {
        const float a0 = MathConstants<float>::twoPi * (float) i / segs, a1 = MathConstants<float>::twoPi * (float) (i + 1) / segs + 0.02f;
        Path p;
        p.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0.0f, a0, a1, true);
        g.setColour (col::rainbow (std::fmod ((float) i / segs + time * 0.08f, 1.0f)));
        g.strokePath (p, PathStrokeType (3.0f));
    }
    const float ri = r * 0.78f;
    ColourGradient inner (Colour (0xff2b2b36), c.x - ri * 0.3f, c.y - ri * 0.5f, Colour (0xff050507), c.x + ri * 0.4f, c.y + ri, true);
    g.setGradientFill (inner);
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2.0f, ri * 2.0f);
    g.setColour (Colours::white);
    g.setFont (font (r * 1.1f, true));
    g.drawText ("M", Rectangle<float> (c.x - r, c.y - r * 0.92f, r * 2.0f, r * 2.0f), Justification::centred, false);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillEllipse (c.x - ri * 0.65f, c.y - ri * 0.85f, ri * 1.0f, ri * 0.45f);
}

void drawScrew (Graphics& g, Point<float> c, float r)
{
    ColourGradient grad (Colour (0xff5a5a66), c.x - r * 0.6f, c.y - r * 0.7f, Colour (0xff141418), c.x + r * 0.7f, c.y + r * 0.8f, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colours::black.withAlpha (0.8f));
    g.drawLine (c.x - r * 0.6f, c.y - r * 0.6f, c.x + r * 0.6f, c.y + r * 0.6f, 1.3f);
}

void drawRainbowText (Graphics& g, const String& text, Rectangle<float> area, Font f, float phase)
{
    GlyphArrangement ga;
    ga.addLineOfText (f, text, area.getX(), area.getCentreY() + f.getAscent() * 0.35f);
    Path p;
    ga.createPath (p);
    const auto b = p.getBounds();
    ColourGradient grad (col::rainbow (std::fmod (phase, 1.0f)), b.getX(), 0.0f,
                         col::rainbow (std::fmod (phase + 0.6f, 1.0f)), b.getRight(), 0.0f, false);
    grad.addColour (0.5, col::rainbow (std::fmod (phase + 0.3f, 1.0f)));
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillPath (p, AffineTransform::translation (1.0f, 2.0f));
    g.setGradientFill (grad);
    g.fillPath (p);
}

Image makeEbony (int w, int h, int seed)
{
    Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
    Image::BitmapData bd (img, Image::BitmapData::writeOnly);
    Random rng (seed);
    std::vector<float> lines ((size_t) w * 4 + 8);
    for (auto& l : lines) l = rng.nextFloat();
    const Colour dark (0xff070605), mid (0xff15110d), light (0xff2a2119);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float warp = 4.0f * std::sin ((float) y * 0.011f + (float) seed) + 1.5f * std::sin ((float) y * 0.04f + (float) x * 0.1f);
            const float t = ((float) x + warp) * 0.7f;
            const float ring = 0.5f + 0.5f * std::sin (t + 1.5f * std::sin (t * 0.3f));
            const float fine = lines[(size_t) jlimit (0, (int) lines.size() - 1, (int) (((float) x + warp * 0.5f + 2.0f) * 4.0f))];
            const float v = 0.5f * ring + 0.5f * fine;
            Colour c = v < 0.5f ? dark.interpolatedWith (mid, v * 2.0f) : mid.interpolatedWith (light, (v - 0.5f) * 2.0f * 0.6f);
            const float edge = (float) jmin (x, w - 1 - x);
            if (edge < 3.0f) c = c.darker (0.8f - edge * 0.2f);
            bd.setPixelColour (x, y, c);
        }
    return img;
}

Image makeBrushed (int w, int h)
{
    Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
    Graphics g (img);
    ColourGradient grad (Colour (0xff15151b), 0.0f, 0.0f, Colour (0xff09090c), 0.0f, (float) h, false);
    g.setGradientFill (grad);
    g.fillAll();
    Random rng (17);
    for (int y = 0; y < h; ++y)
    {
        g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (rng.nextFloat() * 0.03f));
        g.drawHorizontalLine (y, 0.0f, (float) w);
    }
    return img;
}

//==============================================================================
MeqLookAndFeel::MeqLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff14141c));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3b2a6b));
    setColour (PopupMenu::textColourId, col::text);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (PopupMenu::headerTextColourId, col::aiHot);
    setColour (ComboBox::textColourId, col::text);
    setColour (ComboBox::outlineColourId, col::edge);
    setColour (ComboBox::arrowColourId, col::aiHot);
    setColour (TextButton::textColourOffId, col::text);
    setColour (TextButton::buttonOnColourId, col::aiHot);
    setColour (Label::textColourId, col::text);
    setColour (Slider::rotarySliderFillColourId, col::aiHot);
    setColour (Slider::textBoxTextColourId, col::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (AlertWindow::backgroundColourId, Colour (0xff14141c));
    setColour (AlertWindow::textColourId, col::text);
    setColour (AlertWindow::outlineColourId, col::ai);
    setColour (TextEditor::backgroundColourId, Colour (0xff0b0b10));
    setColour (TextEditor::textColourId, col::text);
    setColour (TextEditor::outlineColourId, col::edge);
    setColour (TextEditor::focusedOutlineColourId, col::aiHot);
    setColour (ScrollBar::thumbColourId, col::ai.withAlpha (0.6f));
}

void MeqLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float rOuter = size * 0.5f - 1.0f;
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float angle = a0 + pos * (a1 - a0);
    const bool enabled = s.isEnabled();

    // colourful tick scale, lit up to the current value
    const int ticks = 25;
    for (int i = 0; i < ticks; ++i)
    {
        const float t = (float) i / (float) (ticks - 1);
        const float a = a0 + t * (a1 - a0);
        const bool lit = bipolar ? ((t >= 0.5f && t <= pos + 0.001f) || (t <= 0.5f && t >= pos - 0.001f)) : t <= pos + 0.001f;
        g.setColour (col::rainbow (t).withAlpha (enabled ? (lit ? 0.95f : 0.22f) : 0.12f));
        const float len = (i % 6 == 0) ? 5.0f : 3.0f;
        g.drawLine (Line<float> (c.getPointOnCircumference (rOuter, a), c.getPointOnCircumference (rOuter - len, a)), 1.4f);
    }

    const float rArc = rOuter - 8.0f;
    Path track;
    track.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, a0, a1, true);
    g.setColour (Colours::black.withAlpha (0.8f));
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    if (enabled && std::abs (angle - from) > 0.01f)
    {
        Path val;
        val.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent.withAlpha (0.28f));
        g.strokePath (val, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, PathStrokeType (2.8f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // 3D black knob
    const float r = rArc - 5.0f;
    g.setColour (Colours::black.withAlpha (0.7f));
    g.fillEllipse (c.x - r + 1.0f, c.y - r + 4.0f, r * 2.0f, r * 2.0f);
    ColourGradient bevel (Colour (0xff6c6c7c), c.x, c.y - r, Colour (0xff0e0e12), c.x, c.y + r, false);
    g.setGradientFill (bevel);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    const float rb = r * 0.86f;
    ColourGradient body (Colour (0xff3e3e4c), c.x - rb * 0.35f, c.y - rb * 0.45f, Colour (0xff060608), c.x + rb * 0.7f, c.y + rb * 0.9f, true);
    g.setGradientFill (body);
    g.fillEllipse (c.x - rb, c.y - rb, rb * 2.0f, rb * 2.0f);
    g.setColour (Colours::white.withAlpha (0.05f));
    for (int k = 0; k < 36; ++k)
    {
        const float a = angle + (float) k * MathConstants<float>::twoPi / 36.0f;
        g.drawLine (Line<float> (c.getPointOnCircumference (rb * 0.88f, a), c.getPointOnCircumference (rb * 0.99f, a)), 1.0f);
    }
    g.setColour (Colours::white.withAlpha (0.10f));
    g.fillEllipse (c.x - rb * 0.6f, c.y - rb * 0.82f, rb * 1.0f, rb * 0.5f);

    const auto p1 = c.getPointOnCircumference (rb * 0.22f, angle), p2 = c.getPointOnCircumference (rb * 0.8f, angle);
    const Colour pc = enabled ? accent : Colour (0xff555566);
    g.setColour (pc.withAlpha (0.3f));
    g.drawLine (Line<float> (p1, p2), jmax (4.0f, r * 0.2f));
    g.setColour (pc.brighter (0.3f));
    g.drawLine (Line<float> (p1, p2), jmax (2.0f, r * 0.09f));
    g.fillEllipse (p2.x - 2.0f, p2.y - 2.0f, 4.0f, 4.0f);
}

void MeqLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                       Slider::SliderStyle style, Slider& s)
{
    LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
}

void MeqLookAndFeel::drawButtonBackground (Graphics& g, Button& button, const Colour&, bool over, bool down)
{
    auto b = button.getLocalBounds().toFloat().reduced (1.5f);
    const float corner = jmin (6.0f, b.getHeight() * 0.5f);
    const bool on = button.getToggleState();
    const auto accent = button.findColour (TextButton::buttonOnColourId);
    if (down) b = b.translated (0.0f, 1.0f);

    g.setColour (Colours::black.withAlpha (0.65f));
    g.fillRoundedRectangle (b.translated (0.0f, 2.0f), corner);
    if (on && button.isEnabled())
    {
        drawGlow (g, b, accent.withAlpha (0.25f), 6.0f);
        ColourGradient grad (accent.brighter (0.35f), 0.0f, b.getY(), accent.darker (0.45f), 0.0f, b.getBottom(), false);
        g.setGradientFill (grad);
    }
    else
    {
        ColourGradient grad (Colour (0xff2c2c3a).brighter (over ? 0.25f : 0.0f), 0.0f, b.getY(), Colour (0xff111117), 0.0f, b.getBottom(), false);
        g.setGradientFill (grad);
    }
    g.fillRoundedRectangle (b, corner);
    g.setColour (Colours::white.withAlpha (on ? 0.25f : 0.07f));
    g.fillRoundedRectangle (b.withHeight (b.getHeight() * 0.45f).reduced (2.0f, 1.0f), corner * 0.7f);
    g.setColour (on ? accent.brighter (0.7f) : Colour (0xff383850).brighter (over ? 0.3f : 0.0f));
    g.drawRoundedRectangle (b, corner, 1.0f);
}

void MeqLookAndFeel::drawButtonText (Graphics& g, TextButton& button, bool, bool down)
{
    const bool on = button.getToggleState();
    const auto accent = button.findColour (TextButton::buttonOnColourId);
    Colour tc = on ? (accent.getPerceivedBrightness() > 0.62f ? Colour (0xff101014) : Colours::white) : col::text;
    if (! button.isEnabled()) tc = tc.withAlpha (0.35f);
    g.setColour (tc);
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (3, 0).translated (0, down ? 1 : 0), Justification::centred, 1, 0.8f);
}

Font MeqLookAndFeel::getTextButtonFont (TextButton&, int h)   { return font (jmin (13.0f, (float) h * 0.52f), true); }

void MeqLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto b = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f), 5.0f);
    ColourGradient grad (Colour (0xff22222e), 0.0f, 0.0f, Colour (0xff0d0d12), 0.0f, (float) h, false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (box.findColour (ComboBox::outlineColourId));
    g.drawRoundedRectangle (b, 5.0f, 1.0f);
    Path p;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    p.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.fillPath (p);
}

Font MeqLookAndFeel::getComboBoxFont (ComboBox& box) { return font (jmin (14.0f, (float) box.getHeight() * 0.55f), true); }

void MeqLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (box.getJustificationType());
}

Font MeqLookAndFeel::getPopupMenuFont() { return font (15.0f); }

void MeqLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (col::ai.withAlpha (0.5f));
    g.drawRect (0, 0, w, h, 1);
}

void MeqLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    const auto b = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (Colour (0xf015151e));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (col::ai.withAlpha (0.7f));
    g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (col::text);
    g.setFont (font (13.0f));
    g.drawFittedText (text, b.reduced (6.0f, 3.0f).toNearestInt(), Justification::centredLeft, 4);
}

} // namespace meq::ui
