// The built-in wavetables. All of them are generated here from harmonic recipes or waveform maths (nothing is sampled
// from anywhere); each is 64 frames (32 for the drawbar organ). Position 0 is the first frame and 1 the last.
#pragma once

#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "WtTable.h"

namespace skweepy::wt
{

namespace gen
{
    using Frame = std::vector<double>;
    constexpr double pi = 3.141592653589793, twoPi = 6.283185307179586;
    constexpr int H = 480;                                            // harmonics written into generated spectra

    struct Spectrum
    {
        std::array<double, 513> a {}, ph {};                          // amplitude and phase (of a sine) per harmonic, index 1..
        void clear() { a.fill (0.0); ph.fill (0.0); }
    };

    // sum of a_k sin (k theta + ph_k), one frame of frameSize samples
    inline Frame synth (const Spectrum& s)
    {
        std::vector<std::complex<double>> x ((size_t) frameSize, std::complex<double> (0.0, 0.0));
        for (int k = 1; k <= H; ++k)
        {
            if (! (s.a[(size_t) k] < 0.0 || s.a[(size_t) k] > 0.0)) continue;
            // a e^(j ph) / 2j. Written out by hand: amplitudes can be negative, and std::polar with a negative radius is NaN in libc++ (macOS)
            const double half = s.a[(size_t) k] * 0.5, c = std::cos (s.ph[(size_t) k]), sn = std::sin (s.ph[(size_t) k]);
            const std::complex<double> v (half * sn, -half * c);
            x[(size_t) k] = v;
            x[(size_t) (frameSize - k)] = std::conj (v);
        }
        fft (x.data(), frameSize, true);
        Frame out ((size_t) frameSize);
        for (int i = 0; i < frameSize; ++i) out[(size_t) i] = x[(size_t) i].real();
        return out;
    }

    inline double lerp (double a, double b, double t)  { return a + (b - a) * t; }

    // the four classic shapes as signed harmonic amplitudes
    inline void classic (int shape, std::array<double, 513>& a)
    {
        a.fill (0.0);
        for (int k = 1; k <= H; ++k)
        {
            const bool odd = (k & 1) != 0;
            switch (shape)
            {
                case 0:  a[(size_t) k] = k == 1 ? 1.0 : 0.0; break;                                                  // sine
                case 1:  a[(size_t) k] = odd ? ((k / 2) % 2 == 0 ? 1.0 : -1.0) / (double) (k * k) * 1.2 : 0.0; break;   // triangle
                case 2:  a[(size_t) k] = 1.0 / k; break;                                                             // saw
                default: a[(size_t) k] = odd ? 1.0 / k : 0.0; break;                                                 // square
            }
        }
    }

    struct Formant { double hz, gain, bw; };
    inline void formants (Spectrum& s, double f0, const Formant* f, int nf, double tilt, double floor)
    {
        for (int k = 1; k <= H; ++k)
        {
            const double hz = k * f0;
            double v = 0.0;
            for (int j = 0; j < nf; ++j) v += f[j].gain * std::exp (-0.5 * std::pow ((hz - f[j].hz) / f[j].bw, 2.0));
            s.a[(size_t) k] = (v + floor) / std::pow ((double) k, tilt);
        }
    }

    struct Def { const char* name; int frames; std::function<Frame (int, int)> fn; };

    inline double tOf (int f, int n)  { return n > 1 ? (double) f / (double) (n - 1) : 0.0; }

