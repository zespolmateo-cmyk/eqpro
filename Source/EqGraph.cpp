#include "EqGraph.h"
#include <cmath>

namespace meq::ui
{
using namespace juce;

namespace
{
    constexpr float kPianoH = 30.0f, kLabelH = 15.0f;
    constexpr float kMinF = 20.0f, kMaxF = 20000.0f;
    const float kRanges[4] = { 6.0f, 12.0f, 24.0f, 36.0f };

    String freqText (double f)
    {
        return f >= 1000.0 ? String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : String (roundToInt (f)) + " Hz";
    }

    String noteText (double f)
    {
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        const int n = (int) std::lround (midi);
        const int cents = (int) std::lround ((midi - n) * 100.0);
        return String (noteName (n)) + String (n / 12 - 1) + (cents >= 0 ? " +" : " ") + String (cents) + " ct";
    }

    float easeOutBack (float t)
    {
        t = jlimit (0.0f, 1.0f, t);
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        return 1.0f + c3 * std::pow (t - 1.0f, 3.0f) + c1 * std::pow (t - 1.0f, 2.0f);
    }
}

EqGraph::EqGraph (MateoEqProcessor& p, Analyzer& a, Analyzer& b, KeyDetector& k)
    : proc (p), pre (a), post (b), keyDet (k)
{
    appear.fill (1.0f);
    setMouseCursor (MouseCursor::CrosshairCursor);
}

Rectangle<float> EqGraph::plotArea() const
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    r.removeFromBottom (kPianoH + kLabelH);
    return r;
}

Rectangle<float> EqGraph::pianoArea() const
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    return r.removeFromBottom (kPianoH);
}

float EqGraph::xForFreq (double f) const
{
    const auto r = plotArea();
    return r.getX() + (float) (std::log (f / kMinF) / std::log (kMaxF / kMinF)) * r.getWidth();
}

double EqGraph::freqForX (float x) const
{
    const auto r = plotArea();
    return kMinF * std::pow (kMaxF / kMinF, (double) (x - r.getX()) / r.getWidth());
}

float EqGraph::yForDb (float db) const
{
    const auto r = plotArea();
    const float range = kRanges[dbRangeIdx];
    return r.getCentreY() - db / range * (r.getHeight() * 0.5f - 8.0f);
}

float EqGraph::dbForY (float y) const
{
    const auto r = plotArea();
    const float range = kRanges[dbRangeIdx];
    return (r.getCentreY() - y) / (r.getHeight() * 0.5f - 8.0f) * range;
}

float EqGraph::ySpectrum (float db) const
{
    const auto r = plotArea();
    return r.getBottom() - (db + 96.0f) / 102.0f * r.getHeight();
}

Point<float> EqGraph::nodePos (int b) const
{
    const auto& v = views[(size_t) b];
    const float x = xForFreq (v.s.freq);
    float y;
    if (typeHasGain (v.s.type)) y = yForDb (v.s.gain);
    else if (v.s.type == tLowCut || v.s.type == tHighCut) y = yForDb (-3.0f);
    else if (v.s.type == tBandPass) y = yForDb (0.0f);
    else y = yForDb (-kRanges[dbRangeIdx] * 0.7f);
    return { x, jlimit (plotArea().getY() + 6.0f, plotArea().getBottom() - 6.0f, y) };
}

