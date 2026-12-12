// Checks of the Mateo EQ Pro DSP: filter shapes, KEY bands, dynamics, live MIDI EQ and the assistant.
#include "../Source/EqDsp.h"
#include "../Source/Analysis.h"
#include "../Source/Presets.h"
#include <cstdio>
#include <chrono>

using namespace meq;

static int failures = 0;
static void check (bool ok, const char* what, double value = 0.0)
{
    std::printf ("%s %-60s %8.2f\n", ok ? "ok  " : "FAIL", what, value);
    if (! ok) ++failures;
}

static double magAt (int type, double f0, double gain, double q, double slope, double f, const KeyContext& k = {})
{
    Coeffs c[kMaxSections];
    const int n = designBand (type, 48000.0, f0, gain, q, slope, k, c);
    return magnitudeDb (c, n, f, 48000.0);
}

static double runSine (BandProcessor& bp, const BandSettings& s, double f, double amp, int seconds = 1, const KeyContext& k = {})
{
    const double fs = 48000.0;
    const int total = (int) (fs * seconds);
    std::vector<float> L ((size_t) total), R ((size_t) total);
    for (int i = 0; i < total; ++i) L[(size_t) i] = R[(size_t) i] = (float) (amp * std::sin (2.0 * juce::MathConstants<double>::pi * f * i / fs));
    for (int pos = 0; pos < total; pos += kSubBlock)
        bp.process (L.data() + pos, R.data() + pos, std::min (kSubBlock, total - pos), nullptr, nullptr, s, k, true);
    double sum = 0; int cnt = 0;
    for (int i = total / 2; i < total; ++i) { sum += (double) L[(size_t) i] * L[(size_t) i]; ++cnt; }
    return 20.0 * std::log10 (std::sqrt (sum / cnt) / (amp / std::sqrt (2.0)));
}

