#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace meq;
using namespace juce;

namespace
{
    NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float a, float b, float t) { return a * std::pow (b / a, t); },
                 [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                 [] (float a, float b, float v) { return jlimit (a, b, v); } };
    }

    const float kDefaultFreq[kNumBands] = { 60, 120, 250, 500, 1000, 2000, 3500, 5000, 8000, 12000, 16000, 80 };

    String hz (float v, int)    { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; }
    String db (float v, int)    { return String (v, 1) + " dB"; }
    String ms (float v, int)    { return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; }
    String pct (float v, int)   { return String (roundToInt (v * 100.0f)) + " %"; }
}

AudioProcessorValueTreeState::ParameterLayout MateoEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    StringArray types, stereo, notes, scales;
    for (int t = 0; t < kNumTypes; ++t) types.add (typeName (t));
    for (int s = 0; s < kNumStereoModes; ++s) stereo.add (stereoName (s));
    for (int n = 0; n < 12; ++n) notes.add (noteName (n));
    for (int s = 0; s < kNumScales; ++s) scales.add (scaleName (s));

    auto F = [] (const String& id, const String& name, NormalisableRange<float> r, float def, std::function<String (float, int)> fmt)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (fmt));
    };
    auto B = [] (const String& id, const String& name, bool def) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def); };
    auto C = [] (const String& id, const String& name, const StringArray& c, int def) { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def); };

    for (int b = 0; b < kNumBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        layout.add (B (bandId (b, "on"), n + "On", false));
        layout.add (C (bandId (b, "type"), n + "Type", types, tPeak));
        layout.add (F (bandId (b, "freq"), n + "Freq", logRange (10.0f, 22000.0f), kDefaultFreq[b], hz));
        layout.add (F (bandId (b, "gain"), n + "Gain", NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f, db));
        layout.add (F (bandId (b, "q"), n + "Q", logRange (0.1f, 40.0f), 0.707f, [] (float v, int) { return String (v, 2); }));
        layout.add (F (bandId (b, "slope"), n + "Slope", NormalisableRange<float> (6.0f, 96.0f, 0.1f), 24.0f, [] (float v, int) { return String (v, 1) + " dB/oct"; }));
        layout.add (C (bandId (b, "stereo"), n + "Stereo", stereo, 0));
        layout.add (B (bandId (b, "dyn"), n + "Dynamic", false));
        layout.add (F (bandId (b, "thr"), n + "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f, db));
        layout.add (F (bandId (b, "ratio"), n + "Ratio", logRange (1.0f, 10.0f), 2.0f, [] (float v, int) { return String (v, 1) + ":1"; }));
        layout.add (F (bandId (b, "att"), n + "Attack", logRange (0.1f, 200.0f), 10.0f, ms));
        layout.add (F (bandId (b, "rel"), n + "Release", logRange (5.0f, 2000.0f), 120.0f, ms));
        layout.add (C (bandId (b, "pol"), n + "Polarity", StringArray { "Compress", "Expand" }, 0));
        layout.add (B (bandId (b, "sc"), n + "Ext Sidechain", false));
        layout.add (B (bandId (b, "solo"), n + "Solo", false));
    }

    layout.add (F ("inGain", "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, db));
    layout.add (F ("outGain", "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, db));
    layout.add (F ("width", "Width", NormalisableRange<float> (0.0f, 2.0f, 0.001f), 1.0f, pct));
    layout.add (B ("monoOn", "Mono Bass", false));
    layout.add (F ("monoFreq", "Mono Bass Freq", logRange (20.0f, 400.0f), 120.0f, hz));
    layout.add (B ("match", "Gain Match", false));
    layout.add (B ("inLim", "Input Limiter", false));
    layout.add (B ("outLim", "Output Limiter", false));
    layout.add (F ("ceiling", "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), -0.3f, db));
    layout.add (B ("bassOn", "Bass Comp", false));
    layout.add (F ("bassThr", "Bass Comp Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -20.0f, db));
    layout.add (F ("bassRatio", "Bass Comp Ratio", logRange (1.0f, 10.0f), 2.5f, [] (float v, int) { return String (v, 1) + ":1"; }));
    layout.add (F ("bassFreq", "Bass Comp Freq", logRange (40.0f, 400.0f), 120.0f, hz));
    layout.add (B ("hfOn", "HF Comp", false));
    layout.add (F ("hfThr", "HF Comp Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -26.0f, db));
    layout.add (F ("hfRatio", "HF Comp Ratio", logRange (1.0f, 10.0f), 2.5f, [] (float v, int) { return String (v, 1) + ":1"; }));
    layout.add (F ("hfFreq", "HF Comp Freq", logRange (2000.0f, 16000.0f), 7000.0f, hz));

    layout.add (C ("keySlot", "Scale Slot", StringArray { "A", "B", "C" }, 0));
    for (auto slot : { "A", "B", "C" })
    {
        layout.add (C (String ("root") + slot, String ("Slot ") + slot + " Root", notes, 0));
        layout.add (C (String ("scale") + slot, String ("Slot ") + slot + " Scale", scales, String (slot) == "B" ? 1 : 0));
    }
    layout.add (F ("outKey", "Out-of-Key Amount", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, pct));
    layout.add (F ("focus", "Key Focus", NormalisableRange<float> (0.25f, 1.5f, 0.01f), 0.6f, [] (float v, int) { return String (v, 2) + " st"; }));

    layout.add (B ("liveOn", "Live Mode", false));
    layout.add (B ("liveCut", "Live Cut", false));
    layout.add (F ("liveGain", "Live Gain", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 9.0f, db));
    layout.add (F ("liveQ", "Live Q", logRange (2.0f, 60.0f), 12.0f, [] (float v, int) { return String (v, 1); }));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "liveHarm", 1 }, "Live Harmonics", 0, 3, 2));
    layout.add (F ("liveA", "Live Attack", logRange (0.001f, 2.0f), 0.01f, [] (float v, int) { return String (v * 1000.0f, 0) + " ms"; }));
    layout.add (F ("liveD", "Live Decay", logRange (0.01f, 4.0f), 0.2f, [] (float v, int) { return String (v, 2) + " s"; }));
    layout.add (F ("liveS", "Live Sustain", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.7f, pct));
    layout.add (F ("liveR", "Live Release", logRange (0.01f, 5.0f), 0.3f, [] (float v, int) { return String (v, 2) + " s"; }));
    layout.add (F ("liveVel", "Live Velocity", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.7f, pct));
    layout.add (B ("liveSolo", "Live Solo", false));
    return layout;
}

MateoEqProcessor::MateoEqProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)),
      apvts (*this, &undo, "PARAMS", createLayout())
{
    for (auto& m : customMask) m.store (0xAB5);
    for (int c = 0; c < 2; ++c) { inPeak[c] = 0; outPeak[c] = 0; inRms[c] = 0; outRms[c] = 0; }
    aiGain.fill (0.0f);
}

bool MateoEqProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out) return false;
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
}

void MateoEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (auto& b : bands) b.prepare (sr);
    bassComp.prepare (sr);
    hfComp.prepare (sr);
    live.prepare (sr);
    master.prepare (sr);
    const auto n = (size_t) jmax (64, samplesPerBlock);
    mono.assign (n, 0.0f); soloL.assign (n, 0.0f); soloR.assign (n, 0.0f); listenL.assign (n, 0.0f); listenR.assign (n, 0.0f);
    listenS[0][0] = listenS[0][1] = listenS[1][0] = listenS[1][1] = 0.0;
    setLatencySamples (0);
}

//==============================================================================
BandSettings MateoEqProcessor::readBand (int b) const
{
    auto v = [this, b] (const char* n) { return apvts.getRawParameterValue (bandId (b, n))->load(); };
    BandSettings s;
    s.on = v ("on") > 0.5f;
    s.type = (int) v ("type");
    s.freq = v ("freq");
    s.gain = v ("gain");
    s.q = v ("q");
    s.slope = v ("slope");
    s.stereo = (int) v ("stereo");
    s.dyn = v ("dyn") > 0.5f;
    s.thr = v ("thr");
    s.ratio = v ("ratio");
    s.attack = v ("att");
    s.release = v ("rel");
    s.polarity = (int) v ("pol");
    s.sidechain = v ("sc") > 0.5f;
    s.solo = v ("solo") > 0.5f;
    return s;
}

void MateoEqProcessor::setParam (const String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = p->convertTo0to1 (value);
        if (std::abs (p->getValue() - norm) < 1.0e-7f) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }
}

void MateoEqProcessor::writeBand (int b, const BandSettings& s)
{
    setParam (bandId (b, "type"), (float) s.type);
    setParam (bandId (b, "freq"), s.freq);
    setParam (bandId (b, "gain"), s.gain);
    setParam (bandId (b, "q"), s.q);
    setParam (bandId (b, "slope"), s.slope);
    setParam (bandId (b, "stereo"), (float) s.stereo);
    setParam (bandId (b, "dyn"), s.dyn ? 1.0f : 0.0f);
    setParam (bandId (b, "thr"), s.thr);
    setParam (bandId (b, "ratio"), s.ratio);
    setParam (bandId (b, "att"), s.attack);
    setParam (bandId (b, "rel"), s.release);
    setParam (bandId (b, "pol"), (float) s.polarity);
    setParam (bandId (b, "sc"), s.sidechain ? 1.0f : 0.0f);
    setParam (bandId (b, "solo"), s.solo ? 1.0f : 0.0f);
    setParam (bandId (b, "on"), s.on ? 1.0f : 0.0f);
}

int MateoEqProcessor::currentScaleMask() const
{
    const int slot = jlimit (0, 2, (int) apvts.getRawParameterValue ("keySlot")->load());
    const char* names[3] = { "A", "B", "C" };
    const int root = (int) apvts.getRawParameterValue (String ("root") + names[slot])->load();
    const int scale = (int) apvts.getRawParameterValue (String ("scale") + names[slot])->load();
    if (scale == kNumScales - 1) return customMask[(size_t) slot].load();
    return rotateMask (scaleMask (scale), root);
}

KeyContext MateoEqProcessor::currentKey() const
{
    KeyContext k;
    k.mask = currentScaleMask();
    k.outAmount = apvts.getRawParameterValue ("outKey")->load();
    k.focus = apvts.getRawParameterValue ("focus")->load();
    k.version = (uint32_t) (k.mask * 7919 + roundToInt (k.outAmount * 1000.0f) * 31 + roundToInt (k.focus * 1000.0f));
    return k;
}

//==============================================================================
void MateoEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numOut = getMainBusNumOutputChannels();
    const bool stereoIO = numOut >= 2;
    if (numOut <= 0 || n <= 0) return;

    float* L = buffer.getWritePointer (0);
    float* R = stereoIO ? buffer.getWritePointer (1) : nullptr;

    const float* scL = nullptr;
    const float* scR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            scL = sc.getReadPointer (0);
            scR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : scL;
        }
    }
    hasSidechain.store (scL != nullptr);

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            live.noteOn (m.getNoteNumber(), m.getFloatVelocity());
            midiLearnMask.fetch_or (1 << (m.getNoteNumber() % 12));
        }
        else if (m.isNoteOff()) live.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) live.allOff();
    }

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    std::array<BandSettings, kNumBands> s;
    int soloBand = -1;
    for (int b = 0; b < kNumBands; ++b)
    {
        s[(size_t) b] = readBand (b);
        if (s[(size_t) b].on && s[(size_t) b].solo && soloBand < 0) soloBand = b;
    }
    KeyContext key = currentKey();

    LiveSettings ls;
    ls.on = P ("liveOn") > 0.5f; ls.cut = P ("liveCut") > 0.5f; ls.gain = P ("liveGain"); ls.q = P ("liveQ");
    ls.harmonics = (int) P ("liveHarm"); ls.attack = P ("liveA"); ls.decay = P ("liveD"); ls.sustain = P ("liveS");
    ls.release = P ("liveR"); ls.velocity = P ("liveVel"); ls.solo = P ("liveSolo") > 0.5f;

    BandSettings bc, hc;
    bc.on = P ("bassOn") > 0.5f; bc.type = tLowShelf; bc.freq = P ("bassFreq"); bc.q = 0.7f; bc.dyn = true;
    bc.thr = P ("bassThr"); bc.ratio = P ("bassRatio"); bc.attack = 15.0f; bc.release = 150.0f;
    hc.on = P ("hfOn") > 0.5f; hc.type = tHighShelf; hc.freq = P ("hfFreq"); hc.q = 0.7f; hc.dyn = true;
    hc.thr = P ("hfThr"); hc.ratio = P ("hfRatio"); hc.attack = 3.0f; hc.release = 80.0f;

    // ---- input
    buffer.applyGain (0, 0, n, Decibels::decibelsToGain (P ("inGain")));
    if (stereoIO) buffer.applyGain (1, 0, n, Decibels::decibelsToGain (P ("inGain")));
    if (P ("inLim") > 0.5f)
    {
        MasterSection::limit (L, R, n, 1.0f, master.inLimGain, master.releaseCoef, stereoIO);
        inLimGr.store (Decibels::gainToDecibels (master.inLimGain));
    }
    else inLimGr.store (0.0f);

    auto meter = [n] (const float* x, std::atomic<float>& peak, std::atomic<float>& rms)
    {
        float pk = 0.0f; double sum = 0.0;
        for (int i = 0; i < n; ++i) { pk = jmax (pk, std::abs (x[i])); sum += (double) x[i] * x[i]; }
        peak.store (jmax (pk, peak.load() * 0.0f));
        rms.store ((float) std::sqrt (sum / n));
    };
    meter (L, inPeak[0], inRms[0]);
    meter (stereoIO ? R : L, inPeak[1], inRms[1]);

    const size_t cap = mono.size();
    for (int pos = 0; pos < n; pos += (int) cap)
    {
        const int m = jmin ((int) cap, n - pos);
        for (int i = 0; i < m; ++i) mono[(size_t) i] = stereoIO ? 0.5f * (L[pos + i] + R[pos + i]) : L[pos + i];
        preFifo.push (mono.data(), m);
    }

    double ms = 0;
    for (int i = 0; i < n; ++i) ms += 0.5 * ((double) L[i] * L[i] + (stereoIO ? (double) R[i] * R[i] : (double) L[i] * L[i]));
    ms /= n;
    const double aPow = 1.0 - std::exp (-(double) n / (1.5 * sr));
    master.inPow += (ms - master.inPow) * aPow;

    // ---- the EQ chain
    if (soloBand >= 0)
    {
        const auto& sb = s[(size_t) soloBand];
        if (sb.type == tLowShelf || sb.type == tLowCut || sb.type == tKeyShelfLow) listen = design::lowpass (sr, sb.freq, 0.7071);
        else if (sb.type == tHighShelf || sb.type == tHighCut || sb.type == tKeyShelfHigh) listen = design::highpass (sr, sb.freq, 0.7071);
        else listen = design::bandpass (sr, sb.freq, typeIsKey (sb.type) ? 0.5 : jmax (0.5f, sb.q));
    }

    for (int pos = 0; pos < n; pos += kSubBlock)
    {
        const int m = jmin (kSubBlock, n - pos);
        float* l = L + pos;
        float* r = stereoIO ? R + pos : nullptr;
        const size_t lp = (size_t) pos % cap;

        if (soloBand >= 0 && lp + (size_t) m <= cap)
            for (int i = 0; i < m; ++i)
            {
                listenL[lp + (size_t) i] = processSection (listen, listenS[0][0], listenS[0][1], l[i]);
                listenR[lp + (size_t) i] = r != nullptr ? processSection (listen, listenS[1][0], listenS[1][1], r[i]) : listenL[lp + (size_t) i];
            }

        for (int b = 0; b < kNumBands; ++b)
            bands[(size_t) b].process (l, r, m, scL != nullptr ? scL + pos : nullptr, scR != nullptr ? scR + pos : nullptr,
                                       s[(size_t) b], key, stereoIO);

        float* sl = lp + (size_t) m <= cap ? soloL.data() + lp : nullptr;
        float* sr2 = lp + (size_t) m <= cap ? soloR.data() + lp : nullptr;
        live.process (l, r, m, ls, stereoIO, sl, sr2);

        bassComp.process (l, r, m, nullptr, nullptr, bc, key, stereoIO);
        hfComp.process (l, r, m, nullptr, nullptr, hc, key, stereoIO);

        if (soloBand >= 0 && lp + (size_t) m <= cap)
            for (int i = 0; i < m; ++i) { l[i] = listenL[lp + (size_t) i]; if (r != nullptr) r[i] = listenR[lp + (size_t) i]; }
        else if (ls.on && ls.solo && sl != nullptr)
            for (int i = 0; i < m; ++i) { l[i] = sl[i]; if (r != nullptr) r[i] = sr2[i]; }
    }

    // ---- master
    const float width = P ("width");
    const bool monoOn = P ("monoOn") > 0.5f;
    if (stereoIO && (monoOn || std::abs (width - 1.0f) > 0.001f))
        master.widthAndMono (L, R, n, width, monoOn, P ("monoFreq"));

    double msOut = 0;
    for (int i = 0; i < n; ++i) msOut += 0.5 * ((double) L[i] * L[i] + (stereoIO ? (double) R[i] * R[i] : (double) L[i] * L[i]));
    msOut /= n;
    master.outPow += (msOut - master.outPow) * aPow;
    const bool match = P ("match") > 0.5f;
    const double target = match && master.inPow > 1.0e-8 && master.outPow > 1.0e-8
                              ? jlimit (-12.0, 12.0, 10.0 * std::log10 (master.inPow / master.outPow)) : 0.0;
    master.matchDb += (target - master.matchDb) * (1.0 - std::exp (-(double) n / (0.4 * sr)));
    matchDb.store ((float) master.matchDb);

    const float outGain = Decibels::decibelsToGain (P ("outGain") + (float) master.matchDb);
    buffer.applyGain (0, 0, n, outGain);
    if (stereoIO) buffer.applyGain (1, 0, n, outGain);

    if (P ("outLim") > 0.5f)
    {
        MasterSection::limit (L, R, n, Decibels::decibelsToGain (P ("ceiling")), master.outLimGain, master.releaseCoef, stereoIO);
        outLimGr.store (Decibels::gainToDecibels (master.outLimGain));
    }
    else outLimGr.store (0.0f);

    meter (L, outPeak[0], outRms[0]);
    meter (stereoIO ? R : L, outPeak[1], outRms[1]);
    for (int pos = 0; pos < n; pos += (int) cap)
    {
        const int m = jmin ((int) cap, n - pos);
        for (int i = 0; i < m; ++i) mono[(size_t) i] = stereoIO ? 0.5f * (L[pos + i] + R[pos + i]) : L[pos + i];
        postFifo.push (mono.data(), m);
    }

    for (int c = numOut; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
}

