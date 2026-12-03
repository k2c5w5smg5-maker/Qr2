// The glowing line patterns behind the beings, one per wave: flower of life (Sine), star tetrahedron
// (Triangle), Metatron's cube (Saw), nested squares and a cube (Square), a mandala made from the
// oscillator's own drawn wave (Custom), and rings of sound around the wavetable frame it plays (the tongue).
#pragma once

#include "CelestialArt.h"

namespace skweepy::ui::celestial::geometry
{

struct Source
{
    int wave = 0;
    EditorHost::WaveShape drawn {};                 // the oscillator's drawn wave (Custom)
    std::vector<float> peaks;                       // the tongue's wavetable frame, as levels 0..1
};

// Centre lines of the pattern, centred on (0, 0) and fitting a circle of radius 1. Straight segments only.
juce::Path pattern (const Source&);

} // namespace skweepy::ui::celestial::geometry