    inline const std::vector<Def>& defs()
    {
        static const std::vector<Def> d = []
        {
            std::vector<Def> v;

            v.push_back ({ "Basic Shapes", 64, [] (int f, int n)             // sine > triangle > saw > square
            {
                const double x = tOf (f, n) * 3.0; const int s0 = std::min (2, (int) x); const double t = x - s0;
                std::array<double, 513> a, b; classic (s0, a); classic (s0 + 1, b);
                Spectrum s; s.clear(); for (int k = 1; k <= H; ++k) s.a[(size_t) k] = lerp (a[(size_t) k], b[(size_t) k], t);
                return synth (s);
            } });

            v.push_back ({ "Pulse Width", 64, [] (int f, int n)              // a pulse narrowing from 50 % to 4 %
            {
                const double w = lerp (0.5, 0.04, tOf (f, n));
                Spectrum s; s.clear();
                for (int k = 1; k <= H; ++k) { s.a[(size_t) k] = 2.0 * std::sin (k * pi * w) / (k * pi); s.ph[(size_t) k] = pi * 0.5 - k * pi * w; }
                return synth (s);
            } });

            v.push_back ({ "Harmonic Sweep", 64, [] (int f, int n)           // a sine that gains harmonics one by one
            {
                const double top = 1.0 + tOf (f, n) * 63.0;
                Spectrum s; s.clear();
                for (int k = 1; k <= H; ++k) s.a[(size_t) k] = k <= top ? 1.0 / k : (k < top + 1.0 ? (top + 1.0 - k) / k : 0.0);
                return synth (s);
            } });

            v.push_back ({ "Spectral Tilt", 64, [] (int f, int n)            // a saw from dull to buzzy
            {
                const double slope = lerp (2.4, 0.15, tOf (f, n));
                Spectrum s; s.clear(); for (int k = 1; k <= H; ++k) s.a[(size_t) k] = std::pow ((double) k, -slope);
                return synth (s);
            } });

            v.push_back ({ "Vowels", 64, [] (int f, int n)                   // u o a e i, one mouth shape to the next
            {
                static const Formant vow[5][3] = { { { 300, 1.0, 70 }, { 870, 0.5, 100 }, { 2240, 0.2, 150 } },        // u
                                                   { { 500, 1.0, 80 }, { 800, 0.7, 100 }, { 2500, 0.2, 150 } },        // o
                                                   { { 730, 1.0, 90 }, { 1090, 0.8, 110 }, { 2440, 0.3, 160 } },       // a
                                                   { { 530, 1.0, 80 }, { 1840, 0.6, 130 }, { 2480, 0.3, 160 } },       // e
                                                   { { 270, 1.0, 60 }, { 2290, 0.6, 140 }, { 3010, 0.3, 180 } } };     // i
                const double x = tOf (f, n) * 4.0; const int i0 = std::min (3, (int) x); const double t = x - i0;
                Formant m[3]; for (int j = 0; j < 3; ++j) m[j] = { lerp (vow[i0][j].hz, vow[i0 + 1][j].hz, t), lerp (vow[i0][j].gain, vow[i0 + 1][j].gain, t), lerp (vow[i0][j].bw, vow[i0 + 1][j].bw, t) };
                Spectrum s; s.clear(); formants (s, 110.0, m, 3, 0.6, 0.015);
                return synth (s);
            } });

            v.push_back ({ "Choir", 64, [] (int f, int n)                    // a high voice: a e i o u, with the scatter of many singers
            {
                static const Formant vow[5][3] = { { { 800, 1.0, 110 }, { 1150, 0.6, 130 }, { 2900, 0.2, 200 } },      // a
                                                   { { 350, 1.0, 90 }, { 2000, 0.5, 150 }, { 2800, 0.2, 200 } },       // e
                                                   { { 270, 1.0, 80 }, { 2140, 0.5, 150 }, { 2950, 0.2, 200 } },       // i
                                                   { { 450, 1.0, 90 }, { 800, 0.6, 110 }, { 2830, 0.2, 200 } },        // o
                                                   { { 325, 1.0, 80 }, { 700, 0.5, 110 }, { 2700, 0.2, 200 } } };      // u
                const double x = tOf (f, n) * 4.0; const int i0 = std::min (3, (int) x); const double t = x - i0;
                Formant m[3]; for (int j = 0; j < 3; ++j) m[j] = { lerp (vow[i0][j].hz, vow[i0 + 1][j].hz, t), lerp (vow[i0][j].gain, vow[i0 + 1][j].gain, t), lerp (vow[i0][j].bw, vow[i0 + 1][j].bw, t) };
                Spectrum s; s.clear(); formants (s, 220.0, m, 3, 0.5, 0.01);
                unsigned r = 12345u; for (int k = 1; k <= H; ++k) { r = r * 1664525u + 1013904223u; s.ph[(size_t) k] = twoPi * ((r >> 8) & 0xffff) / 65536.0 * 0.6; }
                return synth (s);
            } });

            v.push_back ({ "Digital FM", 64, [] (int f, int n)               // sin (x + I sin (2x)), the index rising
            {
                const double idx = tOf (f, n) * 7.0; Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i) { const double th = twoPi * i / frameSize; x[(size_t) i] = std::sin (th + idx * std::sin (2.0 * th)); }
                return x;
            } });

            v.push_back ({ "Drawbar Organ", 32, [] (int f, int n)            // eight registrations, one into the next
            {
                static const double reg[8][8] = { { 1, 0, 0, 0, 0, 0, 0, 0 }, { 1, 0.8, 0, 0, 0, 0, 0, 0 }, { 1, 0.8, 0.6, 0.5, 0, 0, 0, 0 }, { 1, 0, 0.7, 0, 0.5, 0, 0, 0 },
                                                  { 1, 0.9, 0, 0.8, 0, 0.7, 0, 0.6 }, { 0.6, 1, 0.8, 0.9, 0.7, 0.8, 0.6, 0.6 }, { 1, 0.3, 0.9, 0.2, 0.8, 0.1, 0.7, 0.1 }, { 0.8, 0.9, 1, 1, 0.9, 0.9, 0.8, 0.8 } };
                static const int harm[8] = { 1, 2, 3, 4, 5, 6, 8, 10 };
                const double x = tOf (f, n) * 7.0; const int r0 = std::min (6, (int) x); const double t = x - r0;
                Spectrum s; s.clear(); for (int j = 0; j < 8; ++j) s.a[(size_t) harm[j]] = lerp (reg[r0][j], reg[r0 + 1][j], t);
                return synth (s);
            } });

            v.push_back ({ "Glass", 64, [] (int f, int n)                    // a bell-like set of partials that shimmer against each other
            {
                static const int partial[] = { 1, 3, 4, 6, 8, 11, 15, 19, 24, 31 };
                const double t = tOf (f, n); Spectrum s; s.clear();
                for (int j = 0; j < 10; ++j) s.a[(size_t) partial[j]] = (0.4 + 0.6 * std::cos (twoPi * t * (1 + j % 3) + j)) * std::exp (-0.08 * j);
                for (int j = 0; j < 10; ++j) s.a[(size_t) partial[j]] = std::abs (s.a[(size_t) partial[j]]) + 0.05;
                return synth (s);
            } });

            v.push_back ({ "Hard Sync", 64, [] (int f, int n)                // a saw hard-synced to a faster one, 1x up to 6x
            {
                const double r = lerp (1.0, 6.0, tOf (f, n)); Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i) { const double p = (double) i / frameSize * r; x[(size_t) i] = 2.0 * (p - std::floor (p)) - 1.0; }
                return x;
            } });

