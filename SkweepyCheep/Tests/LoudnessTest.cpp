// The loudness stage on its own: the meter against the EBU R128 test signals (EBU Tech 3341), the true-peak reading,
// the limiter, the automatic level, and that it changes nothing while it is switched off.
#include "dsp/Loudness.h"
#include "TestUtil.h"

#include <random>
#include <string>

using namespace skweepy::loud;

static void check (bool ok, const std::string& what)   { test::check (ok, what.c_str()); }
static std::string fmt (double v)   { char b[32];  std::snprintf (b, sizeof b, "%.2f", v);  return b; }

struct Stereo { std::vector<float> l, r; };

static Stereo sine (double sr, double hz, double dbfs, double seconds, double phase = 0.0)
{
    Stereo s;
    const double a = std::pow (10.0, dbfs / 20.0);
    const size_t n = (size_t) (seconds * sr);
    s.l.resize (n);  s.r.resize (n);
    for (size_t i = 0; i < n; ++i) s.l[i] = s.r[i] = (float) (a * std::sin (2.0 * 3.141592653589793 * hz * (double) i / sr + phase));
    return s;
}
static void append (Stereo& a, const Stereo& b)   { a.l.insert (a.l.end(), b.l.begin(), b.l.end());  a.r.insert (a.r.end(), b.r.begin(), b.r.end()); }

static void meter (LoudnessMeter& m, Stereo& s, int block = 512)
{
    for (size_t i = 0; i < s.l.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, s.l.size() - i);
        const float* ch[2] = { s.l.data() + i, s.r.data() + i };
        m.process (ch, 2, n);
    }
}
static void run (LoudnessStage& st, Stereo& s, const LoudnessSettings& set, int block = 480)
{
    for (size_t i = 0; i < s.l.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, s.l.size() - i);
        float* ch[2] = { s.l.data() + i, s.r.data() + i };
        st.process (ch, 2, n, set);
    }
}