//==============================================================================
void MateoEqProcessor::applyBands (const std::vector<BandSettings>& list, const std::map<String, float>& m)
{
    for (int b = 0; b < kNumBands; ++b)
    {
        BandSettings s;
        if (b < (int) list.size()) s = list[(size_t) b];
        else { s.on = false; s.freq = kDefaultFreq[b]; }
        writeBand (b, s);
        aiBand[(size_t) b] = false;
    }
    auto get = [&m] (const char* k, float def) { auto it = m.find (k); return it != m.end() ? it->second : def; };
    setParam ("inGain", get ("in", 0)); setParam ("outGain", get ("out", 0)); setParam ("width", get ("width", 1));
    setParam ("monoOn", m.count ("mono") ? 1.0f : 0.0f); setParam ("monoFreq", get ("mono", 120));
    setParam ("match", get ("match", 0)); setParam ("inLim", get ("inlim", 0)); setParam ("outLim", get ("outlim", 0));
    setParam ("ceiling", get ("ceil", -0.3f));
    setParam ("bassOn", m.count ("bass") ? 1.0f : 0.0f); setParam ("bassThr", get ("bass", -20)); setParam ("bassRatio", get ("bassr", 2.5f));
    setParam ("bassFreq", get ("bassf", 120));
    setParam ("hfOn", m.count ("hf") ? 1.0f : 0.0f); setParam ("hfThr", get ("hf", -26)); setParam ("hfRatio", get ("hfr", 2.5f));
    setParam ("hfFreq", get ("hff", 7000));
    setParam ("outKey", get ("outkey", 50) / 100.0f); setParam ("focus", get ("focus", 0.6f));
}

void MateoEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    const auto& p = list[(size_t) index];
    applyBands (parseBands (p.bands), parseMaster (p.master));
    currentPresetName = p.name;
    undo.beginNewTransaction();
}

ValueTree MateoEqProcessor::captureState()
{
    auto t = apvts.copyState();
    auto old = t.getChildWithName ("EXTRA");
    if (old.isValid()) t.removeChild (old, nullptr);
    ValueTree x ("EXTRA");
    x.setProperty ("maskA", customMask[0].load(), nullptr);
    x.setProperty ("maskB", customMask[1].load(), nullptr);
    x.setProperty ("maskC", customMask[2].load(), nullptr);
    StringArray flags, gains;
    for (int b = 0; b < kNumBands; ++b) { flags.add (aiBand[(size_t) b] ? "1" : "0"); gains.add (String (aiGain[(size_t) b], 3)); }
    x.setProperty ("ai", flags.joinIntoString (","), nullptr);
    x.setProperty ("aiGain", gains.joinIntoString (","), nullptr);
    x.setProperty ("aiAmount", aiAmount, nullptr);
    x.setProperty ("preset", currentPresetName, nullptr);
    t.addChild (x, -1, nullptr);
    return t;
}

void MateoEqProcessor::restoreState (const ValueTree& tree)
{
    if (! tree.isValid()) return;
    auto copy = tree.createCopy();
    auto x = copy.getChildWithName ("EXTRA");
    if (x.isValid())
    {
        customMask[0].store ((int) x.getProperty ("maskA", 0xAB5));
        customMask[1].store ((int) x.getProperty ("maskB", 0xAB5));
        customMask[2].store ((int) x.getProperty ("maskC", 0xAB5));
        auto flags = StringArray::fromTokens (x.getProperty ("ai").toString(), ",", "");
        auto gains = StringArray::fromTokens (x.getProperty ("aiGain").toString(), ",", "");
        for (int b = 0; b < kNumBands; ++b)
        {
            aiBand[(size_t) b] = b < flags.size() && flags[b] == "1";
            aiGain[(size_t) b] = b < gains.size() ? gains[b].getFloatValue() : 0.0f;
        }
        aiAmount = (float) x.getProperty ("aiAmount", 1.0);
        currentPresetName = x.getProperty ("preset", "Init (flat)").toString();
        copy.removeChild (x, nullptr);
    }
    apvts.replaceState (copy);
}

void MateoEqProcessor::switchAB (int which)
{
    which = jlimit (0, 1, which);
    if (which == activeAB) return;
    abSlots[activeAB] = captureState();
    if (abSlots[which].isValid())
        restoreState (abSlots[which]);
    activeAB = which;
}

File MateoEqProcessor::userPresetFolder()
{
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Mateo EQ Pro").getChildFile ("Presets");
}

bool MateoEqProcessor::saveUserPreset (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    userPresetFolder().createDirectory();
    currentPresetName = clean;
    if (auto xml = captureState().createXml())
        return xml->writeTo (userPresetFolder().getChildFile (clean + ".meqpreset"));
    return false;
}

bool MateoEqProcessor::loadUserPreset (const File& f)
{
    if (auto xml = XmlDocument::parse (f))
    {
        restoreState (ValueTree::fromXml (*xml));
        currentPresetName = f.getFileNameWithoutExtension();
        undo.beginNewTransaction();
        return true;
    }
    return false;
}

void MateoEqProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = captureState().createXml())
        copyXmlToBinary (*xml, dest);
}

void MateoEqProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            restoreState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MateoEqProcessor::createEditor()
{
    return new MateoEqEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MateoEqProcessor();
}