int main()
{
    // ---- static shapes
    check (std::abs (magAt (tPeak, 1000, 6, 1, 0, 1000) - 6.0) < 0.05, "peak +6 dB at 1 kHz", magAt (tPeak, 1000, 6, 1, 0, 1000));
    check (std::abs (magAt (tLowShelf, 200, -6, 0.7, 0, 30) + 6.0) < 0.3, "low shelf -6 dB at 30 Hz", magAt (tLowShelf, 200, -6, 0.7, 0, 30));
    check (std::abs (magAt (tHighShelf, 5000, 4, 0.7, 0, 18000) - 4.0) < 0.5, "high shelf +4 dB at 18 kHz", magAt (tHighShelf, 5000, 4, 0.7, 0, 18000));
    check (std::abs (magAt (tLowCut, 100, 0, 0.7071, 24, 100) + 3.0) < 0.3, "low cut 24 dB/oct: -3 dB at cutoff", magAt (tLowCut, 100, 0, 0.7071, 24, 100));
    check (std::abs (magAt (tLowCut, 100, 0, 0.7071, 24, 50) + 24.1) < 1.0, "low cut 24 dB/oct: -24 dB one octave down", magAt (tLowCut, 100, 0, 0.7071, 24, 50));
    check (std::abs (magAt (tHighCut, 1000, 0, 0.7071, 48, 4000) + 96.0) < 3.0, "high cut 48 dB/oct: -96 dB two octaves up", magAt (tHighCut, 1000, 0, 0.7071, 48, 4000));
    {
        const double a = magAt (tLowCut, 100, 0, 0.7071, 24, 25), b = magAt (tLowCut, 100, 0, 0.7071, 27, 25), c = magAt (tLowCut, 100, 0, 0.7071, 30, 25);
        check (b < a - 2.0 && c < b - 2.0, "variable slope: 24 -> 27 -> 30 dB/oct gets steeper", b - a);
    }
    check (std::abs (magAt (tNotch, 1000, 0, 4, 0, 1000)) > 40.0, "notch kills 1 kHz", magAt (tNotch, 1000, 0, 4, 0, 1000));
    check (std::abs (magAt (tTilt, 1000, 6, 0, 0, 20000) - 3.0) < 0.6 && std::abs (magAt (tTilt, 1000, 6, 0, 0, 30) + 3.0) < 0.6, "tilt +6: -3 dB lows, +3 dB highs",
           magAt (tTilt, 1000, 6, 0, 0, 20000));

    // ---- KEY bands (C major)
    KeyContext key;
    key.mask = rotateMask (scaleMask (0), 0);
    const double e5 = magAt (tKeyPeak, 800, 6, 1.5, 0, 659.26, key), fs5 = magAt (tKeyPeak, 800, 6, 1.5, 0, 739.99, key);
    const double between = magAt (tKeyPeak, 800, 6, 1.5, 0, 538.6, key);   // half way C5 (in) - C#5 (out)
    check (e5 > 4.0, "key peak: in-key E5 boosted", e5);
    check (fs5 < -1.5, "key peak: out-of-key F#5 cut", fs5);
    check (std::abs (between) < 3.0, "key peak: between notes stays near 0", between);
    const double shelfLow = magAt (tKeyShelfHigh, 2000, 6, 1.5, 0, 261.6, key), shelfHi = magAt (tKeyShelfHigh, 2000, 6, 1.5, 0, 4186.0, key);
    check (std::abs (shelfLow) < 0.5 && shelfHi > 4.0, "key shelf high: only in-key notes above 2 kHz", shelfHi);

    // ---- processing matches the design
    {
        BandProcessor bp; bp.prepare (48000.0);
        BandSettings s; s.on = true; s.type = tKeyPeak; s.freq = 800; s.gain = 6; s.q = 1.5f;
        const double out = runSine (bp, s, 659.26, 0.1, 2, key);
        check (std::abs (out - e5) < 0.5, "key peak processes a sine as designed", out);
    }
    {
        BandProcessor bp; bp.prepare (48000.0);
        BandSettings s; s.on = true; s.type = tPeak; s.freq = 1000; s.gain = 0; s.q = 1; s.stereo = smSide;
        s.gain = 9;
        const double out = runSine (bp, s, 1000, 0.1);
        check (std::abs (out) < 0.1, "side-only band leaves a mono signal untouched", out);
    }

    // ---- dynamics
    {
        BandProcessor bp; bp.prepare (48000.0);
        BandSettings s; s.on = true; s.type = tPeak; s.freq = 1000; s.gain = 0; s.q = 1;
        s.dyn = true; s.thr = -30; s.ratio = 4; s.attack = 5; s.release = 50;
        const double out = runSine (bp, s, 1000, 0.5);
        check (out < -6.0 && bp.dynGainDb.load() < -6.0, "dynamic band compresses a loud 1 kHz tone", out);
        BandProcessor bp2; bp2.prepare (48000.0);
        const double quiet = runSine (bp2, s, 1000, 0.005);
        check (std::abs (quiet) < 0.5, "dynamic band leaves a quiet tone alone", quiet);
        s.polarity = 1;
        BandProcessor bp3; bp3.prepare (48000.0);
        const double exp = runSine (bp3, s, 1000, 0.5);
        check (exp > 6.0, "expand polarity boosts the loud tone", exp);
    }

    // ---- live MIDI EQ
    {
        LiveVoices lv; lv.prepare (48000.0);
        LiveSettings ls; ls.on = true; ls.gain = 12; ls.q = 10; ls.harmonics = 0; ls.attack = 0.001f; ls.sustain = 1.0f;
        lv.noteOn (69, 1.0f);
        const int total = 48000;
        std::vector<float> L ((size_t) total), R ((size_t) total);
        for (int i = 0; i < total; ++i) L[(size_t) i] = R[(size_t) i] = 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / 48000.0);
        for (int pos = 0; pos < total; pos += kSubBlock) lv.process (L.data() + pos, R.data() + pos, kSubBlock, ls, true, nullptr, nullptr);
        double sum = 0; for (int i = total / 2; i < total; ++i) sum += (double) L[(size_t) i] * L[(size_t) i];
        const double db = 20.0 * std::log10 (std::sqrt (sum / (total / 2)) / (0.1 / std::sqrt (2.0)));
        check (std::abs (db - 12.0) < 1.0, "live mode: MIDI A4 boosts 440 Hz by 12 dB", db);
    }

    // ---- presets parse
    {
        int bandsTotal = 0;
        for (auto& p : factoryPresets()) bandsTotal += (int) parseBands (p.bands).size();
        check (factoryPresets().size() >= 40 && bandsTotal > 100, "factory presets parse", (double) factoryPresets().size());
        auto b = parseBands ("P 6500 0 4 D -32 3 3 60 C | KP 900 1.5 1.5 | LC 90 0.7 18 M");
        check (b.size() == 3 && b[0].dyn && std::abs (b[0].thr + 32) < 0.01f && b[1].type == tKeyPeak && b[2].stereo == smMid, "preset syntax: dynamics, key band, stereo mode");
    }

    // ---- assistant: a muddy "vocal" with a ringing resonance in C major
    {
        const double fs = 48000.0;
        Analyzer an; an.setSampleRate (fs);
        Assistant ai; KeyDetector kd;
        ai.start (fs);
        an.onFrame = [&] (const std::vector<float>& p) { ai.addFrame (p); kd.addFrame (p, fs, (double) Analyzer::kHop / fs); };
        const int notes[] = { 60, 64, 67, 72, 69, 65, 62, 67 };
        const int total = (int) (fs * 9.0);
        std::vector<float> x ((size_t) total);
        double ph = 0;
        juce::Random rnd (3);
        for (int i = 0; i < total; ++i)
        {
            const double t = i / fs;
            const int nidx = (int) (t / 1.1) % 8;
            const double f0 = 440.0 * std::pow (2.0, (notes[nidx] - 69 + 0.15 * std::sin (t * 33.0)) / 12.0);
            ph += f0 / fs;
            double s = 0;
            for (int k = 1; k < 30; ++k)
            {
                const double fk = f0 * k;
                if (fk > 16000) break;
                const double formants = 1.0 / (1.0 + std::pow ((fk - 600.0) / 150.0, 2.0)) + 0.6 / (1.0 + std::pow ((fk - 1700.0) / 220.0, 2.0))
                                      + 0.35 / (1.0 + std::pow ((fk - 2800.0) / 350.0, 2.0)) + 0.08;
                const double mud = 1.6 / (1.0 + std::pow ((fk - 320.0) / 110.0, 2.0));
                s += (formants + mud) * std::sin (2.0 * juce::MathConstants<double>::pi * ph * k) / std::sqrt ((double) k);
            }
            s += 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 3150.0 * t);        // ringing resonance
            s += 0.01 * (rnd.nextFloat() * 2.0 - 1.0);                                         // breath
            x[(size_t) i] = (float) (0.2 * s);
        }
        auto t0 = std::chrono::steady_clock::now();
        an.feed (x.data(), total);
        auto res = ai.finish (-1, 1, kd);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     assistant findings (%.0f ms):\n", ms);
        for (auto& f : res.findings) std::printf ("       - %s\n", f.toRawUTF8());
        bool cutsMud = false, notch = false;
        for (auto& b : res.bands)
        {
            if (b.type == tPeak && b.freq > 200 && b.freq < 500 && b.gain < -1.0f) cutsMud = true;
            if (b.dyn && b.freq > 2800 && b.freq < 3500) notch = true;
        }
        check (res.sourceClass == 0, "assistant recognises the vocal-like source", res.confidence);
        check (cutsMud, "assistant cuts the mud around 300 Hz");
        check (notch, "assistant puts a dynamic notch on the 3.15 kHz resonance");
        check (res.keyFound && res.keyRoot == 0 && res.keyScale == 0, "assistant finds C major", res.keyConfidence);
    }

    // ---- CPU
    {
        std::array<BandProcessor, kNumBands> bps;
        std::array<BandSettings, kNumBands> st;
        for (int b = 0; b < kNumBands; ++b)
        {
            bps[(size_t) b].prepare (48000.0);
            st[(size_t) b].on = true;
            st[(size_t) b].type = b < 2 ? tKeyPeak : (b == 2 ? tLowCut : tPeak);
            st[(size_t) b].freq = 100.0f * (float) (b + 1);
            st[(size_t) b].gain = 3.0f;
            st[(size_t) b].dyn = b % 2 == 0;
        }
        std::vector<float> L (48000 * 10), R (48000 * 10);
        for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = 0.1f * (float) std::sin (i * 0.05);
        auto t0 = std::chrono::steady_clock::now();
        for (size_t pos = 0; pos < L.size(); pos += kSubBlock)
            for (int b = 0; b < kNumBands; ++b)
                bps[(size_t) b].process (L.data() + pos, R.data() + pos, kSubBlock, nullptr, nullptr, st[(size_t) b], key, true);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 12 bands (2 KEY, 6 dynamic), 10 s stereo in %.2f s (%.1f%% of one core)\n", secs, secs * 10.0);
    }

    std::printf (failures == 0 ? "ALL DSP TESTS PASSED\n" : "%d DSP TEST FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
