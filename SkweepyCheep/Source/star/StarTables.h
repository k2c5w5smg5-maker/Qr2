// Starling: its wavetables. Every table Kiwibird has, plus twelve made for house basses and stabs (all generated here from
// harmonic recipes; nothing is sampled). Position 0 is the first frame and 1 the last.
#pragma once

#include <cmath>
#include <string>
#include <vector>

#include "../wt/WtLibrary.h"

namespace skweepy::star
{

using wt::Table;
using wt::frameSize;

namespace tgen
{
    using wt::gen::Spectrum;  using wt::gen::Frame;  using wt::gen::synth;  using wt::gen::lerp;  using wt::gen::tOf;  using wt::gen::H;
    constexpr double pi = 3.141592653589793;

    inline const std::vector<wt::gen::Def>& extra()
    {
        static const std::vector<wt::gen::Def> d = []
        {
            std::vector<wt::gen::Def> v;
            v.push_back ({ "Donk", 64, [] (int f, int n)                       // the hollow knock of a phase-modulated sine: index 0 > 6
            {
                const double idx = lerp (0.0, 6.0, tOf (f, n));  Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i) { const double p = 2.0 * pi * i / frameSize; x[(size_t) i] = std::sin (p + idx * std::sin (2.0 * p)); }
                return x;
            } });
            v.push_back ({ "Organ Bass", 64, [] (int f, int n)                 // drawbars pulled one after the other: 8' > +4' > +2 2/3' > +2'
            {
                const double t = tOf (f, n) * 4.0;  Spectrum s;  s.clear();
                const int hs[] = { 1, 2, 3, 4, 6, 8 };  const double g[] = { 1.0, 0.8, 0.55, 0.5, 0.3, 0.25 };
                for (int k = 0; k < 6; ++k) s.a[(size_t) hs[k]] = g[k] * std::max (0.0, std::min (1.0, k == 0 ? 1.0 : t - (k - 1) * 0.8 + 0.2));
                return synth (s);
            } });
            v.push_back ({ "FM Growl", 64, [] (int f, int n)                   // two-operator FM at 1:1 with feedback-like ratio wobble
            {
                const double t = tOf (f, n), idx = lerp (0.5, 9.0, t);  Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i) { const double p = 2.0 * pi * i / frameSize; x[(size_t) i] = std::sin (p + idx * std::sin (p + 0.6 * idx * std::sin (3.0 * p) * 0.2)); }
                return x;
            } });
            v.push_back ({ "Rubber", 64, [] (int f, int n)                     // a triangle whose corners sharpen into a rubbery pulse
            {
                const double t = tOf (f, n);  Spectrum s;  s.clear();
                for (int k = 1; k <= 96; ++k) s.a[(size_t) k] = ((k & 1) ? 1.0 : 0.35 * t) * std::pow ((double) k, -lerp (2.0, 0.9, t)) * (1.0 + 2.5 * t * std::exp (-0.5 * std::pow ((k - 5.0) / 1.5, 2.0)));
                return synth (s);
            } });
            v.push_back ({ "Square Stack", 64, [] (int f, int n)               // a square with its octave and twelfth squares fading in
            {
                const double t = tOf (f, n);  Spectrum s;  s.clear();
                for (int k = 1; k <= H; k += 2)
                {
                    s.a[(size_t) k] += 1.0 / k;
                    if (2 * k <= H) s.a[(size_t) (2 * k)] += 0.7 * t / k;
                    if (3 * k <= H) s.a[(size_t) (3 * k)] += 0.5 * std::max (0.0, 2.0 * t - 1.0) / k;
                }
                return synth (s);
            } });
            v.push_back ({ "Hollow Pipe", 64, [] (int f, int n)                // odd harmonics with a notch that walks upward
            {
                const double kc = lerp (3.0, 21.0, tOf (f, n));  Spectrum s;  s.clear();
                for (int k = 1; k <= 160; k += 2) s.a[(size_t) k] = (1.0 / k) * (1.0 - 0.95 * std::exp (-0.5 * std::pow ((k - kc) / 2.0, 2.0)));
                return synth (s);
            } });
            v.push_back ({ "Metal Bass", 64, [] (int f, int n)                 // a low partial with clangorous clusters above it
            {
                const double t = tOf (f, n);  Spectrum s;  s.clear();  s.a[1] = 1.0;  s.a[2] = 0.4;
                const int cl[] = { 7, 11, 16, 23, 31 };
                for (int j = 0; j < 5; ++j) for (int k = cl[j] - 1; k <= cl[j] + 1; ++k) s.a[(size_t) k] = t * (0.5 - 0.07 * j) * (k == cl[j] ? 1.0 : 0.45);
                return synth (s);
            } });
            v.push_back ({ "Talk Bass", 64, [] (int f, int n)                  // a saw through a mouth: oo > oh > ah > eh
            {
                static const wt::gen::Formant vow[4][3] = { { { 320, 1.0, 70 }, { 800, 0.5, 90 }, { 2300, 0.2, 140 } }, { { 500, 1.0, 80 }, { 900, 0.6, 100 }, { 2500, 0.2, 140 } },
                                                            { { 750, 1.0, 100 }, { 1200, 0.7, 110 }, { 2600, 0.25, 150 } }, { { 550, 1.0, 80 }, { 1850, 0.6, 120 }, { 2550, 0.3, 150 } } };
                const double x = tOf (f, n) * 3.0;  const int i0 = std::min (2, (int) x);  const double t = x - i0;
                wt::gen::Formant fm[3];
                for (int j = 0; j < 3; ++j) fm[j] = { lerp (vow[i0][j].hz, vow[i0 + 1][j].hz, t), lerp (vow[i0][j].gain, vow[i0 + 1][j].gain, t), lerp (vow[i0][j].bw, vow[i0 + 1][j].bw, t) };
                Spectrum s;  s.clear();  wt::gen::formants (s, 55.0, fm, 3, 0.6, 0.02);  s.a[1] += 0.6;
                return synth (s);
            } });
            v.push_back ({ "Acid Saw", 64, [] (int f, int n)                   // a saw with a sharp resonant peak sweeping up
            {
                const double kc = std::exp (lerp (std::log (2.0), std::log (48.0), tOf (f, n)));  Spectrum s;  s.clear();
                for (int k = 1; k <= H; ++k) s.a[(size_t) k] = (1.0 / k) / (1.0 + std::pow (k / (kc * 1.3), 6.0)) + 3.0 * std::exp (-0.5 * std::pow ((k - kc) / 0.5, 2.0)) / std::sqrt ((double) k);
                return synth (s);
            } });
            v.push_back ({ "Sub Blend", 64, [] (int f, int n)                  // sine > sine with a soft second and third > rounded square
            {
                const double t = tOf (f, n);  Spectrum s;  s.clear();  s.a[1] = 1.0;  s.a[2] = 0.35 * std::sin (pi * t);  s.a[3] = 0.33 * t;  s.a[5] = 0.2 * t * t;  s.a[7] = 0.14 * t * t * t;
                return synth (s);
            } });
            v.push_back ({ "Jacking Stab", 64, [] (int f, int n)               // a minor-seventh chord folded into one cycle (root, 6:5, 3:2, 9:5 as harmonics 10 12 15 18), brightening
            {
                const double t = tOf (f, n);  Spectrum s;  s.clear();  const int ch[] = { 10, 12, 15, 18 };
                for (int j = 0; j < 4; ++j) for (int m = 1; m * ch[j] <= 360; ++m) s.a[(size_t) (m * ch[j])] += std::pow ((double) m, -lerp (2.6, 1.0, t)) * ((m & 1) ? 1.0 : 0.6);
                return synth (s);
            } });
            v.push_back ({ "Garage Bell", 64, [] (int f, int n)                // an FM bell at 1 : 3.5 folded to whole harmonics, from dull to struck
            {
                const double idx = lerp (0.3, 4.5, tOf (f, n));  Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i) { const double p = 2.0 * pi * i / frameSize; x[(size_t) i] = std::sin (2.0 * p + idx * std::sin (7.0 * p)) * 0.8 + 0.4 * std::sin (p); }
                return x;
            } });
            return v;
        }();
        return d;
    }
}

