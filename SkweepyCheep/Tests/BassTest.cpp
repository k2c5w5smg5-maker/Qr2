// Bittern: the mono bass engine, checked by numbers. Framework-free (the plug-in, its presets and its editor are checked by
// Tools/BassCheck.cpp; this one looks at the engine on its own: tuning, the one-voice behaviour, dynamics, tone and safety).
#include <chrono>
#include <cstdio>
#include <string>

#include "TestUtil.h"
#include "bass/BassEngine.h"

using namespace skweepy::bass;

static void check (bool ok, const std::string& what)   { test::check (ok, what.c_str()); }

struct Out { std::vector<float> l, r; };

// one synth on its own, plain: a steady tone with the filter wide open and nothing moving it
static Params plain (int kind)
{
    Params p;
    p.dynamics = Dynamics::velocity;  p.velSens = 0.0f;  p.glideMode = GlideMode::off;  p.modToVibrato = 0.0f;
    for (int k = 0; k < numEngines; ++k) p.engine[(size_t) k].on = false;
    auto& e = p.engine[(size_t) kind];
    e.on = true;  e.level = 0.8f;
    e.filter.cutoff = 18000.0f;  e.filter.envAmount = 0.0f;  e.filter.keyTrack = 0.0f;  e.filter.breath = 0.0f;  e.filter.resonance = 0.0f;  e.filter.drive = 0.0f;
    e.amp = { 1.0f, 10.0f, 1.0f, 40.0f };
    e.sub = 0.0f;  e.noise = 0.0f;  e.mix2 = 0.0f;  e.shape = 0.0f;                       // analog: a sine
    e.voices = 1;  e.position = 0.0f;  e.posEnv = 0.0f;                                     // wavetable: the first table, one copy
    e.index1 = 0.0f;  e.index2 = 0.0f;  e.feedback = 0.0f;  e.indexEnv = 0.0f;              // FM: the carrier alone
    return p;
}

// plays: setup, then n samples in blocks of 64; `at` runs before every block with the sample count so far
template <typename F>
static Out play (BassEngine& e, int n, F at)
{
    Out o;  o.l.resize ((size_t) n);  o.r.resize ((size_t) n);
    for (int i = 0; i < n; i += 64)
    {
        at (i);
        const int m = std::min (64, n - i);
        e.render (o.l.data() + i, o.r.data() + i, m);
    }
    return o;
}
static Out note (const Params& p, double sr, int midi, double seconds, float vel = 1.0f)
{
    BassEngine e;  e.prepare (sr);  e.setParams (p);  e.setTempo (120.0);
    return play (e, (int) (seconds * sr), [&] (int i) { if (i == 0) e.noteOn (midi, vel, false); });
}

