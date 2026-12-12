#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "EqDsp.h"
#include "Analysis.h"
#include "Presets.h"

class MateoEqProcessor : public juce::AudioProcessor
{
public:
    MateoEqProcessor();
    ~MateoEqProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                    { return true; }
    const juce::String getName() const override        { return "Mateo EQ Pro"; }
    bool acceptsMidi() const override                  { return true; }
    bool producesMidi() const override                 { return false; }
    bool isMidiEffect() const override                 { return false; }
    double getTailLengthSeconds() const override       { return 0.5; }
    int getNumPrograms() override                      { return 1; }
    int getCurrentProgram() override                   { return 0; }
    void setCurrentProgram (int) override              {}
    const juce::String getProgramName (int) override   { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String bandId (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }

    meq::BandSettings readBand (int b) const;
    void writeBand (int b, const meq::BandSettings& s);       // message thread
    meq::KeyContext currentKey() const;
    int currentScaleMask() const;
    void setParam (const juce::String& id, float realValue);   // message thread, notifies host

    // presets / A-B / user presets (message thread)
    void applyFactoryPreset (int index);
    void applyBands (const std::vector<meq::BandSettings>& bands, const std::map<juce::String, float>& master);
    juce::String currentPresetName = "Init (flat)";
    juce::ValueTree captureState();
    void restoreState (const juce::ValueTree& tree);
    void switchAB (int which);
    int activeAB = 0;
    juce::ValueTree abSlots[2];
    static juce::File userPresetFolder();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& f);

    // scale slots: custom note masks (used when the slot's scale is "Custom")
    std::array<std::atomic<int>, 3> customMask;

    // AI assist bookkeeping (message thread)
    std::array<bool, meq::kNumBands> aiBand {};
    std::array<float, meq::kNumBands> aiGain {};
    float aiAmount = 1.0f;

    // ---- shared with the editor
    meq::SampleFifo preFifo, postFifo;
    std::array<meq::BandProcessor, meq::kNumBands> bands;
    meq::BandProcessor bassComp, hfComp;
    meq::LiveVoices live;
    std::atomic<float> inPeak[2], outPeak[2], inRms[2], outRms[2];
    std::atomic<float> matchDb { 0.0f }, inLimGr { 0.0f }, outLimGr { 0.0f };
    std::atomic<int> midiLearnMask { 0 };
    std::atomic<bool> hasSidechain { false };

private:
    double sr = 44100.0;
    meq::MasterSection master;
    std::vector<float> mono, soloL, soloR, listenL, listenR;
    meq::Coeffs listen {};
    double listenS[2][2] {};
    uint32_t keyVersion = 1;
    int lastKeyHash = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MateoEqProcessor)
};
