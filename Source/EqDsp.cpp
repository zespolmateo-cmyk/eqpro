#include "EqDsp.h"
#include <cmath>

namespace meq
{
namespace
{
    constexpr double kPi = juce::MathConstants<double>::pi;

    const char* kTypeNames[kNumTypes] = { "Peak", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch",
                                          "Band Pass", "Tilt", "Key Peak", "Key Shelf Low", "Key Shelf High" };
    const char* kTypeShort[kNumTypes] = { "PEAK", "LOW SH", "HIGH SH", "LOW CUT", "HIGH CUT", "NOTCH",
                                          "BAND", "TILT", "KEY", "KEY LS", "KEY HS" };
    const char* kStereoNames[kNumStereoModes] = { "Stereo", "Mid", "Side", "Left", "Right" };
    const char* kNotes[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

    const char* kScaleNames[kNumScales] = { "Major", "Minor", "Harmonic Minor", "Melodic Minor", "Dorian", "Phrygian",
                                            "Lydian", "Mixolydian", "Locrian", "Major Pentatonic", "Minor Pentatonic",
                                            "Blues", "Chromatic", "Custom" };
    int maskOf (std::initializer_list<int> steps)
    {
        int m = 0;
        for (int s : steps) m |= 1 << s;
        return m;
    }

    Coeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        Coeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    struct Rbj
    {
        double cw, sw, alpha;
        Rbj (double fs, double f, double q)
        {
            f = juce::jlimit (5.0, fs * 0.49, f);
            q = juce::jlimit (0.05, 80.0, q);
            const double w0 = 2.0 * kPi * f / fs;
            cw = std::cos (w0);
            sw = std::sin (w0);
            alpha = sw / (2.0 * q);
        }
    };

    double erb (double f) { return 24.7 * (4.37 * f / 1000.0 + 1.0); }
}

const char* typeName (int t)       { return kTypeNames[juce::jlimit (0, kNumTypes - 1, t)]; }
const char* typeShortName (int t)  { return kTypeShort[juce::jlimit (0, kNumTypes - 1, t)]; }
const char* stereoName (int m)     { return kStereoNames[juce::jlimit (0, kNumStereoModes - 1, m)]; }
const char* scaleName (int s)      { return kScaleNames[juce::jlimit (0, kNumScales - 1, s)]; }
const char* noteName (int pc)      { return kNotes[((pc % 12) + 12) % 12]; }
bool typeHasGain (int t)           { return t == tPeak || t == tLowShelf || t == tHighShelf || t == tTilt || typeIsKey (t); }
bool typeHasDynamics (int t)       { return typeHasGain (t); }
bool typeIsKey (int t)             { return t == tKeyPeak || t == tKeyShelfLow || t == tKeyShelfHigh; }
bool typeIsCut (int t)             { return t == tLowCut || t == tHighCut; }

int scaleMask (int s)
{
    switch (juce::jlimit (0, kNumScales - 1, s))
    {
        case 0:  return maskOf ({ 0, 2, 4, 5, 7, 9, 11 });
        case 1:  return maskOf ({ 0, 2, 3, 5, 7, 8, 10 });
        case 2:  return maskOf ({ 0, 2, 3, 5, 7, 8, 11 });
        case 3:  return maskOf ({ 0, 2, 3, 5, 7, 9, 11 });
        case 4:  return maskOf ({ 0, 2, 3, 5, 7, 9, 10 });
        case 5:  return maskOf ({ 0, 1, 3, 5, 7, 8, 10 });
        case 6:  return maskOf ({ 0, 2, 4, 6, 7, 9, 11 });
        case 7:  return maskOf ({ 0, 2, 4, 5, 7, 9, 10 });
        case 8:  return maskOf ({ 0, 1, 3, 5, 6, 8, 10 });
        case 9:  return maskOf ({ 0, 2, 4, 7, 9 });
        case 10: return maskOf ({ 0, 3, 5, 7, 10 });
        case 11: return maskOf ({ 0, 3, 5, 6, 7, 10 });
        case 12: return 0xfff;
        default: return maskOf ({ 0, 2, 4, 5, 7, 9, 11 });
    }
}

std::complex<double> Coeffs::response (double w) const noexcept
{
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
}

//==============================================================================
namespace design
{
    Coeffs peak (double fs, double f, double q, double g)
    {
        const Rbj r (fs, f, q);
        const double A = std::pow (10.0, g / 40.0);
        return normalise (1 + r.alpha * A, -2 * r.cw, 1 - r.alpha * A, 1 + r.alpha / A, -2 * r.cw, 1 - r.alpha / A);
    }

