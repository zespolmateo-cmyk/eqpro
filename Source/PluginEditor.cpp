#include "PluginEditor.h"
#include <cmath>

using namespace juce;
using namespace meq;
using namespace meq::ui;

//==============================================================================
class MateoEqEditor::Content : public Component
{
public:
    Content (MateoEqEditor& o)
        : owner (o), proc (o.proc),
          graph (o.proc, o.pre, o.post, o.keyDet), band (o.proc), master (o.proc),
          key (o.proc, o.keyDet), live (o.proc), ai (o.proc), comp (o.proc)
    {
        ebonyL = makeEbony (22, H, 3);
        ebonyR = makeEbony (22, H, 8);
        brushed = makeBrushed (W - 44, H);

        addAndMakeVisible (graph);
        addAndMakeVisible (band);
        addAndMakeVisible (master);
        graph.onSelect = [this] (int b) { band.setBand (b); };
        band.onSelect = [this] (int b) { band.setBand (b); graph.selectedBand = b; };

        const char* tabNames[] = { "KEY / SCALE", "LIVE MIDI", "AI ASSIST", "DYNAMICS" };
        const Colour tabCols[] = { Colour (0xffff7ad9), Colour (0xff6bff9e), col::ai, Colour (0xffffb347) };
        for (int i = 0; i < 4; ++i)
        {
            auto* b = tabs.add (new GlowButton (tabNames[i], tabCols[i]));
            b->setClickingTogglesState (false);
            b->onClick = [this, i] { setTab (i); };
            addAndMakeVisible (b);
        }
        for (auto* c : std::initializer_list<Component*> { &key, &live, &ai, &comp }) addChildComponent (c);
        setTab (0);

        ai.onListen = [this] { owner.startAssist(); };
        ai.onRemove = [this] { owner.removeAiBands(); };
        ai.onAmount = [this] (float v)
        {
            proc.aiAmount = v;
            for (int b = 0; b < kNumBands; ++b)
                if (proc.aiBand[(size_t) b] && typeHasGain (proc.readBand (b).type))
                    proc.setParam (MateoEqProcessor::bandId (b, "gain"), proc.aiGain[(size_t) b] * v);
        };

        // ---- header
        for (auto* b : { &prev, &next, &presetName, &save, &undoB, &redoB, &copyB })
        {
            b->setClickingTogglesState (false);
            addAndMakeVisible (b);
        }
        for (auto* b : { &aB, &bB }) { b->setClickingTogglesState (false); addAndMakeVisible (b); }
        presetName.setColour (TextButton::buttonOnColourId, col::aiHot);
        presetName.onClick = [this] { showPresetMenu(); };
        prev.onClick = [this] { stepPreset (-1); };
        next.onClick = [this] { stepPreset (1); };
        save.onClick = [this] { savePreset(); };
        undoB.onClick = [this] { proc.undo.undo(); };
        redoB.onClick = [this] { proc.undo.redo(); };
        aB.onClick = [this] { proc.switchAB (0); };
        bB.onClick = [this] { proc.switchAB (1); };
        copyB.onClick = [this] { proc.abSlots[1 - proc.activeAB] = proc.captureState(); };
        copyB.setTooltip ("Copy the current settings to the other A/B slot");
        aB.setTooltip ("Compare: settings A");
        bB.setTooltip ("Compare: settings B");
        assist.setClickingTogglesState (false);
        assist.onClick = [this] { owner.startAssist(); };
        assist.setTooltip ("AI ASSIST: listens to your track and sets the EQ for you");
        addAndMakeVisible (assist);

        addMouseListener (this, true);
    }

    void setTab (int newTab)
    {
        tab = newTab;
        Component* pages[] = { &key, &live, &ai, &comp };
        for (int i = 0; i < 4; ++i)
        {
            pages[i]->setVisible (i == newTab);
            tabs[i]->setToggleState (i == newTab, dontSendNotification);
        }
        repaint();
    }

    void tick (float time, float progress, bool listening)
    {
        t = time;
        graph.aiScan = listening ? progress : -1.0f;
        graph.tick (time);
        band.tick (time);
        master.tick();
        if (tab == 0) key.tick();
        if (tab == 1) live.tick (time);
        ai.tick (time, progress, listening);
        if (tab == 3) comp.tick();
        presetName.setButtonText (proc.currentPresetName + "   " + String (CharPointer_UTF8 ("\xe2\x96\xbe")));
        aB.setToggleState (proc.activeAB == 0, dontSendNotification);
        bB.setToggleState (proc.activeAB == 1, dontSendNotification);
        undoB.setEnabled (proc.undo.canUndo());
        redoB.setEnabled (proc.undo.canRedo());
        assist.setButtonText (listening ? "AI LISTENING " + String (roundToInt (progress * 100.0f)) + " %" : String ("AI ASSIST"));
        assist.setToggleState (true, dontSendNotification);
        assist.setColour (TextButton::buttonOnColourId, col::ai.interpolatedWith (col::aiHot, 0.5f + 0.5f * std::sin (time * 2.5f)));
        repaint (22, 0, 330, 66);
    }