            v.push_back ({ "Wavefold", 64, [] (int f, int n)                 // a sine driven into a folder, harder and harder
            {
                const double g = lerp (1.0, 9.0, tOf (f, n)); Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i)
                {
                    double y = std::sin (twoPi * i / frameSize) * g;
                    for (int k = 0; k < 16 && std::abs (y) > 1.0; ++k) y = (y > 0 ? 2.0 : -2.0) - y;
                    x[(size_t) i] = y;
                }
                return x;
            } });

            v.push_back ({ "Stairs", 64, [] (int f, int n)                   // a saw quantised to fewer and fewer steps
            {
                const double steps = std::round (lerp (64.0, 3.0, tOf (f, n))); Frame x ((size_t) frameSize);
                for (int i = 0; i < frameSize; ++i) x[(size_t) i] = std::floor (((double) i / frameSize) * steps) / steps * 2.0 - 1.0;
                return x;
            } });

            v.push_back ({ "Odd to Even", 64, [] (int f, int n)              // a square (odd harmonics) becoming a saw (all of them)
            {
                const double e = tOf (f, n); Spectrum s; s.clear();
                for (int k = 1; k <= H; ++k) s.a[(size_t) k] = ((k & 1) ? 1.0 : e) / k;
                return synth (s);
            } });

            v.push_back ({ "Random Phase", 64, [] (int f, int n)             // the same spectrum with its phases drifting through eight random sets
            {
                static const std::vector<std::array<double, 513>> sets = []
                {
                    std::vector<std::array<double, 513>> r (8); unsigned q = 987654321u;
                    for (auto& a : r) for (int k = 1; k <= 512; ++k) { q = q * 1664525u + 1013904223u; a[(size_t) k] = twoPi * ((q >> 8) & 0xffff) / 65536.0; }
                    return r;
                }();
                const double x = tOf (f, n) * 7.0; const int i0 = std::min (6, (int) x); const double t = x - i0;
                Spectrum s; s.clear();
                for (int k = 1; k <= 160; ++k)
                {
                    const auto c = std::polar (1.0 - t, sets[(size_t) i0][(size_t) k]) + std::polar (t, sets[(size_t) i0 + 1][(size_t) k]);
                    s.a[(size_t) k] = std::abs (c) / std::pow ((double) k, 0.9); s.ph[(size_t) k] = std::arg (c);
                }
                return synth (s);
            } });

