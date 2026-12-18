// Magpipes: the level and the brightness of thirty factory presets, as the engine made them when this file was written.
// The check "30 factory presets keep their level (0.3 dB) and brightness (3 %)" plays them again and compares.
// Written by:  skweepy_magpipes_check --preset-ref Tools/MagpipesPresetRef.h      Do not edit it by hand.
// Write it again only when a preset, or the sound of the engine, is meant to change. Say so when you do.
// How a row is measured: measurePreset() in MagpipesCheckEngine.h. Note 36 at velocity 100, held for a second at 48 kHz,
// with half a second of its release. Level: the RMS of all of it, in dB. Brightness: the spectral centroid, in Hz.
#pragma once

namespace magcheck
{

struct PresetRef { int index;  const char* name;  float levelDb, centroidHz; };

inline constexpr PresetRef presetRefs[] = {
    {   5, "Dirty Organ",                 -23.868f,    119.22f },
    {  15, "Twin Saw",                    -18.859f,    235.02f },
    {  25, "Thick Air",                   -18.737f,    142.19f },
    {  35, "Click Donk",                  -23.885f,     89.67f },
    {  45, "Wobbler",                     -18.575f,    464.75f },
    {  55, "Warble",                      -20.085f,    411.50f },
    {  65, "Wah Talk",                    -18.895f,   2254.11f },
    {  75, "Squelch",                     -19.821f,    437.51f },
    {  85, "Corrode",                     -19.805f,    306.34f },
    {  95, "Operator",                    -21.142f,   1063.03f },
    { 105, "Sub Floor",                   -18.435f,    102.86f },
    { 115, "Foundation",                  -18.630f,    119.33f },
    { 125, "Square Up",                   -20.355f,    341.83f },
    { 135, "Elastic",                     -20.358f,    153.19f },
    { 145, "Putty",                       -20.604f,    250.73f },
    { 155, "Rivet",                       -19.320f,    304.49f },
    { 167, "Grizzly",                     -18.611f,    553.96f },
    { 177, "Pack",                        -18.764f,   1432.63f },
    { 185, "Uh Huh",                      -19.644f,   1766.64f },
    { 195, "Jackin Stab",                 -26.837f,    602.92f },
    { 205, "Uplift",                      -26.760f,    635.12f },
    { 215, "Bell Tower",                  -24.479f,    928.58f },
    { 225, "Pluck",                       -27.557f,    547.77f },
    { 235, "Pip",                         -27.602f,    887.16f },
    { 245, "Blade",                       -22.150f,   1175.90f },
    { 255, "Pipe",                        -20.969f,    738.53f },
    { 265, "Calling",                     -21.345f,    471.53f },
    { 275, "Haze",                        -22.891f,    500.43f },
    { 288, "Tractor Beam",                -19.489f,   4022.08f },
    { 295, "Transmission",                -22.582f,    726.56f },
};

} // namespace magcheck
