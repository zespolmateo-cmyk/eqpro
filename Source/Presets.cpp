#include "Presets.h"

namespace meq
{
using juce::String;
using juce::StringArray;

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list =
    {
        { "Templates", "Init (flat)", "", "" },
        { "Templates", "Basic 4 Bands", "LS 100 0 0.7 | P 500 0 1 | P 2500 0 1 | HS 8000 0 0.7", "" },
        { "Templates", "Key EQ", "KP 1000 2 1.5", "outkey=50" },
        { "Templates", "Dynamic Pair", "P 300 0 1 D -24 2 10 120 C | P 3000 0 1.5 D -24 2 5 80 C", "" },

        { "Vocals", "Vocal - Clean Pop", "LC 90 0.7 18 | P 250 -2.5 1.2 | P 3200 2 0.9 | HS 11000 2.5 0.7 | P 6500 0 4 D -32 3 3 60 C", "" },
        { "Vocals", "Vocal - Warm Ballad", "LC 80 0.7 12 | LS 200 1.5 0.7 | P 2500 -1 1 | HS 10000 1 0.7", "" },
        { "Vocals", "Vocal - Rap Presence", "LC 100 0.7 24 | P 350 -3 1.4 | P 2000 2.5 1.0 | HS 9000 1.5 0.7", "" },
        { "Vocals", "Vocal - De-Ess", "P 6500 0 3 D -35 4 2 60 C | P 8500 0 3 D -38 3 2 60 C", "" },
        { "Vocals", "Vocal - Mud Control", "LC 85 0.7 18 | P 300 0 1.4 D -30 3 10 120 C", "" },
        { "Vocals", "Vocal - Key Tuned Shine", "LC 90 0.7 18 | KP 1200 2 1.2", "outkey=60" },
        { "Vocals", "Backing Vocals - Airy Pad", "LC 160 0.7 18 | P 400 -3 1 | HS 9000 3 0.7", "width=1.3" },
        { "Vocals", "Vocal - Radio Ready", "LC 100 0.7 24 | P 280 -2 1.2 | P 1800 1.5 1.2 | P 4200 2 1.4 | HS 12000 2 0.7 | P 7000 0 3 D -34 3 2 60 C", "" },

        { "Bass", "Bass - Tight Low End", "LC 30 0.7 24 | P 60 2 1 | P 250 -3 1.4 | P 800 1.5 1.5 | HC 8000 0.7 12", "mono=150 bass=-18" },
        { "Bass", "Bass - Growl", "LS 40 1 0.7 | P 100 1.5 1 | P 700 3 1.2 | P 1500 2 2", "" },
        { "Bass", "Bass - Sub Focus", "LC 25 0.7 36 | LS 55 3 0.7 | P 300 -4 1.0 | HC 5000 0.7 18", "mono=120" },
        { "Bass", "Bass - Key Lock", "LC 28 0.7 24 | KSL 400 3 1.5", "outkey=70" },

        { "Drums", "Kick - Punch", "LC 30 0.7 24 | P 60 3 1.4 | P 350 -4 1.6 | P 3500 3 1.5 | HS 9000 -2 0.7", "" },
        { "Drums", "Snare - Crack", "LC 80 0.7 18 | P 200 2 1.2 | P 900 -2.5 2 | P 5000 3 1.0 | HS 10000 2 0.7", "" },
        { "Drums", "Drum Bus - Glue", "LS 80 1.5 0.7 | P 400 -1.5 1 | HS 10000 1.5 0.7", "bass=-22 hf=-28" },
        { "Drums", "Overheads - Air", "LC 150 0.7 18 | P 600 -2 1.0 | HS 12000 3 0.7", "" },

        { "Guitar", "Acoustic - Clear", "LC 90 0.7 18 | P 220 -3 1.2 | P 3000 2 1 | HS 12000 2 0.7", "" },
        { "Guitar", "Electric - Crunch Tame", "LC 80 0.7 18 | P 450 -1.5 1 | P 2500 1.5 1.4 | HC 9000 0.7 12 | P 3800 0 4 D -30 3 5 80 C", "" },
        { "Guitar", "Clean Guitar - Sparkle", "LC 100 0.7 12 | P 300 -2 1 | HS 8000 3 0.7", "" },
        { "Guitar", "Guitar - Key Shine", "LC 80 0.7 18 | KP 1500 2 1.5", "" },

        { "Keys", "Piano - Balanced", "LC 35 0.7 12 | P 250 -1.5 1 | P 2500 1 1 | HS 10000 1.5 0.7", "" },
        { "Keys", "Rhodes - Warm", "LS 150 2 0.7 | P 1000 -1 1 | HC 9000 0.7 12", "" },
        { "Keys", "Pad - Wide", "LC 120 0.7 18 | P 500 -2 0.8 | HS 6000 2 0.7", "width=1.3" },

        { "Orchestra", "Strings - Silk", "LC 40 0.7 12 | P 300 -1.5 1 | P 2700 -1.5 2 | HS 10000 2 0.7", "" },
        { "Orchestra", "Brass - Bold", "LC 60 0.7 12 | P 500 1.5 1 | P 1500 1.5 1.4 | HC 12000 0.7 12", "" },

        { "Synth", "Lead Synth - Cut Through", "LC 150 0.7 18 | P 900 -2 1 | P 3000 3 1.2", "" },
        { "Synth", "Synth Bass - Solid", "LC 25 0.7 24 | P 80 2 1 | P 400 -3 1.2", "mono=140" },
        { "Synth", "Arp - Key Glow", "LC 200 0.7 18 | KSH 1000 3 1.5", "" },

        { "Master", "Master - Gentle Polish", "LS 60 0.8 0.7 | P 300 -0.8 0.8 | HS 12000 1.2 0.7", "match=1 outlim=1 ceil=-0.3" },
        { "Master", "Master - Loud & Clear", "LC 25 0.7 24 | P 250 -1 1 | P 3500 1 1 | HS 12000 1.5 0.7", "bass=-16 hf=-26 outlim=1 ceil=-0.1 mono=100" },
        { "Master", "Master - Warm Vintage", "LS 100 1 0.7 | P 1000 0.5 0.5 | HS 8000 -1 0.7", "match=1" },
        { "Master", "Master - Key Harmony", "KP 1000 1 1", "outkey=40 match=1" },

        { "Mix Bus", "Mix Bus - Clarity", "P 350 -1 0.9 | HS 10000 1 0.7 | T 1000 0.6", "match=1" },
        { "Mix Bus", "Mix Bus - Width", "LC 20 0.7 12", "width=1.25 mono=120" },
        { "Mix Bus", "Mix Bus - Smile", "LS 80 1.5 0.7 | HS 9000 1.5 0.7", "" },

        { "Sound Design", "Telephone", "LC 400 0.7 24 | HC 3200 0.7 24 | P 1500 4 1", "" },
        { "Sound Design", "Radio Band", "BP 1200 2", "" },
        { "Sound Design", "Dark Room", "HC 2500 0.7 12 | LS 120 3 0.7", "" },
    };
    return list;
}

