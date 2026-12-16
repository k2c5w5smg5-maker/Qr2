// Lyrebird: the rack and every effect and defect in it, checked by numbers. Framework-free.
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

#include "TestUtil.h"
#include "lyre/LyreEngine.h"

using namespace skweepy::lyre;

static void check (bool ok, const std::string& what)   { test::check (ok, what.c_str()); }

static const double SR = 48000.0;
static const double PI = 3.14159265358979;

struct Stereo { std::vector<float> l, r; };

// a plucked two-note chord with a little noise on each pluck: something every effect has work to do on
static Stereo music (int n, double sr = SR)
{
    Stereo s;  s.l.resize ((size_t) n);  s.r.resize ((size_t) n);
    uint32_t seed = 1;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        seed = seed * 1664525u + 1013904223u;
        const float nz = (float) (seed >> 9) / 4194304.0f - 1.0f;
        const double env = std::exp (-6.0 * std::fmod (t, 0.5));
        s.l[(size_t) i] = (float) (0.25 * env * (std::sin (2 * PI * 220 * t) + 0.5 * std::sin (2 * PI * 330 * t)) + 0.1 * env * nz);
        s.r[(size_t) i] = (float) (0.25 * env * (std::sin (2 * PI * 220.5 * t) + 0.5 * std::sin (2 * PI * 277 * t)) + 0.1 * env * nz);
    }
    return s;
}
static Stereo sine (int n, double hz, float level = 0.5f)
{
    Stereo s;  s.l.resize ((size_t) n);  s.r.resize ((size_t) n);
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = level * (float) std::sin (2.0 * PI * hz * i / SR);
    return s;
}

// a slot with a type in it and that type's own settings
static SlotSettings slotOf (int type)
{
    SlotSettings s;
    s.type = type;  s.on = true;  s.mix = 1.0f;
    for (int k = 0; k < numKnobs; ++k) s.knob[(size_t) k] = knobNorm (unitInfo (type).k[k], unitInfo (type).k[k].def);
    return s;
}
// sets a knob by its name, in its real units
static void setKnob (SlotSettings& s, const char* name, float value)
{
    const auto& info = unitInfo (s.type);
    for (int k = 0; k < numKnobs; ++k)
        if (info.k[k].name != nullptr && std::strcmp (info.k[k].name, name) == 0) { s.knob[(size_t) k] = knobNorm (info.k[k], value);  return; }
    std::printf ("no knob \"%s\" on %s\n", name, info.name);
    ++test::failures;
}

static Stereo run (const Stereo& in, const RackSettings& settings, int block = 256, double sr = SR,
                   const std::function<void (RackSettings&, int)>& at = {})
{
    Rack rack;
    rack.prepare (sr, block);
    RackSettings s = settings;
    Transport tr;  tr.playing = true;  tr.bpm = 120.0;
    Stereo out = in;
    const int n = (int) in.l.size();
    for (int pos = 0; pos < n; pos += block)
    {
        if (at) at (s, pos);
        tr.ppq = pos * 2.0 / sr;
        rack.process (out.l.data() + pos, out.r.data() + pos, std::min (block, n - pos), s, tr);
    }
    return out;
}
static RackSettings rackWith (const SlotSettings& a)    { RackSettings r;  r.slot[0] = a;  return r; }

static bool finite (const Stereo& s)                    { return test::allFinite (s.l) && test::allFinite (s.r); }
static float peakOf (const Stereo& s)                   { return std::max (test::peak (s.l, 0, s.l.size()), test::peak (s.r, 0, s.r.size())); }
static double energy (const Stereo& s, size_t from, size_t to)
{
    double e = 0.0;
    for (size_t i = from; i < to; ++i) e += (double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i];
    return e;
}
// how much the sound changed, in dB against the input (−inf: not at all)
static double changeDb (const Stereo& a, const Stereo& b, size_t from)
{
    double d = 0.0, e = 0.0;
    for (size_t i = from; i < a.l.size(); ++i)
    {
        d += (double) (a.l[i] - b.l[i]) * (a.l[i] - b.l[i]) + (double) (a.r[i] - b.r[i]) * (a.r[i] - b.r[i]);
        e += (double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i];
    }
    return 10.0 * std::log10 (d / (e + 1e-20) + 1e-20);
}
static float maxDiff (const Stereo& a, const Stereo& b)
{
    float d = 0.0f;
    for (size_t i = 0; i < a.l.size(); ++i) d = std::max (d, std::max (std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i])));
    return d;
}
// energy in a band, by Goertzel at one frequency (the level of that sine in the sound)
static double toneLevel (const std::vector<float>& x, size_t from, size_t to, double hz)
{
    const double w = 2.0 * PI * hz / SR, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = from; i < to; ++i) { const double s0 = x[i] + c * s1 - s2;  s2 = s1;  s1 = s0; }
    return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double) (to - from) * 2.0;
}