int EqGraph::hitNode (Point<float> p) const
{
    int best = -1;
    float bestD = 14.0f;
    for (int b = 0; b < kNumBands; ++b)
    {
        if (! views[(size_t) b].s.on) continue;
        const float d = nodePos (b).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

//==============================================================================
void EqGraph::tick (float t)
{
    time = t;
    sampleRate = (float) jmax (8000.0, proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0);
    const auto key = proc.currentKey();
    keyMask = key.mask;
    const auto plot = plotArea();
    const int cols = jmax (2, (int) (plot.getWidth() / 2.0f));
    if ((int) total.size() != cols)
    {
        total.assign ((size_t) cols, 0.0f);
        for (auto& pb : perBand) pb.assign ((size_t) cols, 0.0f);
        peakHold.assign ((size_t) cols, -120.0f);
        liveCurve.assign ((size_t) cols, 0.0f);
    }
    std::fill (total.begin(), total.end(), 0.0f);

    // ---- live MIDI notes
    std::fill (liveCurve.begin(), liveCurve.end(), 0.0f);
    liveVisible = false;
    if (proc.apvts.getRawParameterValue ("liveOn")->load() > 0.5f && proc.live.activeMask() != 0)
    {
        const double lq = proc.apvts.getRawParameterValue ("liveQ")->load();
        const int harm = jlimit (0, LiveVoices::kHarm - 1, (int) proc.apvts.getRawParameterValue ("liveHarm")->load());
        for (int note = 0; note < 128; ++note)
        {
            const float g = proc.live.noteGainDb (note);
            if (std::abs (g) < 0.05f) continue;
            liveVisible = true;
            const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            for (int h = 0; h <= harm; ++h)
            {
                const double fh = f0 * (h + 1);
                if (fh > sampleRate * 0.45) break;
                const Coeffs c = design::peak (sampleRate, fh, lq, g / std::sqrt ((double) h + 1.0));
                for (int i = 0; i < cols; ++i)
                {
                    const double f = freqForX (plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1));
                    if (std::abs (std::log2 (f / fh)) > 1.5) continue;
                    liveCurve[(size_t) i] += (float) magnitudeDb (&c, 1, f, sampleRate);
                }
            }
        }
        for (int i = 0; i < cols; ++i) total[(size_t) i] += liveCurve[(size_t) i];
    }

    // ---- dynamic low / high shelves (DYNAMICS tab) are part of the total too
    auto addShelf = [&] (const char* onId, const char* freqId, BandProcessor& bp, bool low)
    {
        if (proc.apvts.getRawParameterValue (onId)->load() < 0.5f) return;
        const double gr = bp.dynGainDb.load();
        if (std::abs (gr) < 0.05) return;
        const double f0 = proc.apvts.getRawParameterValue (freqId)->load();
        const Coeffs c = low ? design::lowShelf (sampleRate, f0, 0.7, gr) : design::highShelf (sampleRate, f0, 0.7, gr);
        for (int i = 0; i < cols; ++i)
            total[(size_t) i] += (float) magnitudeDb (&c, 1, freqForX (plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1)), sampleRate);
    };
    addShelf ("bassOn", "bassFreq", proc.bassComp, true);
    addShelf ("hfOn", "hfFreq", proc.hfComp, false);

    for (int b = 0; b < kNumBands; ++b)
    {
        auto& v = views[(size_t) b];
        v.s = proc.readBand (b);
        appear[(size_t) b] = jmin (1.0f, appear[(size_t) b] + 0.06f);
        auto& pb = perBand[(size_t) b];
        if (! v.s.on) { std::fill (pb.begin(), pb.end(), 0.0f); continue; }
        const float target = v.s.gain + (v.s.dyn ? proc.bands[(size_t) b].dynGainDb.load() : 0.0f);
        v.dispGain += (target - v.dispGain) * 0.35f;
        if (std::abs (v.dispGain - target) > 30.0f) v.dispGain = target;
        v.n = designBand (v.s.type, sampleRate, v.s.freq, v.dispGain * appear[(size_t) b], v.s.q, v.s.slope, key, v.c.data());
        for (int i = 0; i < cols; ++i)
        {
            const double f = freqForX (plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1));
            const float m = (float) magnitudeDb (v.c.data(), v.n, f, sampleRate);
            pb[(size_t) i] = m;
            total[(size_t) i] += m;
        }
    }
    repaint();
}

