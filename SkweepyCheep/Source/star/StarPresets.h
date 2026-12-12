// Magpipes: the factory presets. The bank itself (StarPresetBank.h) is written by Tools/magpipes_presets.py.
#pragma once

#include <juce_core/juce_core.h>

#include <string>
#include <utility>
#include <vector>

namespace skweepy::star
{

struct StarPreset
{
    std::string name, category;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> real value (menus: item index)
};

namespace presets
{
    struct BankEntry { const char* name; const char* category; const char* values; };   // values: "id=value;id=value;..."
}

} // namespace skweepy::star

#include "StarPresetBank.h"

namespace skweepy::star::presets
{

inline std::vector<StarPreset> factory()
{
    std::vector<StarPreset> out;
    for (const auto& e : bank())
    {
        StarPreset p { e.name, e.category, {} };
        for (const auto& kv : juce::StringArray::fromTokens (e.values, ";", ""))
            if (kv.containsChar ('='))
                p.values.push_back ({ kv.upToFirstOccurrenceOf ("=", false, false).trim(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue() });
        out.push_back (std::move (p));
    }
    return out;
}

} // namespace skweepy::star::presets