// the frequency of a steady stretch. A first guess of the period comes from the autocorrelation peak;
// then the first period is matched against the same shape as many periods later as the stretch allows,
// so a fraction of a sample of error is spread over thousands of samples (well under a tenth of a cent).
static double peakLag (const std::vector<float>& x, size_t from, size_t len, int lo, int hi)
{
    std::vector<double> ac ((size_t) hi + 2, 0.0);
    double e0 = 0.0;
    for (size_t i = from; i < from + len; ++i) e0 += (double) x[i] * x[i];
    for (int lag = lo - 1; lag <= hi + 1; ++lag)
    {
        double s = 0.0, e1 = 0.0;
        for (size_t i = from; i < from + len; ++i) { const double v = x[i + (size_t) lag];  s += (double) x[i] * v;  e1 += v * v; }
        ac[(size_t) lag] = s / std::sqrt (e0 * e1 + 1e-30);
    }
    int best = lo;
    for (int lag = lo; lag <= hi; ++lag) if (ac[(size_t) lag] > ac[(size_t) best]) best = lag;
    const double a = ac[(size_t) best - 1], b = ac[(size_t) best], c = ac[(size_t) best + 1], den = a - 2 * b + c;
    return best + (std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
}
static double freqOf (const std::vector<float>& x, size_t from, size_t len, double sr, double expect)
{
    const int lo = (int) (sr / (expect * 1.15)), hi = (int) (sr / (expect / 1.15)) + 2;
    const double p0 = peakLag (x, from, std::max<size_t> (len - (size_t) hi - 2, (size_t) hi), lo, hi);
    const int tmpl = (int) std::ceil (p0);                                   // one period of shape
    const int cycles = (int) ((double) (len - (size_t) tmpl - 4) / p0);
    if (cycles < 2) return sr / p0;
    const double guess = cycles * p0;
    const int l2 = (int) std::floor (guess - 0.25 * p0), h2 = (int) std::ceil (guess + 0.25 * p0);
    return sr * cycles / peakLag (x, from, (size_t) tmpl, std::max (l2, 2), h2);
}
static double cents (double f, double ref)   { return 1200.0 * std::log2 (f / ref); }
static double hzOf (double midi)             { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }
static float rmsOf (const std::vector<float>& x, double sr, double t0, double t1)   { return test::rms (x, (size_t) (t0 * sr), (size_t) (t1 * sr)); }
static float db (float v)                    { return 20.0f * std::log10 (v + 1e-12f); }

// the share of energy above a frequency, by a one-pole split (enough to say brighter / darker)
static float brightness (const std::vector<float>& x, double sr, double t0, double t1)
{
    float lp = 0.0f;  const float a = 1.0f - std::exp (-2.0f * 3.14159265f * 1000.0f / (float) sr);
    double hiE = 0.0, all = 0.0;
    for (size_t i = (size_t) (t0 * sr); i < (size_t) (t1 * sr); ++i) { lp += a * (x[i] - lp);  const float h = x[i] - lp;  hiE += (double) h * h;  all += (double) x[i] * x[i]; }
    return (float) (hiE / (all + 1e-20));
}

// how much of a steady tone's energy sits in its 2nd to 12th harmonics, against the fundamental (Hann window, exact bins)
static double harmonicShare (const std::vector<float>& x, double sr, double t0, double t1, double f0)
{
    const size_t i0 = (size_t) (t0 * sr), n = (size_t) ((t1 - t0) * sr);
    auto power = [&] (double f) {
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * (double) i / (double) (n - 1));
            const double ph = 2.0 * 3.141592653589793 * f * (double) i / sr;
            re += w * x[i0 + i] * std::cos (ph);  im -= w * x[i0 + i] * std::sin (ph);
        }
        return re * re + im * im;
    };
    double h = 0.0;
    for (int k = 2; k <= 12; ++k) h += power (f0 * k);
    return h / (power (f0) + 1e-30);
}