int main()
{
    const int N = (int) (SR * 3);
    const Stereo in = music (N);

    // ---- the catalogue ---------------------------------------------------------------------------------------------------------
    check (countEffects() >= 60, "at least 60 effects (" + std::to_string (countEffects()) + ")");
    check (countDefects() >= 30, "at least 30 defects (" + std::to_string (countDefects()) + ")");
    {
        bool idsOk = true, namesOk = true, knobsOk = true;
        for (int t = 0; t < numTypes; ++t)
        {
            const auto& info = unitInfo (t);
            if (typeFromId (info.id) != t) idsOk = false;
            for (int u = 0; u < t; ++u) if (std::strcmp (unitInfo (u).name, info.name) == 0) namesOk = false;
            for (int k = 0; k < numKnobs && t > 0; ++k)
            {
                const auto& spec = info.k[k];
                if (spec.kind == Kind::none) continue;
                const float n = knobNorm (spec, spec.def);
                if (! (n >= 0.0f && n <= 1.0f) || std::abs (knobValue (spec, n) - spec.def) > 1e-3f * std::max (1.0f, std::abs (spec.def))) knobsOk = false;
                if (spec.kind == Kind::choice && (int) std::lround (spec.def) >= choiceCount (spec)) knobsOk = false;
            }
        }
        check (idsOk, "every type has its own id, and the id finds it");
        check (namesOk, "every type has its own name");
        check (knobsOk, "every knob's default is in range and survives the 0..1 round trip");
        int nGroups = 0;  groupNames (nGroups);
        check (nGroups >= 10, "the types come in groups (" + std::to_string (nGroups) + ")");
    }

    // ---- every type, as it comes, and with its knobs moved -----------------------------------------------------------------------
    {
        int bad = 0, still = 0;
        std::string badList, stillList;
        for (int t = 1; t < numTypes; ++t)
        {
            // as it comes; every knob high; every knob low; and four random settings
            bool heard = false;
            uint32_t x = (uint32_t) t * 7919u + 1u;
            for (int pass = 0; pass < 12; ++pass)
            {
                SlotSettings s = slotOf (t);
                if (pass == 1) for (int k = 0; k < numKnobs; ++k) if (unitInfo (t).k[k].kind != Kind::choice) s.knob[(size_t) k] = 0.85f;
                if (pass == 2) for (int k = 0; k < numKnobs; ++k) s.knob[(size_t) k] = unitInfo (t).k[k].kind == Kind::choice ? 0.99f : 0.1f;
                if (pass == 11) s.knob[0] = 0.75f;
                if (pass >= 3 && pass < 11) for (auto& kv : s.knob) { x = x * 1664525u + 1013904223u;  kv = (float) (x >> 8) / 16777216.0f; }
                const auto out = run (in, rackWith (s));
                const double gain = 10.0 * std::log10 (energy (out, (size_t) SR / 5, (size_t) N) / energy (in, (size_t) SR / 5, (size_t) N) + 1e-20);
                if (! finite (out) || peakOf (out) > 6.0f || gain > 24.0)
                {
                    ++bad;  badList += std::string (" ") + unitInfo (t).name + "#" + std::to_string (pass);
                }
                if (pass > 0 && changeDb (in, out, (size_t) SR / 5) > -50.0) heard = true;
            }
            // the ones that are meant to do nothing as they come (EQ flat, gate open...) must do something with the knobs moved
            if (! heard) { ++still;  stillList += std::string (" ") + unitInfo (t).name; }
        }
        check (bad == 0, "every effect and defect stays finite and in bounds, as it comes and pushed both ways" + badList);
        check (still == 0, "every effect and defect changes the sound once its knobs are moved" + stillList);
    }
    {
        // the ones that should change the sound even as they come: everything but the few that start neutral
        const char* neutral[] = { "eq", "tilt", "limiter", "gate", "expander", "transient", "utility" };
        std::string list;
        for (int t = 1; t < numTypes; ++t)
        {
            bool skip = false;
            for (auto* id : neutral) skip = skip || std::strcmp (unitInfo (t).id, id) == 0;
            if (skip) continue;
            const auto out = run (in, rackWith (slotOf (t)));
            if (changeDb (in, out, (size_t) SR / 5) < -40.0) list += std::string (" ") + unitInfo (t).name;
        }
        check (list.empty(), "every effect and defect is heard as soon as it is chosen" + list);
    }

    // ---- bypass is exact -----------------------------------------------------------------------------------------------------------
    {
        const auto empty = run (in, RackSettings {});
        check (maxDiff (in, empty) == 0.0f, "an empty rack leaves the sound exactly as it was");
        SlotSettings off = slotOf (typeFromId ("distortion"));  off.on = false;
        check (maxDiff (in, run (in, rackWith (off))) == 0.0f, "a slot switched off leaves the sound exactly as it was");
        SlotSettings dry = slotOf (typeFromId ("distortion"));  dry.mix = 0.0f;
        check (maxDiff (in, run (in, rackWith (dry))) < 1e-6f, "a slot at 0% mix leaves the sound as it was");
        RackSettings bypass = rackWith (slotOf (typeFromId ("distortion")));  bypass.on = false;
        check (maxDiff (in, run (in, bypass)) == 0.0f, "the rack switched off leaves the sound exactly as it was");
        RackSettings mix0 = rackWith (slotOf (typeFromId ("hall")));  mix0.mix = 0.0f;
        check (maxDiff (in, run (in, mix0)) < 1e-6f, "the rack at 0% mix leaves the sound as it was");
    }

    // ---- the effects do their jobs --------------------------------------------------------------------------------------------------
    {
        Stereo two = sine (N, 100.0, 0.3f);
        const auto hi = sine (N, 8000.0, 0.3f);
        for (size_t i = 0; i < two.l.size(); ++i) { two.l[i] += hi.l[i];  two.r[i] += hi.r[i]; }
        const size_t a = (size_t) SR, b = (size_t) (2 * SR);
        SlotSettings lp = slotOf (typeFromId ("lowpass"));  setKnob (lp, "Cutoff", 800.0f);  setKnob (lp, "Resonance", 0.0f);
        const auto lpo = run (two, rackWith (lp));
        check (toneLevel (lpo.l, a, b, 8000.0) < 0.3 * 0.01 && toneLevel (lpo.l, a, b, 100.0) > 0.25, "Low Pass at 800 Hz keeps 100 Hz and takes 8 kHz down more than 40 dB");
        SlotSettings hp = slotOf (typeFromId ("highpass"));  setKnob (hp, "Cutoff", 2000.0f);  setKnob (hp, "Resonance", 0.0f);
        const auto hpo = run (two, rackWith (hp));
        check (toneLevel (hpo.l, a, b, 100.0) < 0.3 * 0.01 && toneLevel (hpo.l, a, b, 8000.0) > 0.25, "High Pass at 2 kHz keeps 8 kHz and takes 100 Hz down more than 40 dB");
        SlotSettings eq = slotOf (typeFromId ("eq"));  setKnob (eq, "Low", 12.0f);  setKnob (eq, "Low Freq", 400.0f);
        const auto eqo = run (two, rackWith (eq));
        check (std::abs (20.0 * std::log10 (toneLevel (eqo.l, a, b, 100.0) / 0.3) - 12.0) < 1.5 && std::abs (20.0 * std::log10 (toneLevel (eqo.l, a, b, 8000.0) / 0.3)) < 1.0,
               "EQ: +12 dB low shelf lifts 100 Hz by about 12 dB and leaves 8 kHz alone");

        const auto loud = sine (N, 440.0, 0.9f);
        SlotSettings lim = slotOf (typeFromId ("limiter"));  setKnob (lim, "Ceiling", -6.0f);  setKnob (lim, "Drive", 12.0f);
        const auto limo = run (loud, rackWith (lim));
        check (test::peak (limo.l, a, (size_t) N) < 0.501f * 1.02f, "Limiter: nothing over a -6 dB ceiling with 12 dB pushed into it");

        SlotSettings ug = slotOf (typeFromId ("utility"));  setKnob (ug, "Gain", -12.0f);
        const auto ugo = run (loud, rackWith (ug));
        check (std::abs (20.0 * std::log10 (test::rms (ugo.l, a, b) / test::rms (loud.l, a, b)) + 12.0) < 0.1, "Utility: -12 dB of gain is -12 dB");
        SlotSettings mono = slotOf (typeFromId ("utility"));  setKnob (mono, "Channels", 1.0f);
        const auto mo = run (in, rackWith (mono));
        float lr = 0.0f;
        for (size_t i = (size_t) SR / 10; i < mo.l.size(); ++i) lr = std::max (lr, std::abs (mo.l[i] - mo.r[i]));
        check (lr < 1e-6f, "Utility: mono makes left and right the same (once the slot has faded in)");

        // a quiet tone under a gate at -30 dB: closed
        const auto quiet = sine (N, 440.0, 0.01f);
        SlotSettings gate = slotOf (typeFromId ("gate"));  setKnob (gate, "Threshold", -30.0f);
        check (test::rms (run (quiet, rackWith (gate)).l, a, b) < 0.01f * 0.001f, "Gate: a -40 dB tone under a -30 dB threshold is shut out");
        check (test::rms (run (loud, rackWith (gate)).l, a, b) > 0.6f, "Gate: a loud tone goes through");

        // an echo where the time says
        Stereo click;  click.l.assign ((size_t) N, 0.0f);  click.r.assign ((size_t) N, 0.0f);
        click.l[1000] = click.r[1000] = 1.0f;
        SlotSettings dl = slotOf (typeFromId ("delay"));
        setKnob (dl, "Sync L", 0.0f);  setKnob (dl, "Sync R", 0.0f);  setKnob (dl, "Time L", 250.0f);  setKnob (dl, "Time R", 250.0f);  setKnob (dl, "Feedback", 0.0f);
        const auto dlo = run (click, rackWith (dl));
        size_t where = 0;  float best = 0.0f;
        for (size_t i = 2000; i < (size_t) N; ++i) if (std::abs (dlo.l[i]) > best) { best = std::abs (dlo.l[i]);  where = i; }
        check (std::abs ((double) where - (1000.0 + 0.25 * SR)) < 30 && best > 0.2f, "Stereo Delay: the echo comes 250 ms after the click (" + std::to_string ((int) where - 1000) + " samples)");
        check (std::abs (dlo.l[1000] - 1.0f) < 0.05f, "Stereo Delay keeps the dry sound at full mix");

        // a reverb rings on after the sound stops
        Stereo burst = music (N);
        for (size_t i = (size_t) SR; i < (size_t) N; ++i) burst.l[i] = burst.r[i] = 0.0f;
        const auto rv = run (burst, rackWith (slotOf (typeFromId ("hall"))));
        check (test::rms (rv.l, (size_t) (1.2 * SR), (size_t) (1.5 * SR)) > 0.003f, "Hall rings on after the sound stops");

        // an octave up: the tone's energy moves to twice the frequency
        SlotSettings ps = slotOf (typeFromId ("pitch"));  setKnob (ps, "Semitones", 12.0f);
        const auto pso = run (sine (N, 300.0, 0.4f), rackWith (ps));
        check (toneLevel (pso.l, a, b, 600.0) > 4.0 * toneLevel (pso.l, a, b, 300.0), "Pitch Shift +12 moves 300 Hz to 600 Hz");

        // drive makes harmonics
        const auto pure = sine (N, 200.0, 0.4f);
        const auto dso = run (pure, rackWith (slotOf (typeFromId ("distortion"))));
        check (toneLevel (dso.l, a, b, 600.0) > 0.03, "Distortion adds harmonics to a pure tone");
        SlotSettings cr = slotOf (typeFromId ("crush"));  setKnob (cr, "Bits", 3.0f);
        check (changeDb (pure, run (pure, rackWith (cr)), (size_t) a) > -25.0, "Bitcrusher at 3 bits is heard");

        // tremolo wobbles the level
        const auto steady = sine (N, 440.0, 0.5f);
        SlotSettings tr = slotOf (typeFromId ("tremolo"));  setKnob (tr, "Depth", 1.0f);
        const auto tro = run (steady, rackWith (tr));
        float lo = 1.0f, hiL = 0.0f;
        for (size_t blk = a; blk + 480 < b; blk += 480) { const float r = test::rms (tro.l, blk, blk + 480);  lo = std::min (lo, r);  hiL = std::max (hiL, r); }
        check (hiL > 4.0f * lo, "Tremolo at full depth wobbles the level");
    }

    // ---- the defects break things the way they say --------------------------------------------------------------------------------
    {
        const size_t a = (size_t) SR / 2;
        const auto steady = sine (N, 440.0, 0.4f);
        // a dropped call is narrow: the low end is gone
        Stereo lowTone = sine (N, 80.0, 0.4f);
        const auto dc = run (lowTone, rackWith (slotOf (typeFromId ("droppedcall"))));
        check (test::rms (dc.l, a, (size_t) N) < 0.4f * 0.707f * 0.2f, "Dropped Call takes away the low end (80 Hz down more than 14 dB)");
        // a skipping CD repeats itself: some stretch of the output matches an earlier stretch of the input it can't have come from in time
        SlotSettings cd = slotOf (typeFromId ("skippingcd"));
        const auto cdo = run (in, rackWith (cd));
        check (changeDb (in, cdo, a) > -10.0, "Skipping CD makes a big change to the sound");
        // a dying battery sags and chokes
        const auto bat = run (steady, rackWith (slotOf (typeFromId ("battery"))));
        check (finite (bat) && changeDb (steady, bat, a) > -20.0, "Dying Battery changes a steady tone");
    }

    // ---- moving between types makes no click -----------------------------------------------------------------------------------------
    {
        const auto steady = sine (N, 220.0, 0.4f);
        int worstType = 0;  float worst = 0.0f;
        for (int t = 1; t < numTypes; ++t)
        {
            // a steady tone through slot 1; at 1 s the slot changes from Utility (doing nothing) to type t, and back at 2 s
            RackSettings s = rackWith (slotOf (typeFromId ("utility")));
            const auto out = run (steady, s, 64, SR, [t] (RackSettings& r, int pos)
            {
                if (pos == (int) SR) r.slot[0] = slotOf (t);
                if (pos == (int) (2 * SR)) r.slot[0] = slotOf (typeFromId ("utility"));
            });
            // the largest jump from one sample to the next as the type changes, against the largest the effect makes on its own
            // (a distortion's steps are steep, a filter's gentle) and the tone's own
            const float own = 0.4f * (float) (2.0 * PI * 220.0 / SR);
            float jump = 0.0f, ownMax = own;
            for (size_t i = (size_t) (0.98 * SR); i < (size_t) (1.2 * SR); ++i) jump = std::max (jump, std::abs (out.l[i] - out.l[i - 1]));
            for (size_t i = (size_t) (1.4 * SR); i < (size_t) (1.98 * SR); ++i) ownMax = std::max (ownMax, std::abs (out.l[i] - out.l[i - 1]));
            if (jump / ownMax > worst) { worst = jump / ownMax;  worstType = t; }
        }
        check (worst < 4.0f, std::string ("changing a slot's type fades: no clicks (worst ") + unitInfo (worstType).name + ", " + std::to_string (worst) + "x its own largest step)");
    }

    // ---- other sample rates and odd block sizes ----------------------------------------------------------------------------------------
    {
        bool ok = true;
        std::string list;
        for (double sr : { 44100.0, 96000.0 })
        {
            const auto in2 = music ((int) sr, sr);
            for (int t = 1; t < numTypes; ++t)
            {
                const auto out = run (in2, rackWith (slotOf (t)), 512, sr);
                if (! finite (out) || peakOf (out) > 4.0f) { ok = false;  list += std::string (" ") + unitInfo (t).name; }
            }
        }
        check (ok, "every type is fine at 44.1 and 96 kHz" + list);
        RackSettings full;
        for (int k = 0; k < numSlots; ++k) full.slot[(size_t) k] = slotOf (1 + (k * 11) % (numTypes - 1));
        const auto a = run (in, full, 256), b = run (in, full, 1), c = run (in, full, 333);
        check (finite (b) && finite (c), "a full rack runs in blocks of 1 and of 333 samples");
        bool randOk = true;
        uint32_t x = 99;
        for (int trial = 0; trial < 40; ++trial)
        {
            RackSettings r;
            for (auto& sl : r.slot)
            {
                x = x * 1664525u + 1013904223u;  sl.type = (int) (x >> 8) % numTypes;  sl.on = true;  sl.mix = 1.0f;
                for (auto& kv : sl.knob) { x = x * 1664525u + 1013904223u;  kv = (float) (x >> 8) / 16777216.0f; }
            }
            const auto out = run (music ((int) SR), r);
            if (! finite (out) || peakOf (out) > 8.0f) randOk = false;
        }
        check (randOk, "40 racks of 8 random slots with random knobs: all finite, nothing runs away");
    }

    return test::finish();
}
