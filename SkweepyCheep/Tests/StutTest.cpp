// Woodpecker: the engine, checked by numbers. Framework-free.
#include <cstdio>
#include <functional>
#include <set>
#include <string>

#include "TestUtil.h"
#include "stut/StutEngine.h"

using namespace skweepy::stut;

static void check (bool ok, const std::string& what)   { test::check (ok, what.c_str()); }

static const double SR = 48000.0, BPM = 120.0;
static const int BEAT = 24000, BAR = 96000, S16 = 6000;

struct Stereo { std::vector<float> l, r; };

static Stereo noise (int n, float level = 0.3f, uint32_t seed = 12345)
{
    Stereo s;  s.l.resize ((size_t) n);  s.r.resize ((size_t) n);
    uint32_t x = seed;
    auto next = [&x] { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) (x >> 8) / 8388608.0f - 1.0f; };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = next() * level;  s.r[(size_t) i] = next() * level; }
    return s;
}
static Stereo sine (int n, double hz, float level = 0.5f)
{
    Stereo s;  s.l.resize ((size_t) n);  s.r.resize ((size_t) n);
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = level * (float) std::sin (2.0 * 3.14159265358979 * hz * i / SR);
    return s;
}

// plays the input through the engine in blocks of 64, the host running from ppq0; `at` is called before each block
static Stereo run (const Stereo& in, Params p, double ppq0 = 0.0, bool playing = true,
                   const std::function<void (StutEngine&, Params&, int)>& at = {}, StutEngine* keep = nullptr)
{
    StutEngine local;
    StutEngine& e = keep != nullptr ? *keep : local;
    e.setParams (p);
    e.prepare (SR);
    Stereo out = in;
    const int n = (int) in.l.size(), block = 64;
    for (int pos = 0; pos < n; pos += block)
    {
        if (at) at (e, p, pos);
        e.setParams (p);
        e.setTransport (BPM, playing, ppq0 + (double) pos / BEAT);
        e.process (out.l.data() + pos, out.r.data() + pos, std::min (block, n - pos));
    }
    return out;
}
static float maxDiff (const std::vector<float>& a, int aFrom, const std::vector<float>& b, int bFrom, int count, int bStep = 1)
{
    float d = 0.0f;
    for (int i = 0; i < count; ++i) d = std::max (d, std::abs (a[(size_t) (aFrom + i)] - b[(size_t) (bFrom + bStep * i)]));
    return d;
}
static float maxStep (const std::vector<float>& a, int from, int to)
{
    float d = 0.0f;
    for (int i = from + 1; i < to; ++i) d = std::max (d, std::abs (a[(size_t) i] - a[(size_t) (i - 1)]));
    return d;
}
static Params base()
{
    Params p;  p.stutterDiv = 4;  p.refreshDiv = 2;        // 1/16 repeats, a new piece every 1/4
    return p;
}