int main()
{
    // ---- tuning: every synth, two sample rates, low and high notes ----
    const char* names[3] = { "analog", "wavetable", "FM" };
    for (double sr : { 44100.0, 96000.0 })
        for (int kind = 0; kind < 3; ++kind)
        {
            double worst = 0.0;
            for (int m : { 28, 40, 52, 64 })
            {
                const auto o = note (plain (kind), sr, m, 0.6);
                worst = std::max (worst, std::abs (cents (freqOf (o.l, (size_t) (0.2 * sr), (size_t) (0.25 * sr), sr, hzOf (m)), hzOf (m))));
            }
            check (worst < 2.0, std::string ("in tune: the ") + names[kind] + " synth at " + std::to_string ((int) sr) + " Hz, E1 to E4 (worst "
                                    + std::to_string (worst).substr (0, 4) + " cents)");
        }
    {
        Params p = plain (0);  p.octave = 1;
        const auto o = note (p, 48000.0, 40, 0.5);
        check (std::abs (cents (freqOf (o.l, 9600, 9600, 48000.0, hzOf (52)), hzOf (52))) < 2.0, "the octave switch plays an octave up");
        Params q = plain (0);  q.engine[0].octave = -1.0f;  q.engine[0].semis = 7.0f;
        const auto o2 = note (q, 48000.0, 40, 0.5);
        check (std::abs (cents (freqOf (o2.l, 9600, 9600, 48000.0, hzOf (35)), hzOf (35))) < 2.0, "a synth's own octave and semitones move it (down an octave, up a fifth)");
    }

    // ---- one voice: the last note wins, glide, pitch bend, vibrato ----
    {
        const double sr = 48000.0;  Params p = plain (0);
        BassEngine e;  e.prepare (sr);  e.setParams (p);
        const auto o = play (e, (int) (0.9 * sr), [&] (int i) { if (i == 0) e.noteOn (40, 1.0f, false);  if (i == 19200) e.noteOn (47, 1.0f, true); });
        check (std::abs (cents (freqOf (o.l, 28800, 9600, sr, hzOf (47)), hzOf (47))) < 2.0, "one voice: a second key takes over the note");
        Params g = plain (0);  g.glideMode = GlideMode::legato;  g.glideMs = 200.0f;  g.glideFallMs = 200.0f;
        BassEngine e2;  e2.prepare (sr);  e2.setParams (g);
        const auto o2 = play (e2, (int) (1.2 * sr), [&] (int i) { if (i == 0) e2.noteOn (40, 1.0f, false);  if (i == 19200) e2.noteOn (52, 1.0f, true); });
        const double early = cents (freqOf (o2.l, 19200 + 1440, 1200, sr, hzOf (46)), hzOf (40)) / 100.0;
        const double late = cents (freqOf (o2.l, 19200 + 14400, 4800, sr, hzOf (52)), hzOf (40)) / 100.0;
        check (early > 1.0 && early < 9.0 && std::abs (late - 12.0) < 0.1, "legato glide: part way after 30 ms (" + std::to_string (early).substr (0, 4)
                                                                             + " semitones), there after 300 ms");
        BassEngine e3;  e3.prepare (sr);  e3.setParams (g);
        const auto o3 = play (e3, (int) (1.0 * sr), [&] (int i) { if (i == 0) e3.noteOn (40, 1.0f, false);  if (i == 14400) e3.noteOff();
                                                                   if (i == 24000) e3.noteOn (52, 1.0f, false); });
        check (std::abs (cents (freqOf (o3.l, 24000 + 960, 1920, sr, hzOf (52)), hzOf (52))) < 3.0, "legato mode: a detached note starts on its own pitch, no glide");
        BassEngine e4;  e4.prepare (sr);  e4.setParams (plain (0));
        const auto o4 = play (e4, (int) (0.5 * sr), [&] (int i) { if (i == 0) { e4.noteOn (40, 1.0f, false);  e4.setPitchBendSemitones (2.0f); } });
        check (std::abs (cents (freqOf (o4.l, 14400, 9600, sr, hzOf (42)), hzOf (42))) < 3.0, "pitch bend: two semitones up");
        Params v = plain (0);  v.modToVibrato = 0.5f;
        BassEngine e5;  e5.prepare (sr);  e5.setParams (v);
        const auto o5 = play (e5, (int) (1.2 * sr), [&] (int i) { if (i == 0) { e5.noteOn (45, 1.0f, false);  e5.setMod (1.0f); } });
        double fmin = 1e9, fmax = 0.0;
        for (double t = 0.3; t < 1.0; t += 0.02) { const double f = freqOf (o5.l, (size_t) (t * sr), 1200, sr, hzOf (45));  fmin = std::min (fmin, f);  fmax = std::max (fmax, f); }
        check (cents (fmax, fmin) > 40.0 && cents (fmax, fmin) < 140.0, "the mod wheel adds vibrato (swing " + std::to_string ((int) cents (fmax, fmin)) + " cents)");
    }

    // ---- dynamics: velocity and breath ----
    {
        const double sr = 48000.0;  Params p = plain (0);  p.velSens = 1.0f;
        const float soft = rmsOf (note (p, sr, 40, 0.4, 0.3f).l, sr, 0.2, 0.35), hard = rmsOf (note (p, sr, 40, 0.4, 1.0f).l, sr, 0.2, 0.35);
        check (hard > soft * 1.3f, "velocity: a hard key is louder than a soft one");
        p.velSens = 0.0f;
        const float s0 = rmsOf (note (p, sr, 40, 0.4, 0.3f).l, sr, 0.2, 0.35), h0 = rmsOf (note (p, sr, 40, 0.4, 1.0f).l, sr, 0.2, 0.35);
        check (std::abs (db (s0) - db (h0)) < 0.1f, "velocity sensitivity at zero: every note equally loud");
        Params b = plain (0);  b.dynamics = Dynamics::breath;
        float lv[4];  const float br[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
        for (int k = 0; k < 4; ++k)
        {
            BassEngine e;  e.prepare (sr);  e.setParams (b);
            lv[k] = rmsOf (play (e, (int) (0.5 * sr), [&] (int i) { if (i == 0) { e.setBreath (br[k]);  e.noteOn (40, 1.0f, false); } }).l, sr, 0.25, 0.45);
        }
        check (lv[0] < 1e-4f && lv[1] < lv[2] && lv[2] < lv[3] && lv[3] > 0.05f, "breath: none is silent, and more breath is louder");
        BassEngine e;  e.prepare (sr);  e.setParams (b);
        const auto o = play (e, (int) (0.8 * sr), [&] (int i) { if (i == 0) { e.setBreath (1.0f);  e.noteOn (40, 1.0f, false); }  if (i == 19200) e.setBreath (0.0f); });
        check (rmsOf (o.l, sr, 0.6, 0.75) < 1e-3f, "breath: letting go of the breath ends the sound, with the key still down");
    }

    // ---- tone: the filter, distortion, the wobble ----
    {
        const double sr = 48000.0;
        Params p = plain (0);  p.engine[0].shape = 0.66f;                                   // a saw
        p.engine[0].filter.cutoff = 300.0f;  const float dark = brightness (note (p, sr, 40, 0.5).l, sr, 0.2, 0.45);
        p.engine[0].filter.cutoff = 6000.0f; const float bright = brightness (note (p, sr, 40, 0.5).l, sr, 0.2, 0.45);
        check (bright > dark * 3.0f, "the filter: a high cutoff lets the top through, a low one takes it away");
        Params s = plain (0);
        const double clean = harmonicShare (note (s, sr, 33, 0.5).l, sr, 0.2, 0.45, hzOf (33));
        s.engine[0].dist = { true, 1, 0.9f, 12000.0f, 1.0f };
        const double dirty = harmonicShare (note (s, sr, 33, 0.5).l, sr, 0.2, 0.45, hzOf (33));
        check (clean < 0.001 && dirty > 0.01 && dirty > clean * 20.0,
               "distortion adds harmonics to a sine (clean " + std::to_string (clean) + ", distorted " + std::to_string (dirty) + ")");
        Params w = plain (0);  w.engine[0].shape = 0.66f;  w.wobFilter = 1.0f;  w.wobCyclesPerBeat = 1.0;
        const auto o = note (w, sr, 40, 2.1);
        // the swing, measured as brightness in 50 ms steps: at 120 BPM and one cycle a beat it should repeat every 0.5 s
        std::vector<float> b;
        for (double t = 0.1; t < 2.05; t += 0.05) b.push_back (brightness (o.l, sr, t, t + 0.05));
        float corrHalf = 0.0f, corrQuarter = 0.0f, mean = 0.0f;
        for (float v : b) mean += v;
        mean /= (float) b.size();
        for (size_t i = 0; i + 10 < b.size(); ++i) { corrHalf += (b[i] - mean) * (b[i + 10] - mean);  corrQuarter += (b[i] - mean) * (b[i + 5] - mean); }
        check (corrHalf > 0.0f && corrQuarter < 0.0f, "the wobble swings the filter once a beat, in time with the host");
    }

    // ---- release, silence and safety ----
    {
        const double sr = 48000.0;  Params p = plain (0);  p.engine[0].amp.rel = 100.0f;
        BassEngine e;  e.prepare (sr);  e.setParams (p);
        const auto o = play (e, (int) (1.0 * sr), [&] (int i) { if (i == 0) e.noteOn (40, 1.0f, false);  if (i == 14400) e.noteOff(); });
        check (rmsOf (o.l, sr, 0.29, 0.30) > 0.05f && db (rmsOf (o.l, sr, 0.8, 1.0)) < -100.0f && ! e.anyActive(), "a let-go note dies away over its release, and the engine goes idle");
        BassEngine q;  q.prepare (sr);  q.setParams (plain (1));
        const auto z = play (q, 9600, [] (int) {});
        float pk = 0.0f;
        for (float v : z.l) pk = std::max (pk, std::abs (v));
        check (pk == 0.0f, "no note: exact silence");
        Params m = plain (0);  m.engine[0].shape = 0.66f;
        const auto st = note (m, sr, 40, 0.4);
        bool same = true;
        for (size_t i = 0; i < st.l.size(); ++i) same = same && st.l[i] == st.r[i];
        check (same, "with no width the bass is mono: left and right identical");
    }
    {
        // 300 random settings, each with a few random notes, breath and bends: nothing may come out as NaN, infinite or runaway
        uint32_t x = 2463534242u;
        auto u = [&x] { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) (x >> 8) / 16777216.0f; };
        int bad = 0;  float worst = 0.0f;
        for (int trial = 0; trial < 300; ++trial)
        {
            Params p;
            p.dynamics = (Dynamics) (int) (u() * 3.0f);  p.glideMode = (GlideMode) (int) (u() * 3.0f);  p.glideMs = 1.0f + 400.0f * u();
            p.wobFilter = u() < 0.3f ? u() : 0.0f;  p.wobMorph = u() < 0.3f ? u() : 0.0f;  p.wobGrit = u() < 0.3f ? u() : 0.0f;
            p.seed = u() < 0.3f ? u() : 0.0f;  p.width = u() < 0.3f ? u() : 0.0f;  p.octShift = (int) (u() * 3.0f) - 1;
            for (int k = 0; k < numEngines; ++k)
            {
                auto& q = p.engine[(size_t) k];
                q.on = u() < 0.6f || k == 0;  q.level = u();
                q.filter.type = (int) (u() * 12.0f);  q.filter.cutoff = 30.0f * std::pow (600.0f, u());  q.filter.resonance = u();  q.filter.drive = u();
                q.filter.envAmount = 2.0f * u() - 1.0f;  q.waveSweep = 2.0f * u() - 1.0f;
                q.shape = u();  q.pulseWidth = 0.05f + 0.9f * u();  q.mix2 = u();  q.sub = u();  q.noise = u() * 0.5f;
                q.table = (int) (u() * 4.0f);  q.position = u();  q.voices = 1 + (int) (u() * 4.0f);  q.detune = u();
                q.algorithm = (int) (u() * 4.0f);  q.index1 = u();  q.index2 = u();  q.feedback = u();  q.ratio2 = 0.5f + 4.0f * u();
                q.lfo.shape = (int) (u() * 7.0f);  q.lfo.rate = 0.1f + 20.0f * u();  q.lfo.toPitch = u() < 0.2f ? 12.0f * u() : 0.0f;  q.lfo.toCutoff = u();  q.lfo.toAmp = u();
                q.ring.on = u() < 0.3f;  q.dist.on = u() < 0.4f;  q.dist.type = (int) (u() * 4.0f);  q.dist.drive = u();  q.flanger.on = u() < 0.3f;  q.flanger.feedback = 0.9f * u();
            }
            BassEngine e;  e.prepare (u() < 0.5f ? 44100.0 : 96000.0);  e.setParams (p);  e.setTempo (60.0 + 120.0 * u());
            const int n1 = 16 + (int) (u() * 50.0f), n2 = 16 + (int) (u() * 50.0f);
            const auto o = play (e, 24000, [&] (int i) {
                if (i == 0) { e.setBreath (u());  e.noteOn (n1, u(), false); }
                if (i == 6400) { e.noteOn (n2, u(), true);  e.setPitchBendSemitones (4.0f * u() - 2.0f);  e.setMod (u()); }
                if (i == 12800) e.noteOff();
                if (i == 16000) { e.setBreath (u());  e.noteOn (n1, u(), false); } });
            for (size_t i = 0; i < o.l.size(); ++i)
            {
                if (! std::isfinite (o.l[i]) || ! std::isfinite (o.r[i])) { ++bad;  break; }
                worst = std::max (worst, std::max (std::abs (o.l[i]), std::abs (o.r[i])));
            }
        }
        check (bad == 0 && worst <= 1.0f, "300 random settings: never NaN or infinite, never past full scale (loudest " + std::to_string (worst).substr (0, 4) + ")");
    }
    {
        // cheap enough: all three synths with filters, effects and the wobble, far faster than real time
        Params p = plain (0);
        for (int k = 0; k < 3; ++k) { auto& q = p.engine[(size_t) k];  q.on = true;  q.voices = 4;  q.dist.on = true;  q.flanger.on = true;  q.filter.cutoff = 900.0f; }
        p.wobFilter = 0.6f;
        BassEngine e;  e.prepare (48000.0);  e.setParams (p);
        const auto t0 = std::chrono::steady_clock::now();
        play (e, 48000 * 10, [&] (int i) { if (i % 24000 == 0) e.noteOn (28 + (i / 24000) % 12, 1.0f, true); });
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (secs < 5.0, "ten seconds of all three synths at once render in " + std::to_string (secs).substr (0, 4) + " s");
    }
    return test::finish();
}