//==============================================================================
void EqGraph::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto plot = plotArea();
    const float range = kRanges[dbRangeIdx];

    // ---- background + aurora
    g.setColour (Colour (0xff050508));
    g.fillRoundedRectangle (bounds, 10.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip;
        clip.addRoundedRectangle (plot, 9.0f);
        g.reduceClipRegion (clip);
        ColourGradient bg (Colour (0xff0d0d16), plot.getX(), plot.getY(), Colour (0xff040406), plot.getX(), plot.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRect (plot);
        for (int k = 0; k < 3; ++k)
        {
            const float px = plot.getX() + plot.getWidth() * (0.5f + 0.4f * std::sin (time * 0.07f + (float) k * 2.1f));
            const float py = plot.getY() + plot.getHeight() * (0.5f + 0.35f * std::cos (time * 0.05f + (float) k * 1.3f));
            const float rad = plot.getHeight() * 0.75f;
            const auto c = col::rainbow (std::fmod ((float) k / 3.0f + time * 0.015f, 1.0f));
            ColourGradient blob (c.withAlpha (0.10f), px, py, c.withAlpha (0.0f), px + rad, py, true);
            g.setGradientFill (blob);
            g.fillEllipse (px - rad, py - rad, rad * 2.0f, rad * 2.0f);
        }

        // ---- grid
        const float decs[] = { 20, 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000,
                               2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
        for (float f : decs)
        {
            const int fi = (int) f;
            const bool major = fi == 100 || fi == 1000 || fi == 10000;
            g.setColour (Colours::white.withAlpha (major ? 0.12f : 0.045f));
            g.drawVerticalLine ((int) xForFreq (f), plot.getY(), plot.getBottom());
        }
        for (int i = -4; i <= 4; ++i)
        {
            const float db = range * (float) i / 4.0f;
            g.setColour (i == 0 ? Colours::white.withAlpha (0.25f) : Colours::white.withAlpha (0.05f));
            g.drawHorizontalLine ((int) yForDb (db), plot.getX(), plot.getRight());
        }

        // ---- spectrum (tilted +4.5 dB/oct around 1 kHz so music looks flat)
        const int cols = (int) total.size();
        if (cols > 2)
        {
            Path spec, specFill, preLine;
            for (int i = 0; i < cols; ++i)
            {
                const float x = plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1);
                const double f = freqForX (x);
                const float tilt = 4.5f * (float) std::log2 (f / 1000.0);
                const float lv = post.levelDbAt ((float) f) + tilt;
                const float lp = pre.levelDbAt ((float) f) + tilt;
                peakHold[(size_t) i] = jmax (lv, peakHold[(size_t) i] - 0.6f);
                const float y = jlimit (plot.getY(), plot.getBottom(), ySpectrum (lv));
                const float yp = jlimit (plot.getY(), plot.getBottom(), ySpectrum (lp));
                if (i == 0) { spec.startNewSubPath (x, y); specFill.startNewSubPath (x, plot.getBottom()); specFill.lineTo (x, y); preLine.startNewSubPath (x, yp); }
                else { spec.lineTo (x, y); specFill.lineTo (x, y); preLine.lineTo (x, yp); }
            }
            specFill.lineTo (plot.getRight(), plot.getBottom());
            specFill.closeSubPath();
            ColourGradient rb (col::rainbow (0.0f).withAlpha (0.28f), plot.getX(), 0.0f, col::rainbow (1.0f).withAlpha (0.28f), plot.getRight(), 0.0f, false);
            for (int k = 1; k < 6; ++k) rb.addColour ((double) k / 6.0, col::rainbow ((float) k / 6.0f).withAlpha (0.28f));
            g.setGradientFill (rb);
            g.fillPath (specFill);
            ColourGradient rl = rb;
            rl.multiplyOpacity (3.0f);
            g.setGradientFill (rl);
            g.strokePath (spec, PathStrokeType (1.4f));
            if (showPre)
            {
                g.setColour (Colours::white.withAlpha (0.22f));
                g.strokePath (preLine, PathStrokeType (1.0f));
            }
            Path hold;
            for (int i = 0; i < cols; ++i)
            {
                const float x = plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1);
                const float y = jlimit (plot.getY(), plot.getBottom(), ySpectrum (peakHold[(size_t) i]));
                if (i == 0) hold.startNewSubPath (x, y); else hold.lineTo (x, y);
            }
            g.setColour (Colours::white.withAlpha (0.10f));
            g.strokePath (hold, PathStrokeType (1.0f));

            // ---- band curves
            for (int b = 0; b < kNumBands; ++b)
            {
                if (! views[(size_t) b].s.on) continue;
                const auto c = col::band (b);
                Path curve, fill;
                const float y0 = yForDb (0.0f);
                for (int i = 0; i < cols; ++i)
                {
                    const float x = plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1);
                    const float y = jlimit (plot.getY() - 4.0f, plot.getBottom() + 4.0f, yForDb (perBand[(size_t) b][(size_t) i]));
                    if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, y0); fill.lineTo (x, y); }
                    else { curve.lineTo (x, y); fill.lineTo (x, y); }
                }
                fill.lineTo (plot.getRight(), y0);
                fill.closeSubPath();
                const bool focus = b == selectedBand || b == hoverBand || b == dragBand;
                g.setColour (c.withAlpha (focus ? 0.22f : 0.07f));
                g.fillPath (fill);
                g.setColour (c.withAlpha (focus ? 0.9f : 0.45f));
                g.strokePath (curve, PathStrokeType (focus ? 1.6f : 1.0f));
            }

            // ---- live MIDI peaks
            if (liveVisible)
            {
                Path curve, fill;
                const float y0 = yForDb (0.0f);
                for (int i = 0; i < cols; ++i)
                {
                    const float x = plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1);
                    const float y = jlimit (plot.getY() - 4.0f, plot.getBottom() + 4.0f, yForDb (liveCurve[(size_t) i]));
                    if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, y0); fill.lineTo (x, y); }
                    else { curve.lineTo (x, y); fill.lineTo (x, y); }
                }
                fill.lineTo (plot.getRight(), y0);
                fill.closeSubPath();
                const Colour lc (0xffff7ad9);
                ColourGradient lg (lc.withAlpha (0.55f), 0.0f, plot.getY(), lc.withAlpha (0.05f), 0.0f, y0, false);
                g.setGradientFill (lg);
                g.fillPath (fill);
                g.setColour (lc.withAlpha (0.25f));
                g.strokePath (curve, PathStrokeType (5.0f));
                g.setColour (lc);
                g.strokePath (curve, PathStrokeType (1.4f));
            }

            // ---- total curve
            Path totalPath;
            for (int i = 0; i < cols; ++i)
            {
                const float x = plot.getX() + (float) i * plot.getWidth() / (float) (cols - 1);
                const float y = jlimit (plot.getY() - 4.0f, plot.getBottom() + 4.0f, yForDb (total[(size_t) i]));
                if (i == 0) totalPath.startNewSubPath (x, y); else totalPath.lineTo (x, y);
            }
            g.setColour (col::aiHot.withAlpha (0.18f));
            g.strokePath (totalPath, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Colours::white.withAlpha (0.95f));
            g.strokePath (totalPath, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        // ---- AI scanner
        if (aiScan >= 0.0f)
        {
            const float bx = plot.getX() + plot.getWidth() * std::fmod (time * 0.45f, 1.0f);
            ColourGradient beam (col::aiHot.withAlpha (0.0f), bx - 60.0f, 0.0f, col::aiHot.withAlpha (0.35f), bx, 0.0f, false);
            g.setGradientFill (beam);
            g.fillRect (bx - 60.0f, plot.getY(), 60.0f, plot.getHeight());
            g.setColour (col::aiHot);
            g.drawVerticalLine ((int) bx, plot.getY(), plot.getBottom());
            Random rnd (7);
            for (int k = 0; k < 40; ++k)
            {
                const float px = plot.getX() + rnd.nextFloat() * plot.getWidth();
                const float speed = 0.1f + rnd.nextFloat() * 0.3f;
                const float py = plot.getBottom() - std::fmod (time * speed * plot.getHeight() + rnd.nextFloat() * plot.getHeight(), plot.getHeight());
                const float a = 0.25f + 0.5f * rnd.nextFloat();
                g.setColour (col::ai.interpolatedWith (col::aiHot, rnd.nextFloat()).withAlpha (a));
                g.fillEllipse (px, py, 3.0f, 3.0f);
            }
            g.setColour (col::text.withAlpha (0.6f + 0.4f * std::sin (time * 5.0f)));
            g.setFont (font (18.0f, true));
            g.drawText ("AI LISTENING   " + String (roundToInt (aiScan * 100.0f)) + " %", plot.withHeight (40.0f).translated (0.0f, 10.0f), Justification::centred, false);
        }

        // ---- nodes
        for (int b = 0; b < kNumBands; ++b)
        {
            const auto& v = views[(size_t) b];
            if (! v.s.on) continue;
            const auto c = col::band (b);
            const auto p = nodePos (b);
            const float sc = easeOutBack (appear[(size_t) b]);
            const bool sel = b == selectedBand;
            const float r = (sel ? 10.0f : 8.0f) * sc;

            if (v.s.dyn && typeHasGain (v.s.type))
            {
                const float yd = yForDb (v.dispGain);
                ColourGradient bar (c.withAlpha (0.9f), p.x, p.y, c.withAlpha (0.1f), p.x, yd, false);
                g.setGradientFill (bar);
                g.fillRoundedRectangle (p.x - 2.5f, jmin (p.y, yd), 5.0f, std::abs (yd - p.y), 2.0f);
                const float act = jlimit (0.0f, 1.0f, std::abs (v.dispGain - v.s.gain) / 6.0f);
                g.setColour (c.withAlpha (0.25f + 0.5f * act));
                g.drawEllipse (p.x - r - 4.0f - act * 4.0f, p.y - r - 4.0f - act * 4.0f, (r + 4.0f + act * 4.0f) * 2.0f, (r + 4.0f + act * 4.0f) * 2.0f, 1.5f);
            }

            const float pulse = 0.25f + 0.15f * std::sin (time * 3.0f + (float) b);
            drawGlow (g, Rectangle<float> (p.x - r, p.y - r, r * 2.0f, r * 2.0f), c.withAlpha (sel ? pulse + 0.25f : pulse), 10.0f);
            ColourGradient body (c.brighter (0.5f), p.x - r * 0.4f, p.y - r * 0.5f, c.darker (0.5f), p.x + r * 0.6f, p.y + r, true);
            g.setGradientFill (body);
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
            g.setColour (sel ? Colours::white : Colours::black.withAlpha (0.6f));
            g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, sel ? 2.0f : 1.0f);
            g.setColour (Colour (0xff0b0b10));
            g.setFont (font (r * 1.15f, true));
            g.drawText (String (b + 1), Rectangle<float> (p.x - r, p.y - r, r * 2.0f, r * 2.0f), Justification::centred, false);

            if (proc.aiBand[(size_t) b])
            {
                g.setColour (col::ai.withAlpha (0.75f + 0.25f * std::sin (time * 4.0f + (float) b)));
                g.setFont (font (9.5f, true));
                g.drawText ("AI", Rectangle<float> (p.x - 10.0f, p.y - r - 14.0f, 20.0f, 11.0f), Justification::centred, false);
            }
            if (v.s.solo)
            {
                g.setColour (Colour (0xffffd23f));
                g.setFont (font (9.5f, true));
                g.drawText ("SOLO", Rectangle<float> (p.x - 16.0f, p.y + r + 2.0f, 32.0f, 11.0f), Justification::centred, false);
            }
        }

        // ---- hover readout
        if (plot.contains (mouse) && dragBand < 0)
        {
            const double f = freqForX (mouse.x);
            const int col = jlimit (0, (int) total.size() - 1, (int) ((mouse.x - plot.getX()) / plot.getWidth() * (float) (total.size() - 1)));
            String text = freqText (f) + "   " + noteText (f) + "   EQ " + String (total.empty() ? 0.0f : total[(size_t) col], 1) + " dB";
            if (hoverBand >= 0)
            {
                const auto& s = views[(size_t) hoverBand].s;
                text = String (hoverBand + 1) + "  " + typeName (s.type) + "   " + freqText (s.freq)
                     + (typeHasGain (s.type) ? "   " + String (s.gain, 1) + " dB" : String())
                     + (typeIsKey (s.type) ? "   range " + String (keyRangeOctaves (s.q), 1) + " oct" : "   Q " + String (s.q, 2));
            }
            const auto tb = Rectangle<float> (jmin (mouse.x + 14.0f, plot.getRight() - 300.0f), jmax (plot.getY() + 4.0f, mouse.y - 30.0f), 290.0f, 20.0f);
            g.setColour (Colour (0xe0101018));
            g.fillRoundedRectangle (tb, 5.0f);
            g.setColour (col::ai.withAlpha (0.6f));
            g.drawRoundedRectangle (tb, 5.0f, 1.0f);
            g.setColour (col::text);
            g.setFont (font (12.0f, true));
            g.drawText (text, tb.reduced (8.0f, 0.0f), Justification::centredLeft, false);
        }
    }

    // ---- dB labels and controls
    g.setFont (font (10.5f, true));
    for (int i = -4; i <= 4; ++i)
    {
        if (i == 0) continue;
        const float db = range * (float) i / 4.0f;
        g.setColour ((i > 0 ? Colour (0xffffb347) : Colour (0xff5ec8ff)).withAlpha (0.85f));
        g.drawText ((i > 0 ? "+" : "") + String (roundToInt (db)), Rectangle<float> (plot.getX() + 4.0f, yForDb (db) - 7.0f, 30.0f, 14.0f), Justification::centredLeft, false);
    }
    g.setColour (col::dim);
    g.setFont (font (10.5f, true));
    g.drawText ("RANGE +-" + String ((int) range) + " dB", Rectangle<float> (plot.getX() + 40.0f, plot.getY() + 6.0f, 120.0f, 14.0f), Justification::centredLeft, false);
    g.setColour (showPre ? col::text : col::dim);
    g.drawText (showPre ? "PRE: ON" : "PRE: OFF", Rectangle<float> (plot.getX() + 160.0f, plot.getY() + 6.0f, 70.0f, 14.0f), Justification::centredLeft, false);

    // frequency labels
    const float labels[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    const auto lr = Rectangle<float> (plot.getX(), plot.getBottom(), plot.getWidth(), kLabelH);
    for (float f : labels)
    {
        const float x = xForFreq (f);
        g.setColour (col::rainbow ((x - plot.getX()) / plot.getWidth()));
        g.setFont (font (10.5f, true));
        const String t = f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f);
        g.drawText (t, Rectangle<float> (x - 20.0f, lr.getY(), 40.0f, kLabelH), f <= 20 ? Justification::centredLeft : (f >= 20000 ? Justification::centredRight : Justification::centred), false);
    }

    // ---- keyboard of the active scale
    const auto pr = pianoArea();
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (pr.toNearestInt());
        g.setColour (Colour (0xff060608));
        g.fillRect (pr);
        const int liveMask = proc.live.activeMask();
        for (int pass = 0; pass < 2; ++pass)
            for (int midi = kKeyFirstMidi; midi < kKeyFirstMidi + kKeySlots; ++midi)
            {
                const int pc = midi % 12;
                const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
                if ((pass == 0) == black) continue;
                const double f = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
                const float x0 = xForFreq (f * std::pow (2.0, -1.0 / 24.0)), x1 = xForFreq (f * std::pow (2.0, 1.0 / 24.0));
                auto kr = Rectangle<float> (x0, pr.getY(), jmax (1.0f, x1 - x0 - 0.5f), black ? pr.getHeight() * 0.62f : pr.getHeight());
                const bool inKey = (keyMask >> pc) & 1;
                const auto pcCol = col::pitchClass (pc);
                Colour base = black ? Colour (0xff111116) : Colour (0xff2a2a33);
                if (inKey) base = black ? pcCol.withMultipliedBrightness (0.55f) : pcCol.withMultipliedBrightness (0.75f).withMultipliedSaturation (0.75f);
                g.setColour (base);
                g.fillRect (kr);
                const float lvl = jlimit (0.0f, 1.0f, (post.levelDbAt ((float) f) + 4.5f * (float) std::log2 (f / 1000.0) + 70.0f) / 45.0f);
                float glow = keyDet.activity (pc) * lvl;
                if ((liveMask >> pc) & 1) glow = jmax (glow, proc.live.envelopeOf (pc));
                if (glow > 0.05f)
                {
                    g.setColour (pcCol.brighter (0.6f).withAlpha (jlimit (0.0f, 0.9f, glow)));
                    g.fillRect (kr);
                }
                if (! black)
                {
                    g.setColour (Colours::black.withAlpha (0.6f));
                    g.drawVerticalLine ((int) x0, pr.getY(), pr.getBottom());
                }
            }
        for (int midi = 24; midi <= 120; midi += 12)
        {
            const double f = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
            g.setColour (Colours::black.withAlpha (0.75f));
            g.setFont (font (9.0f, true));
            g.drawText ("C" + String (midi / 12 - 1), Rectangle<float> (xForFreq (f) - 1.0f, pr.getBottom() - 11.0f, 22.0f, 10.0f), Justification::centredLeft, false);
        }
        // key band ranges
        for (int b = 0; b < kNumBands; ++b)
        {
            const auto& s = views[(size_t) b].s;
            if (! s.on || ! typeIsKey (s.type)) continue;
            float x0, x1;
            if (s.type == tKeyPeak)
            {
                const float half = keyRangeOctaves (s.q) * 0.5f;
                x0 = xForFreq (s.freq * std::pow (2.0f, -half));
                x1 = xForFreq (s.freq * std::pow (2.0f, half));
            }
            else if (s.type == tKeyShelfHigh) { x0 = xForFreq (s.freq * 0.7071f); x1 = pr.getRight(); }
            else { x0 = pr.getX(); x1 = xForFreq (s.freq * 1.4142f); }
            g.setColour (col::band (b).withAlpha (0.85f));
            g.fillRoundedRectangle (x0, pr.getY(), x1 - x0, 3.0f, 1.5f);
        }
    }
    g.setColour (col::edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);
}