int main()
{
    // ---- the meter: a 1 kHz tone at -23 dBFS on both channels reads -23 LUFS, at every sample rate ----
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        LoudnessMeter m;  m.prepare (sr, 2);
        auto s = sine (sr, 1000.0, -23.0, 20.0);
        meter (m, s);
        check (std::abs (m.getMomentary() + 23.0f) < 0.1f && std::abs (m.getShortTerm() + 23.0f) < 0.1f && std::abs (m.getIntegrated() + 23.0f) < 0.1f,
               "1 kHz at -23 dBFS reads -23 LUFS at " + fmt (sr) + " Hz (M " + fmt (m.getMomentary()) + ", S " + fmt (m.getShortTerm()) + ", I " + fmt (m.getIntegrated()) + ")");
    }
    // a mono signal counts once: one channel at -23 dBFS reads 3 dB lower
    {
        LoudnessMeter m;  m.prepare (48000.0, 1);
        auto s = sine (48000.0, 1000.0, -23.0, 10.0);
        const float* ch[1] = { s.l.data() };
        m.process (ch, 1, (int) s.l.size());
        check (std::abs (m.getIntegrated() + 26.01f) < 0.1f, "one channel alone reads 3 dB lower (" + fmt (m.getIntegrated()) + " LUFS)");
    }
    // EBU Tech 3341 case 3: -36, -23, -36 dBFS for 10, 60, 10 s: the gate keeps the quiet parts out, -23 LUFS
    // and case 4: -72, -36, -23, -36, -72 dBFS for 10, 10, 60, 10, 10 s, also -23
    {
        LoudnessMeter m;  m.prepare (48000.0, 2);
        auto s = sine (48000.0, 1000.0, -36.0, 10.0);  append (s, sine (48000.0, 1000.0, -23.0, 60.0));  append (s, sine (48000.0, 1000.0, -36.0, 10.0));
        meter (m, s);
        check (std::abs (m.getIntegrated() + 23.0f) < 0.1f, "EBU case 3, gated: -23 LUFS (" + fmt (m.getIntegrated()) + ")");
        LoudnessMeter m2;  m2.prepare (48000.0, 2);
        auto t = sine (48000.0, 1000.0, -72.0, 10.0);
        for (auto [db, secs] : { std::pair { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 }, { -72.0, 10.0 } }) append (t, sine (48000.0, 1000.0, db, secs));
        meter (m2, t);
        check (std::abs (m2.getIntegrated() + 23.0f) < 0.1f, "EBU case 4, gated: -23 LUFS (" + fmt (m2.getIntegrated()) + ")");
        m2.resetIntegrated();
        check (m2.getIntegrated() <= silentLufs, "reset: the integrated reading starts again");
    }
    // a 20 s step from -20 to -30: short-term follows within its 3 s window, momentary within 0.4 s
    {
        LoudnessMeter m;  m.prepare (48000.0, 2);
        auto s = sine (48000.0, 1000.0, -20.0, 10.0);  meter (m, s);
        auto t = sine (48000.0, 1000.0, -30.0, 0.5);   meter (m, t);
        const float mom = m.getMomentary();
        auto u = sine (48000.0, 1000.0, -30.0, 3.0);   meter (m, u);
        check (std::abs (mom + 30.0f) < 0.15f && std::abs (m.getShortTerm() + 30.0f) < 0.15f, "momentary follows in 0.4 s, short-term in 3 s");
    }

    // ---- true peak: a tone at a quarter of the sample rate, sampled between its crests ----
    {
        TruePeak tp;  float m = 0.0f;  float sp = 0.0f;
        auto s = sine (48000.0, 12000.0, 0.0, 0.5, 3.141592653589793 / 4.0);
        for (float v : s.l) { m = std::max (m, tp.push (v));  sp = std::max (sp, std::abs (v)); }
        check (gainToDb (sp) < -2.9f && std::abs (gainToDb (m)) < 0.25f,
               "true peak finds the crest between samples (sample peak " + fmt (gainToDb (sp)) + " dB, true peak " + fmt (gainToDb (m)) + " dBTP)");
        TruePeak tp2;  float m2 = 0.0f;
        auto t = sine (48000.0, 997.0, -6.0, 0.5);
        for (float v : t.l) m2 = std::max (m2, tp2.push (v));
        check (std::abs (gainToDb (m2) + 6.0f) < 0.05f, "true peak of a slow tone is its peak (" + fmt (gainToDb (m2)) + " dBTP)");
    }

    // ---- switched off it changes nothing, bit for bit ----
    {
        LoudnessStage st;  st.prepare (48000.0, 2, 480);
        std::mt19937 rng (3);  std::normal_distribution<float> nd (0.0f, 0.3f);
        Stereo s;  for (int i = 0; i < 96000; ++i) { s.l.push_back (nd (rng));  s.r.push_back (nd (rng)); }
        const Stereo before = s;
        run (st, s, LoudnessSettings {});
        check (s.l == before.l && s.r == before.r, "with everything off the sound passes untouched");
        check (st.integrated() > -20.0f && st.integrated() < 0.0f, "and the meter still reads it (" + fmt (st.integrated()) + " LUFS)");
    }

    // ---- trim: exactly the dB asked for ----
    {
        LoudnessStage st;  st.prepare (48000.0, 2, 480);
        auto s = sine (48000.0, 1000.0, -23.0, 6.0);
        LoudnessSettings set;  set.trim = -6.0f;
        run (st, s, set);
        check (std::abs (st.integrated() + 29.0f) < 0.1f, "trim -6 dB: -23 becomes -29 LUFS (" + fmt (st.integrated()) + ")");
    }

    // ---- the limiter: +12 dB of noise and tones, ceiling -1 dBTP ----
    for (double sr : { 44100.0, 96000.0 })
    {
        LoudnessStage st;  st.prepare (sr, 2, 512);
        std::mt19937 rng (5);  std::normal_distribution<float> nd (0.0f, 1.0f);
        Stereo s;
        for (int i = 0; i < (int) (sr * 6); ++i)
        {
            const float t = (float) i / (float) sr;
            const float burst = (i / (int) (sr * 0.25)) % 2 == 0 ? 1.0f : 0.1f;
            s.l.push_back (burst * (0.8f * std::sin (6.2831853f * 55.0f * t) + 0.5f * nd (rng)));
            s.r.push_back (burst * (0.8f * std::sin (6.2831853f * 3001.0f * t) + 0.5f * nd (rng)));
        }
        LoudnessSettings set;  set.trim = 12.0f;  set.limit = true;  set.ceiling = -1.0f;
        run (st, s, set, 512);
        TruePeak a, b;  float m = 0.0f, sp = 0.0f;
        for (size_t i = 0; i < s.l.size(); ++i) { m = std::max ({ m, a.push (s.l[i]), b.push (s.r[i]) });  sp = std::max ({ sp, std::abs (s.l[i]), std::abs (s.r[i]) }); }
        check (gainToDb (m) <= -0.9f && test::allFinite (s.l), "limiter at " + fmt (sr) + " Hz holds -1 dBTP with 12 dB too much (true peak " + fmt (gainToDb (m)) + ", sample peak " + fmt (gainToDb (sp)) + ")");
        check (st.limitingMaxDb() < -6.0f, "and says how hard it works (at most " + fmt (st.limitingMaxDb()) + " dB)");
    }
    // the limiter's gain moves smoothly: a tone that jumps 4x louder is brought down without a step
    {
        PeakLimiter lim;  lim.prepare (48000.0, 1);
        std::vector<float> in;
        for (int i = 0; i < 48000; ++i) in.push_back ((i / 9600) % 2 == 1 ? 3.0f * std::sin (0.026f * (float) i) : 0.7f * std::sin (0.026f * (float) i));
        std::vector<float> x = in;
        float* ch[1] = { x.data() };
        lim.process (ch, 1, (int) x.size(), 0.891f);
        float worst = 0.0f, last = -1.0f;
        for (size_t i = (size_t) lim.latency(); i < x.size(); ++i)
        {
            const float v = in[i - (size_t) lim.latency()];
            if (std::abs (v) < 0.3f) { last = -1.0f;  continue; }          // only neighbours both well away from a zero crossing
            const float g = x[i] / v;
            if (last >= 0.0f) worst = std::max (worst, std::abs (g - last));
            last = g;
        }
        check (worst < 0.02f, "the limiter's gain moves without steps (largest change " + fmt (worst * 100.0f) + "% a sample)");
    }
    // the limiter's delay is what it reports, so the host can line the track up
    {
        PeakLimiter lim;  lim.prepare (48000.0, 1);
        std::vector<float> x (4000, 0.0f);  x[1000] = 0.5f;
        float* ch[1] = { x.data() };
        lim.process (ch, 1, (int) x.size(), 1.0f);
        const int at = (int) (std::max_element (x.begin(), x.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }) - x.begin());
        check (at - 1000 == lim.latency() && std::abs (x[(size_t) at] - 0.5f) < 1e-6f, "the limiter's delay is what it reports (" + std::to_string (at - 1000) + " samples)");
    }

    // ---- automatic level: a quiet sound comes up to the target, a loud one comes down, silence is left alone ----
    for (float startDb : { -34.0f, -6.0f })
        for (int speed = 0; speed < 3; ++speed)
        {
            LoudnessStage st;  st.prepare (48000.0, 2, 480);
            LoudnessSettings set;  set.autoLevel = true;  set.target = -14.0f;  set.speed = speed;  set.maxBoost = 24.0f;
            std::mt19937 rng (9);  std::normal_distribution<float> nd (0.0f, 1.0f);
            const float a = std::pow (10.0f, startDb / 20.0f);
            Stereo s;
            for (int i = 0; i < 48000 * 30; ++i) { s.l.push_back (a * (0.5f * nd (rng) + std::sin (0.0157f * (float) i)));  s.r.push_back (s.l.back()); }
            run (st, s, set);
            const float after = st.shortTerm();
            check (std::abs (after + 14.0f) < 0.6f, "auto level, " + std::string (speed == 0 ? "slow" : speed == 1 ? "medium" : "fast") + ": from " + fmt (startDb)
                                                     + " dBFS to the -14 LUFS target (short-term " + fmt (after) + ", gain " + fmt (st.autoGainDb()) + " dB)");
            const float g = st.autoGainDb();
            Stereo quiet;  quiet.l.assign (48000 * 5, 0.0f);  quiet.r = quiet.l;
            run (st, quiet, set);
            check (std::abs (st.autoGainDb() - g) < 0.75f, "a tail and silence do not get turned up (" + fmt (st.autoGainDb() - g) + " dB)");
        }
    {
        LoudnessStage st;  st.prepare (48000.0, 2, 480);
        LoudnessSettings set;  set.autoLevel = true;  set.target = -14.0f;  set.maxBoost = 6.0f;
        auto s = sine (48000.0, 440.0, -40.0, 20.0);
        run (st, s, set);
        check (std::abs (st.autoGainDb() - 6.0f) < 0.01f, "the most it boosts is the limit set (" + fmt (st.autoGainDb()) + " dB)");
    }
    // a gain change never clicks: the auto level moving on a steady tone gives no step bigger than the tone's own
    {
        LoudnessStage st;  st.prepare (48000.0, 2, 480);
        LoudnessSettings set;  set.autoLevel = true;  set.target = -10.0f;  set.speed = 2;  set.maxBoost = 24.0f;
        auto s = sine (48000.0, 50.0, -30.0, 10.0);
        run (st, s, set, 1024);
        float worst = 0.0f;
        for (size_t i = 2; i < s.l.size(); ++i) worst = std::max (worst, std::abs ((s.l[i] - s.l[i - 1]) - (s.l[i - 1] - s.l[i - 2])));
        check (worst < 2e-3f, "the gain glides: no clicks while it moves (" + fmt (worst * 1000.0f) + " / 1000)");
    }
    return test::finish();
}