    Coeffs lowShelf (double fs, double f, double q, double g)
    {
        const Rbj r (fs, f, q);
        const double A = std::pow (10.0, g / 40.0), s = 2.0 * std::sqrt (A) * r.alpha;
        return normalise (A * ((A + 1) - (A - 1) * r.cw + s), 2 * A * ((A - 1) - (A + 1) * r.cw), A * ((A + 1) - (A - 1) * r.cw - s),
                          (A + 1) + (A - 1) * r.cw + s, -2 * ((A - 1) + (A + 1) * r.cw), (A + 1) + (A - 1) * r.cw - s);
    }

    Coeffs highShelf (double fs, double f, double q, double g)
    {
        const Rbj r (fs, f, q);
        const double A = std::pow (10.0, g / 40.0), s = 2.0 * std::sqrt (A) * r.alpha;
        return normalise (A * ((A + 1) + (A - 1) * r.cw + s), -2 * A * ((A - 1) + (A + 1) * r.cw), A * ((A + 1) + (A - 1) * r.cw - s),
                          (A + 1) - (A - 1) * r.cw + s, 2 * ((A - 1) - (A + 1) * r.cw), (A + 1) - (A - 1) * r.cw - s);
    }

    Coeffs lowpass (double fs, double f, double q)
    {
        const Rbj r (fs, f, q);
        return normalise ((1 - r.cw) / 2, 1 - r.cw, (1 - r.cw) / 2, 1 + r.alpha, -2 * r.cw, 1 - r.alpha);
    }

    Coeffs highpass (double fs, double f, double q)
    {
        const Rbj r (fs, f, q);
        return normalise ((1 + r.cw) / 2, -(1 + r.cw), (1 + r.cw) / 2, 1 + r.alpha, -2 * r.cw, 1 - r.alpha);
    }

    Coeffs notch (double fs, double f, double q)
    {
        const Rbj r (fs, f, q);
        return normalise (1, -2 * r.cw, 1, 1 + r.alpha, -2 * r.cw, 1 - r.alpha);
    }

    Coeffs bandpass (double fs, double f, double q)
    {
        const Rbj r (fs, f, q);
        return normalise (r.alpha, 0, -r.alpha, 1 + r.alpha, -2 * r.cw, 1 - r.alpha);
    }

    Coeffs lowpass1 (double fs, double f)
    {
        const double K = std::tan (kPi * juce::jlimit (5.0, fs * 0.49, f) / fs);
        Coeffs c;
        c.b0 = K / (K + 1); c.b1 = c.b0; c.b2 = 0; c.a1 = (K - 1) / (K + 1); c.a2 = 0;
        return c;
    }

    Coeffs highpass1 (double fs, double f)
    {
        const double K = std::tan (kPi * juce::jlimit (5.0, fs * 0.49, f) / fs);
        Coeffs c;
        c.b0 = 1 / (K + 1); c.b1 = -c.b0; c.b2 = 0; c.a1 = (K - 1) / (K + 1); c.a2 = 0;
        return c;
    }