//==============================================================================
void EqGraph::mouseMove (const MouseEvent& e)
{
    mouse = e.position;
    const int h = hitNode (e.position);
    if (h != hoverBand) hoverBand = h;
    setMouseCursor (h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
}

void EqGraph::mouseExit (const MouseEvent&)
{
    mouse = { -1.0f, -1.0f };
    hoverBand = -1;
}

void EqGraph::beginDrag (int b)
{
    dragBand = b;
    for (auto* id : { "freq", "gain" })
        if (auto* p = proc.apvts.getParameter (MateoEqProcessor::bandId (b, id))) p->beginChangeGesture();
}

void EqGraph::endDrag()
{
    if (dragBand >= 0)
        for (auto* id : { "freq", "gain" })
            if (auto* p = proc.apvts.getParameter (MateoEqProcessor::bandId (dragBand, id))) p->endChangeGesture();
    dragBand = -1;
    proc.undo.beginNewTransaction();
}

void EqGraph::mouseDown (const MouseEvent& e)
{
    const auto plot = plotArea();
    if (Rectangle<float> (plot.getX() + 40.0f, plot.getY() + 4.0f, 115.0f, 18.0f).contains (e.position))
    {
        dbRangeIdx = (dbRangeIdx + 1) % 4;
        return;
    }
    if (Rectangle<float> (plot.getX() + 160.0f, plot.getY() + 4.0f, 70.0f, 18.0f).contains (e.position))
    {
        showPre = ! showPre;
        return;
    }

    const int b = hitNode (e.position);
    if (b < 0) return;
    selectedBand = b;
    if (onSelect) onSelect (b);

    if (e.mods.isPopupMenu()) { showBandMenu (b); return; }
    if (e.mods.isAltDown())
    {
        proc.setParam (MateoEqProcessor::bandId (b, "solo"), views[(size_t) b].s.solo ? 0.0f : 1.0f);
        return;
    }
    dragStart = e.position;
    startFreq = views[(size_t) b].s.freq;
    startGain = views[(size_t) b].s.gain;
    beginDrag (b);
}

void EqGraph::mouseDrag (const MouseEvent& e)
{
    mouse = e.position;
    if (dragBand < 0) return;
    const bool f = e.mods.isShiftDown();
    const float k = f ? 0.15f : 1.0f;
    const float x = dragStart.x + (e.position.x - dragStart.x) * k;
    const float y = dragStart.y + (e.position.y - dragStart.y) * k;
    const float newFreq = (float) jlimit (10.0, 22000.0, freqForX (x) * (double) startFreq / freqForX (dragStart.x));
    if (auto* p = proc.apvts.getParameter (MateoEqProcessor::bandId (dragBand, "freq"))) p->setValueNotifyingHost (p->convertTo0to1 (newFreq));
    if (typeHasGain (views[(size_t) dragBand].s.type))
    {
        const float newGain = jlimit (-30.0f, 30.0f, startGain + dbForY (y) - dbForY (dragStart.y));
        if (auto* p = proc.apvts.getParameter (MateoEqProcessor::bandId (dragBand, "gain"))) p->setValueNotifyingHost (p->convertTo0to1 (newGain));
    }
}

void EqGraph::mouseUp (const MouseEvent&)
{
    endDrag();
}

void EqGraph::createBandAt (Point<float> p)
{
    for (int b = 0; b < kNumBands; ++b)
    {
        if (views[(size_t) b].s.on) continue;
        BandSettings s;
        s.on = true;
        s.type = tPeak;
        s.freq = (float) freqForX (p.x);
        s.gain = jlimit (-30.0f, 30.0f, dbForY (p.y));
        s.q = 1.0f;
        if (s.freq < 40.0f) { s.type = tLowCut; s.gain = 0.0f; s.q = 0.7071f; }
        else if (s.freq > 15000.0f) { s.type = tHighCut; s.gain = 0.0f; s.q = 0.7071f; }
        proc.writeBand (b, s);
        proc.aiBand[(size_t) b] = false;
        flashBand (b);
        selectedBand = b;
        if (onSelect) onSelect (b);
        proc.undo.beginNewTransaction();
        return;
    }
}

void EqGraph::mouseDoubleClick (const MouseEvent& e)
{
    const int b = hitNode (e.position);
    if (b >= 0)
    {
        proc.setParam (MateoEqProcessor::bandId (b, "on"), 0.0f);
        proc.aiBand[(size_t) b] = false;
        proc.undo.beginNewTransaction();
        return;
    }
    if (plotArea().contains (e.position))
        createBandAt (e.position);
}

void EqGraph::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    int b = hitNode (e.position);
    if (b < 0) b = hoverBand >= 0 ? hoverBand : -1;
    if (b < 0) return;
    const auto& s = views[(size_t) b].s;
    if (typeIsCut (s.type))
        proc.setParam (MateoEqProcessor::bandId (b, "slope"), jlimit (6.0f, 96.0f, s.slope + w.deltaY * 24.0f));
    else
        proc.setParam (MateoEqProcessor::bandId (b, "q"), jlimit (0.1f, 40.0f, s.q * std::pow (2.0f, w.deltaY * 2.0f)));
}

