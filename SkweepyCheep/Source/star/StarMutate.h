// Magpipes: variations of a sound, and six character moves. It works on a plain list of (parameter id, real value), so it
// knows nothing of the plug-in: the processor hands it the sound as it stands and writes back what comes out.
//
// Variations. From a seed, an amount and a diversity come four new sounds near the one you have.
// - Only a chosen set of parameters may move (see variation() below), each by at most a fixed step, and only inside a window
//   that keeps it musical. A value already outside its window may move back in, never further out.
// - Never moved: the master level, voices, glide, pitch and bend, the wind controller and breath settings, the macros, the
//   performers, the trackers, the routing, the pad and the animator. The loudness settings are not in the list at all.
// - Amount 0..1: how far each one moves (0: not at all). Diversity 0..1: how much the four differ from each other. At 0 all
//   four are the same sound; at 1 each one draws its own moves. The same seed, amount, diversity and groups always give the
//   same four sounds.
//
// Character. Six fixed moves over groups of parameters, each with an amount from -1 to +1 (0: no change). Each one moves
// the sound it is given; the processor keeps the sound they start from, so a move can always be taken back exactly.
// - Brightness: the filter's cutoff (3 octaves either way, never under 150 Hz on the way down) and each oscillator's own
//   low-pass filter (opened, and once open a touch of low cut; or closed down to 80 %).
// - Thin: a low cut on each oscillator (its own filter, high-pass side), less unison detune and fewer unison voices, and the
//   sub oscillators (a fifth or more under the loudest one) quieter. Below 0: the low cut goes, the subs get louder, and a
//   sound with no sub gets a round one an octave under its loudest oscillator.
// - Haze: noise and reverb. Up: a quiet noise comes in (or the noise there gets louder) and the reverb gets wetter; a reverb
//   is put in a free effect slot if the sound has none. Down: both go away.
// - Wobble: how far the LFOs move the wavetable position and the cutoff. Up: those matrix rows get deeper, and where the
//   cutoff or the position has none, a row comes in from the LFO that moves the other if it cycles in a second or less
//   (else from an unused LFO, made a 2.5 Hz sine). Down: those rows get shallower.
// - Bloom: a slower amp attack, a longer release, and a bigger, longer reverb. Down: all three shorter.
// - Complexity: more oscillators on (an octave up, then a fifth above that), deeper phase modulation, and deeper matrix rows.
//   Down: the oscillators other than the main one fade out, and phase modulation and the matrix rows get shallower.
#pragma once