            v.push_back ({ "Bass Growl", 64, [] (int f, int n)               // low harmonics with a hump that climbs the spectrum
            {
                const double kc = lerp (2.0, 14.0, tOf (f, n)); Spectrum s; s.clear();
                for (int k = 1; k <= 96; ++k) s.a[(size_t) k] = std::pow ((double) k, -1.2) * (1.0 + 9.0 * std::exp (-0.5 * std::pow ((k - kc) / 1.6, 2.0)));
                return synth (s);
            } });

            v.push_back ({ "Resonant Sweep", 64, [] (int f, int n)           // a saw through a resonant low-pass opening up
            {
                const double kc = std::exp (lerp (std::log (1.5), std::log (70.0), tOf (f, n))); Spectrum s; s.clear();
                for (int k = 1; k <= H; ++k) s.a[(size_t) k] = (1.0 / k) / std::sqrt (1.0 + std::pow (k / kc, 4.0)) + 5.0 * std::exp (-0.5 * std::pow ((k - kc) / 0.7, 2.0)) / std::pow ((double) k, 0.3);
                return synth (s);
            } });
            return v;
        }();
        return d;
    }
}

// All the built-in tables, built once (about a second) the first time they are asked for.
class Library
{
public:
    static const Library& get()                           { static const Library lib; return lib; }
    static int count()                                    { return (int) gen::defs().size(); }
    static std::vector<std::string> names()
    {
        std::vector<std::string> n; for (const auto& d : gen::defs()) n.push_back (d.name);
        return n;
    }
    static int userIndex()                                { return count(); }      // the "User Wavetable" choice, after the built-in tables
    const Table& table (int i) const                      { return tables[(size_t) std::max (0, std::min (count() - 1, i))]; }

private:
    Library()
    {
        tables.resize (gen::defs().size());
        for (size_t i = 0; i < tables.size(); ++i)
        {
            const auto& d = gen::defs()[i];
            std::vector<std::vector<double>> frames;
            for (int f = 0; f < d.frames; ++f) frames.push_back (d.fn (f, d.frames));
            tables[i].build (d.name, frames);
        }
    }
    std::vector<Table> tables;
};

// the oscillators' table menu: every built-in table, then the wavetable the user loaded into that oscillator
inline std::vector<std::string> tableChoiceNames()        { auto n = Library::names(); n.push_back ("User Wavetable"); return n; }

} // namespace skweepy::wt
