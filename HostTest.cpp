// Loads the built VST3 like a host: scan, instantiate, bus layouts, process, editor, state.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf ("usage: MeqHostTest <path to .vst3>\n"); return 2; }
    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile (found, juce::String (argv[1]));
    if (found.isEmpty()) { std::printf ("FAIL: no plugin found\n"); return 1; }
    auto& d = *found[0];
    std::printf ("found: %s by %s, category '%s', ins %d outs %d, midi %d\n", d.name.toRawUTF8(), d.manufacturerName.toRawUTF8(),
                 d.category.toRawUTF8(), d.numInputChannels, d.numOutputChannels, (int) d.isInstrument);
    juce::String err;
    auto inst = fmt.createInstanceFromDescription (d, 48000.0, 512, err);
    if (inst == nullptr) { std::printf ("FAIL: %s\n", err.toRawUTF8()); return 1; }
    std::printf ("buses in %d out %d, params %d, latency %d, accepts midi %d\n", inst->getBusCount (true), inst->getBusCount (false),
                 (int) inst->getParameters().size(), inst->getLatencySamples(), (int) inst->acceptsMidi());

    bool ok = true;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        inst->setPlayConfigDetails (2, 2, sr, 256);
        inst->prepareToPlay (sr, 256);
        juce::AudioBuffer<float> buf (juce::jmax (2, inst->getTotalNumInputChannels()), 256);
        juce::MidiBuffer midi;
        double ph = 0, peak = 0;
        bool finite = true;
        for (int b = 0; b < 200; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                const float v = (float) (0.3 * std::sin (ph));
                ph += 2.0 * juce::MathConstants<double>::pi * 220.0 / sr;
                for (int c = 0; c < buf.getNumChannels(); ++c) buf.setSample (c, i, v);
            }
            if (b == 10) midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
            inst->processBlock (buf, midi);
            midi.clear();
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                {
                    const float v = buf.getSample (c, i);
                    finite = finite && std::isfinite (v);
                    peak = std::max (peak, (double) std::abs (v));
                }
        }
        inst->releaseResources();
        std::printf ("  %6.0f Hz: output peak %.3f %s\n", sr, peak, finite ? "finite" : "NaN/INF!");
        ok = ok && finite && peak > 0.2 && peak < 0.5;
    }

    // random parameter automation must stay finite
    {
        inst->prepareToPlay (48000.0, 128);
        juce::Random r (11);
        juce::AudioBuffer<float> buf (juce::jmax (2, inst->getTotalNumInputChannels()), 128);
        juce::MidiBuffer midi;
        bool finite = true;
        double maxOut = 0;
        for (int b = 0; b < 600; ++b)
        {
            if (b % 20 == 0)
                for (auto* p : inst->getParameters()) if (r.nextFloat() < 0.3f) p->setValue (r.nextFloat());
            for (int c = 0; c < buf.getNumChannels(); ++c)
                for (int i = 0; i < 128; ++i) buf.setSample (c, i, (r.nextFloat() * 2.0f - 1.0f) * 0.5f);
            inst->processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 128; ++i)
                {
                    const float v = buf.getSample (c, i);
                    finite = finite && std::isfinite (v);
                    if (std::isfinite (v)) maxOut = std::max (maxOut, (double) std::abs (v));
                }
            if (! finite) { std::printf ("  NaN at block %d\n", b); break; }
        }
        inst->releaseResources();
        finite = finite && maxOut < 1.0e4;   // extreme boosts get loud, but nothing may blow up
        std::printf ("random automation: %s (max %.1f dBFS)\n", finite ? "stable" : "UNSTABLE", 20.0 * std::log10 (maxOut + 1e-9));
        ok = ok && finite;
    }

    juce::MemoryBlock state;
    inst->getStateInformation (state);
    inst->setStateInformation (state.getData(), (int) state.getSize());
    std::printf ("state: %d bytes\n", (int) state.getSize());

    if (auto* ed = inst->createEditorIfNeeded())
    {
        std::printf ("editor: %d x %d, resizable %d\n", ed->getWidth(), ed->getHeight(), (int) ed->isResizable());
        juce::Thread::sleep (300);
        delete ed;
    }
    else { std::printf ("FAIL: no editor\n"); ok = false; }
    inst.reset();
    std::printf (ok ? "HOST TEST PASSED\n" : "HOST TEST FAILED\n");
    return ok ? 0 : 1;
}