    // first-order shelves after Zoelzer (DAFX): allpass based, exact at DC / Nyquist
    Coeffs lowShelf1 (double fs, double f, double g)
    {
        const double K = std::tan (kPi * juce::jlimit (5.0, fs * 0.49, f) / fs);
        const double V0 = std::pow (10.0, g / 20.0), H0 = V0 - 1.0;
        const double a = g >= 0 ? (K - 1) / (K + 1) : (K - V0) / (K + V0);
        Coeffs c;
        c.b0 = 1.0 + H0 * 0.5 * (1.0 + a);
        c.b1 = a + H0 * 0.5 * (1.0 + a);
        c.b2 = 0; c.a1 = a; c.a2 = 0;
        return c;
    }

    Coeffs highShelf1 (double fs, double f, double g)
    {
        const double K = std::tan (kPi * juce::jlimit (5.0, fs * 0.49, f) / fs);
        const double V0 = std::pow (10.0, g / 20.0), H0 = V0 - 1.0;
        const double a = g >= 0 ? (K - 1) / (K + 1) : (V0 * K - 1) / (V0 * K + 1);
        Coeffs c;
        c.b0 = 1.0 + H0 * 0.5 * (1.0 - a);
        c.b1 = a - H0 * 0.5 * (1.0 - a);
        c.b2 = 0; c.a1 = a; c.a2 = 0;
        return c;
    }
}

float keyRangeOctaves (float q)
{
    return juce::jlimit (0.5f, 10.0f, 6.0f / juce::jmax (0.05f, q));
}

int designBand (int type, double fs, double f, double g, double q, double slope, const KeyContext& key, Coeffs* out)
{
    using namespace design;
    switch (type)
    {
        case tPeak:      out[0] = peak (fs, f, q, g); return 1;
        case tLowShelf:  out[0] = lowShelf (fs, f, juce::jlimit (0.3, 4.0, q), g); return 1;
        case tHighShelf: out[0] = highShelf (fs, f, juce::jlimit (0.3, 4.0, q), g); return 1;
        case tNotch:     out[0] = notch (fs, f, q); return 1;
        case tBandPass:  out[0] = bandpass (fs, f, q); return 1;
        case tTilt:      out[0] = lowShelf1 (fs, f, -g * 0.5); out[1] = highShelf1 (fs, f, g * 0.5); return 2;

        case tLowCut:
        case tHighCut:
        {
            const bool hp = type == tLowCut;
            for (int i = 0; i < 10; ++i) out[i] = Coeffs();
            const double s = juce::jlimit (6.0, 96.0, slope);
            int order = juce::jlimit (1, 16, (int) std::floor (s / 6.0 + 1.0e-9));
            const double frac = order >= 16 ? 0.0 : s / 6.0 - order;
            const double resonance = juce::jlimit (0.2, 12.0, q / 0.7071);
            int slot = 1;
            if (order % 2 == 1)
                out[0] = hp ? highpass1 (fs, f) : lowpass1 (fs, f);
            const int pairs = order / 2;
            for (int k = 1; k <= pairs; ++k)
            {
                double qk = order % 2 == 1 ? 1.0 / (2.0 * std::cos (k * kPi / order))
                                           : 1.0 / (2.0 * std::cos ((2 * k - 1) * kPi / (2.0 * order)));
                if (k == pairs) qk *= resonance;       // the sharpest section carries the resonance
                out[slot++] = hp ? highpass (fs, f, qk) : lowpass (fs, f, qk);
            }
            if (order == 1 && std::abs (resonance - 1.0) > 0.01)
                out[slot] = hp ? highpass (fs, f, 0.7071 * resonance) : lowpass (fs, f, 0.7071 * resonance);
            // continuously variable slope: a first-order shelf adds the fractional part
            if (frac > 0.001)
                out[9] = hp ? lowShelf1 (fs, f, -18.0 * frac) : highShelf1 (fs, f, -18.0 * frac);
            return 10;
        }

        case tKeyPeak:
        case tKeyShelfLow:
        case tKeyShelfHigh:
        {
            const double range = keyRangeOctaves ((float) q);
            const double step = std::pow (2.0, 1.0 / 12.0) - 1.0;
            for (int i = 0; i < kKeySlots; ++i)
            {
                out[i] = Coeffs();
                const int midi = kKeyFirstMidi + i;
                const double fn = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
                if (fn > fs * 0.45) continue;
                const double oct = std::log2 (fn / juce::jmax (10.0, f));
                double w = 0.0;
                if (type == tKeyPeak)
                {
                    const double d = std::abs (oct);
                    if (d < range * 0.5) w = 0.5 * (1.0 + std::cos (kPi * d / (range * 0.5)));
                }
                else
                {
                    const double t = type == tKeyShelfHigh ? oct : -oct;
                    w = t <= -0.5 ? 0.0 : (t >= 0.5 ? 1.0 : 0.5 * (1.0 + std::sin (kPi * t)));
                }
                if (w <= 0.0) continue;
                const bool inKey = (key.mask >> (midi % 12)) & 1;
                const double gn = (inKey ? g : -g * key.outAmount) * w;
                if (std::abs (gn) < 0.05) continue;
                const double bw = juce::jmax (key.focus * fn * step, 0.12 * erb (fn));
                out[i] = peak (fs, fn, juce::jlimit (2.0, 60.0, fn / bw), gn);
            }
            return kKeySlots;
        }

        default:
            out[0] = Coeffs();
            return 1;
    }
}

double magnitudeDb (const Coeffs* c, int n, double f, double fs)
{
    const double w = 2.0 * kPi * f / fs;
    double mag = 1.0;
    for (int i = 0; i < n; ++i)
        if (! c[i].isUnity())
            mag *= std::abs (c[i].response (w));
    return 20.0 * std::log10 (juce::jmax (1.0e-9, mag));
}

//==============================================================================
void BandProcessor::prepare (double sampleRate)
{
    fs = sampleRate > 0 ? sampleRate : 44100.0;
    reset();
}

void BandProcessor::reset()
{
    for (auto& ch : s1) std::fill (std::begin (ch), std::end (ch), 0.0);
    for (auto& ch : s2) std::fill (std::begin (ch), std::end (ch), 0.0);
    active.fill (false);
    numSlots = 0;
    layoutType = -1;
    designedType = -1;
    wasOn = false;
    d1 = d2 = 0;
    env = -120.0;
    dyn = 0.0;
    dynGainDb.store (0.0f);
    levelDb.store (-120.0f);
}

void BandProcessor::redesign (const BandSettings& s, const KeyContext& key, double gain)
{
    std::array<Coeffs, kMaxSections> tmp;
    const int n = designBand (s.type, fs, curFreq, gain, curQ, curSlope, key, tmp.data());
    for (int k = 0; k < kMaxSections; ++k)
    {
        const bool use = k < n && ! tmp[(size_t) k].isUnity();
        if (use && ! active[(size_t) k])
        {
            s1[0][k] = s1[1][k] = s2[0][k] = s2[1][k] = 0.0;
        }
        active[(size_t) k] = use;
        if (use) c[(size_t) k] = tmp[(size_t) k];
    }
    numSlots = n;
    designedType = s.type;
    designedFreq = curFreq;
    designedGain = gain;
    designedQ = curQ;
    designedSlope = curSlope;
    designedKey = key.version;
}

void BandProcessor::process (float* L, float* R, int n, const float* scL, const float* scR,
                             const BandSettings& s, const KeyContext& key, bool stereoIO)
{
    if (! s.on)
    {
        if (wasOn) reset();
        effGainDb.store (0.0f);
        return;
    }
    if (! wasOn)
    {
        curFreq = s.freq; curGain = s.gain; curQ = s.q; curSlope = s.slope;
        wasOn = true;
    }
    if (s.type != layoutType)
    {
        for (auto& ch : s1) std::fill (std::begin (ch), std::end (ch), 0.0);
        for (auto& ch : s2) std::fill (std::begin (ch), std::end (ch), 0.0);
        active.fill (false);
        layoutType = s.type;
        designedType = -1;
    }

    // parameter smoothing (~20 ms)
    const double a = 1.0 - std::exp (-(double) n / (0.02 * fs));
    curFreq = std::exp (std::log (curFreq) + (std::log (juce::jmax (10.0f, s.freq)) - std::log (curFreq)) * a);
    curGain += (s.gain - curGain) * a;
    curQ = std::exp (std::log (curQ) + (std::log (juce::jmax (0.05f, s.q)) - std::log (curQ)) * a);
    curSlope += (s.slope - curSlope) * a;

    // ---- dynamics
    const bool dynOn = s.dyn && typeHasDynamics (s.type);
    if (dynOn)
    {
        if (s.type == tLowShelf || s.type == tKeyShelfLow)        det = design::lowpass (fs, curFreq, 0.7071);
        else if (s.type == tHighShelf || s.type == tKeyShelfHigh) det = design::highpass (fs, curFreq, 0.7071);
        else if (s.type == tPeak)                                 det = design::bandpass (fs, curFreq, juce::jlimit (0.4, 8.0, curQ));
        else                                                      det = design::bandpass (fs, curFreq, 0.5);

        const double att = std::exp (-1.0 / (juce::jmax (0.1f, s.attack) * 0.001 * fs));
        const double rel = std::exp (-1.0 / (juce::jmax (1.0f, s.release) * 0.001 * fs));
        for (int i = 0; i < n; ++i)
        {
            double x;
            if (s.sidechain && scL != nullptr)  x = 0.5 * (scL[i] + (scR != nullptr ? scR[i] : scL[i]));
            else if (! stereoIO)               x = L[i];
            else switch (s.stereo)
            {
                case smLeft:  x = L[i]; break;
                case smRight: x = R[i]; break;
                case smSide:  x = 0.5 * (L[i] - R[i]); break;
                default:      x = 0.5 * (L[i] + R[i]); break;
            }
            const double y = processSection (det, d1, d2, x);
            const double lvl = 20.0 * std::log10 (std::abs (y) + 1.0e-9);
            env = lvl > env ? att * env + (1.0 - att) * lvl : rel * env + (1.0 - rel) * lvl;
        }
        const double over = env - s.thr;
        const double change = over > 0.0 ? juce::jmin (30.0, over * (1.0 - 1.0 / juce::jmax (1.0f, s.ratio))) : 0.0;
        const double target = juce::jlimit (-24.0, 24.0, s.polarity == 0 ? -change : change);
        dyn += (target - dyn) * 0.6;
    }
    else
    {
        dyn *= 0.5;
        env = juce::jmax (-120.0, env - 1.0);
    }
    dynGainDb.store ((float) dyn);
    levelDb.store ((float) env);

    const double gain = curGain + dyn;
    effGainDb.store ((float) gain);

    const bool isKey = typeIsKey (s.type);
    if (designedType != s.type
        || std::abs (curFreq / designedFreq - 1.0) > 0.0004
        || std::abs (gain - designedGain) > (isKey ? 0.05 : 0.01)
        || std::abs (curQ / designedQ - 1.0) > 0.001
        || std::abs (curSlope - designedSlope) > 0.01
        || (isKey && key.version != designedKey))
        redesign (s, key, gain);

    // ---- filter
    int idx[kMaxSections];
    int count = 0;
    for (int k = 0; k < numSlots; ++k)
        if (active[(size_t) k]) idx[count++] = k;
    if (count == 0) return;

    auto run = [&] (float* x, int ch)
    {
        for (int i = 0; i < n; ++i)
        {
            double v = x[i];
            for (int j = 0; j < count; ++j)
            {
                const int k = idx[j];
                v = processSection (c[(size_t) k], s1[ch][k], s2[ch][k], v);
            }
            x[i] = (float) v;
        }
    };

    if (! stereoIO || R == nullptr) { run (L, 0); return; }

    switch (s.stereo)
    {
        case smLeft:  run (L, 0); break;
        case smRight: run (R, 1); break;
        case smMid:
        case smSide:
        {
            float m[kSubBlock], sd[kSubBlock];
            for (int i = 0; i < n; ++i) { m[i] = 0.5f * (L[i] + R[i]); sd[i] = 0.5f * (L[i] - R[i]); }
            run (s.stereo == smMid ? m : sd, 0);
            for (int i = 0; i < n; ++i) { L[i] = m[i] + sd[i]; R[i] = m[i] - sd[i]; }
            break;
        }
        default: run (L, 0); run (R, 1); break;
    }
}

//==============================================================================
void LiveVoices::prepare (double sampleRate)
{
    fs = sampleRate > 0 ? sampleRate : 44100.0;
    reset();
}

void LiveVoices::reset()
{
    for (auto& v : voices) v = Voice();
    activeNotesMask.store (0);
    for (auto& e : pcEnv) e.store (0.0f);
    for (auto& e : noteGain) e.store (0.0f);
    anyNoteGain = false;
}

void LiveVoices::noteOn (int note, float vel)
{
    Voice* target = nullptr;
    for (auto& v : voices) if (v.stage != 0 && v.note == note) target = &v;
    if (target == nullptr) for (auto& v : voices) if (v.stage == 0) { target = &v; break; }
    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices) if (v.age < target->age) target = &v;
    }
    if (target->stage == 0)
    {
        *target = Voice();
    }
    target->note = note;
    target->vel = juce::jlimit (0.0f, 1.0f, vel);
    target->stage = 1;
    target->age = ++counter;
}

