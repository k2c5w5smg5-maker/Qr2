// Offline checks of the wavetable synth's engine (no JUCE needed).
#include "wt/WtEngine.h"
#include "TestUtil.h"

#include <chrono>
#include <memory>
#include <tuple>

using namespace skweepy::wt;
using namespace test;

namespace
{
    constexpr double sr = 48000.0;

    struct Rig
    {
        std::unique_ptr<Engine> owned = std::make_unique<Engine>();       // on the heap: sixteen voices make the engine large
        Engine& e = *owned;
        std::vector<float> l, r;
        Rig()
        {
            e.prepare (sr);
            auto& p = e.params;
            p.osc[0].on = true;  p.osc[0].rand = 0.0f;  p.osc[0].unison = 1;  p.osc[0].level = 0.8f;  p.osc[0].table = 0;  p.osc[0].pos = 0.66f;     // a saw
            for (int k = 1; k < numOsc; ++k) { p.osc[k].on = false;  p.osc[k].rand = 0.0f; }
            p.env[0].attack = 1.0f;  p.env[0].decay = 100.0f;  p.env[0].sustain = 1.0f;  p.env[0].release = 30.0f;
            p.velocity = 0.0f;  p.master = 0.7f;
        }
        void run (double seconds)
        {
            const size_t n = (size_t) (seconds * sr), start = l.size();
            l.resize (start + n);  r.resize (start + n);
            for (size_t done = 0; done < n; done += 256)
                e.render (l.data() + start + done, r.data() + start + done, (int) std::min<size_t> (256, n - done));
        }
        size_t at (double s) const  { return (size_t) (s * sr); }
        size_t now() const          { return l.size(); }
    };

    SlotP slot (int src, int dst, float amount, bool bipolar = false, int aux = sNone)
    {
        SlotP s;  s.src = src;  s.dst = dst;  s.amount = amount;  s.bipolar = bipolar;  s.aux = aux;
        return s;
    }
}

