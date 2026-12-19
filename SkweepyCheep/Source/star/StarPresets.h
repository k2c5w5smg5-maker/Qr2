// Magpipes: the factory presets. The bank itself (StarPresetBank.h) is written by Tools/magpipes_presets.py.
#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace skweepy::star
{

struct StarPreset
{
    static constexpr int macros = 16, corners = 4;                  // numMacro and anim::numCorners (StarProcessor checks they agree)
    std::string name, category;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> real value (menus: item index)
    // what a preset carries besides its parameters: its macros' names (empty: named from what they move), the wheel's
    // name, and the pad's links and corners (no links: the pad does nothing, as before)
    std::array<juce::String, macros> macroName;
    juce::String wheelName;
    juce::uint32 padLinks = 0;                                       // bit m: macro m is linked to the pad
    std::array<float, (size_t) (macros * corners)> padCorner {};    // corner c, macro m at [c * macros + m]
};

namespace presets
{
    // values: "id=value;id=value;...". extras (may be left out): "m1=Name;...;m16=Name;wheel=Name;links=1100;c2=0.8,0.1;c3=...":
    // a name per macro, the wheel's name, the macros linked to the pad (one 0 or 1 per macro, in order) and each corner's
    // values for macros 1, 2, ... in order (corners 1 to 4 are c1 to c4; a value left out is 0).
    struct BankEntry { const char* name; const char* category; const char* values; const char* extras = nullptr; };
}

} // namespace skweepy::star

#include "StarPresetBank.h"

namespace skweepy::star::presets
{

inline void readExtras (StarPreset& p, const char* text)
{
    if (text == nullptr) return;
    for (const auto& kv : juce::StringArray::fromTokens (text, ";", ""))
    {
        const auto key = kv.upToFirstOccurrenceOf ("=", false, false).trim(), value = kv.fromFirstOccurrenceOf ("=", false, false).trim();
        if (key.length() >= 2 && key[0] == 'm' && key.substring (1).containsOnly ("0123456789"))
        {
            const int m = key.substring (1).getIntValue() - 1;
            if (m >= 0 && m < StarPreset::macros) p.macroName[(size_t) m] = value;
        }
        else if (key == "wheel") p.wheelName = value;
        else if (key == "links")
        {
            for (int m = 0; m < StarPreset::macros && m < value.length(); ++m) if (value[m] == '1') p.padLinks |= 1u << m;
        }
        else if (key.length() == 2 && key[0] == 'c' && key[1] >= '1' && key[1] <= '0' + StarPreset::corners)
        {
            const int c = key[1] - '1';
            const auto v = juce::StringArray::fromTokens (value, ",", "");
            for (int m = 0; m < StarPreset::macros && m < v.size(); ++m)
                p.padCorner[(size_t) (c * StarPreset::macros + m)] = juce::jlimit (0.0f, 1.0f, v[m].getFloatValue());
        }
    }
}

inline std::vector<StarPreset> factory()
{
    std::vector<StarPreset> out;
    for (const auto& e : bank())
    {
        StarPreset p { e.name, e.category, {}, {}, {}, 0, {} };
        for (const auto& kv : juce::StringArray::fromTokens (e.values, ";", ""))
            if (kv.containsChar ('='))
                p.values.push_back ({ kv.upToFirstOccurrenceOf ("=", false, false).trim(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue() });
        readExtras (p, e.extras);
        out.push_back (std::move (p));
    }
    return out;
}

} // namespace skweepy::star::presets
