#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel.h"

namespace meq::ui
{
/** The big animated EQ display: live spectrum, band curves, draggable nodes, keyboard of the active scale. */
class EqGraph : public juce::Component
{
public:
    EqGraph (MateoEqProcessor&, Analyzer& pre, Analyzer& post, KeyDetector& key);

    void tick (float timeSeconds);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int selectedBand = 0;
    std::function<void (int)> onSelect;
    float aiScan = -1.0f;          // listening progress (0..1), -1 when idle
    void flashBand (int b)         { appear[(size_t) b] = 0.0f; }

private:
    juce::Rectangle<float> plotArea() const;
    juce::Rectangle<float> pianoArea() const;
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    float ySpectrum (float db) const;
    juce::Point<float> nodePos (int b) const;
    int hitNode (juce::Point<float>) const;
    void beginDrag (int b);
    void endDrag();
    void showBandMenu (int b);
    void createBandAt (juce::Point<float>);

    MateoEqProcessor& proc;
    Analyzer& pre;
    Analyzer& post;
    KeyDetector& keyDet;

    struct View
    {
        BandSettings s;
        float dispGain = 0.0f;
        std::array<Coeffs, kMaxSections> c {};
        int n = 0;
    };
    std::array<View, kNumBands> views;
    std::vector<float> total;                       // total response per column
    std::array<std::vector<float>, kNumBands> perBand;
    std::vector<float> liveCurve;                   // what the played MIDI notes do
    bool liveVisible = false;
    std::array<float, kNumBands> appear {};
    std::vector<float> peakHold;

    float time = 0.0f;
    int dbRangeIdx = 1;
    bool showPre = true;
    int dragBand = -1, hoverBand = -1;
    bool fine = false;
    juce::Point<float> mouse { -1.0f, -1.0f }, dragStart;
    float startFreq = 1000.0f, startGain = 0.0f;
    int keyMask = 0xAB5;
    float sampleRate = 44100.0f;
};

} // namespace meq::ui