    void paint (Graphics& g) override
    {
        g.drawImageAt (brushed, 22, 0);
        g.drawImageAt (ebonyL, 0, 0);
        g.drawImageAt (ebonyR, W - 22, 0);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawVerticalLine (22, 0.0f, (float) H);
        g.drawVerticalLine (W - 23, 0.0f, (float) H);
        for (auto p : { Point<float> (32.0f, 10.0f), Point<float> ((float) W - 32.0f, 10.0f), Point<float> (32.0f, (float) H - 10.0f), Point<float> ((float) W - 32.0f, (float) H - 10.0f) })
            drawScrew (g, p, 4.0f);

        drawMLogo (g, { 62.0f, 34.0f }, 23.0f, t);
        g.setColour (col::text);
        g.setFont (font (27.0f, true));
        g.drawText ("MATEO", 94, 10, 120, 32, Justification::centredLeft, false);
        drawRainbowText (g, "EQ PRO", Rectangle<float> (196.0f, 10.0f, 140.0f, 32.0f), font (27.0f, true), t * 0.05f);
        g.setColour (col::dim);
        g.setFont (Font (FontOptions (10.5f, Font::bold)).withExtraKerningFactor (0.22f));
        g.drawText ("AI MUSICAL EQUALIZER", 95, 42, 240, 14, Justification::centredLeft, false);

        auto tabArea = Rectangle<float> (676.0f, 554.0f, 530.0f, 234.0f);
        drawPanel (g, tabArea);
    }

    void resized() override
    {
        prev.setBounds (348, 18, 30, 30);
        presetName.setBounds (382, 18, 262, 30);
        next.setBounds (648, 18, 30, 30);
        save.setBounds (682, 18, 56, 30);
        aB.setBounds (752, 18, 34, 30);
        bB.setBounds (790, 18, 34, 30);
        copyB.setBounds (828, 18, 46, 30);
        undoB.setBounds (884, 18, 54, 30);
        redoB.setBounds (942, 18, 54, 30);
        assist.setBounds (1006, 13, 200, 40);
        graph.setBounds (34, 72, 930, 440);
        master.setBounds (976, 72, 230, 440);
        band.setBounds (34, 524, 630, 264);
        for (int i = 0; i < 4; ++i) tabs[i]->setBounds (676 + i * 133, 524, 129, 26);
        for (auto* c : std::initializer_list<Component*> { &key, &live, &ai, &comp }) c->setBounds (676, 556, 530, 232);
    }

    void mouseUp (const MouseEvent&) override { proc.undo.beginNewTransaction(); }

    void showPresetMenu()
    {
        PopupMenu menu;
        const auto& list = factoryPresets();
        for (auto& cat : presetCategories())
        {
            PopupMenu sub;
            for (int i = 0; i < (int) list.size(); ++i)
                if (cat == list[(size_t) i].category)
                    sub.addItem (i + 1, list[(size_t) i].name, true, proc.currentPresetName == list[(size_t) i].name);
            menu.addSubMenu (cat, sub);
        }
        PopupMenu user;
        userFiles = MateoEqProcessor::userPresetFolder().findChildFiles (File::findFiles, false, "*.meqpreset");
        userFiles.sort();
        for (int i = 0; i < userFiles.size(); ++i) user.addItem (1000 + i, userFiles[i].getFileNameWithoutExtension());
        if (userFiles.isEmpty()) user.addItem (999, "(no user presets yet)", false);
        menu.addSeparator();
        menu.addSubMenu ("User", user);
        menu.addItem (5000, "Save current as...");
        menu.addItem (5001, "Open preset folder");
        SafePointer<Content> safe (this);
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetName), [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& p = safe->proc;
            if (r >= 1 && r < 1000) { p.applyFactoryPreset (r - 1); safe->band.setBand (safe->band.getBand()); }
            else if (r >= 1000 && r < 5000) p.loadUserPreset (safe->userFiles[r - 1000]);
            else if (r == 5000) safe->savePreset();
            else if (r == 5001) { MateoEqProcessor::userPresetFolder().createDirectory(); MateoEqProcessor::userPresetFolder().revealToUser(); }
        });
    }

    void stepPreset (int dir)
    {
        const auto& list = factoryPresets();
        int idx = -1;
        for (int i = 0; i < (int) list.size(); ++i) if (proc.currentPresetName == list[(size_t) i].name) idx = i;
        idx = (idx + dir + (int) list.size()) % (int) list.size();
        proc.applyFactoryPreset (idx);
    }

    void savePreset()
    {
        auto* aw = new AlertWindow ("Save preset", "Name of the preset:", MessageBoxIconType::NoIcon, this);
        aw->addTextEditor ("name", proc.currentPresetName);
        aw->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        SafePointer<Content> safe (this);
        aw->enterModalState (true, ModalCallbackFunction::create ([safe, aw] (int r)
        {
            if (safe != nullptr && r == 1) safe->proc.saveUserPreset (aw->getTextEditorContents ("name"));
        }), true);
    }

    MateoEqEditor& owner;
    MateoEqProcessor& proc;
    Image ebonyL, ebonyR, brushed;
    EqGraph graph;
    BandPanel band;
    MasterPanel master;
    KeyPanel key;
    LivePanel live;
    AiPanel ai;
    CompPanel comp;
    OwnedArray<GlowButton> tabs;
    GlowButton prev { "<", col::aiHot }, next { ">", col::aiHot }, presetName { "Init (flat)", col::aiHot }, save { "SAVE", col::aiHot };
    GlowButton aB { "A", Colour (0xffffb347) }, bB { "B", Colour (0xff5ee7ff) }, copyB { "COPY", col::dim };
    GlowButton undoB { "UNDO", col::dim }, redoB { "REDO", col::dim };
    GlowButton assist { "AI ASSIST", col::ai };
    Array<File> userFiles;
    int tab = 0;
    float t = 0.0f;
};

