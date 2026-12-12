#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel.h"

namespace meq::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

class Knob3D : public juce::Component, private juce::Slider::Listener
{
public:
    Knob3D (const juce::String& caption, juce::Colour colour, bool bipolar = false);
    ~Knob3D() override;
    juce::Slider slider;
    void attach (APVTS& state, const juce::String& id);
    void setCaption (const juce::String& c)   { caption = c; repaint(); }
    void setColour (juce::Colour c)           { slider.setColour (juce::Slider::rotarySliderFillColourId, c); slider.repaint(); }
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }
    juce::String caption;
    std::unique_ptr<APVTS::SliderAttachment> att;
};

class GlowButton : public juce::TextButton
{
public:
    GlowButton (const juce::String& buttonText, juce::Colour c);
    void attach (APVTS& state, const juce::String& id);
private:
    std::unique_ptr<APVTS::ButtonAttachment> att;
};

/** Stereo level meter with peak hold. */
class Meter : public juce::Component
{
public:
    void setLevels (float peakL, float peakR, float rmsL, float rmsR);
    void paint (juce::Graphics&) override;
    juce::String label;
private:
    float pk[2] {}, rm[2] {}, hold[2] {};
    int holdTime[2] {};
};

//==============================================================================
class BandPanel : public juce::Component
{
public:
    explicit BandPanel (MateoEqProcessor&);
    void setBand (int b);
    int getBand() const { return band; }
    void tick (float time);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int)> onSelect;

private:
    juce::Rectangle<float> chipRect (int b) const;
    juce::Rectangle<float> typeRect (int t) const;
    void drawTypeIcon (juce::Graphics&, int type, juce::Rectangle<float>, juce::Colour);

    MateoEqProcessor& proc;
    int band = 0;
    Knob3D freq { "FREQ", col::band (0) }, gain { "GAIN", col::band (0), true }, q { "Q", col::band (0) }, slope { "SLOPE", col::band (0) };
    Knob3D thr { "THRESH", col::aiHot }, ratio { "RATIO", col::aiHot }, att { "ATTACK", col::aiHot }, rel { "RELEASE", col::aiHot };
    GlowButton on { "ON", col::band (0) }, solo { "SOLO", juce::Colour (0xffffd23f) }, del { "DELETE", juce::Colour (0xffff5a5a) };
    GlowButton dyn { "DYNAMIC", col::aiHot }, pol { "EXPAND", juce::Colour (0xffff8a3d) }, sc { "EXT SC", col::ai };
    juce::OwnedArray<GlowButton> stereoButtons;
    BandSettings cur;
    float gr = 0.0f, time = 0.0f;
};

class MasterPanel : public juce::Component
{
public:
    explicit MasterPanel (MateoEqProcessor&);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MateoEqProcessor& proc;
    Meter inMeter, outMeter;
    Knob3D input { "INPUT", juce::Colour (0xff5ee7ff), true }, output { "OUTPUT", juce::Colour (0xffff7ad9), true };
    Knob3D width { "WIDTH", juce::Colour (0xffb36bff) }, monoFreq { "MONO <", juce::Colour (0xff6bff9e) }, ceiling { "CEILING", juce::Colour (0xffff5a5a) };
    GlowButton mono { "MONO BASS", juce::Colour (0xff6bff9e) }, match { "GAIN MATCH", juce::Colour (0xff5ee7ff) };
    GlowButton inLim { "IN LIMIT", juce::Colour (0xffffb347) }, outLim { "OUT LIMIT", juce::Colour (0xffff5a5a) };
};

//==============================================================================
class KeyPanel : public juce::Component
{
public:
    KeyPanel (MateoEqProcessor&, KeyDetector&);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> pianoKey (int pc) const;
    void attachSlot();
    int slot() const;
    MateoEqProcessor& proc;
    KeyDetector& det;
    juce::OwnedArray<GlowButton> slotButtons;
    juce::ComboBox root, scale;
    std::unique_ptr<APVTS::ComboBoxAttachment> rootAtt, scaleAtt;
    GlowButton detect { "DETECT KEY", col::aiHot }, learn { "MIDI LEARN", col::ai };
    Knob3D outKey { "OUT-OF-KEY", juce::Colour (0xffff7ad9) }, focus { "FOCUS", juce::Colour (0xff5ee7ff) };
    int attachedSlot = -1;
    juce::String heard, detectMsg;
};

class LivePanel : public juce::Component
{
public:
    explicit LivePanel (MateoEqProcessor&);
    void tick (float time);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MateoEqProcessor& proc;
    GlowButton on { "LIVE ON", juce::Colour (0xff6bff9e) }, cut { "CUT MODE", juce::Colour (0xffff5a5a) }, solo { "SOLO NOTES", juce::Colour (0xffffd23f) };
    Knob3D gain { "GAIN", juce::Colour (0xff6bff9e) }, q { "Q", juce::Colour (0xff5ee7ff) }, harm { "HARMONICS", juce::Colour (0xffb36bff) }, vel { "VELOCITY", juce::Colour (0xffffb347) };
    Knob3D a { "ATTACK", juce::Colour (0xffff7ad9) }, d { "DECAY", juce::Colour (0xffff7ad9) }, s { "SUSTAIN", juce::Colour (0xffff7ad9) }, r { "RELEASE", juce::Colour (0xffff7ad9) };
    float time = 0.0f;
};

class AiPanel : public juce::Component
{
public:
    AiPanel (MateoEqProcessor&);
    void tick (float time, float progress, bool listening);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setFindings (const juce::StringArray& f) { findings = f; repaint(); }
    std::function<void()> onListen, onRemove;
    std::function<void (float)> onAmount;
    int getSourceChoice() const { return source.getSelectedId() - 2; }     // -1 auto
    int getStyle() const        { return style.getSelectedId() - 1; }
    GlowButton listen { "LISTEN", col::ai };
private:
    MateoEqProcessor& proc;
    juce::ComboBox source, style;
    GlowButton remove { "REMOVE AI", juce::Colour (0xffff5a5a) };
    Knob3D amount { "AMOUNT", col::ai };
    juce::StringArray findings;
    float time = 0.0f, progress = 0.0f;
    bool listening = false;
};

class CompPanel : public juce::Component
{
public:
    explicit CompPanel (MateoEqProcessor&);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MateoEqProcessor& proc;
    GlowButton bassOn { "BASS COMP", juce::Colour (0xffffb347) }, hfOn { "HF COMP", juce::Colour (0xff5ee7ff) };
    Knob3D bThr { "THRESH", juce::Colour (0xffffb347) }, bRatio { "RATIO", juce::Colour (0xffffb347) }, bFreq { "FREQ", juce::Colour (0xffffb347) };
    Knob3D hThr { "THRESH", juce::Colour (0xff5ee7ff) }, hRatio { "RATIO", juce::Colour (0xff5ee7ff) }, hFreq { "FREQ", juce::Colour (0xff5ee7ff) };
    float bassGr = 0.0f, hfGr = 0.0f;
};

} // namespace meq::ui
