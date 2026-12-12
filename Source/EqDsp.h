#pragma once
#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <complex>

namespace meq
{
constexpr int kNumBands = 12;
constexpr int kKeySlots = 120;          // MIDI notes 16 (20.6 Hz) .. 135 (19.9 kHz)
constexpr int kKeyFirstMidi = 16;
constexpr int kMaxSections = kKeySlots;
constexpr int kSubBlock = 32;

enum BandType
{
    tPeak = 0, tLowShelf, tHighShelf, tLowCut, tHighCut, tNotch, tBandPass, tTilt,
    tKeyPeak, tKeyShelfLow, tKeyShelfHigh,
    kNumTypes
};

enum StereoMode { smStereo = 0, smMid, smSide, smLeft, smRight, kNumStereoModes };

const char* typeName (int type);
const char* typeShortName (int type);
const char* stereoName (int mode);
bool typeHasGain (int type);
bool typeHasDynamics (int type);
bool typeIsKey (int type);
bool typeIsCut (int type);

constexpr int kNumScales = 14;
const char* scaleName (int scale);
int scaleMask (int scale);                      // bit 0 = root
const char* noteName (int pitchClass);
inline int rotateMask (int maskFromRoot, int root)
{
    int m = 0;
    for (int i = 0; i < 12; ++i)
        if ((maskFromRoot >> i) & 1)
            m |= 1 << ((i + root) % 12);
    return m;
}

struct Coeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    bool isUnity() const noexcept { return std::abs (b0 - 1.0) < 1.0e-12 && std::abs (b1) < 1.0e-12 && std::abs (b2) < 1.0e-12 && std::abs (a1) < 1.0e-12 && std::abs (a2) < 1.0e-12; }
    std::complex<double> response (double w) const noexcept;
};

namespace design
{
    Coeffs peak (double fs, double f, double q, double gainDb);
    Coeffs lowShelf (double fs, double f, double q, double gainDb);
    Coeffs highShelf (double fs, double f, double q, double gainDb);
    Coeffs lowpass (double fs, double f, double q);
    Coeffs highpass (double fs, double f, double q);
    Coeffs lowpass1 (double fs, double f);
    Coeffs highpass1 (double fs, double f);
    Coeffs lowShelf1 (double fs, double f, double gainDb);
    Coeffs highShelf1 (double fs, double f, double gainDb);
    Coeffs notch (double fs, double f, double q);
    Coeffs bandpass (double fs, double f, double q);
}

/** Pitch classes of the active scale and how the KEY bands treat notes. */
struct KeyContext
{
    int   mask = 0xAB5;          // C major
    float outAmount = 0.5f;      // how strongly out-of-key notes move the other way (0..1)
    float focus = 0.6f;          // note filter width in semitones (0.25 .. 1.5)
    uint32_t version = 0;
};

struct BandSettings
{
    bool  on = false;
    int   type = tPeak;
    float freq = 1000.0f, gain = 0.0f, q = 0.707f, slope = 24.0f;
    int   stereo = smStereo;
    bool  dyn = false;
    float thr = -24.0f, ratio = 2.0f, attack = 10.0f, release = 120.0f;
    int   polarity = 0;          // 0 compress (gain moves down when loud), 1 expand (gain moves up when loud)
    bool  sidechain = false;
    bool  solo = false;
};

/** Fills the fixed section layout of a band; returns the number of slots used. */
int designBand (int type, double fs, double freq, double gainDb, double q, double slope,
                const KeyContext& key, Coeffs* out);
double magnitudeDb (const Coeffs* c, int n, double f, double fs);
float keyRangeOctaves (float q);                // KEY bands use Q as their width

//==============================================================================
class BandProcessor
{
public:
    void prepare (double sampleRate);
    void reset();

    /** n <= kSubBlock. scL/scR may be null (no external sidechain). */
    void process (float* L, float* R, int n, const float* scL, const float* scR,
                  const BandSettings& s, const KeyContext& key, bool stereoIO);