void LiveVoices::noteOff (int note)
{
    for (auto& v : voices)
        if (v.note == note && v.stage >= 1 && v.stage <= 3)
            v.stage = 4;
}

void LiveVoices::allOff()
{
    for (auto& v : voices)
        if (v.stage >= 1 && v.stage <= 3) v.stage = 4;
}

void LiveVoices::process (float* L, float* R, int n, const LiveSettings& s, bool stereoIO, float* soloL, float* soloR)
{
    if (! s.on)
    {
        bool any = false;
        for (auto& v : voices) any = any || v.stage != 0;
        if (any) reset();
        return;
    }

    const double dt = (double) n / fs;
    float pcLocal[12] = {};
    float noteLocal[128] = {};
    int mask = 0;
    const int harm = juce::jlimit (0, kHarm - 1, s.harmonics);

    for (auto& v : voices)
    {
        if (v.stage == 0) continue;
        switch (v.stage)
        {
            case 1: v.env += (float) (dt / juce::jmax (0.001f, s.attack)); if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 2; } break;
            case 2: v.env -= (float) (dt / juce::jmax (0.001f, s.decay)) * (1.0f - s.sustain);
                    if (v.env <= s.sustain) { v.env = s.sustain; v.stage = 3; } break;
            case 3: v.env = s.sustain; break;
            case 4: v.env -= (float) (dt / juce::jmax (0.001f, s.release)); if (v.env <= 0.0f) { v.env = 0.0f; v.stage = 0; } break;
            default: break;
        }
        if (v.stage == 0) continue;

        const float velScale = 1.0f - s.velocity + s.velocity * v.vel;
        const float g = s.gain * v.env * velScale * (s.cut ? -1.0f : 1.0f);
        const double f0 = 440.0 * std::pow (2.0, (v.note - 69) / 12.0);
        for (int h = 0; h < kHarm; ++h)
        {
            const double fh = f0 * (h + 1);
            v.c[h] = (h <= harm && fh < fs * 0.45) ? design::peak (fs, fh, s.q, g / std::sqrt ((double) h + 1.0)) : Coeffs();
        }
        v.bp = design::bandpass (fs, f0, juce::jmax (1.0f, s.q * 0.5f));
        noteLocal[v.note & 127] = std::abs (g) > std::abs (noteLocal[v.note & 127]) ? g : noteLocal[v.note & 127];
        mask |= 1 << (v.note % 12);
        pcLocal[v.note % 12] = juce::jmax (pcLocal[v.note % 12], v.env * velScale);
    }

    if (s.solo && soloL != nullptr)
    {
        for (int i = 0; i < n; ++i) { soloL[i] = 0.0f; if (soloR != nullptr) soloR[i] = 0.0f; }
        for (auto& v : voices)
        {
            if (v.stage == 0) continue;
            const float e = v.env;
            for (int i = 0; i < n; ++i)
            {
                soloL[i] += processSection (v.bp, v.b1[0], v.b2[0], L[i]) * e;
                if (stereoIO && soloR != nullptr && R != nullptr) soloR[i] += processSection (v.bp, v.b1[1], v.b2[1], R[i]) * e;
            }
        }
    }

    for (auto& v : voices)
    {
        if (v.stage == 0) continue;
        for (int h = 0; h <= harm; ++h)
        {
            if (v.c[h].isUnity()) continue;
            for (int i = 0; i < n; ++i)
            {
                L[i] = processSection (v.c[h], v.s1[0][h], v.s2[0][h], L[i]);
                if (stereoIO && R != nullptr) R[i] = processSection (v.c[h], v.s1[1][h], v.s2[1][h], R[i]);
            }
        }
    }

    activeNotesMask.store (mask);
    for (int i = 0; i < 12; ++i) pcEnv[(size_t) i].store (pcLocal[i]);
    if (mask != 0 || anyNoteGain)
    {
        for (int i = 0; i < 128; ++i) noteGain[(size_t) i].store (noteLocal[i]);
        anyNoteGain = mask != 0;
    }
}

