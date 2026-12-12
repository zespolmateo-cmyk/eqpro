#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel.h"
#include "EqGraph.h"
#include "Panels.h"

class MateoEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int W = 1240, H = 800;

    explicit MateoEqEditor (MateoEqProcessor&);
    ~MateoEqEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    // used by the snapshot tool
    void refreshNow (int frames = 1)  { for (int i = 0; i < frames; ++i) timerCallback(); }
    void showTab (int t);
    void startAssist();

private:
    class Content;
    void timerCallback() override;
    void finishAssist();
    void removeAiBands();

    MateoEqProcessor& proc;
    meq::ui::MeqLookAndFeel lnf;
    meq::Analyzer pre, post;
    meq::KeyDetector keyDet;
    meq::Assistant assistant;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tips { this, 600 };

    float time = 0.0f;
    bool assistRunning = false;
    float rampT = 2.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MateoEqEditor)
};