#include "StarParameters.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace skweepy::star::mutate
{

using Values = std::vector<std::pair<juce::String, float>>;

// ---- a sound: one real value per parameter, in the order of paramDefs() ----------------------------------------------------
inline const std::map<juce::String, int>& indexMap()
{
    static const std::map<juce::String, int> m = []
    {
        std::map<juce::String, int> r;
        const auto& d = paramDefs();
        for (size_t i = 0; i < d.size(); ++i) r[d[i].id] = (int) i;
        return r;
    }();
    return m;
}
inline int indexOf (const juce::String& id)      { const auto& m = indexMap();  const auto it = m.find (id);  return it == m.end() ? -1 : it->second; }

// a value the parameter can hold: inside its range, a whole number for a switch, a menu or a count
inline float legal (int index, float x)
{
    const auto& d = paramDefs()[(size_t) index];
    if (! std::isfinite (x)) x = d.def;
    x = juce::jlimit (d.range.start, d.range.end, x);
    if (d.kind == ParamDef::toggle) return x > 0.5f ? 1.0f : 0.0f;
    if (d.kind != ParamDef::real) return (float) std::lround (x);
    return d.range.interval > 0.0f ? d.range.snapToLegalValue (x) : x;
}

struct Sound
{
    std::vector<float> v;                                   // index: paramDefs()

    Sound()                                                 { for (const auto& d : paramDefs()) v.push_back (d.def); }
    explicit Sound (const Values& list) : Sound()           { for (const auto& [id, x] : list) set (id, x); }

    int size() const                                        { return (int) v.size(); }
    float get (const juce::String& id) const                { const int i = indexOf (id);  return i < 0 ? 0.0f : v[(size_t) i]; }
    int whole (const juce::String& id) const                { return (int) std::lround (get (id)); }
    bool on (const juce::String& id) const                  { return get (id) > 0.5f; }
    void set (const juce::String& id, float x)              { const int i = indexOf (id);  if (i >= 0) v[(size_t) i] = legal (i, x); }

    Values list() const
    {
        Values out;
        const auto& d = paramDefs();
        for (size_t i = 0; i < v.size(); ++i) out.push_back ({ d[i].id, v[i] });
        return out;
    }
    // the parameters whose value differs from `from`, with this sound's values
    Values changesFrom (const Sound& from) const
    {
        Values out;
        const auto& d = paramDefs();
        for (size_t i = 0; i < v.size(); ++i)
            if (v[i] < from.v[i] || from.v[i] < v[i]) out.push_back ({ d[i].id, v[i] });
        return out;
    }
    bool operator== (const Sound& o) const                  { return v == o.v; }
    bool operator!= (const Sound& o) const                  { return ! (*this == o); }
};

// ---- what Vary never writes -------------------------------------------------------------------------------------------------
// The player's settings and what the sound is played with, not the sound's colour. Variations and the character moves leave
// these exactly as they were (the check tool reads this list).
inline bool neverMoves (const juce::String& id)
{
    static const char* exact[] = { "master", "voices", "vmode", "glide", "glidealways", "glideon", "bendrange", "pitch", "pitchfine", "wind",
                                   "breathlevel", "breathsmooth", "breathbright", "lipvib", "remote", "route", "fxroute", "feedback", "fbtap", "fbhp",
                                   "amp_level", "amp_vel", "amp_pan", "xy_x", "xy_y", "rt_mod1", "rt_mod2" };
    for (auto* e : exact) if (id == e) return true;
    for (auto* p : { "anim_", "macro", "perf", "trk", "rt_", "lufs_" }) if (id.startsWith (p)) return true;
    return false;
}
inline bool neverMoves (int index)
{
    static const std::vector<bool> mask = []
    {
        std::vector<bool> m;
        for (const auto& d : paramDefs()) m.push_back (neverMoves (d.id));
        return m;
    }();
    return index >= 0 && index < (int) mask.size() && mask[(size_t) index];
}

// ---- groups the player can leave out of the variations ------------------------------------------------------------------------
enum Group { gOsc = 1, gFilter = 2, gMod = 4, gFx = 8, allGroups = 15 };

struct Settings
{
    float amount = 0.5f;                                    // 0..1: how far each parameter moves
    float diversity = 0.5f;                                 // 0..1: how much the four differ from each other
    int groups = allGroups;                                 // Group bits: what may change
};
inline constexpr int numVariations = 4;

namespace detail
{
    inline std::uint64_t mix64 (std::uint64_t z)
    {
        z += 0x9e3779b97f4a7c15ull;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    // a number in [0, 1) from the seed, a stream (0: the one the four share; k + 1: variation k's own), a parameter and a use
    inline float draw (juce::uint32 seed, int stream, int index, int use)
    {
        const std::uint64_t s = (std::uint64_t) (juce::uint32) (stream + 1), i = (std::uint64_t) (juce::uint32) index, w = (std::uint64_t) (juce::uint32) use;
        const std::uint64_t h = mix64 (mix64 (mix64 ((std::uint64_t) seed) ^ (s * std::uint64_t { 0x51ed27 })) ^ ((i << 8) | w));
        return (float) (h >> 40) / (float) (1u << 24);
    }

    inline bool pitchLike (int d)
    {
        if (d == dPitch || d == dPm1Pitch || d == dPm2Pitch || d == dNoise1Pitch || d == dNoise2Pitch) return true;
        if ((d >= dOsc0 && d < dPm1Pitch) || (d >= dOscMore0 && d < dUniPos))
        {
            const int w = (d - (d < dPm1Pitch ? (int) dOsc0 : (int) dOscMore0)) % numOscDests;
            return w == odPitch || w == odFine;
        }
        return false;
    }
    // a matrix row the variations and Complexity may deepen or soften: in use, and not onto pitch, the level or the pan
    inline bool softRow (const Sound& s, int row)
    {
        const int src = s.whole (pid::slot (row, "src")), dst = s.whole (pid::slot (row, "dst"));
        const float amt = s.get (pid::slot (row, "amt"));
        return src > sNone && dst > dNone && std::abs (amt) > 1.0e-4f && ! pitchLike (dst) && dst != dAmp && dst != dPan;
    }
    inline bool isLfo (int type)                            { return type == mtLfo || type == mtRandom || type == mtSwitcher; }
    // the loudest oscillator that is on (the first of equals); -1: none
    inline int mainOsc (const Sound& s)
    {
        int best = -1;  float level = -1.0f;
        for (int o = 0; o < numWt; ++o)
            if (s.on (pid::osc (o, "on")) && s.get (pid::osc (o, "level")) > level) { best = o;  level = s.get (pid::osc (o, "level")); }
        return best;
    }

    // one variation's moves over one sound
    struct Mover
    {
        const Sound& base;
        Sound& out;
        juce::uint32 seed;
        int k;
        float amount, diversity;

        // which stream decides this parameter: the shared one, or (with a chance of `diversity`) this variation's own
        int stream (int i) const                            { return draw (seed, k + 1, i, 0) < diversity ? k + 1 : 0; }
        float u (int i, int use) const                      { return draw (seed, stream (i), i, use); }
        bool moves (int i) const                            { return u (i, 1) < 0.45f + 0.4f * amount; }
        float r (int i) const                               { return u (i, 2) * 2.0f - 1.0f; }

        // a step of up to `step` either way, inside [lo, hi] (widened to take in where it was)
        void lin (const juce::String& id, float step, float lo, float hi)
        {
            const int i = indexOf (id);
            if (i < 0 || ! moves (i)) return;
            const float x = base.v[(size_t) i];
            out.v[(size_t) i] = legal (i, juce::jlimit (std::min (lo, x), std::max (hi, x), x + amount * step * r (i)));
        }
        // up to `octaves` either way on a log scale, inside [lo, hi] (widened); `offset` lets a time near zero still move
        void octave (const juce::String& id, float octaves, float lo, float hi, float offset = 0.0f)
        {
            const int i = indexOf (id);
            if (i < 0 || ! moves (i)) return;
            const float x = base.v[(size_t) i];
            const float y = (std::max (x, 0.0f) + offset) * std::exp2 (amount * octaves * r (i)) - offset;
            out.v[(size_t) i] = legal (i, juce::jlimit (std::min (lo, x), std::max (hi, x), y));
        }
        // with a chance of chance x amount, one of `options`
        void choose (const juce::String& id, float chance, const std::vector<float>& options)
        {
            const int i = indexOf (id);
            if (i < 0 || options.empty() || u (i, 3) >= chance * amount) return;
            const int pick = juce::jlimit (0, (int) options.size() - 1, (int) (u (i, 4) * (float) options.size()));
            out.v[(size_t) i] = legal (i, options[(size_t) pick]);
        }
    };
}

// ---- one variation -------------------------------------------------------------------------------------------------------------
// What may move, and how far at amount 1:
// - oscillators (each one that is on): position 25 %, the mode's two controls 20 % (up to 70 %), its own filter 25 %, pan 25 %
//   (within 50 %), phase-mod depths 20 % where they are in use (up to 70 %), and about one time in seven another wavetable; the
//   oscillators other than the loudest also fine tune 8 cents (within 20) and level 15 % (25 % to full). Each noise that is on:
//   level 10 % (up to 50 %), colour 20 %. Unison detune, spread and blend when there is more than one unison voice. A phase-mod
//   oscillator in use may take another whole ratio (1/2, 1, 2, 3, 4).
// - filter (while on): cutoff 1.5 octaves (80 Hz to 18 kHz), resonance 20 % (up to 70 %), key tracking 20 %, the third control
//   10 % (up to 40 %: it is a drive for most types); each insert in use: mix 15 % (from 20 %), and the two controls of a
//   distortion, fold or crusher 15 %.
// Each of these moves in a variation with a chance of 45 % plus 40 % of the amount; the others stay as they were.
// - modulation: the amp envelope (attack 1.2 octaves up to 600 ms, decay and release 1 octave, sustain 12 % if it has one), the
//   modulators' envelopes and free-running LFO rates (1 octave), and the depth of matrix rows in use (20 %, never changing
//   sign, never rows onto pitch, level or pan).
// - effects (each one on): mix 12 % (up to 60 %); the reverb's size, damping and decay, the delay's feedback (up to 70 %) and
//   tone, and the rate, depth and feedback of the moving effects.
inline Sound variation (const Sound& base, juce::uint32 seed, int k, const Settings& s)
{
    Sound out = base;
    const float amount = juce::jlimit (0.0f, 1.0f, s.amount), diversity = juce::jlimit (0.0f, 1.0f, s.diversity);
    if (! (amount > 0.0f)) return out;
    detail::Mover m { base, out, seed, k, amount, diversity };

    if ((s.groups & gOsc) != 0)
    {
        const int main = detail::mainOsc (base);
        const int userTable = (int) paramDefs()[(size_t) indexOf (pid::osc (0, "table"))].choices.size() - 1;
        std::vector<float> tables;
        for (int t = 0; t < userTable; ++t) tables.push_back ((float) t);
        bool pmUsed[numPm] = { false, false };
        for (int o = 0; o < numWt; ++o)
        {
            if (! base.on (pid::osc (o, "on"))) continue;
            m.lin (pid::osc (o, "pos"), 0.25f, 0.0f, 1.0f);
            m.lin (pid::osc (o, "a"), 0.2f, 0.0f, 0.7f);
            m.lin (pid::osc (o, "b"), 0.2f, 0.0f, 0.7f);
            m.lin (pid::osc (o, "filter"), 0.25f, -0.6f, 0.4f);
            m.lin (pid::osc (o, "pan"), 0.25f, -0.5f, 0.5f);
            if (o != main)
            {
                m.lin (pid::osc (o, "fine"), 8.0f, -20.0f, 20.0f);
                m.lin (pid::osc (o, "level"), 0.15f, 0.25f, 1.0f);
            }
            for (int j = 0; j < numPm; ++j)
            {
                const auto id = pid::osc (o, j == 0 ? "pm1" : "pm2");
                if (base.get (id) > 1.0e-3f) { m.lin (id, 0.2f, 0.0f, 0.7f);  pmUsed[j] = true; }
            }
            if (base.whole (pid::osc (o, "table")) < userTable) m.choose (pid::osc (o, "table"), 0.15f, tables);
        }
        for (int n = 0; n < numNoise; ++n)
            if (base.on (pid::noise (n, "on")))
            {
                m.lin (pid::noise (n, "level"), 0.1f, 0.02f, 0.5f);
                m.lin (pid::noise (n, "color"), 0.2f, 0.1f, 0.9f);
            }
        if (base.whole ("unison") > 1)
        {
            m.lin ("unidetune", 0.12f, 0.03f, 0.5f);
            m.lin ("unispread", 0.2f, 0.2f, 1.0f);
            m.lin ("uniblend", 0.15f, 0.3f, 1.0f);
        }
        for (int j = 0; j < numPm; ++j)
            if (pmUsed[j]) m.choose (pid::pm (j, "ratio"), 0.2f, { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f });
    }

    if ((s.groups & gFilter) != 0)
    {
        if (base.on (pid::fil ("on")))
        {
            m.octave (pid::fil ("cutoff"), 1.5f, 80.0f, 18000.0f);
            m.lin (pid::fil ("res"), 0.2f, 0.0f, 0.7f);
            m.lin (pid::fil ("key"), 0.2f, 0.0f, 1.0f);
            m.lin (pid::fil ("third"), 0.1f, 0.0f, 0.4f);
        }
        for (int i = 0; i < numIns; ++i)
        {
            const int type = base.whole (pid::ins (i, "type"));
            if (type == itOff) continue;
            m.lin (pid::ins (i, "mix"), 0.15f, 0.2f, 1.0f);
            if (type == itDist || type == itFold || type == itCrush)
            {
                m.lin (pid::ins (i, "p1"), 0.15f, 0.2f, 0.8f);
                m.lin (pid::ins (i, "p2"), 0.15f, 0.2f, 0.8f);
            }
        }
    }

    if ((s.groups & gMod) != 0)
    {
        m.octave (pid::amp ("attack"), 1.2f, 0.0f, 600.0f, 2.0f);
        m.octave (pid::amp ("decay"), 1.0f, 30.0f, 8000.0f);
        if (base.get (pid::amp ("sustain")) > 0.05f) m.lin (pid::amp ("sustain"), 0.12f, 0.25f, 1.0f);
        m.octave (pid::amp ("release"), 1.0f, 10.0f, 4000.0f);
        for (int i = 0; i < numMod; ++i)
        {
            const int type = base.whole (pid::mod (i, "type"));
            if (type == mtEnv || type == mtExciter)
            {
                m.octave (pid::mod (i, "attack"), 1.0f, 0.0f, 2000.0f, 2.0f);
                m.octave (pid::mod (i, "decay"), 1.0f, 20.0f, 6000.0f);
                if (base.get (pid::mod (i, "sustain")) > 0.05f) m.lin (pid::mod (i, "sustain"), 0.15f, 0.0f, 1.0f);
                m.octave (pid::mod (i, "release"), 1.0f, 10.0f, 5000.0f);
            }
            else if (detail::isLfo (type) && base.whole (pid::mod (i, "sync")) == 0)
                m.octave (pid::mod (i, "rate"), 1.0f, 0.05f, 15.0f);
        }
        for (int row = 0; row < numSlots; ++row)
            if (detail::softRow (base, row))
            {
                const auto id = pid::slot (row, "amt");
                if (base.get (id) > 0.0f) m.lin (id, 0.2f, 0.02f, 1.0f);
                else                      m.lin (id, 0.2f, -1.0f, -0.02f);
            }
    }

    if ((s.groups & gFx) != 0)
        for (int f = 0; f < numFx; ++f)
        {
            const int type = base.whole (pid::fx (f, "type"));
            if (type == fxOff) continue;
            m.lin (pid::fx (f, "mix"), 0.12f, 0.0f, 0.6f);
            switch (type)
            {
                case fxReverb:  m.lin (pid::fx (f, "p1"), 0.2f, 0.1f, 0.9f);  m.lin (pid::fx (f, "p2"), 0.2f, 0.1f, 0.9f);  m.lin (pid::fx (f, "p4"), 0.2f, 0.2f, 0.85f);  break;
                case fxDelay:   m.lin (pid::fx (f, "p2"), 0.15f, 0.0f, 0.7f);  m.lin (pid::fx (f, "p3"), 0.2f, 0.1f, 0.9f);  break;
                case fxChorus:
                case fxDimension: m.lin (pid::fx (f, "p1"), 0.2f, 0.05f, 0.8f);  m.lin (pid::fx (f, "p2"), 0.2f, 0.1f, 0.9f);  break;
                case fxFlanger:
                case fxPhaser:  m.lin (pid::fx (f, "p1"), 0.2f, 0.05f, 0.8f);  m.lin (pid::fx (f, "p2"), 0.2f, 0.1f, 0.9f);  m.lin (pid::fx (f, "p3"), 0.15f, 0.0f, 0.7f);  break;
                default:        break;
            }
        }

    for (int i = 0; i < out.size(); ++i)                    // belt and braces: what is never moved stays
        if (neverMoves (i)) out.v[(size_t) i] = base.v[(size_t) i];
    return out;
}

inline std::array<Sound, numVariations> variations (const Sound& base, juce::uint32 seed, const Settings& s)
{
    std::array<Sound, numVariations> v;
    for (int k = 0; k < numVariations; ++k) v[(size_t) k] = variation (base, seed, k, s);
    return v;
}

// ---- the six character moves ------------------------------------------------------------------------------------------------
enum Character { chBrightness = 0, chThin, chHaze, chWobble, chBloom, chComplexity, numCharacters };
inline const char* characterName (int c)
{
    static const char* n[numCharacters] = { "Brightness", "Thin", "Haze", "Wobble", "Bloom", "Complexity" };
    return n[c < 0 || c >= numCharacters ? 0 : c];
}
// the order they are laid over each other (an oscillator Complexity adds is then thinned and brightened like the others)
inline constexpr int characterOrder[numCharacters] = { chComplexity, chThin, chBrightness, chHaze, chBloom, chWobble };

namespace detail
{
    // towards `target` while a > 0 (past it: half as fast again), towards zero while a < 0
    inline float grow (float x, float target, float a)
    {
        if (a >= 0.0f) return x < target ? x + a * (target - x) : x * (1.0f + 0.5f * a);
        return x * (1.0f + 0.9f * a);
    }
    // towards `target` while a > 0 (never past it), towards zero while a < 0
    inline float towards (float x, float target, float a)   { return a >= 0.0f ? (x < target ? x + a * (target - x) : x) : x * (1.0f + a); }
    inline int firstFx (const Sound& s, int type)          { for (int f = 0; f < numFx; ++f) if (s.whole (pid::fx (f, "type")) == type) return f;  return -1; }
    // the reverb, or (with `add`) a new one in the last free slot (`added` says so); -1: none
    inline int reverb (Sound& s, bool add, float mix, bool& added)
    {
        added = false;
        const int f = firstFx (s, fxReverb);
        if (f >= 0 || ! add) return f;
        for (int g = numFx; --g >= 0;)
            if (s.whole (pid::fx (g, "type")) == fxOff)
            {
                s.set (pid::fx (g, "type"), (float) fxReverb);  s.set (pid::fx (g, "mode"), 1.0f);                 // Hall
                s.set (pid::fx (g, "p1"), 0.55f);  s.set (pid::fx (g, "p2"), 0.5f);  s.set (pid::fx (g, "p3"), 0.1f);
                s.set (pid::fx (g, "p4"), 0.55f);  s.set (pid::fx (g, "p5"), 0.0f);  s.set (pid::fx (g, "mix"), mix);
                s.set (pid::fx (g, "send"), 1.0f);                                                                 // all of the sound goes in
                added = true;
                return g;
            }
        return -1;
    }
    inline int freeRow (const Sound& s, int after = -1)
    {
        for (int r = after + 1; r < numSlots; ++r) if (s.whole (pid::slot (r, "src")) == sNone) return r;
        return -1;
    }
    inline void scaleRow (Sound& s, int row, float by)       { const auto id = pid::slot (row, "amt");  s.set (id, juce::jlimit (-1.0f, 1.0f, s.get (id) * by)); }

    inline void brightness (Sound& s, float a)
    {
        if (s.on (pid::fil ("on")))
        {
            const float c = s.get (pid::fil ("cutoff"));
            s.set (pid::fil ("cutoff"), a > 0.0f ? std::max (c, std::min (20000.0f, c * std::exp2 (3.0f * a))) : std::min (c, std::max (150.0f, c * std::exp2 (3.0f * a))));
        }
        for (int o = 0; o < numWt; ++o)
        {
            if (! s.on (pid::osc (o, "on"))) continue;
            const auto id = pid::osc (o, "filter");
            const float f = s.get (id);
            // up: open the low-pass, and once it is open a touch of low cut; down: close it (to -80 %)
            s.set (id, a > 0.0f ? std::min (f + a, std::max (f, 0.25f * a)) : std::max (std::min (f, -0.8f), f + 0.8f * a));
        }
    }
    inline void thin (Sound& s, float a)
    {
        const int main = mainOsc (s);
        if (main < 0) return;
        const auto pitchOf = [&s] (int o) { return 12 * s.whole (pid::osc (o, "oct")) + s.whole (pid::osc (o, "semi")); };
        bool anySub = false;
        for (int o = 0; o < numWt; ++o)
        {
            if (! s.on (pid::osc (o, "on"))) continue;
            const auto f = pid::osc (o, "filter");
            const float x = s.get (f);
            s.set (f, a > 0.0f ? std::max (x, std::min (0.45f, x + 0.45f * a)) : (x > 0.0f ? std::max (0.0f, x + 0.45f * a) : x));
            if (pitchOf (o) <= pitchOf (main) - 7)                                    // a sub: a fifth or more under the main one
            {
                anySub = true;
                const auto l = pid::osc (o, "level");
                s.set (l, a > 0.0f ? s.get (l) * (1.0f - 0.65f * a) : std::min (1.0f, s.get (l) * (1.0f - 0.6f * a)));
            }
        }
        if (a < 0.0f && ! anySub)                               // none: a round sub an octave under the main one, one voice in the middle
            for (int o = 0; o < numWt; ++o)
            {
                if (s.on (pid::osc (o, "on"))) continue;
                for (const char* w : { "table", "pos", "mode", "a", "b", "key", "interp" }) s.set (pid::osc (o, w), s.get (pid::osc (main, w)));
                s.set (pid::osc (o, "on"), 1.0f);
                s.set (pid::osc (o, "oct"), (float) (s.whole (pid::osc (main, "oct")) - 1));
                s.set (pid::osc (o, "semi"), (float) s.whole (pid::osc (main, "semi")));
                s.set (pid::osc (o, "filter"), -0.9f);          // its own low-pass close to the note: nearly a sine
                s.set (pid::osc (o, "level"), -0.6f * a);
                for (const char* w : { "fine", "pan", "pm1", "pm2", "aux", "phase", "free", "uni", "rev", "inv", "strong" }) s.set (pid::osc (o, w), 0.0f);
                break;
            }
        const int u = s.whole ("unison");
        if (u > 1)
        {
            const float d = s.get ("unidetune");
            if (a > 0.0f) { s.set ("unison", (float) std::max (1, (int) std::lround ((float) u - (float) (u - 1) * a)));  s.set ("unidetune", d * (1.0f - 0.7f * a)); }
        }
    }
    inline void haze (Sound& s, float a)
    {
        int noise = -1;
        for (int n = 0; n < numNoise && noise < 0; ++n) if (s.on (pid::noise (n, "on"))) noise = n;
        if (noise >= 0)
        {
            const auto l = pid::noise (noise, "level");
            const float x = s.get (l);
            s.set (l, a > 0.0f ? (x < 0.5f ? x + a * (0.5f - x) * 0.6f : x) : x * (1.0f + a));
        }
        else if (a > 0.0f)                                      // a quiet hiss, in from nothing
        {
            s.set (pid::noise (0, "on"), 1.0f);  s.set (pid::noise (0, "type"), (float) ntHiss);  s.set (pid::noise (0, "color"), 0.5f);
            s.set (pid::noise (0, "key"), 0.0f);  s.set (pid::noise (0, "pitch"), 0.0f);  s.set (pid::noise (0, "track"), 0.0f);
            s.set (pid::noise (0, "level"), 0.15f * a);
        }
        bool added = false;
        const int f = reverb (s, a > 0.0f, 0.35f * a, added);
        if (f >= 0 && ! added)
        {
            const auto m = pid::fx (f, "mix");
            const float x = s.get (m);
            s.set (m, a > 0.0f ? (x < 0.6f ? x + a * (0.6f - x) * 0.7f : x + a * 0.1f * (1.0f - x)) : x * (1.0f + 0.85f * a));
        }
    }
    inline void wobble (Sound& s, float a)
    {
        // the two things it moves: 0 the cutoff, 1 a wavetable position
        const auto kindOf = [] (int d)
        {
            if (d == dCutoff) return 0;
            for (int o = 0; o < numWt; ++o) if (d == oscDest (o, odPos)) return 1;
            return -1;
        };
        const auto lfoRow = [&s] (int row)
        {
            const int src = s.whole (pid::slot (row, "src"));
            return src >= sMod1 && src < sMod1 + numMod && isLfo (s.whole (pid::mod (src - sMod1, "type"))) && std::abs (s.get (pid::slot (row, "amt"))) >= 1.0e-4f;
        };
        // how long one cycle of modulator i lasts, in seconds (a synced one at 120 BPM)
        const auto cycle = [&s] (int i)
        {
            const int sync = s.whole (pid::mod (i, "sync"));
            return sync > 0 ? (float) wt::lfoSyncBeats (sync) * 0.5f : 1.0f / std::max (0.01f, s.get (pid::mod (i, "rate")));
        };
        bool has[2] = { false, false };
        int lfo = -1;                                           // an LFO already moving one of them, if it is quick enough to wobble
        for (int row = 0; row < numSlots; ++row)
        {
            const int kind = kindOf (s.whole (pid::slot (row, "dst")));
            if (kind < 0 || ! lfoRow (row)) continue;
            has[kind] = true;
            const int src = s.whole (pid::slot (row, "src")) - sMod1;
            if (lfo < 0 && cycle (src) <= 1.0f) lfo = src;
            scaleRow (s, row, a > 0.0f ? 1.0f + 1.5f * a : 1.0f + a);
        }
        const int main = mainOsc (s);
        const bool want[2] = { ! has[0] && s.on (pid::fil ("on")), ! has[1] && main >= 0 };
        if (! (a > 0.0f) || ! (want[0] || want[1])) return;
        if (lfo < 0)                                            // else an LFO the sound does not use (made a 2.5 Hz sine), else the first LFO
        {
            int firstLfo = -1;
            for (int i = 0; i < numMod && lfo < 0; ++i)
            {
                if (! isLfo (s.whole (pid::mod (i, "type")))) continue;
                if (firstLfo < 0) firstLfo = i;
                bool used = false;
                for (int row = 0; row < numSlots && ! used; ++row) used = s.whole (pid::slot (row, "src")) == sMod1 + i || s.whole (pid::slot (row, "via")) == sMod1 + i;
                if (! used) lfo = i;
            }
            if (lfo >= 0)
            {
                s.set (pid::mod (lfo, "type"), (float) mtLfo);  s.set (pid::mod (lfo, "shape"), 0.0f);  s.set (pid::mod (lfo, "sync"), 0.0f);
                s.set (pid::mod (lfo, "rate"), 2.5f);  s.set (pid::mod (lfo, "level"), 1.0f);  s.set (pid::mod (lfo, "bipolar"), 1.0f);
            }
            else lfo = firstLfo;
        }
        if (lfo < 0) return;
        int row = -1;
        const auto add = [&s, &row, lfo] (int dst, float amt)
        {
            row = freeRow (s, row);
            if (row < 0) return;
            s.set (pid::slot (row, "src"), (float) (sMod1 + lfo));  s.set (pid::slot (row, "dst"), (float) dst);
            s.set (pid::slot (row, "via"), (float) sNone);  s.set (pid::slot (row, "amt"), amt);
        };
        if (want[0]) add (dCutoff, 0.15f * a);
        if (want[1]) add (oscDest (main, odPos), 0.2f * a);
    }
    inline void bloom (Sound& s, float a)
    {
        s.set (pid::amp ("attack"), grow (s.get (pid::amp ("attack")), 700.0f, a));
        s.set (pid::amp ("release"), grow (s.get (pid::amp ("release")), 2500.0f, a));
        bool added = false;
        const int f = reverb (s, a > 0.0f, 0.25f * a, added);
        if (f >= 0)
            for (const char* w : { "p1", "p4" })
            {
                const auto id = pid::fx (f, w);
                const float x = s.get (id);
                s.set (id, a > 0.0f ? x + a * std::max (0.0f, 0.9f - x) : x * (1.0f + 0.7f * a));
            }
    }
    inline void complexity (Sound& s, float a)
    {
        const int main = mainOsc (s);
        if (main < 0) return;
        bool wasOn[numWt];
        for (int o = 0; o < numWt; ++o) wasOn[o] = s.on (pid::osc (o, "on"));
        if (a > 0.0f)
        {
            int extra = 0;                                  // up to two more: an octave up, then a fifth above that
            for (int o = 0; o < numWt && extra < 2; ++o)
            {
                if (wasOn[o]) continue;
                const float level = 0.45f * juce::jlimit (0.0f, 1.0f, 2.0f * a - (float) extra);
                if (level <= 0.0f) break;
                for (const char* w : { "table", "mode", "a", "b", "key", "uni", "interp", "strong", "rev", "inv", "filter" })
                    s.set (pid::osc (o, w), s.get (pid::osc (main, w)));
                s.set (pid::osc (o, "on"), 1.0f);
                s.set (pid::osc (o, "pos"), std::fmod (s.get (pid::osc (main, "pos")) + 0.15f * (float) (extra + 1), 1.0f));
                s.set (pid::osc (o, "oct"), (float) (s.whole (pid::osc (main, "oct")) + 1));
                s.set (pid::osc (o, "semi"), (float) (s.whole (pid::osc (main, "semi")) + (extra == 0 ? 0 : 7)));
                s.set (pid::osc (o, "fine"), extra == 0 ? 6.0f : -6.0f);
                s.set (pid::osc (o, "pan"), extra == 0 ? 0.3f : -0.3f);
                s.set (pid::osc (o, "level"), level);
                for (const char* w : { "pm1", "pm2", "aux", "phase" }) s.set (pid::osc (o, w), 0.0f);
                s.set (pid::osc (o, "free"), 0.0f);
                ++extra;
            }
            for (int o = 0; o < numWt; ++o)
                if (wasOn[o])
                {
                    const auto p1 = pid::osc (o, "pm1"), p2 = pid::osc (o, "pm2");
                    s.set (p1, towards (s.get (p1), o == main ? 0.4f : 0.2f, a));
                    if (s.get (p2) > 1.0e-3f) s.set (p2, towards (s.get (p2), 0.3f, a));
                }
        }
        else
        {
            for (int o = 0; o < numWt; ++o)
            {
                if (! wasOn[o]) continue;
                if (o != main) s.set (pid::osc (o, "level"), s.get (pid::osc (o, "level")) * (1.0f + a));
                for (const char* w : { "pm1", "pm2" }) s.set (pid::osc (o, w), s.get (pid::osc (o, w)) * (1.0f + a));
            }
        }
        for (int row = 0; row < numSlots; ++row)
            if (softRow (s, row)) scaleRow (s, row, 1.0f + 0.6f * a);
    }
}

// one character move of `amount` (-1..+1) over a sound
inline void applyCharacter (Sound& s, int which, float amount)
{
    const float a = juce::jlimit (-1.0f, 1.0f, amount);
    if (std::abs (a) < 1.0e-6f) return;
    switch (which)
    {
        case chBrightness:  detail::brightness (s, a);  break;
        case chThin:        detail::thin (s, a);  break;
        case chHaze:        detail::haze (s, a);  break;
        case chWobble:      detail::wobble (s, a);  break;
        case chBloom:       detail::bloom (s, a);  break;
        case chComplexity:  detail::complexity (s, a);  break;
        default:            break;
    }
}
// all six over a sound, in characterOrder
inline Sound withCharacter (const Sound& base, const std::array<float, numCharacters>& amounts)
{
    Sound s = base;
    for (int c : characterOrder) applyCharacter (s, c, amounts[(size_t) c]);
    return s;
}

} // namespace skweepy::star::mutate