//==============================================================================
void MasterSection::prepare (double sampleRate)
{
    fs = sampleRate > 0 ? sampleRate : 44100.0;
    releaseCoef = (float) std::exp (-1.0 / (0.08 * fs));
    reset();
}

void MasterSection::reset()
{
    inLimGain = outLimGain = 1.0f;
    inPow = outPow = 1.0e-9;
    matchDb = 0.0;
    lastMonoFreq = -1.0f;
    hpState.fill (0.0);
}

void MasterSection::limit (float* L, float* R, int n, float ceiling, float& g, float rel, bool stereoIO)
{
    for (int i = 0; i < n; ++i)
    {
        const float peak = juce::jmax (std::abs (L[i]), stereoIO && R != nullptr ? std::abs (R[i]) : 0.0f);
        const float target = peak > ceiling ? ceiling / peak : 1.0f;
        g = target < g ? target : target + (g - target) * rel;
        L[i] = juce::jlimit (-ceiling, ceiling, L[i] * g);
        if (stereoIO && R != nullptr) R[i] = juce::jlimit (-ceiling, ceiling, R[i] * g);
    }
}

void MasterSection::widthAndMono (float* L, float* R, int n, float width, bool monoBass, float monoFreq)
{
    if (monoBass && std::abs (monoFreq - lastMonoFreq) > 0.5f)
    {
        hp1 = design::highpass (fs, monoFreq, 0.7071);
        hp2 = hp1;
        lastMonoFreq = monoFreq;
    }
    for (int i = 0; i < n; ++i)
    {
        const double m = 0.5 * (L[i] + R[i]);
        double sd = 0.5 * (L[i] - R[i]);
        if (monoBass)
        {
            sd = processSection (hp1, hpState[0], hpState[1], sd);
            sd = processSection (hp2, hpState[2], hpState[3], sd);
        }
        sd *= width;
        L[i] = (float) (m + sd);
        R[i] = (float) (m - sd);
    }
}

} // namespace meq
