// Renders the Mateo EQ Pro editor to PNG files and runs AI ASSIST end to end.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

using namespace meq;

static void writePng (juce::Component& c, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), out);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    const double fs = 48000.0;

    MateoEqProcessor proc;
    proc.setPlayConfigDetails (2, 2, fs, 512);
    proc.prepareToPlay (fs, 512);

    // a muddy vocal-like phrase in C major with a ringing resonance
    const int notes[] = { 60, 64, 67, 72, 69, 65, 62, 67 };
    double ph = 0;
    juce::Random rnd (3);
    int64_t sampleClock = 0;
    auto render = [&] (juce::AudioBuffer<float>& buf)
    {
        for (int i = 0; i < buf.getNumSamples(); ++i, ++sampleClock)
        {
            const double t = (double) sampleClock / fs;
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
            s += 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 3150.0 * t) + 0.01 * (rnd.nextFloat() * 2.0 - 1.0);
            const float v = (float) (0.12 * s);
            buf.setSample (0, i, v);
            buf.setSample (1, i, v * 0.97f);
        }
    };

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<MateoEqEditor*> (ed.get());
    editor->setSize (MateoEqEditor::W, MateoEqEditor::H);

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    auto play = [&] (double seconds, juce::MidiBuffer* m = nullptr)
    {
        const int blocks = (int) (seconds * fs / 512);
        for (int b = 0; b < blocks; ++b)
        {
            render (buf);
            juce::MidiBuffer& mb = m != nullptr && b == 0 ? *m : midi;
            proc.processBlock (buf, mb);
            if (b % 2 == 0) editor->refreshNow();
            midi.clear();
        }
    };

    // ---- AI ASSIST end to end
    editor->startAssist();
    play (9.5);
    editor->refreshNow (40);
    int aiBands = 0;
    for (int b = 0; b < kNumBands; ++b) aiBands += proc.aiBand[(size_t) b] ? 1 : 0;
    std::printf ("AI ASSIST placed %d bands, preset name: %s\n", aiBands, proc.currentPresetName.toRawUTF8());
    for (int b = 0; b < kNumBands; ++b)
    {
        const auto s = proc.readBand (b);
        if (s.on) std::printf ("  band %d: %s %.0f Hz %+.1f dB Q %.2f%s%s\n", b + 1, typeName (s.type), s.freq, s.gain, s.q,
                               s.dyn ? " dynamic" : "", proc.aiBand[(size_t) b] ? " [AI]" : "");
    }
    play (1.0);
    writePng (*editor, outDir.getChildFile ("eq_ai.png"));

    // ---- KEY tab with a preset
    for (int i = 0; i < (int) factoryPresets().size(); ++i)
        if (juce::String (factoryPresets()[(size_t) i].name) == "Vocal - Radio Ready") proc.applyFactoryPreset (i);
    BandSettings kb; kb.on = true; kb.type = tKeyPeak; kb.freq = 900; kb.gain = 3; kb.q = 1.5f;
    proc.writeBand (7, kb);
    play (2.0);
    editor->showTab (0);
    editor->refreshNow (10);
    writePng (*editor, outDir.getChildFile ("eq_key.png"));

    // ---- LIVE MIDI tab
    proc.setParam ("liveOn", 1.0f);
    juce::MidiBuffer chord;
    chord.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 110), 0);
    chord.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), 0);
    chord.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 0);
    play (1.0, &chord);
    editor->showTab (1);
    editor->refreshNow (5);
    writePng (*editor, outDir.getChildFile ("eq_live.png"));
    proc.setParam ("liveOn", 0.0f);

    // ---- DYNAMICS tab
    proc.setParam ("bassOn", 1.0f);
    proc.setParam ("hfOn", 1.0f);
    proc.setParam ("bassThr", -42.0f);
    proc.setParam ("bassFreq", 300.0f);
    proc.setParam ("hfThr", -50.0f);
    proc.setParam ("hfFreq", 3000.0f);
    proc.setParam ("match", 1.0f);
    proc.setParam ("outLim", 1.0f);
    play (1.5);
    editor->showTab (3);
    editor->refreshNow (5);
    writePng (*editor, outDir.getChildFile ("eq_dyn.png"));

    // ---- state round trip
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    MateoEqProcessor other;
    other.setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (int b = 0; b < kNumBands; ++b)
    {
        const auto a = proc.readBand (b), c = other.readBand (b);
        same = same && a.on == c.on && a.type == c.type && std::abs (a.freq - c.freq) < 0.5f && std::abs (a.gain - c.gain) < 0.01f;
    }
    std::printf ("state round trip: %s\n", same ? "OK" : "MISMATCH");
    ed.reset();
    return same ? 0 : 1;
}
