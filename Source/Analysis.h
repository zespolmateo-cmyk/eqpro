#pragma once

#include <juce_dsp/juce_dsp.h>
#include "EqDsp.h"
#include <vector>

namespace meq
{
/** Lock-free audio -> UI sample queue (mono). */
class SampleFifo
{
public:
    SampleFifo() : buffer ((size_t) kSize, 0.0f) {}
    void push (const float* x, int n) noexcept
    {
        int s1, z1, s2, z2;
        fifo.prepareToWrite (n, s1, z1, s2, z2);
        if (z1 > 0) std::copy (x, x + z1, buffer.begin() + s1);
        if (z2 > 0) std::copy (x + z1, x + z1 + z2, buffer.begin() + s2);
        fifo.finishedWrite (z1 + z2);
    }
    int pull (float* dst, int maxN) noexcept
    {
        int s1, z1, s2, z2;
        fifo.prepareToRead (juce::jmin (maxN, fifo.getNumReady()), s1, z1, s2, z2);
        if (z1 > 0) std::copy (buffer.begin() + s1, buffer.begin() + s1 + z1, dst);
        if (z2 > 0) std::copy (buffer.begin() + s2, buffer.begin() + s2 + z2, dst + z1);
        fifo.finishedRead (z1 + z2);
        return z1 + z2;
    }
private:
    static constexpr int kSize = 1 << 16;
    juce::AbstractFifo fifo { kSize };
    std::vector<float> buffer;
};

/** FFT analyser for the display; delivers calibrated power spectra (mean-square per bin). */
class Analyzer
{
public:
    static constexpr int kOrder = 12;
    static constexpr int kSize = 1 << kOrder;
    static constexpr int kBins = kSize / 2 + 1;
    static constexpr int kHop = 1024;

    Analyzer();
    void setSampleRate (double sr)  { sampleRate = sr; }
    double getSampleRate() const    { return sampleRate; }

    /** returns the number of new frames */
    int feed (const float* x, int n);
    float levelDbAt (float freq) const;            // smoothed display level
    const std::vector<float>& power() const { return lastPower; }
    std::function<void (const std::vector<float>&)> onFrame;

private:
    juce::dsp::FFT fft { kOrder };
    std::vector<float> window, ring, fftData, smoothedDb, lastPower;
    int ringPos = 0, sinceLast = 0;
    double sampleRate = 44100.0;
};

/** Key detection from the spectrum (Krumhansl-Schmuckler profiles) + live pitch-class activity. */
class KeyDetector
{
public:
    void addFrame (const std::vector<float>& power, double sampleRate, double frameSeconds);
    void addMidiNote (int note, float weight);
    bool estimate (int& root, int& scale, float& confidence) const;   // scale 0 major, 1 minor
    float activity (int pc) const { return live[(size_t) pc]; }
    void clear();
    float totalWeight() const;
private:
    std::array<float, 12> chroma {}, live {};
};

//==============================================================================
struct AssistResult
{
    int sourceClass = 6;
    float confidence = 0.0f;
    bool keyFound = false;
    int keyRoot = 0, keyScale = 0;
    float keyConfidence = 0.0f;
    std::vector<BandSettings> bands;
    juce::StringArray findings;
};

/** "AI ASSIST": listens to the track, classifies the source, compares it with target curves,
    finds resonances and proposes EQ bands. All analysis runs locally, no network. */
class Assistant
{
public:
    static constexpr int kNumClasses = 7;
    static const char* className (int c);
    static constexpr int kStyles = 3;
    static const char* styleName (int s);

    void start (double sampleRate);
    void addFrame (const std::vector<float>& power);
    bool isListening() const noexcept    { return listening; }
    float progress() const noexcept      { return juce::jlimit (0.0f, 1.0f, (float) frames / (float) framesNeeded); }
    bool hasEnough() const noexcept      { return frames >= framesNeeded; }
    AssistResult finish (int forcedClass, int style, const KeyDetector& key);
    void cancel() { listening = false; }

    /** target curve (dB, relative) of a class at a frequency, used by the display too */
    static float targetDb (int cls, float freq, int style);
    std::vector<float> measuredCurve() const;      // 1/6-octave grid, for the display
    static float gridFreq (int i);
    static constexpr int kGridMin = -33, kGridMax = 25, kGrid = kGridMax - kGridMin + 1;

private:
    bool listening = false;
    double sr = 44100.0;
    int frames = 0, framesNeeded = 300;
    std::vector<double> ltas;                      // mean power per bin
    std::vector<float> prev;
    double fCentroid = 0, fRolloff = 0, fFlat = 0, fLow = 0, fHigh = 0, fFlux = 0, fConc = 0, fF0 = 0;
    static constexpr int kRes = 80;                // 1/12-octave resonance grid from 150 Hz
    std::array<int, kRes> resCount {};
    std::array<double, kRes> resProm {}, resLevel {}, resCents {}, resCents2 {};
};

} // namespace meq