StringArray presetCategories()
{
    StringArray cats;
    for (auto& p : factoryPresets())
        cats.addIfNotAlreadyThere (p.category);
    return cats;
}

std::vector<BandSettings> parseBands (const String& text)
{
    std::vector<BandSettings> out;
    for (auto item : StringArray::fromTokens (text, "|", ""))
    {
        auto t = StringArray::fromTokens (item.trim(), " ", "");
        t.removeEmptyStrings();
        if (t.size() < 2) continue;
        BandSettings b;
        b.on = true;
        const auto code = t[0].toUpperCase();
        int i = 2;
        auto num = [&] (float def) { return i < t.size() && t[i].containsOnly ("-0123456789.") ? t[i++].getFloatValue() : def; };
        b.freq = t[1].getFloatValue();
        if      (code == "P")   { b.type = tPeak;        b.gain = num (0); b.q = num (1); }
        else if (code == "LS")  { b.type = tLowShelf;    b.gain = num (0); b.q = num (0.7f); }
        else if (code == "HS")  { b.type = tHighShelf;   b.gain = num (0); b.q = num (0.7f); }
        else if (code == "LC")  { b.type = tLowCut;      b.q = num (0.7071f); b.slope = num (24); }
        else if (code == "HC")  { b.type = tHighCut;     b.q = num (0.7071f); b.slope = num (24); }
        else if (code == "N")   { b.type = tNotch;       b.q = num (4); }
        else if (code == "BP")  { b.type = tBandPass;    b.q = num (1); }
        else if (code == "T")   { b.type = tTilt;        b.gain = num (0); }
        else if (code == "KP")  { b.type = tKeyPeak;     b.gain = num (0); b.q = num (1.5f); }
        else if (code == "KSL") { b.type = tKeyShelfLow; b.gain = num (0); b.q = num (1.5f); }
        else if (code == "KSH") { b.type = tKeyShelfHigh; b.gain = num (0); b.q = num (1.5f); }
        else continue;
        while (i < t.size())
        {
            const auto f = t[i++].toUpperCase();
            if (f == "M") b.stereo = smMid;
            else if (f == "S") b.stereo = smSide;
            else if (f == "L") b.stereo = smLeft;
            else if (f == "R") b.stereo = smRight;
            else if (f == "D")
            {
                b.dyn = true;
                b.thr = num (-24); b.ratio = num (2); b.attack = num (10); b.release = num (120);
                if (i < t.size()) b.polarity = t[i++].toUpperCase() == "E" ? 1 : 0;
            }
        }
        out.push_back (b);
    }
    return out;
}

std::map<String, float> parseMaster (const String& text)
{
    std::map<String, float> m;
    for (auto item : StringArray::fromTokens (text, " ", ""))
    {
        const auto k = item.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto v = item.fromFirstOccurrenceOf ("=", false, false).trim();
        if (k.isNotEmpty() && v.isNotEmpty())
            m[k] = v.getFloatValue();
    }
    return m;
}

String bandsToText (const std::vector<BandSettings>& bands)
{
    static const char* codes[kNumTypes] = { "P", "LS", "HS", "LC", "HC", "N", "BP", "T", "KP", "KSL", "KSH" };
    StringArray items;
    for (auto& b : bands)
    {
        if (! b.on) continue;
        String s = String (codes[b.type]) + " " + String (b.freq, 1);
        if (typeHasGain (b.type)) s << " " << String (b.gain, 2);
        if (b.type != tTilt) s << " " << String (b.q, 3);
        if (typeIsCut (b.type)) s << " " << String (b.slope, 1);
        if (b.stereo != smStereo) s << " " << String ("SMSLR").substring (b.stereo, b.stereo + 1);
        if (b.dyn) s << " D " << String (b.thr, 1) << " " << String (b.ratio, 2) << " " << String (b.attack, 1) << " "
                     << String (b.release, 0) << " " << (b.polarity == 0 ? "C" : "E");
        items.add (s);
    }
    return items.joinIntoString (" | ");
}

} // namespace meq