int main()
{
    const auto nz = noise (BAR * 2);

    // ---- nothing in the way ----
    {
        Params p = base();  p.on = false;
        check (maxDiff (run (nz, p).l, 0, nz.l, 0, BAR * 2) == 0.0f, "switched off: the sound passes untouched");
        p = base();  p.depth = 0.0f;
        check (maxDiff (run (nz, p).l, 0, nz.l, 0, BAR * 2) < 1.0e-6f, "depth at zero: the sound passes untouched");
        p = base();  p.stutterDiv = 12;  p.refreshDiv = 4;
        check (maxDiff (run (nz, p).l, 0, nz.l, 0, BAR * 2) < 1.0e-6f, "a repeat as long as the refresh: nothing repeats");
        p = base();  p.mix = 0.0f;
        check (maxDiff (run (nz, p).r, 0, nz.r, 0, BAR * 2) < 1.0e-6f, "mix at zero: the sound passes untouched");
    }

    // ---- the repeats ----
    {
        const auto out = run (nz, base());
        bool first = true, repeats = true;
        for (int c = 0; c < 8; ++c)
        {
            const int start = c * BEAT;
            first = first && maxDiff (out.l, start + 200, nz.l, start + 200, S16 - 400) < 1.0e-5f;
            for (int k = 1; k < 4; ++k) repeats = repeats && maxDiff (out.l, start + k * S16 + 200, nz.l, start + 200, S16 - 400) < 1.0e-5f
                                                           && maxDiff (out.r, start + k * S16 + 200, nz.r, start + 200, S16 - 400) < 1.0e-5f;
        }
        check (first, "the first pass of every refresh is the sound itself");
        check (repeats, "then the grabbed 1/16 plays again and again, exactly (both channels)");
        check (maxDiff (out.l, BEAT + S16 + 200, nz.l, 200, S16 - 400) > 0.05f, "every refresh grabs a new piece");
    }
    {
        Params p = base();  p.depth = 0.5f;
        const auto out = run (nz, p);
        float d = 0.0f;
        for (int i = 200; i < S16 - 200; ++i) d = std::max (d, std::abs (out.l[(size_t) (S16 + i)] - 0.5f * (nz.l[(size_t) (S16 + i)] + nz.l[(size_t) i])));
        check (d < 1.0e-5f, "depth at half: half the repeat, half the sound coming in");
    }
    {
        const auto out = run (nz, base(), 0.0, true, [] (StutEngine&, Params& p, int pos) { p.freeze = pos >= BEAT + 3000; });
        bool held = true;
        for (int c = 2; c < 6; ++c)
            for (int k = 0; k < 4; ++k) held = held && maxDiff (out.l, c * BEAT + k * S16 + 200, nz.l, BEAT + 200, S16 - 400) < 1.0e-5f;
        check (held, "freeze: the piece that was grabbed keeps playing, refresh after refresh");
    }
    {
        const auto sn = sine (BAR * 2, 110.0);
        const auto out = run (sn, base());
        check (maxStep (out.l, 0, BAR * 2) < 0.04f, "no clicks where a repeat starts (a low sine stays smooth: step " + std::to_string (maxStep (out.l, 0, BAR * 2)) + ")");
        Params p = base();
        const auto sw = run (sn, p, 0.0, true, [] (StutEngine&, Params& q, int pos) { q.on = (pos / 9000) % 2 == 0; });
        check (maxStep (sw.l, 0, BAR * 2) < 0.04f, "no clicks when it is switched on and off");
    }
    {
        const auto out = run (nz, base(), 0.5);                         // the host starts half a beat into a refresh
        check (maxDiff (out.l, BEAT / 2 + S16 + 200, nz.l, BEAT / 2 + 200, S16 - 400) < 1.0e-5f
               && maxDiff (out.l, BEAT / 2 + BEAT + 2 * S16 + 200, nz.l, BEAT / 2 + BEAT + 200, S16 - 400) < 1.0e-5f, "started in the middle of a refresh: it joins the host's grid");
        const auto freeRun = run (nz, base(), 0.0, false);
        check (maxDiff (freeRun.l, 2 * S16 + 200, nz.l, 200, S16 - 400) < 1.0e-5f, "host stopped: it runs by itself at the tempo");
    }
    {
        Params p = base();  p.stutterSync = false;  p.stutterMs = 50.0f;  p.refreshSync = false;  p.refreshMs = 400.0f;
        const auto out = run (nz, p);
        check (maxDiff (out.l, 2400 * 3 + 100, nz.l, 100, 2200) < 1.0e-5f && maxDiff (out.l, 19200 + 2400 + 100, nz.l, 19200 + 100, 2200) < 1.0e-5f, "lengths in milliseconds: 50 ms repeats, a new piece every 400 ms");
    }

    // ---- the moves ----
    {
        Params p = base();  p.stutterDiv = 7;  p.refreshDiv = 4;  p.roll = 1.0f;
        StutEngine e;
        double len[4] = { 0, 0, 0, 0 };
        run (nz, p, 0.0, true, [&len] (StutEngine& eng, Params&, int pos)
        {
            for (int q = 0; q < 4; ++q) if (pos == (int) (BAR * (0.125 + 0.25 * q)) / 64 * 64) len[q] = eng.repeatLengthNow();
        }, &e);
        check (std::abs (len[0] - 12000) < 2 && std::abs (len[1] - 6000) < 2 && std::abs (len[2] - 3000) < 2 && std::abs (len[3] - 1500) < 2,
               "roll: the repeats halve every quarter of the refresh (1/8, 1/16, 1/32, 1/64)");
        p.roll = -1.0f;  p.stutterDiv = 2;
        run (nz, p, 0.0, true, [&len] (StutEngine& eng, Params&, int pos)
        {
            for (int q = 0; q < 4; ++q) if (pos == (int) (BAR * (0.125 + 0.25 * q)) / 64 * 64) len[q] = eng.repeatLengthNow();
        }, &e);
        check (std::abs (len[0] - 3000) < 2 && std::abs (len[3] - 24000) < 2, "roll the other way: they double");
        p = base();  p.swing = 1.0f;
        double a = 0, b = 0;
        run (nz, p, 0.0, true, [&] (StutEngine& eng, Params&, int pos) { if (pos == 3008) a = eng.repeatLengthNow(); if (pos == 9984) b = eng.repeatLengthNow(); }, &e);
        check (std::abs (a - 8000) < 2 && std::abs (b - 4000) < 2, "swing at full: long, short (a triplet feel)");
    }
    {
        Params p = base();  p.refreshDiv = 4;  p.pitch = 12.0f;
        const auto out = run (sine (BAR * 2, 200.0), p);
        const int from = BAR * 15 / 16 + 600;
        const float up = test::magnitudeAt (out.l, (size_t) from, 4800, 200.0 * std::pow (2.0, 15.0 / 16.0), SR), plain = test::magnitudeAt (out.l, (size_t) from, 4800, 200.0, SR);
        check (up > 0.3f && plain < 0.05f, "pitch +12: the last repeat of the refresh plays almost an octave up");
        const float early = test::magnitudeAt (out.l, (size_t) (S16 + 600), 4800, 200.0 * std::pow (2.0, 1.0 / 16.0), SR);
        check (early > 0.3f, "and the first repeat only a little (it climbs repeat by repeat)");
    }
    {
        Params p = base();  p.reverse = 1.0f;
        const auto out = run (nz, p);
        check (maxDiff (out.l, S16 + 200, nz.l, S16 - 201, S16 - 400, -1) < 1.0e-5f && maxDiff (out.l, BEAT + 3 * S16 + 200, nz.l, BEAT + S16 - 201, S16 - 400, -1) < 1.0e-5f,
               "reverse: the repeats play the grabbed piece backwards");
        p.reverse = 0.5f;
        const auto half = run (noise (BAR * 8), p);
        const auto src = noise (BAR * 8);
        int fwd = 0, back = 0;
        for (int c = 0; c < 32; ++c)
            for (int k = 1; k < 4; ++k)
            {
                if (maxDiff (half.l, c * BEAT + k * S16 + 200, src.l, c * BEAT + 200, S16 - 400) < 1.0e-5f) ++fwd;
                else if (maxDiff (half.l, c * BEAT + k * S16 + 200, src.l, c * BEAT + S16 - 201, S16 - 400, -1) < 1.0e-5f) ++back;
            }
        check (fwd + back == 96 && fwd > 24 && back > 24, "reverse at half: about half of them (" + std::to_string (back) + " of 96)");
    }
    {
        Params p = base();  p.depth = 0.0f;  p.refreshDiv = 4;  p.stop = 0.5f;
        const auto out = run (sine (BAR * 2, 440.0), p);
        const float before = test::rms (out.l, BAR / 4, BAR / 2), end = test::rms (out.l, (size_t) (BAR * 0.995), BAR - 50);
        const float half = test::magnitudeAt (out.l, (size_t) (BAR * 0.75) - 700, 1400, 220.0, SR), full = test::magnitudeAt (out.l, (size_t) (BAR * 0.75) - 700, 1400, 440.0, SR);
        check (before > 0.3f && end < 0.03f, "tape stop: the last part of the refresh dies away to nothing");
        check (half > 0.25f && full < 0.1f, "and slows on the way: half-way through the stop it plays an octave down");
        check (maxDiff (out.l, BAR + 2000, sine (BAR * 2, 440.0).l, BAR + 2000, BAR / 4) < 1.0e-4f && maxStep (out.l, 0, BAR * 2) < 0.06f, "the next refresh starts clean and at full speed again");
    }

    // ---- the keys ----
    {
        Params p = base();  p.trigger = 1;
        const auto out = run (nz, p, 0.0, true, [] (StutEngine& e, Params&, int pos) { if (pos == 9984) e.noteOn (60); if (pos == 60032) e.noteOff (60); });
        check (maxDiff (out.l, 0, nz.l, 0, 9984) < 1.0e-6f, "hold a key: nothing happens until a key is pressed");
        check (maxDiff (out.l, 9984 + S16 + 400, nz.l, 9984 + 400, S16 - 800) < 1.0e-5f, "the stutter starts on the key press, not on the grid");
        check (maxDiff (out.l, 60032 + 400, nz.l, 60032 + 400, 20000) < 1.0e-6f, "and stops when the key is let go");
        p.trigger = 2;
        StutEngine e;
        double len = 0;
        run (nz, p, 0.0, true, [&len] (StutEngine& eng, Params&, int pos) { if (pos == 960) eng.noteOn (62); if (pos == 4992) len = eng.repeatLengthNow(); if (pos == 48000) { eng.noteOff (62); eng.noteOn (67); } if (pos == 50048) len += eng.repeatLengthNow(); }, &e);
        check (std::abs (len - (24000 + 8000)) < 3, "keys: D plays 1/4 repeats, G plays 1/8 triplets");
    }

    // ---- the 24 effects ----
    {
        Stereo mixed = noise (BAR * 2, 0.15f);
        const auto tone = sine (BAR * 2, 200.0, 0.3f);
        for (size_t i = 0; i < mixed.l.size(); ++i) { mixed.l[i] += tone.l[i];  mixed.r[i] += tone.r[i]; }
        const float inRms = test::rms (mixed.l, 0, mixed.l.size());
        bool finite = true, bounded = true, changes = true, comesBack = true;
        std::string bad;
        for (int m = 0; m < numModules; ++m)
        {
            Params p = base();  p.depth = 0.0f;  p.modOn[(size_t) m] = true;  p.amt[(size_t) m] = 0.7f;
            const auto out = run (mixed, p, 0.0, true, [m] (StutEngine&, Params& q, int pos) { q.modOn[(size_t) m] = pos < BAR; });
            const bool f = test::allFinite (out.l) && test::allFinite (out.r);
            const bool b = test::peak (out.l, 0, out.l.size()) < 3.0f && test::rms (out.l, 0, BAR) < inRms * 3.0f;
            float diff = 0.0f;
            for (int i = BEAT; i < BAR; ++i) diff += std::abs (out.l[(size_t) i] - mixed.l[(size_t) i]) + std::abs (out.r[(size_t) i] - mixed.r[(size_t) i]);
            const bool c = diff / (float) (BAR - BEAT) > 0.002f;
            const bool tail = m == modDelay || m == modReverb || m == modVinyl || m == modTape;      // these ring on or make their own noise
            const bool back = tail || maxDiff (out.l, BAR + BEAT, mixed.l, BAR + BEAT, BAR - BEAT) < 2.0e-3f;
            if (! (f && b && c && back)) bad += std::string (" ") + moduleInfo (m).name + (f ? "" : ":nan") + (b ? "" : ":loud") + (c ? "" : ":same") + (back ? "" : ":stuck");
            finite = finite && f;  bounded = bounded && b;  changes = changes && c;  comesBack = comesBack && back;
        }
        check (finite && bounded, "every effect: finite and not wildly louder" + bad);
        check (changes, "every effect changes the sound when it is on");
        check (comesBack, "and leaves it alone again once it is off");
    }
    auto withModule = [] (int m, float amount, float second = -1.0f)
    {
        Params p = base();  p.depth = 0.0f;  p.modOn[(size_t) m] = true;  p.amt[(size_t) m] = amount;  if (second >= 0.0f) p.tone[(size_t) m] = second;
        return p;
    };
    {
        const auto hi = sine (BAR, 6000.0), lo = sine (BAR, 80.0);
        check (test::rms (run (hi, withModule (modLoPass, 0.7f)).l, BEAT, BAR) < 0.02f && test::rms (run (lo, withModule (modLoPass, 0.7f)).l, BEAT, BAR) > 0.3f, "lo pass: the top goes, the bottom stays");
        check (test::rms (run (lo, withModule (modHiPass, 0.7f)).l, BEAT, BAR) < 0.02f && test::rms (run (hi, withModule (modHiPass, 0.7f)).l, BEAT, BAR) > 0.3f, "hi pass: the bottom goes, the top stays");
        const auto mid = sine (BAR, 1200.0);
        check (test::rms (run (lo, withModule (modPhone, 1.0f)).l, BEAT, BAR) < 0.03f && test::rms (run (hi, withModule (modPhone, 1.0f)).l, BEAT, BAR) < 0.1f
               && test::rms (run (mid, withModule (modPhone, 1.0f)).l, BEAT, BAR) > 0.25f, "phone: only the middle is left");
        check (std::abs (test::rms (run (hi, withModule (modLoPass, 0.0f, 0.0f)).l, BEAT, BAR) / test::rms (hi.l, BEAT, BAR) - 1.0f) < 0.12f, "lo pass at zero: (almost) nothing taken");
    }
    {
        const auto s = sine (BAR, 200.0);
        const auto sat = run (s, withModule (modSaturate, 0.8f)), dist = run (s, withModule (modDistort, 0.8f)), fold = run (s, withModule (modDistort, 0.8f, 1.0f));
        check (test::magnitudeAt (sat.l, BEAT, 24000, 600.0, SR) > 0.02f && test::magnitudeAt (sat.l, BEAT, 24000, 400.0, SR) < 0.005f, "saturate: adds odd harmonics");
        check (test::magnitudeAt (run (s, withModule (modSaturate, 0.8f, 1.0f)).l, BEAT, 24000, 400.0, SR) > 0.02f, "with bias, even ones too");
        check (test::magnitudeAt (dist.l, BEAT, 24000, 600.0, SR) > 0.05f && test::peak (dist.l, BEAT, BAR) < 0.6f, "distort: a clipped wave, kept in check");
        check (test::magnitudeAt (fold.l, BEAT, 24000, 200.0, SR) < test::magnitudeAt (dist.l, BEAT, 24000, 200.0, SR), "folded: the wave turns back on itself");
        const auto ex = run (sine (BAR, 5000.0, 0.3f), withModule (modExcite, 0.8f));
        check (test::magnitudeAt (ex.l, BEAT, 24000, 10000.0, SR) > 0.003f, "excite: new harmonics above the top");
        // the shapers should not fold much back down (aliasing): a 5 kHz sine through the distortion, checked at a frequency no harmonic lands on
        const auto al = run (sine (BAR, 5000.0), withModule (modDistort, 1.0f));
        check (test::magnitudeAt (al.l, BEAT, 48000, 1700.0, SR) < 0.02f, "distortion keeps aliasing low (" + std::to_string (test::magnitudeAt (al.l, BEAT, 48000, 1700.0, SR)) + ")");
    }
    {
        const auto s = sine (BAR, 200.0, 0.9f);
        const auto crushed = run (s, withModule (modCrush, 1.0f, 0.0f));
        std::set<float> values (crushed.l.begin() + BEAT, crushed.l.end());
        check (values.size() <= 9, "bitcrush at full: " + std::to_string (values.size()) + " levels left");
        const auto lofi = run (s, withModule (modLofi, 0.8f, 0.0f));
        int same = 0;
        for (int i = BEAT + 1; i < BAR; ++i) if (lofi.l[(size_t) i] == lofi.l[(size_t) (i - 1)]) ++same;
        check (same > (BAR - BEAT) * 8 / 10, "lo-fi: the sample is held (a lower sample rate)");
        Stereo silent;  silent.l.assign (BAR, 0.0f);  silent.r.assign (BAR, 0.0f);
        check (test::rms (run (silent, withModule (modVinyl, 0.5f, 1.0f)).l, BEAT, BAR) > 1.0e-4f && test::rms (run (silent, withModule (modVinyl, 0.5f, 0.0f)).l, BEAT, BAR) == 0.0f, "vinyl: dust makes crackle and hiss; without dust it is silent");
    }
    {
        const auto s = sine (BAR * 2, 1000.0);
        const auto vib = run (s, withModule (modVibrato, 1.0f));
        check (test::magnitudeAt (vib.l, BEAT, BAR, 1000.0, SR) < 0.4f && std::abs (test::rms (vib.l, BEAT, BAR) / test::rms (s.l, BEAT, BAR) - 1.0f) < 0.05f, "vibrato: the pitch moves, the level does not");
        const auto trem = run (s, withModule (modTremolo, 1.0f, 0.55f));
        check (test::rms (trem.l, BEAT + 2700, BEAT + 3300) < 0.05f && test::rms (trem.l, BEAT, BEAT + 300) > 0.3f, "tremolo: full on the 1/16, silent between");
        const auto duck = run (s, withModule (modDuck, 1.0f, 0.3f));
        check (test::rms (duck.l, BEAT + 100, BEAT + 700) < 0.05f && test::rms (duck.l, 2 * BEAT - 1500, 2 * BEAT - 500) > 0.3f, "sidechain: ducked on the beat, back up before the next");
        Params p = withModule (modFade, 1.0f, 0.0f);  p.refreshDiv = 4;
        const auto fade = run (s, p);
        check (test::rms (fade.l, 500, 2500) > 0.3f && test::rms (fade.l, BAR - 2500, BAR - 500) < 0.02f, "fade: out across the refresh");
        p.tone[modFade] = 1.0f;
        const auto fadeIn = run (s, p);
        check (test::rms (fadeIn.l, BAR + 500, BAR + 2500) < 0.02f && test::rms (fadeIn.l, 2 * BAR - 2500, 2 * BAR - 500) > 0.3f, "or in");
        p = base();  p.depth = 0.0f;  p.modOn[modGate] = true;  p.amt[modGate] = 0.5f;
        const auto gate = run (s, p);
        check (test::rms (gate.l, BEAT + 500, BEAT + 2800) > 0.3f && test::rms (gate.l, BEAT + 3800, BEAT + 5800) < 0.005f, "gate: the end of every 1/16 is cut");
    }
    {
        Stereo burst = noise (BAR * 2, 0.3f);
        for (int i = BEAT; i < BAR * 2; ++i) burst.l[(size_t) i] = burst.r[(size_t) i] = 0.0f;
        const auto del = run (burst, withModule (modDelay, 0.7f, 0.6f));
        check (test::rms (del.l, BEAT + 400, BEAT + 11000) > 0.01f + 0.0f && test::rms (del.r, BEAT + 12400, BEAT + 23000) > 0.01f, "delay: echoes after the sound has stopped, left then right");
        const auto rev = run (burst, withModule (modReverb, 0.8f, 0.8f));
        const float early = test::rms (rev.l, BEAT + 2000, BEAT + 12000), late = test::rms (rev.l, BEAT + 40000, BEAT + 50000);
        check (early > 0.003f && late > 0.0003f && late < early, "reverb: a tail that dies away (" + std::to_string (early) + " then " + std::to_string (late) + ")");
        const auto dryish = run (noise (BAR, 0.3f), withModule (modReverb, 0.5f));
        check (test::rms (dryish.l, BEAT, BAR) < 0.3f * 0.6f * 1.6f && test::rms (dryish.l, BEAT, BAR) > 0.3f * 0.6f * 0.6f, "reverb does not change the level much");
    }
    {
        Stereo monoIn = noise (BAR, 0.3f);  monoIn.r = monoIn.l;
        const auto wide = run (monoIn, withModule (modSpread, 1.0f));
        float side = 0.0f, mid = 0.0f;
        for (int i = BEAT; i < BAR; ++i) { side += std::abs (wide.l[(size_t) i] - wide.r[(size_t) i]);  mid += std::abs (wide.l[(size_t) i] + wide.r[(size_t) i]); }
        check (side > 0.15f * mid, "spread: a mono sound gets a stereo side");
        const auto bass = sine (BAR, 60.0);
        const auto wb = run (bass, withModule (modSpread, 1.0f, 0.5f));
        check (maxDiff (wb.l, BEAT, wb.r, BEAT, BAR - BEAT) < 0.05f, "and the bass stays in the middle");
    }
    {
        Stereo dyn = sine (BAR * 2, 300.0, 0.8f);
        for (int i = BAR; i < BAR * 2; ++i) { dyn.l[(size_t) i] *= 0.1f;  dyn.r[(size_t) i] *= 0.1f; }
        const auto comp = run (dyn, withModule (modComp, 0.8f));
        const float ratioIn = test::rms (dyn.l, BEAT, BAR) / test::rms (dyn.l, BAR + BEAT, 2 * BAR), ratioOut = test::rms (comp.l, BEAT, BAR) / test::rms (comp.l, BAR + BEAT, 2 * BAR);
        check (ratioOut < 0.5f * ratioIn, "comp: loud and quiet come closer together");
        const auto lim = run (noise (BAR, 0.9f), withModule (modLimiter, 1.0f));
        check (test::peak (lim.l, 0, BAR) <= 0.9661f && test::peak (lim.r, 0, BAR) <= 0.9661f && test::rms (lim.l, BEAT, BAR) > 0.5f, "limiter: pushed hard, never over the ceiling");
        const auto quietIn = run (noise (BAR, 0.05f), withModule (modLimiter, 1.0f));
        check (test::rms (quietIn.l, BEAT, BAR) > 5.0f * test::rms (noise (BAR, 0.05f).l, BEAT, BAR), "and a quiet sound comes up by the push");
        const auto ess = run (sine (BAR, 7000.0), withModule (modDeEss, 0.8f)), body = run (sine (BAR, 200.0), withModule (modDeEss, 0.8f));
        check (test::rms (ess.l, BEAT, BAR) < 0.5f * 0.3536f && std::abs (test::rms (body.l, BEAT, BAR) / 0.3536f - 1.0f) < 0.03f, "de-ess: a loud 7 kHz is held down, 200 Hz is left alone");
    }
    {
        Params p = base();  p.refreshDiv = 4;  p.roll = 1.0f;  p.pitch = 7.0f;  p.reverse = 0.5f;  p.stop = 0.25f;  p.swing = 0.5f;
        for (int m = 0; m < numModules; ++m) p.modOn[(size_t) m] = true;
        const auto out = run (noise (BAR * 4, 0.5f), p);
        check (test::allFinite (out.l) && test::allFinite (out.r) && test::peak (out.l, 0, out.l.size()) <= 0.9661f, "everything on at once: finite, and under the limiter's ceiling");
        Stereo silent;  silent.l.assign (BAR, 0.0f);  silent.r.assign (BAR, 0.0f);
        p.modOn[modVinyl] = false;  p.modOn[modTape] = false;
        const auto quiet = run (silent, p);
        check (test::peak (quiet.l, 0, BAR) == 0.0f, "silence in, silence out (the two that make noise aside)");
    }
    {
        // other sample rates, and odd block sizes
        bool ok = true;
        for (double rate : { 44100.0, 96000.0 })
        {
            StutEngine e;  Params p = base();  p.stutterDiv = 7;  p.modOn[modReverb] = true;  p.modOn[modDelay] = true;  p.modOn[modChorus] = true;
            e.setParams (p);  e.prepare (rate);
            const int n = (int) rate * 2;
            std::vector<float> l ((size_t) n), r ((size_t) n);
            for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = 0.4f * (float) std::sin (i * 0.05);
            const auto ref = l;
            int pos = 0, block = 1;
            while (pos < n) { const int c = std::min (block, n - pos); e.setTransport (BPM, true, pos * BPM / (60.0 * rate)); e.process (l.data() + pos, r.data() + pos, c); pos += c; block = block % 97 + 13; }
            const int s16 = (int) (rate * 0.25);              // a 1/8 at 120: a whole number of samples at both rates
            ok = ok && test::allFinite (l) && test::peak (l, 0, l.size()) < 2.0f;
            p.modOn[modReverb] = p.modOn[modDelay] = p.modOn[modChorus] = false;
            StutEngine e2;  e2.setParams (p);  e2.prepare (rate);
            auto l2 = ref, r2 = ref;
            pos = 0;  block = 1;
            while (pos < n) { const int c = std::min (block, n - pos); e2.setTransport (BPM, true, pos * BPM / (60.0 * rate)); e2.process (l2.data() + pos, r2.data() + pos, c); pos += c; block = block % 97 + 13; }
            ok = ok && maxDiff (l2, s16 + 300, ref, 300, s16 - 600) < 1.0e-4f;
        }
        check (ok, "44.1 and 96 kHz, blocks of every size: the repeats still line up");
    }
    return test::finish();
}
