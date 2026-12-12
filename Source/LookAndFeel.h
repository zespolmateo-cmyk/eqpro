#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace meq::ui
{
namespace col
{
    const juce::Colour bg       { 0xff09090d };
    const juce::Colour panel    { 0xff111118 };
    const juce::Colour panelHi  { 0xff1b1b25 };
    const juce::Colour edge     { 0xff2a2a3a };
    const juce::Colour text     { 0xffeef0ff };
    const juce::Colour dim      { 0xff8a8ca8 };
    const juce::Colour ai       { 0xffb36bff };
    const juce::Colour aiHot    { 0xff5ee7ff };

    juce::Colour band (int index);          // 12 rainbow colours
    juce::Colour pitchClass (int pc);       // 12 note colours
    juce::Colour rainbow (float t);         // 0..1 across the spectrum
}

juce::Font font (float h, bool bold = false);
void drawPanel (juce::Graphics&, juce::Rectangle<float>, float corner = 10.0f);
void drawGlow (juce::Graphics&, juce::Rectangle<float> area, juce::Colour c, float radius);
void drawMLogo (juce::Graphics&, juce::Point<float> centre, float radius, float time);
void drawScrew (juce::Graphics&, juce::Point<float>, float r);
void drawRainbowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Font, float phase);
juce::Image makeEbony (int w, int h, int seed);
juce::Image makeBrushed (int w, int h);

class MeqLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MeqLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
};

} // namespace meq::ui