//==============================================================================
MateoEqEditor::MateoEqEditor (MateoEqProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    pre.onFrame = [this] (const std::vector<float>& power)
    {
        keyDet.addFrame (power, pre.getSampleRate(), (double) Analyzer::kHop / pre.getSampleRate());
        if (assistant.isListening()) assistant.addFrame (power);
    };
    content = std::make_unique<Content> (*this);
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 16 / 10, H * 16 / 10);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) W / (double) H);
    setSize (W, H);
    startTimerHz (40);
}

MateoEqEditor::~MateoEqEditor()
{
    stopTimer();
    content.reset();
    setLookAndFeel (nullptr);
}

void MateoEqEditor::resized()
{
    content->setBounds (0, 0, W, H);
    content->setTransform (AffineTransform::scale ((float) getWidth() / (float) W));
}

void MateoEqEditor::showTab (int t)  { content->setTab (t); }

void MateoEqEditor::startAssist()
{
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    pre.setSampleRate (sr);
    post.setSampleRate (sr);
    assistant.start (sr);
    assistRunning = true;
    content->setTab (2);
    content->ai.setFindings ({ "Listening... play the track now.", "AI ASSIST needs about 8 seconds of audio." });
}

void MateoEqEditor::removeAiBands()
{
    for (int b = 0; b < kNumBands; ++b)
        if (proc.aiBand[(size_t) b])
        {
            proc.setParam (MateoEqProcessor::bandId (b, "on"), 0.0f);
            proc.aiBand[(size_t) b] = false;
        }
    proc.undo.beginNewTransaction();
}

void MateoEqEditor::finishAssist()
{
    assistRunning = false;
    const auto res = assistant.finish (content->ai.getSourceChoice(), content->ai.getStyle(), keyDet);
    removeAiBands();
    int placed = 0;
    for (const auto& s : res.bands)
    {
        int slot = -1;
        for (int b = 0; b < kNumBands && slot < 0; ++b)
            if (! proc.readBand (b).on) slot = b;
        if (slot < 0) break;
        BandSettings start = s;
        if (typeHasGain (s.type)) start.gain = 0.0f;
        proc.writeBand (slot, start);
        proc.aiBand[(size_t) slot] = true;
        proc.aiGain[(size_t) slot] = s.gain;
        content->graph.flashBand (slot);
        ++placed;
    }
    if (res.keyFound)
    {
        const char* names[3] = { "A", "B", "C" };
        const int slot = jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("keySlot")->load());
        proc.setParam (String ("root") + names[slot], (float) res.keyRoot);
        proc.setParam (String ("scale") + names[slot], (float) res.keyScale);
    }
    auto findings = res.findings;
    if (placed < (int) res.bands.size())
        findings.add ("Not all suggestions fit: free some bands and press LISTEN again.");
    content->ai.setFindings (findings);
    proc.currentPresetName = String ("AI: ") + Assistant::className (res.sourceClass);
    rampT = 0.0f;
    proc.undo.beginNewTransaction();
}

void MateoEqEditor::timerCallback()
{
    time += 1.0f / 40.0f;
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    pre.setSampleRate (sr);
    post.setSampleRate (sr);
    float buf[4096];
    for (int n; (n = proc.preFifo.pull (buf, 4096)) > 0;) pre.feed (buf, n);
    for (int n; (n = proc.postFifo.pull (buf, 4096)) > 0;) post.feed (buf, n);

    if (assistRunning && ! assistant.isListening())
        finishAssist();

    if (rampT < 1.0f)
    {
        rampT = jmin (1.0f, rampT + 1.0f / (40.0f * 0.8f));
        const float e = 1.0f - std::pow (1.0f - rampT, 3.0f);
        for (int b = 0; b < kNumBands; ++b)
            if (proc.aiBand[(size_t) b] && typeHasGain (proc.readBand (b).type))
                proc.setParam (MateoEqProcessor::bandId (b, "gain"), proc.aiGain[(size_t) b] * proc.aiAmount * e);
    }

    content->tick (time, assistant.progress(), assistRunning);
}
