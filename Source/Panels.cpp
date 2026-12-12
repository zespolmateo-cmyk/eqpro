#include "Panels.h"
#include <cmath>

namespace meq::ui
{
using namespace juce;

namespace
{
    const char* kSlotNames[3] = { "A", "B", "C" };

    String freqText (double f)
    {
        return f >= 1000.0 ? String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : String (roundToInt (f)) + " Hz";
    }

    String noteOf (double f)
    {
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        const int n = (int) std::lround (midi);
        const int cents = (int) std::lround ((midi - n) * 100.0);
        return String (noteName (n)) + String (n / 12 - 1) + (cents >= 0 ? " +" : " ") + String (cents) + " ct";
    }

    const Path& typeIcon (int type)
    {
        static std::array<Path, kNumTypes> icons;
        static bool made = false;
        if (! made)
        {
            KeyContext k;
            for (int t = 0; t < kNumTypes; ++t)
            {
                Coeffs c[kMaxSections];
                const double gain = (t == tKeyPeak || t == tKeyShelfLow || t == tKeyShelfHigh) ? 9.0 : (t == tTilt ? 12.0 : 9.0);
                const double q = typeIsKey (t) ? 2.0 : (t == tNotch ? 2.0 : 1.0);
                const int n = designBand (t, 48000.0, 1000.0, gain, q, 24.0, k, c);
                Path& p = icons[(size_t) t];
                for (int i = 0; i <= 60; ++i)
                {
                    const double f = 20.0 * std::pow (1000.0, i / 60.0);
                    const float db = (float) jlimit (-14.0, 14.0, magnitudeDb (c, n, f, 48000.0));
                    const float x = (float) i / 60.0f, y = 0.5f - db / 30.0f;
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
            }
            made = true;
        }
        return icons[(size_t) jlimit (0, kNumTypes - 1, type)];
    }
}

//==============================================================================
Knob3D::Knob3D (const String& c, Colour colour, bool bipolar) : caption (c)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    slider.setColour (Slider::rotarySliderFillColourId, colour);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setMouseDragSensitivity (220);
    slider.addListener (this);
    addAndMakeVisible (slider);
}

Knob3D::~Knob3D() { slider.removeListener (this); }

void Knob3D::attach (APVTS& state, const String& id)
{
    att.reset();
    att = std::make_unique<APVTS::SliderAttachment> (state, id, slider);
    repaint();
}

void Knob3D::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (13).withTrimmedBottom (14));
}

void Knob3D::paint (Graphics& g)
{
    g.setColour (col::dim.withAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (font (10.5f, true));
    g.drawText (caption, getLocalBounds().removeFromTop (13), Justification::centred, false);
    const auto c = slider.findColour (Slider::rotarySliderFillColourId);
    g.setColour (c.brighter (0.4f).withAlpha (isEnabled() ? 1.0f : 0.35f));
    g.setFont (font (11.0f, true));
    g.drawText (slider.getTextFromValue (slider.getValue()), getLocalBounds().removeFromBottom (14), Justification::centred, false);
}

GlowButton::GlowButton (const String& buttonText, Colour c) : TextButton (buttonText)
{
    setClickingTogglesState (true);
    setColour (TextButton::buttonOnColourId, c);
}

void GlowButton::attach (APVTS& state, const String& id)
{
    att.reset();
    att = std::make_unique<APVTS::ButtonAttachment> (state, id, *this);
}

//==============================================================================
void Meter::setLevels (float pL, float pR, float rL, float rR)
{
    const float p[2] = { pL, pR }, r[2] = { rL, rR };
    for (int c = 0; c < 2; ++c)
    {
        pk[c] = jmax (p[c], pk[c] * 0.86f);
        rm[c] = jmax (r[c], rm[c] * 0.92f);
        if (pk[c] >= hold[c]) { hold[c] = pk[c]; holdTime[c] = 45; }
        else if (--holdTime[c] < 0) hold[c] *= 0.96f;
    }
    repaint();
}

void Meter::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::dim);
    g.setFont (font (10.5f, true));
    g.drawText (label, b.removeFromTop (14.0f), Justification::centred, false);
    auto readout = b.removeFromBottom (14.0f);
    auto toY = [&b] (float lin)
    {
        const float db = Decibels::gainToDecibels (lin, -60.0f);
        return b.getBottom() - jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f) * b.getHeight();
    };
    const float bw = (b.getWidth() - 6.0f) / 2.0f;
    for (int c = 0; c < 2; ++c)
    {
        auto bar = Rectangle<float> (b.getX() + (float) c * (bw + 6.0f), b.getY(), bw, b.getHeight());
        g.setColour (Colour (0xff050507));
        g.fillRoundedRectangle (bar, 3.0f);
        ColourGradient grad (Colour (0xff3dff8b), 0.0f, bar.getBottom(), Colour (0xffff3df2), 0.0f, bar.getY(), false);
        grad.addColour (0.55, Colour (0xffd8ff3d));
        grad.addColour (0.80, Colour (0xffffa23d));
        grad.addColour (0.91, Colour (0xffff3d3d));
        g.setGradientFill (grad);
        const float yr = toY (rm[c]), yp = toY (pk[c]);
        g.fillRoundedRectangle (bar.withTop (yr), 2.0f);
        g.setGradientFill (grad);
        g.setOpacity (0.45f);
        g.fillRect (bar.withTop (yp).withBottom (yr));
        g.setOpacity (1.0f);
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillRect (bar.getX(), toY (hold[c]) - 1.0f, bar.getWidth(), 2.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (bar, 3.0f, 1.0f);
    }
    for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
    {
        const float y = toY (Decibels::decibelsToGain (db));
        g.setColour (Colours::white.withAlpha (0.18f));
        g.drawHorizontalLine ((int) y, b.getX(), b.getRight());
    }
    const float maxHold = jmax (hold[0], hold[1]);
    g.setColour (maxHold > 1.0f ? Colour (0xffff3d3d) : col::text);
    g.setFont (font (10.5f, true));
    g.drawText (maxHold < 0.001f ? String ("-inf") : String (Decibels::gainToDecibels (maxHold), 1), readout, Justification::centred, false);
}

