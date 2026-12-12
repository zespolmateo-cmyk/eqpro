#include "Analysis.h"
#include <cmath>
#include <algorithm>

namespace meq
{
using juce::String;

namespace
{
    const float kMajor[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    const float kMinor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    // relative octave-band levels (31.5 Hz .. 16 kHz) of a well balanced source of each class
    const float kTargets[Assistant::kNumClasses][10] =
    {
        { -30, -18, -4,  0,  1,  0, -1, -2,  -6, -14 },   // vocal
        {   2,   4,  3,  0, -5, -10, -16, -22, -30, -40 }, // bass
        {  -2,   3,  1, -2, -4, -4, -3, -2,  -3,  -7 },    // drums
        { -30, -14, -2,  1,  1,  0, -1, -3,  -8, -16 },    // guitar
        { -20,  -6,  0,  1,  0, -1, -2, -4,  -8, -14 },    // keys
        {  -8,   0,  0, -1, -1, -1, -1, -2,  -4,  -9 },    // synth
        {   1,   3,  2,  0, -1, -1, -2, -3,  -5, -10 },    // full mix
    };

    // prototypes: log2(centroid/1k), log2(rolloff/1k), flatness, low ratio, high ratio, flux, pitch concentration,
    // log2(lowest strong partial / 200 Hz)
    constexpr int kFeat = 8;
    const float kProto[Assistant::kNumClasses][kFeat] =
    {
        {  0.26f,  1.8f, 0.15f, 0.03f, 0.05f,  0.15f, 0.45f,  0.6f },
        { -2.00f, -0.7f, 0.05f, 0.55f, 0.005f, 0.10f, 0.50f, -1.3f },
        {  0.58f,  3.0f, 0.40f, 0.30f, 0.15f,  0.50f, 0.20f, -0.6f },
        {  0.00f,  1.6f, 0.12f, 0.06f, 0.03f,  0.20f, 0.30f,  0.3f },
        { -0.50f,  1.3f, 0.08f, 0.12f, 0.02f,  0.15f, 0.25f, -0.2f },
        {  0.85f,  2.6f, 0.25f, 0.12f, 0.10f,  0.15f, 0.30f,  0.3f },
        {  0.38f,  2.6f, 0.30f, 0.35f, 0.08f,  0.30f, 0.18f, -0.8f },
    };
    const float kWeight[kFeat] = { 0.8f, 0.6f, 4.0f, 3.0f, 5.0f, 2.0f, 2.0f, 1.6f };

    float binFreq (int k, double sr) { return (float) (k * sr / Analyzer::kSize); }

    void framePitchClasses (const std::vector<float>& P, double sr, float* out)
    {
        std::fill (out, out + 12, 0.0f);
        float maxP = 0.0f;
        for (auto p : P) maxP = std::max (maxP, p);
        const int k0 = std::max (2, (int) (55.0 * Analyzer::kSize / sr));
        const int k1 = std::min ((int) P.size() - 2, (int) (2000.0 * Analyzer::kSize / sr));
        for (int k = k0; k <= k1; ++k)
        {
            if (P[(size_t) k] <= P[(size_t) k - 1] || P[(size_t) k] < P[(size_t) k + 1] || P[(size_t) k] < maxP * 1.0e-5f) continue;
            const double a = std::log (P[(size_t) k - 1] + 1e-30), b = std::log (P[(size_t) k] + 1e-30), c = std::log (P[(size_t) k + 1] + 1e-30);
            const double den = a - 2 * b + c;
            const double shift = std::abs (den) > 1e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den) : 0.0;
            const double f = (k + shift) * sr / Analyzer::kSize;
            const int pc = (((int) std::lround (69.0 + 12.0 * std::log2 (f / 440.0)) % 12) + 12) % 12;
            out[pc] += std::sqrt (P[(size_t) k]);
        }
    }
}

//==============================================================================
Analyzer::Analyzer()
    : window ((size_t) kSize), ring ((size_t) kSize, 0.0f), fftData ((size_t) kSize * 2, 0.0f),
      smoothedDb ((size_t) kBins, -120.0f), lastPower ((size_t) kBins, 0.0f)
{
    for (int i = 0; i < kSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (kSize - 1));
}

int Analyzer::feed (const float* x, int n)
{
    int newFrames = 0;
    const float norm = 2.0f / ((float) kSize * (float) kSize * 0.375f);
    for (int i = 0; i < n; ++i)
    {
        ring[(size_t) ringPos] = x[i];
        ringPos = (ringPos + 1) % kSize;
        if (++sinceLast < kHop) continue;
        sinceLast = 0;

        for (int j = 0; j < kSize; ++j)
            fftData[(size_t) j] = ring[(size_t) ((ringPos + j) % kSize)] * window[(size_t) j];
        std::fill (fftData.begin() + kSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        for (int k = 0; k < kBins; ++k)
        {
            const float p = fftData[(size_t) k] * fftData[(size_t) k] * norm;
            lastPower[(size_t) k] = p;
            const float db = 10.0f * std::log10 (p + 1.0e-20f);
            auto& s = smoothedDb[(size_t) k];
            s += (db - s) * (db > s ? 0.6f : 0.22f);
        }
        if (onFrame) onFrame (lastPower);
        ++newFrames;
    }
    return newFrames;
}

float Analyzer::levelDbAt (float freq) const
{
    const double binW = sampleRate / kSize;
    const double lo = freq * 0.9715 / binW, hi = freq * 1.0293 / binW;      // +-1/24 octave
    int k0 = (int) std::floor (lo), k1 = (int) std::ceil (hi);
    k0 = juce::jlimit (1, kBins - 1, k0);
    k1 = juce::jlimit (k0, kBins - 1, k1);
    if (k1 - k0 <= 1)
    {
        const double pos = juce::jlimit (1.0, (double) kBins - 2.0, freq / binW);
        const int i = (int) pos;
        const float f = (float) (pos - i);
        return smoothedDb[(size_t) i] + f * (smoothedDb[(size_t) i + 1] - smoothedDb[(size_t) i]);
    }
    float m = -200.0f;
    for (int k = k0; k <= k1; ++k) m = std::max (m, smoothedDb[(size_t) k]);
    return m;
}

//==============================================================================
void KeyDetector::addFrame (const std::vector<float>& power, double sr, double frameSeconds)
{
    float local[12];
    framePitchClasses (power, sr, local);
    float sum = 0.0f, mx = 0.0f;
    for (float v : local) { sum += v; mx = std::max (mx, v); }
    const float decay = (float) std::exp (-frameSeconds / 30.0);
    for (int i = 0; i < 12; ++i)
    {
        chroma[(size_t) i] *= decay;
        if (sum > 1.0e-6f) chroma[(size_t) i] += local[i] / sum * (float) frameSeconds;
        const float target = mx > 1.0e-6f ? local[i] / mx : 0.0f;
        live[(size_t) i] += (target - live[(size_t) i]) * (target > live[(size_t) i] ? 0.5f : 0.15f);
    }
}

void KeyDetector::addMidiNote (int note, float weight)
{
    chroma[(size_t) (((note % 12) + 12) % 12)] += weight;
}

void KeyDetector::clear()
{
    chroma.fill (0.0f);
    live.fill (0.0f);
}

float KeyDetector::totalWeight() const
{
    float t = 0.0f;
    for (float c : chroma) t += c;
    return t;
}

bool KeyDetector::estimate (int& root, int& scale, float& confidence) const
{
    const float total = totalWeight();
    if (total < 0.5f) return false;
    auto corr = [&] (const float* prof, int r)
    {
        float mw = total / 12.0f, mp = 0;
        for (int i = 0; i < 12; ++i) mp += prof[i];
        mp /= 12.0f;
        float num = 0, dw = 0, dp = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float a = chroma[(size_t) ((i + r) % 12)] - mw, b = prof[i] - mp;
            num += a * b; dw += a * a; dp += b * b;
        }
        return num / std::sqrt (std::max (1.0e-9f, dw * dp));
    };
    float best = -2.0f;
    for (int r = 0; r < 12; ++r)
    {
        const float cM = corr (kMajor, r), cm = corr (kMinor, r);
        if (cM > best) { best = cM; root = r; scale = 0; }
        if (cm > best) { best = cm; root = r; scale = 1; }
    }
    confidence = juce::jlimit (0.0f, 1.0f, best);
    return true;
}

//==============================================================================
const char* Assistant::className (int c)
{
    static const char* names[kNumClasses] = { "Vocal", "Bass", "Drums", "Guitar", "Keys / Piano", "Synth", "Full Mix" };
    return names[juce::jlimit (0, kNumClasses - 1, c)];
}

const char* Assistant::styleName (int s)
{
    static const char* names[kStyles] = { "Warm", "Neutral", "Bright" };
    return names[juce::jlimit (0, kStyles - 1, s)];
}

float Assistant::gridFreq (int i)    { return 1000.0f * std::pow (2.0f, (float) i / 6.0f); }

float Assistant::targetDb (int cls, float f, int style)
{
    const float oct = juce::jlimit (0.0f, 9.0f, std::log2 (f / 31.5f));
    const int i = std::min (8, (int) oct);
    const float frac = oct - (float) i;
    const auto& t = kTargets[juce::jlimit (0, kNumClasses - 1, cls)];
    float v = t[i] + frac * (t[i + 1] - t[i]);
    const float tilt = style == 0 ? -0.6f : (style == 2 ? 0.6f : 0.0f);
    return v + tilt * std::log2 (f / 1000.0f);
}

void Assistant::start (double sampleRate)
{
    sr = sampleRate;
    listening = true;
    frames = 0;
    framesNeeded = (int) std::lround (8.0 * sr / Analyzer::kHop);
    ltas.assign ((size_t) Analyzer::kBins, 0.0);
    prev.assign ((size_t) Analyzer::kBins, 0.0f);
    fCentroid = fRolloff = fFlat = fLow = fHigh = fFlux = fConc = fF0 = 0;
    resCount.fill (0);
    resCents.fill (0.0);
    resCents2.fill (0.0);
    resProm.fill (0.0);
    resLevel.fill (0.0);
}

void Assistant::addFrame (const std::vector<float>& P)
{
    if (! listening) return;
    const int nb = (int) P.size();
    double E = 0, wsum = 0, low = 0, high = 0, logSum = 0, linSum = 0;
    int flatN = 0;
    for (int k = 1; k < nb; ++k)
    {
        const double f = binFreq (k, sr), p = P[(size_t) k];
        if (f < 20.0 || f > 20000.0) continue;
        E += p;
        wsum += f * p;
        if (f < 150.0) low += p;
        if (f > 5000.0) high += p;
        if (f >= 100.0 && f <= 10000.0) { logSum += std::log (p + 1e-30); linSum += p; ++flatN; }
    }
    if (10.0 * std::log10 (E + 1e-30) < -65.0) return;

    double acc = 0, rolloff = 20000.0;
    for (int k = 1; k < nb; ++k)
    {
        acc += P[(size_t) k];
        if (acc >= 0.85 * E) { rolloff = binFreq (k, sr); break; }
    }
    double flux = 0;
    for (int k = 1; k < nb; ++k)
    {
        const double d = std::sqrt ((double) P[(size_t) k]) - std::sqrt ((double) prev[(size_t) k]);
        if (d > 0) flux += d * d;
        ltas[(size_t) k] += P[(size_t) k];
    }
    prev = P;
    float pcs[12];
    framePitchClasses (P, sr, pcs);
    float pcSum = 0, pcMax = 0;
    for (float v : pcs) { pcSum += v; pcMax = std::max (pcMax, v); }

    fCentroid += std::log2 (std::max (50.0, wsum / E) / 1000.0);
    fRolloff  += std::log2 (std::max (50.0, rolloff) / 1000.0);
    fFlat     += flatN > 0 ? std::exp (logSum / flatN) / (linSum / flatN + 1e-30) : 0.0;
    fLow      += low / E;
    fHigh     += high / E;
    fFlux     += std::min (1.0, flux / (E + 1e-30));
    fConc     += pcSum > 0 ? pcMax / pcSum : 0.0;

    // lowest strong partial (rough fundamental)
    {
        float maxP = 0.0f;
        for (auto p : P) maxP = std::max (maxP, p);
        double f0 = 200.0;
        const int k0 = std::max (2, (int) (40.0 * Analyzer::kSize / sr));
        for (int k = k0; k + 1 < nb; ++k)
            if (P[(size_t) k] > maxP * 0.003f && P[(size_t) k] >= P[(size_t) k - 1] && P[(size_t) k] >= P[(size_t) k + 1])
            { f0 = binFreq (k, sr); break; }
        fF0 += std::log2 (f0 / 200.0);
    }

    // resonance tracking on a 1/12-octave grid
    std::array<double, kRes> bandDb {};
    std::array<double, kRes> bandPow {};
    const double binW = sr / Analyzer::kSize;
    for (int i = 0; i < kRes; ++i)
    {
        const double f = 150.0 * std::pow (2.0, i / 12.0);
        const int k0 = std::max (1, (int) std::floor (f * 0.9715 / binW)), k1 = std::min (nb - 1, (int) std::ceil (f * 1.0293 / binW));
        double p = 0;
        for (int k = k0; k <= k1; ++k) p += P[(size_t) k];
        bandPow[(size_t) i] = p;
        bandDb[(size_t) i] = 10.0 * std::log10 (p + 1e-30);
    }
    for (int i = 4; i < kRes - 4; ++i)
    {
        const double base = (bandDb[(size_t) i - 4] + bandDb[(size_t) i - 3] + bandDb[(size_t) i - 2]
                           + bandDb[(size_t) i + 2] + bandDb[(size_t) i + 3] + bandDb[(size_t) i + 4]) / 6.0;
        const double prom = bandDb[(size_t) i] - base;
        if (prom > 6.0)
        {
            const double f = 150.0 * std::pow (2.0, i / 12.0);
            const int k0 = std::max (1, (int) std::floor (f * 0.9715 / binW)), k1 = std::min (nb - 1, (int) std::ceil (f * 1.0293 / binW));
            int kp = k0;
            for (int k = k0; k <= k1; ++k) if (P[(size_t) k] > P[(size_t) kp]) kp = k;
            const double cents = 1200.0 * std::log2 (std::max (1.0, (double) binFreq (kp, sr)) / f);
            ++resCount[(size_t) i];
            resProm[(size_t) i] += prom;
            resCents[(size_t) i] += cents;
            resCents2[(size_t) i] += cents * cents;
        }
        resLevel[(size_t) i] += bandPow[(size_t) i];
    }

    if (++frames >= framesNeeded)
        listening = false;
}

std::vector<float> Assistant::measuredCurve() const
{
    std::vector<float> m ((size_t) kGrid, -120.0f);
    if (ltas.empty() || frames == 0) return m;
    const double binW = sr / Analyzer::kSize;
    for (int g = 0; g < kGrid; ++g)
    {
        const double f = gridFreq (kGridMin + g);
        const double lo = f * std::pow (2.0, -1.0 / 12.0), hi = f * std::pow (2.0, 1.0 / 12.0);
        int k0 = (int) std::ceil (lo / binW), k1 = (int) std::floor (hi / binW);
        double p = 0;
        if (k1 >= k0 && k0 >= 1)
            for (int k = k0; k <= std::min (k1, (int) ltas.size() - 1); ++k) p += ltas[(size_t) k];
        else
        {
            const int k = juce::jlimit (1, (int) ltas.size() - 1, (int) std::lround (f / binW));
            p = ltas[(size_t) k] * (hi - lo) / binW;
        }
        m[(size_t) g] = (float) (10.0 * std::log10 (p / frames + 1e-30));
    }
    std::vector<float> s = m;
    for (int g = 1; g + 1 < kGrid; ++g)
        s[(size_t) g] = (m[(size_t) g - 1] + m[(size_t) g] + m[(size_t) g + 1]) / 3.0f;
    return s;
}

AssistResult Assistant::finish (int forcedClass, int style, const KeyDetector& key)
{
    listening = false;
    AssistResult res;
    if (frames < 20)
    {
        res.findings.add ("Not enough audio - play the track while AI ASSIST is listening.");
        return res;
    }

    // ---- what is it?
    const double n = frames;
    const float v[kFeat] = { (float) (fCentroid / n), (float) (fRolloff / n), (float) (fFlat / n), (float) (fLow / n),
                             (float) (fHigh / n), (float) (fFlux / n), (float) (fConc / n), (float) (fF0 / n) };
    double dist[kNumClasses], sumExp = 0;
    int best = 0;
    for (int c = 0; c < kNumClasses; ++c)
    {
        double d = 0;
        for (int j = 0; j < kFeat; ++j) { const double e = (v[j] - kProto[c][j]) * kWeight[j]; d += e * e; }
        dist[c] = d;
        if (d < dist[best]) best = c;
    }
    for (int c = 0; c < kNumClasses; ++c) sumExp += std::exp (-(dist[c] - dist[best]) * 2.0);
    res.sourceClass = forcedClass >= 0 ? forcedClass : best;
    res.confidence = forcedClass >= 0 ? 1.0f : (float) (1.0 / sumExp);
    const int cls = res.sourceClass;
    res.findings.add (String ("Source: ") + className (cls)
                      + (forcedClass >= 0 ? String (" (chosen)") : " (" + String (juce::roundToInt (res.confidence * 100.0f)) + " % sure)"));

    // ---- spectrum vs target
    const auto m = measuredCurve();
    float maxM = -200.0f;
    for (float x : m) maxM = std::max (maxM, x);
    std::vector<float> r ((size_t) kGrid, 0.0f);
    std::vector<bool> valid ((size_t) kGrid, false);
    std::vector<float> mid;
    for (int g = 0; g < kGrid; ++g)
    {
        const float f = gridFreq (kGridMin + g);
        valid[(size_t) g] = m[(size_t) g] > maxM - 40.0f;
        r[(size_t) g] = targetDb (cls, f, style) - m[(size_t) g];
        if (valid[(size_t) g] && f >= 200.0f && f <= 5000.0f) mid.push_back (r[(size_t) g]);
    }
    float offset = 0.0f;
    if (! mid.empty())
    {
        std::nth_element (mid.begin(), mid.begin() + (std::ptrdiff_t) mid.size() / 2, mid.end());
        offset = mid[mid.size() / 2];
    }
    for (int g = 0; g < kGrid; ++g)
    {
        float v2 = valid[(size_t) g] ? juce::jlimit (-9.0f, 9.0f, r[(size_t) g] - offset) * 0.6f : 0.0f;
        if (v2 > 0.0f && m[(size_t) g] < maxM - 30.0f) v2 = 0.0f;     // never pump up what is (almost) not there
        r[(size_t) g] = v2;
    }

    auto avgM = [&] (float f0, float f1)
    {
        double s = 0; int c = 0;
        for (int g = 0; g < kGrid; ++g) { const float f = gridFreq (kGridMin + g); if (f >= f0 && f <= f1) { s += m[(size_t) g]; ++c; } }
        return c > 0 ? (float) (s / c) : -120.0f;
    };

    // ---- rumble
    float cutFreq = 0.0f;
    if (cls == 0 || cls == 3 || cls == 4)
    {
        const float lowE = avgM (40.0f, 70.0f), refE = avgM (200.0f, 400.0f);
        const float targetDiff = targetDb (cls, 55.0f, style) - targetDb (cls, 300.0f, style);
        if (lowE - refE > targetDiff + 4.0f)
        {
            cutFreq = cls == 0 ? 85.0f : (cls == 3 ? 75.0f : 45.0f);
            BandSettings b;
            b.on = true; b.type = tLowCut; b.freq = cutFreq; b.q = 0.7071f; b.slope = 18.0f;
            res.bands.push_back (b);
            res.findings.add ("Rumble below " + String ((int) cutFreq) + " Hz -> Low Cut");
            for (int g = 0; g < kGrid; ++g) if (gridFreq (kGridMin + g) < cutFreq * 1.4f) r[(size_t) g] = 0.0f;
        }
    }

    // ---- tonal balance: fit up to four bands to the difference curve
    const double fs = 48000.0;
    KeyContext noKey;
    // the residual is smoothed so bands follow broad trends, not every wiggle
    {
        std::vector<float> sm = r;
        for (int g = 2; g + 2 < kGrid; ++g)
            sm[(size_t) g] = (r[(size_t) g - 2] + 2 * r[(size_t) g - 1] + 3 * r[(size_t) g] + 2 * r[(size_t) g + 1] + r[(size_t) g + 2]) / 9.0f;
        r = sm;
    }
    std::vector<std::pair<int, float>> placed;      // grid index, gain sign
    for (int b = 0; b < 4; ++b)
    {
        int gi = -1; float mx = 0.0f;
        for (int g = 0; g < kGrid; ++g)
        {
            const float f = gridFreq (kGridMin + g);
            if (f < 35.0f || f > 16000.0f) continue;
            bool blocked = false;
            for (auto& [pg, sign] : placed)
            {
                const int d = std::abs (pg - g);
                if (d <= 2) blocked = true;                                   // one band per 1/3 octave
                if (d <= 4 && sign * r[(size_t) g] < 0.0f) blocked = true;      // no boost right next to a cut
            }
            if (blocked) continue;
            if (std::abs (r[(size_t) g]) > mx) { mx = std::abs (r[(size_t) g]); gi = g; }
        }
        if (gi < 0 || mx < 1.0f) break;
        const float peakVal = r[(size_t) gi];
        int wl = 0, wr = 0;
        while (gi - wl - 1 >= 0 && r[(size_t) (gi - wl - 1)] * peakVal > 0 && std::abs (r[(size_t) (gi - wl - 1)]) > mx * 0.5f) ++wl;
        while (gi + wr + 1 < kGrid && r[(size_t) (gi + wr + 1)] * peakVal > 0 && std::abs (r[(size_t) (gi + wr + 1)]) > mx * 0.5f) ++wr;
        const double wOct = juce::jmax (1.0, (double) (wl + wr + 1)) / 6.0;
        const double p2 = std::pow (2.0, wOct);
        const float q = (float) juce::jlimit (0.5, 4.0, std::sqrt (p2) / (p2 - 1.0));
        const float f = gridFreq (kGridMin + gi);

        BandSettings bs;
        bs.on = true;
        bs.freq = f;
        bs.gain = juce::jlimit (-6.0f, 4.0f, peakVal);
        bs.q = q;
        bs.type = f < 80.0f ? tLowShelf : (f > 9000.0f ? tHighShelf : tPeak);
        if (bs.type != tPeak) bs.q = 0.7071f;
        res.bands.push_back (bs);
        placed.push_back ({ gi, bs.gain });

        Coeffs c[kMaxSections];
        const int nc = designBand (bs.type, fs, bs.freq, bs.gain, bs.q, 24.0, noKey, c);
        for (int g = 0; g < kGrid; ++g)
            r[(size_t) g] -= (float) magnitudeDb (c, nc, gridFreq (kGridMin + g), fs);

        const char* region = f < 120 ? "low end" : f < 400 ? "warmth / mud" : f < 1500 ? "body" : f < 5000 ? "presence" : f < 10000 ? "brilliance" : "air";
        const String fs2 = f >= 1000 ? String (f / 1000.0f, 1) + " kHz" : String ((int) f) + " Hz";
        res.findings.add (String (bs.gain > 0 ? "Needs more " : "Too much ") + region + " around " + fs2
                          + "  (" + (bs.gain > 0 ? "+" : "") + String (bs.gain, 1) + " dB)");
    }

    // ---- resonances -> dynamic notches
    struct Cand { int i; double prom; };
    std::vector<Cand> cands;
    for (int i = 0; i < kRes; ++i)
        if ((double) resCount[(size_t) i] / n > 0.7)
        {
            const double cnt = juce::jmax (1, resCount[(size_t) i]);
            const double avgProm = resProm[(size_t) i] / cnt;
            const double mean = resCents[(size_t) i] / cnt;
            const double sd = std::sqrt (juce::jmax (0.0, resCents2[(size_t) i] / cnt - mean * mean));
            if (avgProm > 6.0 && sd < 20.0) cands.push_back ({ i, avgProm });   // a fixed frequency, not moving notes
        }
    std::sort (cands.begin(), cands.end(), [] (const Cand& a, const Cand& b) { return a.prom > b.prom; });
    std::vector<int> chosen;
    for (auto& c : cands)
    {
        bool near = false;
        for (int x : chosen) near = near || std::abs (x - c.i) < 4;
        if (near) continue;
        chosen.push_back (c.i);
        const float f = (float) (150.0 * std::pow (2.0, c.i / 12.0));
        if (cutFreq > 0 && f < cutFreq * 1.5f) continue;
        BandSettings b;
        b.on = true; b.type = tPeak; b.freq = f; b.gain = 0.0f; b.q = 6.0f;
        b.dyn = true; b.polarity = 0; b.ratio = 3.0f; b.attack = 5.0f; b.release = 80.0f;
        const double levelDb = 10.0 * std::log10 (resLevel[(size_t) c.i] / n + 1e-30);
        b.thr = (float) juce::jlimit (-60.0, 0.0, levelDb - 4.0);
        res.bands.push_back (b);
        res.findings.add ("Resonance at " + (f >= 1000 ? String (f / 1000.0f, 2) + " kHz" : String ((int) f) + " Hz") + " -> dynamic notch");
        if (chosen.size() >= 3) break;
    }

    // ---- key
    int root = 0, scale = 0; float conf = 0.0f;
    if (key.estimate (root, scale, conf) && conf > 0.6f)
    {
        res.keyFound = true; res.keyRoot = root; res.keyScale = scale; res.keyConfidence = conf;
        res.findings.add (String ("Key: ") + noteName (root) + (scale == 0 ? " major" : " minor")
                          + " (" + String (juce::roundToInt (conf * 100.0f)) + " %)");
        if (cls != 1 && cls != 2)
        {
            BandSettings b;
            b.on = true; b.type = tKeyPeak; b.freq = 900.0f; b.gain = 1.5f; b.q = 1.5f;
            res.bands.push_back (b);
            res.findings.add ("Key Peak: in-key notes +1.5 dB, out-of-key notes softened");
        }
    }
    if (res.bands.empty())
        res.findings.add ("Already well balanced - nothing to fix.");
    return res;
}

} // namespace meq
