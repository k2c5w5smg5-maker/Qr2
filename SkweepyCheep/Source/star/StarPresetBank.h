// Written by Tools/star_presets.py: do not edit by hand.
#pragma once
#include <vector>
namespace skweepy::star::presets
{
inline const std::vector<BankEntry>& bank()
{
    static const std::vector<BankEntry> b {
        { "Init Saw", "Init", "" },
    };
    return b;
}
} // namespace skweepy::star::presets