//==============================================================================
BandPanel::BandPanel (MateoEqProcessor& p) : proc (p)
{
    for (auto* k : { &freq, &gain, &q, &slope, &thr, &ratio, &att, &rel })
        addAndMakeVisible (k);
    for (auto* b : { &on, &solo, &dyn, &pol, &sc })
        addAndMakeVisible (b);
    del.setClickingTogglesState (false);
    del.onClick = [this] { proc.setParam (MateoEqProcessor::bandId (band, "on"), 0.0f); proc.aiBand[(size_t) band] = false; proc.undo.beginNewTransaction(); };
    addAndMakeVisible (del);
    const char* st[] = { "ST", "MID", "SIDE", "L", "R" };
    for (int i = 0; i < kNumStereoModes; ++i)
    {
        auto* b = stereoButtons.add (new GlowButton (st[i], col::aiHot));
        b->setClickingTogglesState (false);
        b->setTooltip (String ("Process ") + stereoName (i));
        b->onClick = [this, i] { proc.setParam (MateoEqProcessor::bandId (band, "stereo"), (float) i); };
        addAndMakeVisible (b);
    }
    on.setTooltip ("Band on/off");
    solo.setTooltip ("Listen to this band only");
    dyn.setTooltip ("Dynamic EQ: the band's gain follows the level of the signal at its frequency");
    pol.setTooltip ("Off = compress (gain goes down when loud). On = expand (gain goes up when loud)");
    sc.setTooltip ("Use the external sidechain input as the detector");
    setBand (0);
}

void BandPanel::setBand (int b)
{
    band = jlimit (0, kNumBands - 1, b);
    auto id = [this] (const char* n) { return MateoEqProcessor::bandId (band, n); };
    freq.attach (proc.apvts, id ("freq"));
    gain.attach (proc.apvts, id ("gain"));
    q.attach (proc.apvts, id ("q"));
    slope.attach (proc.apvts, id ("slope"));
    thr.attach (proc.apvts, id ("thr"));
    ratio.attach (proc.apvts, id ("ratio"));
    att.attach (proc.apvts, id ("att"));
    rel.attach (proc.apvts, id ("rel"));
    on.attach (proc.apvts, id ("on"));
    solo.attach (proc.apvts, id ("solo"));
    dyn.attach (proc.apvts, id ("dyn"));
    pol.attach (proc.apvts, id ("pol"));
    sc.attach (proc.apvts, id ("sc"));
    const auto c = col::band (band);
    for (auto* k : { &freq, &gain, &q, &slope }) k->setColour (c);
    on.setColour (TextButton::buttonOnColourId, c);
    repaint();
}

Rectangle<float> BandPanel::chipRect (int b) const    { return { 12.0f + (float) b * 38.0f, 10.0f, 32.0f, 24.0f }; }
Rectangle<float> BandPanel::typeRect (int t) const    { return { 12.0f + (float) t * 55.4f, 42.0f, 52.0f, 34.0f }; }

void BandPanel::tick (float t)
{
    time = t;
    cur = proc.readBand (band);
    const bool hasGain = typeHasGain (cur.type), hasDyn = typeHasDynamics (cur.type);
    gain.setEnabled (hasGain);
    slope.setEnabled (typeIsCut (cur.type));
    q.setCaption (typeIsKey (cur.type) ? "RANGE" : (cur.type == tTilt ? "-" : "Q"));
    q.setEnabled (cur.type != tTilt);
    for (auto* c : std::initializer_list<Component*> { &dyn, &pol, &thr, &ratio, &att, &rel })
        c->setEnabled (hasDyn);
    sc.setEnabled (hasDyn && proc.hasSidechain.load());
    for (int i = 0; i < stereoButtons.size(); ++i)
        stereoButtons[i]->setToggleState (cur.stereo == i, dontSendNotification);
    const float g = cur.dyn ? proc.bands[(size_t) band].dynGainDb.load() : 0.0f;
    if (std::abs (g - gr) > 0.05f) gr = g;
    repaint (0, 0, getWidth(), 80);
    repaint (360, 180, 270, 84);
    repaint (0, 186, 360, 78);
}