int main()
{
    {   // the built-in tables
        const auto& lib = Library::get();
        bool ok = Library::count() == 16, finite = true, bounded = true;
        for (int t = 0; t < Library::count(); ++t)
        {
            const auto& tb = lib.table (t);
            ok = ok && tb.numFrames >= 32 && ! tb.name.empty();
            for (int f = 0; f < tb.numFrames; ++f)
                for (int m = 0; m < numMips; ++m)
                {
                    const float* d = tb.data (f, m);
                    for (int i = 0; i < mipSize (m); ++i) { finite = finite && std::isfinite (d[i]); bounded = bounded && std::abs (d[i]) <= 1.0f; }
                }
        }
        check (ok, "sixteen built-in tables, each with at least 32 frames");
        check (finite && bounded, "every frame at every mip level is finite and inside full scale");
        check (Library::names().size() == 16 && Library::names()[0] == "Basic Shapes", "the table names are available without building the tables");
    }

    {   // pitch
        Rig t;
        t.e.noteOn (69, 1.0f);  t.run (0.6);
        check (closeTo (pitchHz (t.l, t.at (0.3), sr), 440.0f, 0.6f), "A4 plays at 440 Hz");
        t.e.noteOff (69);  t.run (0.3);
        check (rms (t.l, t.now() - 2400, t.now()) < 1.0e-4f, "note-off releases to silence");
        Rig u;
        u.e.params.osc[0].octave = 1;  u.e.params.osc[0].semi = 7.0f;
        u.e.noteOn (60, 1.0f);  u.run (0.5);
        check (closeTo (pitchHz (u.l, u.at (0.25), sr), 261.63f * 2.0f * 1.4983f, 3.0f), "octave +1 and 7 semitones: C4 plays at 784 Hz");
        Rig b;
        b.e.params.tune = 12.0f;  b.e.params.bendRange = 12.0f;  b.e.setPitchBend (-1.0f);
        b.e.noteOn (69, 1.0f);  b.run (0.6);
        check (closeTo (pitchHz (b.l, b.at (0.3), sr), 440.0f, 1.0f), "master tune +12 and a full bend down over 12 semitones cancel out");
    }

    {   // band-limiting: a saw at 4186 Hz has no energy at the alias frequencies of its upper harmonics
        Rig t;
        t.e.noteOn (108, 1.0f);  t.run (0.6);
        const float f0 = magnitudeAt (t.l, t.at (0.2), 16384, 4186.01, sr);
        float worst = 0.0f;                                           // alias frequencies of the 7th, 8th, 9th ... harmonics, and some in between: all in the audible band
        for (double hz : { 18698.0, 14512.0, 10326.0, 6140.0, 2000.0, 3000.0, 5000.0, 7000.0, 9000.0, 11000.0, 15000.0, 19000.0 })
            worst = std::max (worst, magnitudeAt (t.l, t.at (0.2), 16384, hz, sr));
        std::printf ("      saw at 4186 Hz: fundamental %.3f, strongest alias below 20 kHz %.5f (%.1f dB)\n", (double) f0, (double) worst, 20.0 * std::log10 ((double) worst / f0 + 1.0e-9));
        check (f0 > 0.05f && worst < f0 * 0.001f, "a very high saw has no aliasing in the audible band above -60 dB");
    }

    {   // quality: at 1x oversampling the sound is the same note, level and brightness (and costs about half)
        auto render = [] (int os)
        {
            Rig t;  auto& p = t.e.params;  p.oversample = os;  p.osc[0].unison = 5;  p.osc[0].detune = 0.2f;  p.osc[0].rand = 0.0f;
            p.filt[0].on = true;  p.filt[0].type = fLadder24;  p.filt[0].cutoff = 2500.0f;  p.filt[0].res = 0.3f;
            p.bass.on = true;  p.bass.level = 0.4f;  p.bass.tone = 8000.0f;  p.delayOn = false;
            t.e.noteOn (57, 1.0f);  t.run (0.6);
            return std::make_tuple (rms (t.l, t.at (0.3), t.at (0.6)), magnitudeAt (t.l, t.at (0.3), 8192, 220.0, sr), magnitudeAt (t.l, t.at (0.3), 8192, 1100.0, sr), allFinite (t.l));
        };
        const auto a1 = render (1), a2 = render (2);
        std::printf("      1x vs 2x: rms %.3f / %.3f, fundamental %.3f / %.3f, 5th harmonic %.4f / %.4f\n", (double) std::get<0> (a1), (double) std::get<0> (a2), (double) std::get<1> (a1),
                    (double) std::get<1> (a2), (double) std::get<2> (a1), (double) std::get<2> (a2));
        check (std::get<3> (a1) && std::abs (std::get<0> (a1) / std::get<0> (a2) - 1.0f) < 0.15f && std::abs (std::get<2> (a1) / std::get<2> (a2) - 1.0f) < 0.25f,
              "1x oversampling gives the same level and tone as 2x");
        Rig sw;  sw.e.params.oversample = 2;  sw.e.noteOn (57, 1.0f);  sw.run (0.2);  sw.e.params.oversample = 1;  sw.run (0.2);  sw.e.params.oversample = 2;  sw.run (0.3);
        check (allFinite (sw.l) && peak (sw.l, 0, sw.l.size()) <= 1.0f && closeTo (pitchHz (sw.l, sw.at (0.5) - 1, sr, 60.0, 1000.0) , 220.0f, 1.5f), "switching the quality while a note sounds is safe");
    }

    {   // table position morphs the shape: the first frame is a sine, the last a square
        auto third = [] (float pos)
        {
            Rig t;  t.e.params.osc[0].pos = pos;
            t.e.noteOn (57, 1.0f);  t.run (0.5);
            return magnitudeAt (t.l, t.at (0.2), 16384, 3.0 * 220.0, sr) / std::max (1.0e-6f, magnitudeAt (t.l, t.at (0.2), 16384, 220.0, sr));
        };
        const float sine = third (0.0f), square = third (1.0f);
        std::printf ("      3rd harmonic / fundamental: first frame %.3f, last frame %.3f\n", (double) sine, (double) square);
        check (sine < 0.01f && closeTo (square, 1.0f / 3.0f, 0.05f), "position 0 is a sine and position 1 a square (its 3rd harmonic is a third)");
    }

    {   // unison
        auto level = [] (int n, float detune, float spread, bool& beating, float& corr)
        {
            Rig t;  auto& o = t.e.params.osc[0];  o.unison = n;  o.detune = detune;  o.spread = spread;  o.blend = 1.0f;  o.rand = 0.0f;  o.phase = 0.0f;
            t.e.noteOn (57, 1.0f);  t.run (1.5);
            float lo = 1.0f, hi = 0.0f;
            for (double s = 0.3; s < 1.45; s += 0.02) { const float v = rms (t.l, t.at (s), t.at (s + 0.02)); lo = std::min (lo, v); hi = std::max (hi, v); }
            beating = (hi - lo) / std::max (1.0e-6f, hi) > 0.08f;
            double a = 0, b = 0, c = 0;
            for (size_t i = t.at (0.4); i < t.at (1.4); ++i) { a += (double) t.l[i] * t.r[i]; b += (double) t.l[i] * t.l[i]; c += (double) t.r[i] * t.r[i]; }
            corr = (float) (a / std::sqrt (b * c + 1.0e-12));
            return rms (t.l, t.at (0.3), t.at (1.4));
        };
        bool b1, b7, bw; float c1, c7, cw;
        const float one = level (1, 0.0f, 0.0f, b1, c1), seven = level (7, 0.4f, 0.0f, b7, c7);
        level (7, 0.4f, 1.0f, bw, cw);
        std::printf ("      unison rms: 1 voice %.3f, 7 voices %.3f; L/R correlation: no spread %.3f, full spread %.3f\n", (double) one, (double) seven, (double) c7, (double) cw);
        check (! b1 && b7, "seven detuned voices beat; one voice does not");
        check (seven > one * 0.5f && seven < one * 1.6f, "seven voices are about as loud as one (equal power)");
        check (c7 > 0.99f && cw < 0.9f, "stereo spread decorrelates left and right; none keeps them identical");
    }

    {   // every warp: finite, inside full scale, sounding, and the period is the note's (except sync, which is meant to change it)
        bool ok = true, loud = true, pitched = true;
        for (int w = 0; w < numWarps; ++w)
        {
            Rig t;  auto& o = t.e.params.osc[0];  o.warp[0] = w;  o.warpAmt[0] = 0.7f;  o.warp[1] = (w + 5) % numWarps;  o.warpAmt[1] = 0.4f;
            o.unison = 3;  o.detune = 0.2f;
            t.e.params.osc[1].on = true;  t.e.params.osc[1].table = 4;  t.e.params.osc[2].on = true;  t.e.params.osc[2].table = 10;
            t.e.noteOn (45 + w, 1.0f);  t.run (0.5);
            ok = ok && allFinite (t.l) && allFinite (t.r) && peak (t.l, 0, t.l.size()) <= 1.0f;
            loud = loud && rms (t.l, t.at (0.2), t.at (0.5)) > 0.01f;
        }
        for (int w : { (int) wBendP, (int) wBendM, (int) wAsymP, (int) wPwm, (int) wMirror, (int) wFold, (int) wQuantize })
        {
            Rig t;  auto& o = t.e.params.osc[0];  o.warp[0] = w;  o.warpAmt[0] = 0.6f;
            t.e.noteOn (57, 1.0f);  t.run (0.6);
            const float hz = pitchHz (t.l, t.at (0.3), sr, 60.0, 1000.0);
            if (w != wMirror) pitched = pitched && closeTo (hz, 220.0f, 1.5f);
        }
        check (ok, "all sixteen warps stay finite and inside full scale, even stacked, on three oscillators with unison");
        check (loud, "every warp still sounds");
        check (pitched, "the phase warps keep the note's pitch");
    }

    {   // polyphony and voice allocation
        Rig t;  t.e.params.voices = 16;
        for (int n : { 60, 64, 67 }) t.e.noteOn (n, 1.0f);
        t.run (0.3);
        check (t.e.soundingVoices() == 3, "three keys sound three voices");
        t.e.noteOff (64);  t.run (0.3);
        check (t.e.soundingVoices() == 2, "letting go of one key releases only its voice");

        Rig u;  u.e.params.voices = 6;
        for (int n = 40; n < 52; ++n) { u.e.noteOn (n, 1.0f);  u.run (0.02); }
        u.run (0.2);
        check (u.e.soundingVoices() <= 6 && allFinite (u.l) && peak (u.l, 0, u.l.size()) <= 1.0f, "the voice limit holds: twelve keys over six voices steal the oldest, without blowing up");

        Rig v;  v.e.noteOn (60, 1.0f);  v.run (0.2);  v.e.setSustain (true);  v.e.noteOff (60);  v.run (0.5);
        const float held = rms (v.l, v.now() - 4800, v.now());
        v.e.setSustain (false);  v.run (0.3);
        check (held > 0.05f && rms (v.l, v.now() - 2400, v.now()) < 1.0e-4f, "the sustain pedal holds a released key until it lets go");
    }

    {   // mono, legato, glide
        Rig t;  t.e.params.voiceMode = 1;
        t.e.noteOn (57, 1.0f);  t.run (0.3);  t.e.noteOn (64, 1.0f);  t.run (0.5);
        check (t.e.soundingVoices() == 1 && closeTo (pitchHz (t.l, t.at (0.5), sr), 329.63f, 1.0f), "mono: one voice, the newest note");
        t.e.noteOff (64);  t.run (0.5);
        check (closeTo (pitchHz (t.l, t.at (0.9), sr, 60.0, 1000.0), 220.0f, 1.0f), "mono: letting go of the newest note returns to the one still held");

        Rig g;  g.e.params.voiceMode = 2;  g.e.params.glideMs = 300.0f;  g.e.params.glideMode = 2;
        g.e.noteOn (57, 1.0f);  g.run (0.3);  g.e.noteOn (69, 1.0f);  g.run (0.05);
        const float early = instantHz (g.l, g.now() - 240, sr);
        g.run (1.5);
        const float late = pitchHz (g.l, g.at (1.4), sr);
        std::printf ("      glide 220 -> 440 Hz: after 50 ms %.0f Hz, after a second %.1f Hz\n", (double) early, (double) late);
        check (early > 225.0f && early < 420.0f && closeTo (late, 440.0f, 1.5f), "legato glide slides up to the new note instead of jumping");
    }

    {   // the bass oscillator: one note only, folded into the bass range
        auto bassRig = [] (int shape)
        {
            auto t = std::make_unique<Rig>();
            auto& p = t->e.params;  p.osc[0].on = false;  p.bass.on = true;  p.bass.shape = shape;  p.bass.octave = -1;  p.bass.level = 0.8f;  p.bass.tone = 12000.0f;  p.bass.minHz = 40.0f;
            return t;
        };
        auto t = bassRig (bsSine);
        t->e.noteOn (48, 1.0f);  t->run (0.8);
        check (closeTo (pitchHz (t->l, t->at (0.4), sr, 30.0, 400.0), 65.41f, 0.5f), "bass: C3 an octave down plays 65.4 Hz");

        auto two = bassRig (bsSine);                                      // two keys: the bass plays the last
        two->e.noteOn (48, 1.0f);  two->run (0.1);  two->e.noteOn (55, 1.0f);  two->run (0.7);
        check (closeTo (pitchHz (two->l, two->at (0.5), sr, 30.0, 400.0), 98.0f, 0.8f), "bass: two keys held, it plays only the last (G2 = 98 Hz)");
        auto low = bassRig (bsSine);  low->e.params.bass.priority = 1;
        low->e.noteOn (55, 1.0f);  low->run (0.1);  low->e.noteOn (48, 1.0f);  low->run (0.1);  low->e.noteOn (60, 1.0f);  low->run (0.7);
        check (closeTo (pitchHz (low->l, low->at (0.5), sr, 30.0, 400.0), 65.41f, 0.5f), "bass: with lowest-note priority it stays on the lowest key");
        two->e.noteOff (55);  two->run (0.5);
        check (closeTo (pitchHz (two->l, two->at (1.0), sr, 30.0, 400.0), 65.41f, 0.6f), "bass: letting go of the top key returns to the one still held");

        auto deep = bassRig (bsSine);                                     // C1 an octave down would be 16 Hz: it is folded up into the range
        deep->e.noteOn (24, 1.0f);  deep->run (0.8);
        const float hz = pitchHz (deep->l, deep->at (0.4), sr, 20.0, 400.0);
        std::printf ("      C1, octave -1, minimum 40 Hz: plays %.1f Hz\n", (double) hz);
        check (hz >= 39.0f && hz < 82.0f, "bass: a key that would fall below the minimum is folded up an octave at a time");

        auto poly = bassRig (bsSine);  poly->e.params.osc[0].on = true;
        for (int n : { 48, 52, 55 }) poly->e.noteOn (n, 1.0f);
        poly->run (0.4);
        check (poly->e.soundingVoices() == 3 && poly->e.bassSounding(), "bass: three keys give three voices from the oscillators and still one bass note");

        bool ok = true;
        for (int s = 0; s < numBassShapes; ++s)
        {
            auto b = bassRig (s);  b->e.params.bass.drive = 0.7f;  b->e.params.bass.glide = 80.0f;
            b->e.noteOn (40, 1.0f);  b->run (0.3);  b->e.noteOn (47, 1.0f);  b->run (0.4);
            ok = ok && allFinite (b->l) && peak (b->l, 0, b->l.size()) <= 1.0f && rms (b->l, b->at (0.5), b->at (0.7)) > 0.02f;
        }
        check (ok, "bass: all seven shapes sound, with drive and glide, finite and inside full scale");
        auto off = bassRig (bsSine);  off->e.params.bass.on = false;
        off->e.noteOn (48, 1.0f);  off->run (0.4);
        check (rms (off->l, off->at (0.2), off->at (0.4)) < 1.0e-4f, "bass: switched off, it is silent");
    }

    {   // modulation matrix
        {   // env 2 -> filter cutoff: bright at the start, dull later
            Rig t;  auto& p = t.e.params;
            p.filt[0].on = true;  p.filt[0].type = fLow12;  p.filt[0].cutoff = 300.0f;  p.filt[0].res = 0.1f;
            p.env[1].attack = 1.0f;  p.env[1].decay = 150.0f;  p.env[1].sustain = 0.0f;
            p.slot[0] = slot (sEnv2, filterDest (0, 0), 0.8f);
            t.e.noteOn (45, 1.0f);  t.run (1.0);
            auto high = [&] (double s) { return magnitudeAt (t.l, t.at (s), 2048, 2200.0, sr); };
            std::printf ("      env 2 > cutoff: 2.2 kHz at 10 ms %.4f, at 900 ms %.5f\n", (double) high (0.01), (double) high (0.9));
            check (high (0.01) > high (0.9) * 8.0f, "env 2 > cutoff: the filter opens on the attack and closes again");
        }
        {   // LFO -> pitch (vibrato)
            Rig t;  auto& p = t.e.params;
            p.lfo[0].rate = 5.0f;  p.lfo[0].shape = lsSine;  p.lfo[0].mode = 1;
            p.slot[0] = slot (sLfo1, dPitchAll, 0.05f);                                  // about 1.2 semitones
            t.e.noteOn (69, 1.0f);  t.run (1.0);
            float lo, hi;  hzRange (t.l, t.at (0.3), t.at (1.0), sr, lo, hi);
            std::printf ("      LFO > pitch: %.0f - %.0f Hz around 440\n", (double) lo, (double) hi);
            check (hi - lo > 15.0f && lo > 400.0f && hi < 480.0f, "LFO > pitch: a vibrato of about a semitone each way");
        }
        {   // macro -> table position, and the bipolar flag and aux source
            auto bright = [] (float macro, bool bipolar, int aux, float mod)
            {
                Rig t;  auto& p = t.e.params;  p.osc[0].pos = 0.0f;  p.macro[0] = macro;
                p.slot[0] = slot (sMacro1, oscDest (0, odPos), 1.0f, bipolar, aux);
                t.e.setModWheel (mod);
                t.e.noteOn (57, 1.0f);  t.run (0.5);
                return magnitudeAt (t.l, t.at (0.2), 16384, 3.0 * 220.0, sr) / std::max (1.0e-6f, magnitudeAt (t.l, t.at (0.2), 16384, 220.0, sr));     // 3rd / 1st harmonic
            };
            check (bright (0.0f, false, sNone, 0.0f) < 0.01f && bright (1.0f, false, sNone, 0.0f) > 0.25f, "macro 1 > position: turning the macro sweeps the table from sine to square");
            check (bright (0.5f, true, sNone, 0.0f) < 0.01f, "the bipolar flag centres a unipolar source (macro at half does nothing)");
            check (bright (1.0f, false, sModWheel, 0.0f) < 0.01f && bright (1.0f, false, sModWheel, 1.0f) > 0.25f, "an aux source scales the slot (the mod wheel gates the macro)");
        }
        {   // velocity -> level
            auto lev = [] (float vel)
            {
                Rig t;  t.e.params.velocity = 1.0f;
                t.e.noteOn (57, vel);  t.run (0.4);
                return rms (t.l, t.at (0.2), t.at (0.4));
            };
            check (lev (1.0f) > lev (0.3f) * 2.0f, "velocity scales the level");
        }
        {   // LFO sync and modes
            auto cycles = [] (int mode, int sync, double bpm, double secs)
            {
                Rig t;  auto& p = t.e.params;  p.lfo[0].mode = mode;  p.lfo[0].sync = sync;  p.lfo[0].shape = lsSquare;  p.lfo[0].rate = 3.0f;
                p.slot[0] = slot (sLfo1, oscDest (0, odLevel), -0.5f, false);
                t.e.setTempo (bpm, -1.0);
                t.e.noteOn (57, 1.0f);  t.run (secs);
                float top = 0.0f;
                for (size_t i = t.at (0.1); i + 480 < t.now(); i += 480) top = std::max (top, rms (t.l, i, i + 480));
                int edges = 0; bool lowState = false;
                for (size_t i = t.at (0.1); i + 480 < t.now(); i += 480) { const bool low = rms (t.l, i, i + 480) < 0.5f * top; if (low != lowState) { ++edges; lowState = low; } }
                return edges / 2.0;
            };
            const double synced = cycles (0, 6, 120.0, 2.1), freeHz = cycles (1, 0, 120.0, 2.1);       // 1/4 note at 120 BPM = 2 Hz; free: 3 Hz
            std::printf ("      LFO cycles in 2 s: 1/4 note at 120 BPM %.1f (expect 4), 3 Hz free %.1f (expect 6)\n", synced, freeHz);
            check (closeTo ((float) synced, 4.0f, 1.0f) && closeTo ((float) freeHz, 6.0f, 1.0f), "LFO: tempo sync follows the BPM, and free mode runs at its rate");
        }
    }

    {   // filters
        bool ok = true;
        for (int k = 0; k < numFilterKinds; ++k)
            for (float cut : { 20.0f, 800.0f, 20000.0f })
            {
                Rig t;  auto& p = t.e.params;  p.osc[0].unison = 5;  p.noise.on = true;  p.noise.level = 0.6f;
                p.filt[0].on = true;  p.filt[0].type = k;  p.filt[0].cutoff = cut;  p.filt[0].res = 1.0f;  p.filt[0].drive = 1.0f;
                p.filt[1].on = true;  p.filt[1].type = (k + 3) % numFilterKinds;  p.filt[1].cutoff = cut;  p.filt[1].res = 0.9f;  p.serial = (k & 1) != 0;
                t.e.noteOn (36, 1.0f);  t.run (0.3);
                ok = ok && allFinite (t.l) && peak (t.l, 0, t.l.size()) <= 1.0f;
            }
        check (ok, "all fourteen filters stay finite and inside full scale at extreme settings, in parallel and in series");

        auto tenth = [] (int kind, float cut)
        {
            Rig t;  auto& p = t.e.params;  p.filt[0].on = true;  p.filt[0].type = kind;  p.filt[0].cutoff = cut;  p.filt[0].res = 0.1f;
            t.e.noteOn (45, 1.0f);  t.run (0.5);
            return std::make_pair (magnitudeAt (t.l, t.at (0.2), 16384, 110.0, sr), magnitudeAt (t.l, t.at (0.2), 16384, 1100.0, sr));
        };
        const auto open = tenth (fLow12, 20000.0f), lp = tenth (fLow24, 300.0f), hp = tenth (fHigh12, 900.0f);
        check (lp.second < open.second * 0.05f && lp.first > open.first * 0.5f, "low-pass 24 removes the highs and keeps the fundamental");
        check (hp.first < open.first * 0.1f && hp.second > open.second * 0.5f, "high-pass 12 removes the fundamental and keeps the highs");

        // a comb filter puts peaks at multiples of its frequency and notches between
        Rig c;  auto& p = c.e.params;  p.osc[0].on = false;  p.noise.on = true;  p.noise.level = 0.7f;  p.filt[0].on = true;  p.filt[0].type = fCombP;  p.filt[0].cutoff = 500.0f;  p.filt[0].res = 0.8f;
        c.e.noteOn (60, 1.0f);  c.run (0.5);
        float peaks = 0, between = 0;
        for (int k = 1; k <= 6; ++k) { peaks += magnitudeAt (c.l, c.at (0.2), 16384, 500.0 * k, sr); between += magnitudeAt (c.l, c.at (0.2), 16384, 500.0 * k + 250.0, sr); }
        check (peaks > between * 2.0f, "the comb filter peaks at multiples of its frequency");
    }

    {   // routing: an oscillator can bypass a filter; serial feeds filter 1 into filter 2
        auto tenthOf = [] (bool routeA, bool serial)
        {
            Rig t;  auto& p = t.e.params;  p.osc[1].on = true;  p.osc[1].table = 0;  p.osc[1].pos = 0.66f;  p.osc[1].octave = 0;
            p.filt[0].on = true;  p.filt[0].type = fLow24;  p.filt[0].cutoff = 200.0f;  p.filt[0].route[0] = routeA;  p.filt[0].route[1] = false;  p.filt[0].route[2] = false;  p.filt[0].route[3] = false;
            p.serial = serial;
            t.e.noteOn (45, 1.0f);  t.run (0.5);
            return magnitudeAt (t.l, t.at (0.2), 16384, 1100.0, sr);
        };
        check (tenthOf (false, false) > tenthOf (true, false) * 1.5f, "routing: an oscillator not sent to the filter keeps its highs while the others are filtered");
    }

    {   // modulation of the bass, and a heavy patch for stability and cost
        Rig t;  auto& p = t.e.params;  p.osc[0].on = false;  p.bass.on = true;  p.bass.level = 0.2f;  p.bass.tone = 12000.0f;
        p.slot[0] = slot (sMacro1, dBassLevel, 0.6f);
        t.e.params.macro[0] = 0.0f;  t.e.noteOn (48, 1.0f);  t.run (0.4);
        const float quiet = rms (t.l, t.at (0.2), t.at (0.4));
        t.e.params.macro[0] = 1.0f;  t.run (0.6);
        check (rms (t.l, t.now() - 4800, t.now()) > quiet * 2.0f, "bass level takes modulation (macro 1 > bass level)");
    }
    {
        Rig t;  auto& p = t.e.params;
        for (int k = 0; k < numOsc; ++k)
        {
            auto& o = p.osc[k];  o.on = true;  o.table = k * 5;  o.pos = 0.3f * (k + 1);  o.unison = 16;  o.detune = 0.9f;  o.spread = 1.0f;  o.rand = 1.0f;  o.level = 0.9f;
            o.warp[0] = wSync + k;  o.warpAmt[0] = 0.9f;  o.warp[1] = wFmPrev;  o.warpAmt[1] = 0.8f;
        }
        p.noise.on = true;  p.noise.level = 0.5f;  p.bass.on = true;  p.bass.shape = bsReese;  p.bass.drive = 1.0f;
        p.filt[0].on = true;  p.filt[0].type = fLadder24;  p.filt[0].res = 1.0f;  p.filt[0].drive = 1.0f;
        p.filt[1].on = true;  p.filt[1].type = fCombM;  p.filt[1].res = 1.0f;  p.serial = true;
        for (int i = 0; i < numSlots; ++i) p.slot[i] = slot (sLfo1 + i % 4, i % (numDests - 1) + 1, 1.0f, (i & 1) != 0, i % 5 == 0 ? sEnv2 : sNone);
        for (auto& l : p.lfo) { l.rate = 11.0f; l.mode = 1; l.shape = lsRandom; }
        p.delayOn = true;  p.delayFeedback = 0.9f;  p.delayMix = 1.0f;  p.master = 1.0f;
        for (int n = 30; n < 46; ++n) t.e.noteOn (n, 1.0f);
        const auto t0 = std::chrono::steady_clock::now();
        t.run (3.0);
        const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("      heaviest patch (16 voices x 3 oscillators x 16 unison, every warp and filter): 3.0 s of audio in %.2f s\n", took);
        check (allFinite (t.l) && allFinite (t.r) && peak (t.l, 0, t.l.size()) <= 1.0f && peak (t.r, 0, t.r.size()) <= 1.0f, "the heaviest patch stays finite and inside full scale");
        check (took < 3.0 * 30.0, "the heaviest patch does not hang (the speed is for reading, it depends on the machine)");
    }

    {   // a wind controller's one line (NuRAD, EWI): one legato voice whatever the voice mode, breath for loudness, bite glide, lip vibrato
        Rig t;  auto& p = t.e.params;
        p.osc[0].pos = 0.0f;  p.env[0].attack = 200.0f;  p.velocity = 0.6f;  p.voiceMode = 0;          // a sine with a slow attack, in poly mode
        t.e.setWind (true);  t.e.setBreath (1.0f);
        t.e.windNoteOn (60, 0.8f);  t.run (0.1);
        const float early = rms (t.l, t.at (0.03), t.at (0.05));
        t.run (0.6);
        const float full = rms (t.l, t.at (0.6), t.at (0.7));
        t.e.windSlur (67, 0.2f, 0.0f);  t.run (0.1);
        const float afterSlur = rms (t.l, t.at (0.71), t.at (0.73));
        std::printf ("      wind: tongued, 30-50 ms in %.4f, full %.4f; just after a slur %.4f at %.1f Hz\n", (double) early, (double) full, (double) afterSlur, (double) instantHz (t.l, t.at (0.76), sr));
        check (early < 0.5f * full && full > 0.02f, "wind: a tongued note starts the envelopes");
        check (std::abs (afterSlur / full - 1.0f) < 0.05f && t.e.soundingVoices() == 1 && closeTo (instantHz (t.l, t.at (0.76), sr), 392.0f, 1.0f),
               "wind: a slur moves the pitch at once and restarts nothing: the same level (its velocity is not a step), one voice, in poly mode too");
        t.e.windSlur (60, 0.8f, 300.0f);  t.run (0.09);
        const float gliding = instantHz (t.l, t.now() - 480, sr);
        t.run (1.2);
        check (gliding > 270.0f && gliding < 380.0f && closeTo (instantHz (t.l, t.now() - 2400, sr), 261.63f, 0.5f), "wind: a slur with a glide time slides to the new note");
        t.e.setBreath (0.0f);  t.run (0.3);
        const float noBreath = rms (t.l, t.now() - 2400, t.now());
        t.e.setBreath (1.0f);  t.run (0.2);
        check (noBreath < 1.0e-5f && rms (t.l, t.now() - 2400, t.now()) > 0.9f * full && t.e.soundingVoices() == 1, "wind: no breath is silence, and the held note comes back with the breath");
        t.e.windNoteOff();  t.run (0.4);
        check (t.e.soundingVoices() == 0 && rms (t.l, t.now() - 2400, t.now()) < 1.0e-4f, "wind: the end of the breath releases the voice");

        p.glideMs = 0.0f;  p.glideMode = 0;
        const bool none = closeTo (t.e.windSlurGlideMs (false, 1.0f), 0.0f, 0.001f), bitten = closeTo (t.e.windSlurGlideMs (true, 0.5f), 125.0f, 0.5f);
        p.glideMs = 400.0f;
        const bool upToOwn = closeTo (t.e.windSlurGlideMs (true, 1.0f), 400.0f, 0.5f) && closeTo (t.e.windSlurGlideMs (false, 1.0f), 0.0f, 0.001f);
        p.glideMode = 2;
        const bool presetGlides = closeTo (t.e.windSlurGlideMs (false, 0.0f), 400.0f, 0.5f);
        check (none && bitten && upToOwn && presetGlides, "wind: only the bite glides (up to 250 ms, or the preset's glide time), unless the preset glides by itself");

        Rig v;  v.e.params.osc[0].pos = 0.0f;
        v.e.setWind (true);  v.e.setBreath (1.0f);  v.e.windNoteOn (69, 0.8f);  v.run (0.4);
        float lo, hi;
        hzRange (v.l, v.at (0.2), v.at (0.4), sr, lo, hi);
        const float still = 1200.0f * std::log2 (hi / lo);
        v.e.setLip (1.0f);  v.run (1.0);
        hzRange (v.l, v.at (0.6), v.at (1.4), sr, lo, hi);
        const float swing = 600.0f * std::log2 (hi / lo);
        std::printf ("      wind: the lip at full swings the pitch %.1f cents each way (%.2f without it)\n", (double) swing, (double) still);
        check (still < 0.5f && closeTo (swing, 35.0f, 1.5f), "wind: the lip is a vibrato of 35 cents each way at full, and none at rest");

        Rig b;  auto& q = b.e.params;  q.osc[0].on = false;  q.bass.on = true;  q.bass.tone = 12000.0f;     // the bass oscillator follows the line
        b.e.setWind (true);  b.e.setBreath (1.0f);  b.e.windNoteOn (60, 0.8f);  b.run (0.6);
        const float bass1 = pitchHz (b.l, b.at (0.3), sr, 30.0, 400.0);
        b.e.windSlur (67, 0.8f, 0.0f);  b.run (0.6);
        check (closeTo (bass1, 130.81f, 0.6f) && closeTo (pitchHz (b.l, b.at (0.9), sr, 30.0, 400.0), 196.0f, 0.8f) && b.e.bassSounding(), "wind: the bass oscillator follows the line, note by note");

        Rig k;  k.e.params.osc[0].pos = 0.0f;                                                              // and back to a keyboard
        k.e.setWind (true);  k.e.windNoteOn (60, 0.8f);  k.run (0.2);
        const float waiting = rms (k.l, 0, k.now());                                                       // no breath yet
        k.e.setWind (false);  k.e.noteOn (64, 1.0f);  k.run (0.3);
        const int both = k.e.soundingVoices();
        const float keys = rms (k.l, k.now() - 2400, k.now());
        k.e.noteOff (60);  k.e.noteOff (64);  k.run (0.4);
        check (waiting < 1.0e-6f && both == 2 && keys > 0.02f && k.e.soundingVoices() == 0,
               "wind switched off again: the line's note carries on as a held key, new keys sound without breath, and each lets go at its note-off");
    }

    return finish();
}