    std::atomic<float> dynGainDb { 0.0f };
    std::atomic<float> levelDb { -120.0f };
    std::atomic<float> effGainDb { 0.0f };

    // smoothed values (for display of what is actually playing)
    float currentFreq() const noexcept { return (float) curFreq; }

private:
    void redesign (const BandSettings& s, const KeyContext& key, double gain);

    double fs = 44100.0;
    std::array<Coeffs, kMaxSections> c {};
    std::array<bool, kMaxSections> active {};
    double s1[2][kMaxSections] {}, s2[2][kMaxSections] {};
    int numSlots = 0;
    int layoutType = -1;
    bool wasOn = false;

    double curFreq = 1000.0, curGain = 0.0, curQ = 0.707, curSlope = 24.0;
    double designedFreq = -1, designedGain = -1000, designedQ = -1, designedSlope = -1;
    uint32_t designedKey = 0xffffffff;
    int designedType = -1;

    Coeffs det {};
    double d1 = 0, d2 = 0;
    double env = -120.0;
    double dyn = 0.0;
};

//==============================================================================
/** MIDI-played EQ ("LIVE" mode): each held note opens peaks at its pitch and harmonics. */
struct LiveSettings
{
    bool  on = false;
    bool  cut = false;
    float gain = 9.0f, q = 12.0f;
    int   harmonics = 2;
    float attack = 0.01f, decay = 0.2f, sustain = 0.7f, release = 0.3f;
    float velocity = 0.7f;
    bool  solo = false;
};

class LiveVoices
{
public:
    static constexpr int kVoices = 16;
    static constexpr int kHarm = 4;

    void prepare (double sampleRate);
    void reset();
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allOff();
    /** EQ the signal in place; when solo is on, soloOut receives only what the notes pass. */
    void process (float* L, float* R, int n, const LiveSettings& s, bool stereoIO, float* soloL, float* soloR);
    int activeMask() const noexcept { return activeNotesMask.load(); }
    float envelopeOf (int pitchClass) const noexcept { return pcEnv[(size_t) pitchClass].load(); }
    /** Current gain (dB, signed) each MIDI note applies - for the display. */
    float noteGainDb (int note) const noexcept { return noteGain[(size_t) (note & 127)].load(); }

private:
    struct Voice
    {
        int note = -1;
        float vel = 0, env = 0;
        int stage = 0;          // 0 idle, 1 attack, 2 decay, 3 sustain, 4 release
        uint32_t age = 0;
        Coeffs c[kHarm] {};
        double s1[2][kHarm] {}, s2[2][kHarm] {};
        Coeffs bp {};
        double b1[2] {}, b2[2] {};
    };
    double fs = 44100.0;
    std::array<Voice, kVoices> voices {};
    uint32_t counter = 0;
    std::atomic<int> activeNotesMask { 0 };
    std::array<std::atomic<float>, 12> pcEnv {};
    std::array<std::atomic<float>, 128> noteGain {};
    bool anyNoteGain = false;
};

//==============================================================================
/** Stereo width, mono bass, gain match, limiters, meters. */
class MasterSection
{
public:
    void prepare (double sampleRate);
    void reset();
    static void limit (float* L, float* R, int n, float ceilingGain, float& gainState, float releaseCoef, bool stereoIO);

    void widthAndMono (float* L, float* R, int n, float width, bool monoBass, float monoFreq);

    float releaseCoef = 0.999f;
    float inLimGain = 1.0f, outLimGain = 1.0f;
    double inPow = 1.0e-9, outPow = 1.0e-9, matchDb = 0.0;

private:
    double fs = 44100.0;
    Coeffs hp1 {}, hp2 {};
    std::array<double, 4> hpState {};
    float lastMonoFreq = -1.0f;
};

inline float processSection (const Coeffs& c, double& z1, double& z2, double x) noexcept
{
    const double y = c.b0 * x + z1;
    z1 = c.b1 * x - c.a1 * y + z2;
    z2 = c.b2 * x - c.a2 * y;
    return (float) y;
}

} // namespace meq