void BandPanel::drawTypeIcon (Graphics& g, int type, Rectangle<float> r, Colour c)
{
    Path p = typeIcon (type);
    p.applyTransform (AffineTransform::scale (r.getWidth() - 10.0f, r.getHeight() - 10.0f).translated (r.getX() + 5.0f, r.getY() + 5.0f));
    g.setColour (c.withAlpha (0.35f));
    g.strokePath (p, PathStrokeType (3.5f));
    g.setColour (c);
    g.strokePath (p, PathStrokeType (1.4f));
}

void BandPanel::paint (Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    const auto bc = col::band (band);

    // band chips
    for (int b = 0; b < kNumBands; ++b)
    {
        const auto r = chipRect (b);
        const auto c = col::band (b);
        const auto s = proc.readBand (b);
        if (b == band) drawGlow (g, r, c.withAlpha (0.35f + 0.15f * std::sin (time * 3.0f)), 6.0f);
        if (s.on)
        {
            ColourGradient grad (c.brighter (0.4f), r.getX(), r.getY(), c.darker (0.5f), r.getX(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, 6.0f);
        }
        else
        {
            g.setColour (Colour (0xff15151c));
            g.fillRoundedRectangle (r, 6.0f);
        }
        g.setColour (b == band ? Colours::white : c.withAlpha (s.on ? 0.9f : 0.5f));
        g.drawRoundedRectangle (r, 6.0f, b == band ? 2.0f : 1.0f);
        g.setColour (s.on ? Colour (0xff0b0b10) : c.withAlpha (0.8f));
        g.setFont (font (12.0f, true));
        g.drawText (String (b + 1), r, Justification::centred, false);
        if (proc.aiBand[(size_t) b] && s.on)
        {
            g.setColour (col::ai);
            g.fillEllipse (r.getRight() - 7.0f, r.getY() + 1.0f, 6.0f, 6.0f);
        }
    }

    // filter types
    for (int t = 0; t < kNumTypes; ++t)
    {
        const auto r = typeRect (t);
        const bool sel = cur.type == t;
        if (sel)
        {
            drawGlow (g, r, bc.withAlpha (0.25f), 5.0f);
            g.setColour (bc.withAlpha (0.22f));
        }
        else g.setColour (Colour (0xff0d0d12));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (sel ? bc : col::edge);
        g.drawRoundedRectangle (r, 6.0f, sel ? 1.6f : 1.0f);
        drawTypeIcon (g, t, r.withTrimmedBottom (9.0f), sel ? bc : (typeIsKey (t) ? col::pitchClass (t * 3) : col::dim));
        g.setColour (sel ? col::text : col::dim);
        g.setFont (font (8.5f, true));
        g.drawText (typeShortName (t), r.withTrimmedTop (r.getHeight() - 11.0f), Justification::centred, false);
    }

    // info
    auto info = Rectangle<float> (14.0f, 192.0f, 340.0f, 66.0f);
    g.setColour (Colour (0xff0b0b10));
    g.fillRoundedRectangle (info, 6.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (info, 6.0f, 1.0f);
    g.setColour (bc);
    g.setFont (font (13.0f, true));
    String l1 = "BAND " + String (band + 1) + "   " + String (typeName (cur.type)).toUpperCase() + (cur.on ? "" : "   (OFF)");
    if (proc.aiBand[(size_t) band]) l1 << "   AI";
    g.drawText (l1, info.reduced (10.0f, 6.0f).removeFromTop (16.0f), Justification::centredLeft, false);
    g.setColour (col::text);
    g.setFont (font (11.5f, true));
    g.drawText (freqText (cur.freq) + "  =  " + noteOf (cur.freq) + "   " + stereoName (cur.stereo),
                info.reduced (10.0f, 6.0f).withTrimmedTop (19.0f).removeFromTop (15.0f), Justification::centredLeft, false);
    g.setColour (col::dim);
    g.setFont (font (11.0f));
    String l3;
    if (typeIsKey (cur.type)) l3 = "In-key notes " + String (cur.gain >= 0 ? "up" : "down") + ", out-of-key the other way.  Range " + String (keyRangeOctaves (cur.q), 1) + " oct";
    else if (typeIsCut (cur.type)) l3 = "Slope " + String (cur.slope, 1) + " dB/oct   resonance Q " + String (cur.q, 2);
    else if (cur.dyn) l3 = "Dynamic: " + String (cur.polarity == 0 ? "compress" : "expand") + " above " + String (cur.thr, 1) + " dB";
    else l3 = "Drag the node in the display, wheel = Q, alt-click = solo";
    g.drawText (l3, info.reduced (10.0f, 6.0f).withTrimmedTop (36.0f), Justification::centredLeft, false);

    // gain-reduction meter
    auto m = Rectangle<float> (606.0f, 84.0f, 14.0f, 172.0f);
    g.setColour (Colour (0xff050507));
    g.fillRoundedRectangle (m, 3.0f);
    const float mid = m.getCentreY();
    const float h = jlimit (-1.0f, 1.0f, gr / 24.0f) * m.getHeight() * 0.5f;
    g.setColour (gr < 0 ? col::aiHot : Colour (0xffff8a3d));
    if (h < 0) g.fillRect (m.getX() + 2.0f, mid, m.getWidth() - 4.0f, -h);
    else g.fillRect (m.getX() + 2.0f, mid - h, m.getWidth() - 4.0f, h);
    g.setColour (Colours::white.withAlpha (0.4f));
    g.drawHorizontalLine ((int) mid, m.getX(), m.getRight());
    g.setColour (col::edge);
    g.drawRoundedRectangle (m, 3.0f, 1.0f);
    g.setColour (col::dim);
    g.setFont (font (9.5f, true));
    g.drawText ("DYN " + String (gr, 1), Rectangle<float> (530.0f, 238.0f, 74.0f, 14.0f), Justification::centredRight, false);
}

void BandPanel::resized()
{
    on.setBounds (476, 9, 44, 26);
    solo.setBounds (524, 9, 48, 26);
    del.setBounds (576, 9, 46, 26);
    freq.setBounds (8, 80, 86, 104);
    gain.setBounds (96, 80, 86, 104);
    q.setBounds (184, 80, 86, 104);
    slope.setBounds (272, 80, 86, 104);
    for (int i = 0; i < stereoButtons.size(); ++i)
        stereoButtons[i]->setBounds (366 + i * 47, 84, 45, 22);
    dyn.setBounds (366, 112, 84, 24);
    pol.setBounds (454, 112, 76, 24);
    sc.setBounds (534, 112, 66, 24);
    thr.setBounds (362, 142, 61, 84);
    ratio.setBounds (422, 142, 61, 84);
    att.setBounds (482, 142, 61, 84);
    rel.setBounds (542, 142, 61, 84);
}

void BandPanel::mouseDown (const MouseEvent& e)
{
    for (int b = 0; b < kNumBands; ++b)
        if (chipRect (b).contains (e.position))
        {
            if (e.mods.isPopupMenu())
            {
                const bool isOn = proc.readBand (b).on;
                proc.setParam (MateoEqProcessor::bandId (b, "on"), isOn ? 0.0f : 1.0f);
            }
            if (onSelect) onSelect (b);
            return;
        }
    for (int t = 0; t < kNumTypes; ++t)
        if (typeRect (t).contains (e.position))
        {
            proc.setParam (MateoEqProcessor::bandId (band, "type"), (float) t);
            if (typeIsKey (t) && proc.readBand (band).q < 0.5f) proc.setParam (MateoEqProcessor::bandId (band, "q"), 1.5f);
            if (! proc.readBand (band).on) proc.setParam (MateoEqProcessor::bandId (band, "on"), 1.0f);
            proc.undo.beginNewTransaction();
            return;
        }
}

//==============================================================================
MasterPanel::MasterPanel (MateoEqProcessor& p) : proc (p)
{
    inMeter.label = "IN";
    outMeter.label = "OUT";
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);
    input.attach (proc.apvts, "inGain");
    output.attach (proc.apvts, "outGain");
    width.attach (proc.apvts, "width");
    monoFreq.attach (proc.apvts, "monoFreq");
    ceiling.attach (proc.apvts, "ceiling");
    mono.attach (proc.apvts, "monoOn");
    match.attach (proc.apvts, "match");
    inLim.attach (proc.apvts, "inLim");
    outLim.attach (proc.apvts, "outLim");
    match.setTooltip ("Keeps the output as loud as the input, so you judge the EQ and not the volume");
    mono.setTooltip ("Makes everything below the MONO frequency mono");
    for (auto* c : std::initializer_list<Component*> { &input, &output, &width, &monoFreq, &ceiling, &mono, &match, &inLim, &outLim })
        addAndMakeVisible (c);
}

void MasterPanel::tick()
{
    inMeter.setLevels (proc.inPeak[0].load(), proc.inPeak[1].load(), proc.inRms[0].load(), proc.inRms[1].load());
    outMeter.setLevels (proc.outPeak[0].load(), proc.outPeak[1].load(), proc.outRms[0].load(), proc.outRms[1].load());
    repaint (60, 30, 110, 170);
}

void MasterPanel::paint (Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (col::text);
    g.setFont (font (13.0f, true));
    g.drawText ("MASTER", Rectangle<float> (0.0f, 6.0f, (float) getWidth(), 16.0f), Justification::centred, false);
    auto r = Rectangle<float> (64.0f, 46.0f, 102.0f, 150.0f);
    auto line = [&] (const String& label, const String& value, Colour c, float y)
    {
        g.setColour (col::dim);
        g.setFont (font (9.5f, true));
        g.drawText (label, Rectangle<float> (r.getX(), y, r.getWidth(), 12.0f), Justification::centred, false);
        g.setColour (c);
        g.setFont (font (15.0f, true));
        g.drawText (value, Rectangle<float> (r.getX(), y + 12.0f, r.getWidth(), 18.0f), Justification::centred, false);
    };
    const float m = proc.matchDb.load(), il = proc.inLimGr.load(), ol = proc.outLimGr.load();
    line ("GAIN MATCH", (m >= 0 ? "+" : "") + String (m, 1) + " dB", Colour (0xff5ee7ff), r.getY());
    line ("IN LIMIT", String (il, 1) + " dB", Colour (0xffffb347), r.getY() + 46.0f);
    line ("OUT LIMIT", String (ol, 1) + " dB", Colour (0xffff5a5a), r.getY() + 92.0f);
}

void MasterPanel::resized()
{
    inMeter.setBounds (12, 28, 48, 172);
    outMeter.setBounds (170, 28, 48, 172);
    input.setBounds (12, 204, 100, 92);
    output.setBounds (118, 204, 100, 92);
    width.setBounds (6, 298, 74, 86);
    monoFreq.setBounds (78, 298, 74, 86);
    ceiling.setBounds (150, 298, 74, 86);
    mono.setBounds (10, 388, 102, 23);
    match.setBounds (118, 388, 102, 23);
    inLim.setBounds (10, 413, 102, 23);
    outLim.setBounds (118, 413, 102, 23);
}

//==============================================================================
KeyPanel::KeyPanel (MateoEqProcessor& p, KeyDetector& d) : proc (p), det (d)
{
    for (int i = 0; i < 3; ++i)
    {
        auto* b = slotButtons.add (new GlowButton (kSlotNames[i], col::pitchClass (i * 4)));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { proc.setParam ("keySlot", (float) i); };
        b->setTooltip ("Scale slot - automate 'Scale Slot' to change key during the song");
        addAndMakeVisible (b);
    }
    for (int n = 0; n < 12; ++n) root.addItem (noteName (n), n + 1);
    for (int s = 0; s < kNumScales; ++s) scale.addItem (scaleName (s), s + 1);
    root.setJustificationType (Justification::centred);
    addAndMakeVisible (root);
    addAndMakeVisible (scale);
    detect.setClickingTogglesState (false);
    detect.setTooltip ("Detect the key from the audio playing through the plugin");
    detect.onClick = [this]
    {
        int r = 0, sc = 0; float conf = 0.0f;
        if (det.estimate (r, sc, conf))
        {
            const String sn = kSlotNames[slot()];
            proc.setParam ("root" + sn, (float) r);
            proc.setParam ("scale" + sn, (float) sc);
            detectMsg = String ("Detected ") + noteName (r) + (sc == 0 ? " major" : " minor") + "  (" + String (roundToInt (conf * 100.0f)) + " %)";
        }
        else detectMsg = "Play some music through the plugin first";
        repaint();
    };
    learn.setTooltip ("Play notes on your MIDI keyboard: they become the scale");
    learn.onClick = [this]
    {
        if (learn.getToggleState())
        {
            proc.midiLearnMask.store (0);
            proc.customMask[(size_t) slot()].store (0);
            proc.setParam ("scale" + String (kSlotNames[slot()]), (float) (kNumScales - 1));
        }
    };
    addAndMakeVisible (detect);
    addAndMakeVisible (learn);
    outKey.attach (proc.apvts, "outKey");
    focus.attach (proc.apvts, "focus");
    addAndMakeVisible (outKey);
    addAndMakeVisible (focus);
}

int KeyPanel::slot() const { return jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("keySlot")->load()); }

