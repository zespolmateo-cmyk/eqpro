#pragma once

#include "EqDsp.h"
#include <map>
#include <vector>

namespace meq
{
struct FactoryPreset
{
    const char* category;
    const char* name;
    const char* bands;     // "TYPE freq gain q [slope] [M|S|L|R] [D thr ratio att rel C|E]" separated by '|'
    const char* master;    // "key=value ..." (in, out, width, mono, match, inlim, outlim, ceil, bass, bassr, bassf, hf, hfr, hff, outkey, focus)
};

const std::vector<FactoryPreset>& factoryPresets();
juce::StringArray presetCategories();
std::vector<BandSettings> parseBands (const juce::String& text);
std::map<juce::String, float> parseMaster (const juce::String& text);
juce::String bandsToText (const std::vector<BandSettings>& bands);

} // namespace meq