void EqGraph::showBandMenu (int b)
{
    const auto s = views[(size_t) b].s;
    PopupMenu types, stereo;
    for (int t = 0; t < kNumTypes; ++t) types.addItem (100 + t, typeName (t), true, s.type == t);
    for (int m = 0; m < kNumStereoModes; ++m) stereo.addItem (200 + m, stereoName (m), true, s.stereo == m);
    PopupMenu menu;
    menu.addSectionHeader ("Band " + String (b + 1));
    menu.addSubMenu ("Type", types);
    menu.addSubMenu ("Stereo", stereo);
    menu.addItem (1, "Dynamic", typeHasDynamics (s.type), s.dyn);
    menu.addItem (2, "Solo (listen)", true, s.solo);
    menu.addSeparator();
    menu.addItem (3, "Delete band");
    SafePointer<EqGraph> safe (this);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, b, s] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = safe->proc;
        if (r == 1) p.setParam (MateoEqProcessor::bandId (b, "dyn"), s.dyn ? 0.0f : 1.0f);
        if (r == 2) p.setParam (MateoEqProcessor::bandId (b, "solo"), s.solo ? 0.0f : 1.0f);
        if (r == 3) { p.setParam (MateoEqProcessor::bandId (b, "on"), 0.0f); p.aiBand[(size_t) b] = false; }
        if (r >= 100 && r < 200) p.setParam (MateoEqProcessor::bandId (b, "type"), (float) (r - 100));
        if (r >= 200 && r < 300) p.setParam (MateoEqProcessor::bandId (b, "stereo"), (float) (r - 200));
        p.undo.beginNewTransaction();
    });
}

} // namespace meq::ui