// All of Starling's built-in tables: Kiwibird's (shared, built once) followed by its own.
class Tables
{
public:
    static const Tables& get()                            { static const Tables t; return t; }
    static int count()                                    { return wt::Library::count() + (int) tgen::extra().size(); }
    static int userIndex()                                { return count(); }
    static std::vector<std::string> names()
    {
        auto n = wt::Library::names();
        for (const auto& d : tgen::extra()) n.push_back (d.name);
        return n;
    }
    static std::vector<std::string> choiceNames()         { auto n = names(); n.push_back ("User Wavetable"); return n; }
    static int indexOf (const std::string& name)          { const auto n = names(); for (size_t i = 0; i < n.size(); ++i) if (n[i] == name) return (int) i; return 0; }
    const Table& table (int i) const
    {
        const int nk = wt::Library::count();
        i = std::max (0, std::min (count() - 1, i));
        return i < nk ? wt::Library::get().table (i) : own[(size_t) (i - nk)];
    }

private:
    Tables()
    {
        (void) wt::Library::get();
        own.resize (tgen::extra().size());
        for (size_t i = 0; i < own.size(); ++i)
        {
            const auto& d = tgen::extra()[i];
            std::vector<std::vector<double>> frames;
            for (int f = 0; f < d.frames; ++f) frames.push_back (d.fn (f, d.frames));
            own[i].build (d.name, frames);
        }
    }
    std::vector<Table> own;
};

} // namespace skweepy::star