void KeyPanel::attachSlot()
{
    const int s = slot();
    if (s == attachedSlot) return;
    attachedSlot = s;
    rootAtt.reset();
    scaleAtt.reset();
    rootAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "root" + String (kSlotNames[s]), root);
    scaleAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "scale" + String (kSlotNames[s]), scale);
}

void KeyPanel::tick()
{
    attachSlot();
    for (int i = 0; i < 3; ++i) slotButtons[i]->setToggleState (i == slot(), dontSendNotification);
    if (learn.getToggleState())
    {
        const int m = proc.midiLearnMask.exchange (0);
        if (m != 0)
        {
            auto& cm = proc.customMask[(size_t) slot()];
            cm.store (cm.load() | m);
        }
    }
    int r = 0, sc = 0; float conf = 0.0f;
    const String h = det.estimate (r, sc, conf) ? String (noteName (r)) + (sc == 0 ? " major" : " minor") + "  " + String (roundToInt (conf * 100.0f)) + " %" : String ("...");
    if (h != heard) heard = h;
    repaint (0, 40, 380, 192);
}

Rectangle<float> KeyPanel::pianoKey (int pc) const
{
    static const int whiteIndex[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    static const float blackPos[12] = { 0, 0.68f, 0, 1.72f, 0, 0, 3.66f, 0, 4.7f, 0, 5.74f, 0 };
    const float x0 = 10.0f, y0 = 44.0f, w = 360.0f / 7.0f, h = 92.0f;
    if (whiteIndex[pc] >= 0) return { x0 + whiteIndex[pc] * w, y0, w - 2.0f, h };
    return { x0 + blackPos[pc] * w, y0, w * 0.62f, h * 0.6f };
}

void KeyPanel::paint (Graphics& g)
{
    const int mask = proc.currentScaleMask();
    const int r = (int) proc.apvts.getRawParameterValue ("root" + String (kSlotNames[slot()]))->load();
    for (int pass = 0; pass < 2; ++pass)
        for (int pc = 0; pc < 12; ++pc)
        {
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            if ((pass == 0) == black) continue;
            const auto k = pianoKey (pc);
            const bool in = (mask >> pc) & 1;
            const auto c = col::pitchClass (pc);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (k.translated (0.0f, 2.0f), 4.0f);
            Colour base = black ? Colour (0xff121217) : Colour (0xff2c2c36);
            if (in) base = black ? c.withMultipliedBrightness (0.6f) : c.withMultipliedBrightness (0.85f).withMultipliedSaturation (0.8f);
            ColourGradient grad (base.brighter (0.25f), k.getX(), k.getY(), base.darker (0.3f), k.getX(), k.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (k, 4.0f);
            const float act = det.activity (pc);
            if (act > 0.05f)
            {
                g.setColour (Colours::white.withAlpha (act * 0.5f));
                g.fillRoundedRectangle (k.withTrimmedTop (k.getHeight() * (1.0f - act)), 4.0f);
            }
            g.setColour (Colours::black.withAlpha (0.7f));
            g.drawRoundedRectangle (k, 4.0f, 1.0f);
            g.setColour (in ? Colour (0xff0b0b10) : col::dim);
            g.setFont (font (11.0f, true));
            g.drawText (noteName (pc), k.withTrimmedTop (k.getHeight() - 18.0f), Justification::centred, false);
            if (pc == r && proc.apvts.getRawParameterValue ("scale" + String (kSlotNames[slot()]))->load() < (float) (kNumScales - 1))
            {
                g.setColour (Colours::white);
                g.fillEllipse (k.getCentreX() - 3.0f, k.getY() + 6.0f, 6.0f, 6.0f);
            }
        }

    auto info = Rectangle<float> (10.0f, 146.0f, 510.0f, 80.0f);
    g.setColour (Colour (0xff0b0b10));
    g.fillRoundedRectangle (info, 6.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (info, 6.0f, 1.0f);
    g.setFont (font (12.5f, true));
    float x = info.getX() + 10.0f;
    g.setColour (col::dim);
    g.drawText ("SCALE  " + String (kSlotNames[slot()]) + ":", Rectangle<float> (x, info.getY() + 6.0f, 80.0f, 16.0f), Justification::centredLeft, false);
    x += 80.0f;
    for (int i = 0; i < 12; ++i)
    {
        const int pc = (r + i) % 12;
        if (! ((mask >> pc) & 1)) continue;
        g.setColour (col::pitchClass (pc));
        g.drawText (noteName (pc), Rectangle<float> (x, info.getY() + 6.0f, 30.0f, 16.0f), Justification::centredLeft, false);
        x += 30.0f;
    }
    g.setColour (col::text);
    g.setFont (font (11.5f, true));
    g.drawText ("HEARD:  " + heard, Rectangle<float> (info.getX() + 10.0f, info.getY() + 26.0f, 300.0f, 16.0f), Justification::centredLeft, false);
    g.setColour (col::aiHot);
    g.drawText (detectMsg, Rectangle<float> (info.getX() + 250.0f, info.getY() + 26.0f, 250.0f, 16.0f), Justification::centredLeft, false);
    g.setColour (col::dim);
    g.setFont (font (10.5f));
    g.drawText ("Click keys to make your own scale.  KEY bands boost notes of the scale and soften the others.",
                Rectangle<float> (info.getX() + 10.0f, info.getY() + 46.0f, 500.0f, 14.0f), Justification::centredLeft, false);
    g.drawText ("Automate SCALE SLOT (A / B / C) to follow key changes in the song.",
                Rectangle<float> (info.getX() + 10.0f, info.getY() + 60.0f, 500.0f, 14.0f), Justification::centredLeft, false);
}

void KeyPanel::resized()
{
    for (int i = 0; i < 3; ++i) slotButtons[i]->setBounds (10 + i * 38, 8, 34, 26);
    root.setBounds (128, 8, 66, 26);
    scale.setBounds (198, 8, 172, 26);
    detect.setBounds (380, 8, 140, 26);
    learn.setBounds (380, 40, 140, 24);
    outKey.setBounds (378, 66, 72, 80);
    focus.setBounds (450, 66, 72, 80);
}

void KeyPanel::mouseDown (const MouseEvent& e)
{
    for (int pass = 1; pass >= 0; --pass)
        for (int pc = 0; pc < 12; ++pc)
        {
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            if ((pass == 1) != black) continue;
            if (! pianoKey (pc).contains (e.position)) continue;
            const int s = slot();
            const int mask = proc.currentScaleMask() ^ (1 << pc);
            proc.customMask[(size_t) s].store (mask);
            proc.setParam ("scale" + String (kSlotNames[s]), (float) (kNumScales - 1));
            repaint();
            return;
        }
}

//==============================================================================
LivePanel::LivePanel (MateoEqProcessor& p) : proc (p)
{
    on.attach (proc.apvts, "liveOn");
    cut.attach (proc.apvts, "liveCut");
    solo.attach (proc.apvts, "liveSolo");
    gain.attach (proc.apvts, "liveGain");
    q.attach (proc.apvts, "liveQ");
    harm.attach (proc.apvts, "liveHarm");
    vel.attach (proc.apvts, "liveVel");
    a.attach (proc.apvts, "liveA");
    d.attach (proc.apvts, "liveD");
    s.attach (proc.apvts, "liveS");
    r.attach (proc.apvts, "liveR");
    on.setTooltip ("Play the EQ with MIDI: every note opens a peak at its pitch");
    cut.setTooltip ("Notes cut instead of boost");
    solo.setTooltip ("Hear only what the played notes pass");
    for (auto* c : std::initializer_list<Component*> { &on, &cut, &solo, &gain, &q, &harm, &vel, &a, &d, &s, &r })
        addAndMakeVisible (c);
}

void LivePanel::tick (float t)
{
    time = t;
    repaint (310, 36, 220, 196);
}

void LivePanel::paint (Graphics& g)
{
    auto box = Rectangle<float> (316.0f, 40.0f, 204.0f, 186.0f);
    g.setColour (Colour (0xff07070a));
    g.fillRoundedRectangle (box, 6.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (box, 6.0f, 1.0f);
    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const float A = P ("liveA"), D = P ("liveD"), S = P ("liveS"), R = P ("liveR");
    const float total = A + D + 0.4f + R;
    auto env = box.reduced (10.0f, 28.0f).withTrimmedTop (-10.0f);
    auto px = [&] (float t) { return env.getX() + t / total * env.getWidth(); };
    auto py = [&] (float v) { return env.getBottom() - v * env.getHeight(); };
    Path p;
    p.startNewSubPath (px (0), py (0));
    p.lineTo (px (A), py (1));
    p.lineTo (px (A + D), py (S));
    p.lineTo (px (A + D + 0.4f), py (S));
    p.lineTo (px (total), py (0));
    Path fill = p;
    fill.closeSubPath();
    ColourGradient grad (Colour (0xffff7ad9).withAlpha (0.45f), 0.0f, env.getY(), Colour (0xff6bff9e).withAlpha (0.08f), 0.0f, env.getBottom(), false);
    g.setGradientFill (grad);
    g.fillPath (fill);
    g.setColour (Colour (0xffff7ad9));
    g.strokePath (p, PathStrokeType (2.0f));

    const int mask = proc.live.activeMask();
    String playing;
    for (int pc = 0; pc < 12; ++pc)
        if ((mask >> pc) & 1)
        {
            playing << noteName (pc) << " ";
            const float e = proc.live.envelopeOf (pc);
            g.setColour (col::pitchClass (pc).withAlpha (0.8f));
            g.fillEllipse (px (A * 0.5f + (float) pc * 0.01f) - 4.0f, py (e) - 4.0f, 8.0f, 8.0f);
        }
    g.setColour (col::text);
    g.setFont (font (11.5f, true));
    g.drawText (mask != 0 ? "PLAYING  " + playing : String ("PLAY MIDI NOTES INTO THE PLUGIN"), box.reduced (8.0f).removeFromTop (16.0f), Justification::centredLeft, false);
    g.setColour (col::dim);
    g.setFont (font (10.0f));
    g.drawText ("ADSR of every note", box.reduced (8.0f).removeFromBottom (14.0f), Justification::centredLeft, false);
}

void LivePanel::resized()
{
    on.setBounds (10, 8, 96, 26);
    cut.setBounds (110, 8, 96, 26);
    solo.setBounds (210, 8, 104, 26);
    int x = 8;
    for (auto* k : { &gain, &q, &harm, &vel }) { k->setBounds (x, 40, 76, 92); x += 76; }
    x = 8;
    for (auto* k : { &a, &d, &s, &r }) { k->setBounds (x, 136, 76, 92); x += 76; }
}

//==============================================================================
AiPanel::AiPanel (MateoEqProcessor& p) : proc (p)
{
    listen.setClickingTogglesState (false);
    listen.setTooltip ("AI ASSIST: play your track for a few seconds; it detects the source, the key and resonances and sets the bands");
    listen.onClick = [this] { if (onListen) onListen(); };
    remove.setClickingTogglesState (false);
    remove.onClick = [this] { if (onRemove) onRemove(); };
    source.addItem ("Source: Auto", 1);
    for (int c = 0; c < Assistant::kNumClasses; ++c) source.addItem (String ("Source: ") + Assistant::className (c), c + 2);
    source.setSelectedId (1, dontSendNotification);
    for (int s = 0; s < Assistant::kStyles; ++s) style.addItem (Assistant::styleName (s), s + 1);
    style.setSelectedId (2, dontSendNotification);
    amount.slider.setRange (0.0, 1.5, 0.01);
    amount.slider.setValue (proc.aiAmount, dontSendNotification);
    amount.slider.setDoubleClickReturnValue (true, 1.0);
    amount.slider.textFromValueFunction = [] (double v) { return String (roundToInt (v * 100.0)) + " %"; };
    amount.slider.onValueChange = [this] { if (onAmount) onAmount ((float) amount.slider.getValue()); };
    for (auto* c : std::initializer_list<Component*> { &listen, &remove, &source, &style, &amount })
        addAndMakeVisible (c);
    findings.add ("Press LISTEN and play the track (about 8 seconds).");
    findings.add ("AI ASSIST recognises the source, finds the key and resonances");
    findings.add ("and places EQ bands for you. AMOUNT scales everything it did.");
}

void AiPanel::tick (float t, float prog, bool isListening)
{
    time = t;
    progress = prog;
    listening = isListening;
    listen.setButtonText (listening ? "LISTENING " + String (roundToInt (progress * 100.0f)) + " %" : String ("LISTEN"));
    listen.setToggleState (listening || std::fmod (time, 2.0f) < 1.0f, dontSendNotification);
    listen.setColour (TextButton::buttonOnColourId, col::ai.interpolatedWith (col::aiHot, 0.5f + 0.5f * std::sin (time * 3.0f)));
    repaint (0, 46, 120, 10);
}

void AiPanel::paint (Graphics& g)
{
    auto bar = Rectangle<float> (10.0f, 50.0f, 150.0f, 4.0f);
    g.setColour (Colour (0xff050507));
    g.fillRoundedRectangle (bar, 2.0f);
    if (listening)
    {
        ColourGradient grad (col::ai, bar.getX(), 0.0f, col::aiHot, bar.getRight(), 0.0f, false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * progress), 2.0f);
    }
    auto box = Rectangle<float> (120.0f, 60.0f, 400.0f, 142.0f);
    g.setColour (Colour (0xff07070a));
    g.fillRoundedRectangle (box, 6.0f);
    g.setColour (col::ai.withAlpha (0.5f));
    g.drawRoundedRectangle (box, 6.0f, 1.0f);
    float y = box.getY() + 8.0f;
    for (int i = 0; i < findings.size() && y < box.getBottom() - 14.0f; ++i)
    {
        g.setColour (col::rainbow ((float) i / 8.0f));
        g.fillEllipse (box.getX() + 10.0f, y + 5.0f, 5.0f, 5.0f);
        g.setColour (col::text);
        g.setFont (font (11.5f, i == 0));
        g.drawFittedText (findings[i], Rectangle<float> (box.getX() + 22.0f, y, box.getWidth() - 30.0f, 15.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        y += 16.5f;
    }
    g.setColour (col::dim);
    g.setFont (font (10.0f));
    g.drawText ("Local analysis inside the plugin - no internet, no cloud.  Bands it creates are marked AI.",
                Rectangle<float> (10.0f, 208.0f, 510.0f, 16.0f), Justification::centredLeft, false);
}

void AiPanel::resized()
{
    listen.setBounds (10, 6, 150, 40);
    source.setBounds (170, 12, 164, 26);
    style.setBounds (340, 12, 100, 26);
    remove.setBounds (446, 12, 76, 26);
    amount.setBounds (14, 64, 96, 120);
}

//==============================================================================
CompPanel::CompPanel (MateoEqProcessor& p) : proc (p)
{
    bassOn.attach (proc.apvts, "bassOn");
    hfOn.attach (proc.apvts, "hfOn");
    bThr.attach (proc.apvts, "bassThr");
    bRatio.attach (proc.apvts, "bassRatio");
    bFreq.attach (proc.apvts, "bassFreq");
    hThr.attach (proc.apvts, "hfThr");
    hRatio.attach (proc.apvts, "hfRatio");
    hFreq.attach (proc.apvts, "hfFreq");
    bassOn.setTooltip ("Controls boomy low end: a low shelf that turns down when the bass gets loud");
    hfOn.setTooltip ("Tames harsh highs: a high shelf that turns down when the top gets loud");
    for (auto* c : std::initializer_list<Component*> { &bassOn, &hfOn, &bThr, &bRatio, &bFreq, &hThr, &hRatio, &hFreq })
        addAndMakeVisible (c);
}

void CompPanel::tick()
{
    bassGr = proc.bassComp.dynGainDb.load();
    hfGr = proc.hfComp.dynGainDb.load();
    repaint (0, 140, getWidth(), 92);
}

void CompPanel::paint (Graphics& g)
{
    auto drawGr = [&] (Rectangle<float> r, float gr, Colour c, const String& name)
    {
        g.setColour (Colour (0xff050507));
        g.fillRoundedRectangle (r, 4.0f);
        const float w = jlimit (0.0f, 1.0f, -gr / 12.0f) * r.getWidth();
        ColourGradient grad (c, r.getRight() - w, 0.0f, c.brighter (0.6f), r.getRight(), 0.0f, false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r.withLeft (r.getRight() - w), 4.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (col::text);
        g.setFont (font (11.5f, true));
        g.drawText (name + "   GR " + String (gr, 1) + " dB", r.translated (0.0f, -18.0f).withHeight (16.0f), Justification::centredLeft, false);
    };
    drawGr ({ 12.0f, 172.0f, 236.0f, 14.0f }, bassGr, Colour (0xffffb347), "LOW END");
    drawGr ({ 278.0f, 172.0f, 236.0f, 14.0f }, hfGr, Colour (0xff5ee7ff), "HIGH END");
    g.setColour (col::edge);
    g.drawVerticalLine (264, 8.0f, 224.0f);
    g.setColour (col::dim);
    g.setFont (font (10.0f));
    g.drawText ("Dynamic shelves: they act only when the lows / highs get loud.", Rectangle<float> (12.0f, 198.0f, 500.0f, 14.0f), Justification::centredLeft, false);
}

void CompPanel::resized()
{
    bassOn.setBounds (10, 8, 120, 26);
    bThr.setBounds (8, 40, 80, 100);
    bRatio.setBounds (88, 40, 80, 100);
    bFreq.setBounds (168, 40, 80, 100);
    hfOn.setBounds (276, 8, 120, 26);
    hThr.setBounds (274, 40, 80, 100);
    hRatio.setBounds (354, 40, 80, 100);
    hFreq.setBounds (434, 40, 80, 100);
}

} // namespace meq::ui
