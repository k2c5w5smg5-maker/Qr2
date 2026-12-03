// Offline checks of the sound engine (no JUCE needed).
#include "dsp/SynthEngine.h"
#include "wt/WtLibrary.h"
#include "dsp/WaveFromSample.h"
#include "TestUtil.h"

#include <memory>

using namespace skweepy;
using namespace test;

namespace
{
    constexpr double sr = 48000.0;
    constexpr size_t sec = 48000;

    struct Rig
    {
        // the engine lives on the heap: with eight voices it is about 19 KB, and dozens of rigs as locals of main()
        // overflow the 1 MB stack that Windows gives a program
        std::unique_ptr<Engine> owned = std::make_unique<Engine>();
        Engine& e = *owned;
        std::vector<float> l, r;

        // each oscillator's four envelopes (they must outlive their use by the engine)
        std::unique_ptr<std::array<EnvSet, numOscs>> sets = []
        {
            auto all = std::make_unique<std::array<EnvSet, numOscs>>();
            for (auto& set : *all) { for (auto& sh : set.shape) sh = EnvShape::standard(); set.prepare(); }
            return all;
        }();

        Rig()                               { e.prepare (sr); for (int k = 0; k < numOscs; ++k) e.setEnvelopes (k, &(*sets)[(size_t) k]); }
        void envelope (int osc, int env, const EnvShape& shape, EnvTarget target, float amount)
        {
            auto& set = (*sets)[(size_t) osc];
            set.shape[env] = shape;
            set.prepare();
            e.params.envTarget[osc][env] = target;
            e.params.envAmount[osc][env] = amount;
        }
        void run (double seconds)
        {
            const size_t n = (size_t) (seconds * sr), start = l.size();
            l.resize (start + n);
            r.resize (start + n);
            for (size_t done = 0; done < n; done += 256)         // realistic block size
                e.render (l.data() + start + done, r.data() + start + done, (int) std::min<size_t> (256, n - done));
        }
        size_t at (double seconds) const    { return (size_t) (seconds * sr); }
        size_t now() const                  { return l.size(); }
    };

    std::vector<float> sawShape()
    {
        std::vector<float> s (128);
        for (size_t i = 0; i < s.size(); ++i) s[i] = 2.0f * (float) i / 127.0f - 1.0f;
        return s;
    }
}

int main()
{
    {   // Init patch: a plain sine whose loudness follows breath
        Rig t;
        t.e.setBreath (0.0f);
        t.e.noteOn (69, 1.0f, false);
        t.run (1.0);                    // held, no air
        t.e.setBreath (0.3f);  t.run (1.0);
        t.e.setBreath (1.0f);  t.run (1.0);
        const float silent = rms (t.l, t.at (0.5), t.at (1.0)), soft = rms (t.l, t.at (1.5), t.at (2.0)), loud = rms (t.l, t.at (2.5), t.at (3.0));
        std::printf ("      init: silent=%g soft=%g loud=%g\n", silent, soft, loud);
        check (allFinite (t.l), "init patch output is finite");
        check (t.e.isBreathDriven(), "a note with fresh breath data is breath-driven");
        check (silent < 1.0e-4f, "held note with zero breath is silent");
        check (soft > 0.02f && loud > soft * 2.5f, "more breath is louder");
        check (closeTo (pitchHz (t.l, t.at (2.5), sr), 440.0f, 0.5f), "A4 plays at 440 Hz");
        const float fundamental = magnitudeAt (t.l, t.at (2.5), 16384, 440.0, sr);
        const float second = magnitudeAt (t.l, t.at (2.5), 16384, 880.0, sr), third = magnitudeAt (t.l, t.at (2.5), 16384, 1320.0, sr);
        std::printf ("      init: fundamental=%g h2=%g h3=%g\n", fundamental, second, third);
        check (closeTo (fundamental, 0.5f, 0.02f), "full breath sine sits at the master volume (-6 dB)");
        check (second < fundamental * 0.003f && third < fundamental * 0.003f, "the init sound is a clean sine");
        check (std::abs (t.l[t.at (2.7)] - t.r[t.at (2.7)]) < 1.0e-6f, "dry signal is centred");
        t.e.noteOff();  t.run (1.0);
        check (rms (t.l, t.at (3.5), t.at (4.0)) < 1.0e-4f, "note-off silences the voice");
    }

    {   // keyboards: no breath data at all -> velocity plays the note
        Rig t;
        t.e.noteOn (60, 0.8f, false);
        t.run (1.0);
        check (! t.e.isBreathDriven() && rms (t.l, t.at (0.5), t.at (1.0)) > 0.1f, "without breath data, velocity drives the note");
        Rig q;
        q.e.noteOn (60, 0.25f, false);
        q.run (1.0);
        check (rms (q.l, q.at (0.5), q.at (1.0)) < rms (t.l, t.at (0.5), t.at (1.0)) * 0.5f, "softer velocity is quieter");
        t.e.noteOff();  t.run (1.0);
        check (rms (t.l, t.at (1.6), t.at (2.0)) < 1.0e-4f, "velocity note releases to silence");

        // ...and a breath controller taking over mid-note wins
        t.e.noteOn (60, 0.8f, false);  t.run (0.5);
        t.e.setBreath (0.1f);          t.run (0.5);
        check (t.e.isBreathDriven(), "breath arriving during a note takes over");
        check (rms (t.l, t.at (2.8), t.at (3.0)) < 0.06f, "level then follows the (low) breath, not the velocity");
    }

    {   // stale breath must not silence the on-screen keyboard
        Rig t;
        t.e.setBreath (0.0f);
        t.run (1.0);                    // a second passes with no breath activity
        t.e.noteOn (60, 0.8f, false);
        t.run (0.5);
        check (! t.e.isBreathDriven() && rms (t.l, t.at (1.2), t.at (1.5)) > 0.1f, "after the wind controller goes quiet, keys play by velocity");
    }

    {   // every waveform: right pitch, sensible level
        const Wave waves[] = { Wave::triangle, Wave::saw, Wave::square, Wave::custom };
        const char* names[] = { "triangle", "saw", "square", "custom (drawn)" };
        auto table = std::make_unique<Wavetable>();
        const auto shape = sawShape();
        table->build (shape.data(), (int) shape.size());

        for (int w = 0; w < 4; ++w)
        {
            Rig t;
            t.e.setWavetable (0, table.get());
            t.e.params.osc[0].wave = waves[w];
            t.e.setBreath (1.0f);
            t.e.noteOn (69, 1.0f, false);
            t.run (1.5);
            const float hz = pitchHz (t.l, t.at (0.8), sr), level = rms (t.l, t.at (0.8), t.at (1.5));
            std::printf ("      %-15s pitch=%.2f Hz rms=%.3f peak=%.3f\n", names[w], (double) hz, (double) level, (double) peak (t.l, 0, t.l.size()));
            char msg[96];
            std::snprintf (msg, sizeof msg, "%s wave plays A4 in tune", names[w]);
            check (closeTo (hz, 440.0f, 1.0f), msg);
            std::snprintf (msg, sizeof msg, "%s wave has a healthy level and no clipping", names[w]);
            check (level > 0.12f && peak (t.l, 0, t.l.size()) <= 1.0f && allFinite (t.l), msg);
        }

        // band-limiting: a drawn saw played high must not fold harmonics back into the bass
        Rig t;
        t.e.setWavetable (0, table.get());
        t.e.params.osc[0].wave = Wave::custom;
        t.e.setBreath (1.0f);
        t.e.noteOn (103, 1.0f, false);              // G7, 3136 Hz
        t.run (1.0);
        const float fund = magnitudeAt (t.l, t.at (0.5), 16384, 3135.96, sr);
        float worst = 0.0f;
        for (double f = 200.0; f < 3000.0; f += 137.0) worst = std::max (worst, magnitudeAt (t.l, t.at (0.5), 16384, f, sr));
        std::printf ("      high custom saw: fundamental=%g, worst alias below it=%g\n", fund, worst);
        check (worst < fund * 0.01f, "drawn wave stays alias-free when played high (better than -40 dB)");

        // an untouched (flat) drawing is silent rather than noise
        std::vector<float> flat (128, 0.0f);
        table->build (flat.data(), 128);
        Rig f;
        f.e.setWavetable (0, table.get());
        f.e.params.osc[0].wave = Wave::custom;
        f.e.setBreath (1.0f);
        f.e.noteOn (60, 1.0f, false);
        f.run (0.5);
        check (allFinite (f.l) && rms (f.l, 0, f.l.size()) < 1.0e-4f, "a flat drawn wave is silent, not garbage");
    }

    {   // three oscillators, each switchable
        Rig t;
        t.e.setBreath (1.0f);
        t.e.noteOn (57, 1.0f, false);
        t.run (1.0);
        const float one = magnitudeAt (t.l, t.at (0.5), 16384, 110.0, sr);          // osc 3 lives an octave down
        t.e.params.osc[2].on = true;   t.run (1.0);
        const float withSub = magnitudeAt (t.l, t.at (1.5), 16384, 110.0, sr);
        t.e.params.osc[2].on = false;  t.run (1.0);
        const float off = magnitudeAt (t.l, t.at (2.5), 16384, 110.0, sr);
        std::printf ("      110 Hz component: osc3 off=%g on=%g off again=%g\n", one, withSub, off);
        check (one < 0.005f && withSub > 0.1f && off < 0.005f, "oscillator 3 can be switched on and off");
        t.e.params.osc[0].on = false;  t.run (1.0);
        check (rms (t.l, t.at (3.5), t.at (4.0)) < 1.0e-4f, "all oscillators off is silent");
    }

    {   // filter: on/off and types
        auto tenthHarmonic = [] (bool on, FilterType type, float cutoff)
        {
            Rig t;
            t.e.params.osc[0].wave = Wave::saw;
            t.e.params.filterOn = on;
            t.e.params.filterType = type;
            t.e.params.cutoffHz = cutoff;
            t.e.params.keyTrack = 0.0f;
            t.e.params.breathToCutoff = 0.0f;
            t.e.params.resonance = 0.1f;
            t.e.setBreath (1.0f);
            t.e.noteOn (45, 1.0f, false);           // A2 = 110 Hz
            t.run (1.0);
            struct R { float fundamental, tenth; };
            return R { magnitudeAt (t.l, 24000, 16384, 110.0, sr), magnitudeAt (t.l, 24000, 16384, 1100.0, sr) };
        };
        const auto open = tenthHarmonic (false, FilterType::ladder24, 300.0f);
        const auto ladder = tenthHarmonic (true, FilterType::ladder24, 300.0f);
        const auto lp12 = tenthHarmonic (true, FilterType::lowPass12, 300.0f);
        const auto hp = tenthHarmonic (true, FilterType::highPass12, 2000.0f);
        const auto bp = tenthHarmonic (true, FilterType::bandPass12, 1100.0f);
        const auto notch = tenthHarmonic (true, FilterType::notch12, 110.0f);
        std::printf ("      saw 110 Hz  (fundamental, 10th): off %.3f %.4f | ladder %.3f %.5f | lp12 %.3f %.5f | hp %.4f %.4f | bp %.4f %.4f | notch %.4f %.4f\n",
                     open.fundamental, open.tenth, ladder.fundamental, ladder.tenth, lp12.fundamental, lp12.tenth,
                     hp.fundamental, hp.tenth, bp.fundamental, bp.tenth, notch.fundamental, notch.tenth);
        check (open.tenth > 0.02f, "filter off leaves the saw bright");
        check (ladder.tenth < open.tenth * 0.02f && ladder.fundamental > 0.15f, "ladder low-pass removes highs steeply and keeps the bass");
        check (lp12.tenth < open.tenth * 0.2f && lp12.tenth > ladder.tenth * 2.0f, "12 dB low-pass is gentler than the ladder");
        check (hp.fundamental < open.fundamental * 0.05f, "high-pass removes the fundamental");
        check (bp.fundamental < open.fundamental * 0.3f && bp.tenth > open.tenth * 0.7f, "band-pass keeps its centre and thins out the bass");
        check (notch.fundamental < open.fundamental * 0.2f && notch.tenth > open.tenth * 0.5f, "notch removes its centre and keeps the rest");
    }

    {   // breath and the filter envelope both open the filter
        auto brightness = [] (float breath, float envAmount, double atSeconds)
        {
            Rig t;
            t.e.params.osc[0].wave = Wave::saw;
            t.e.params.filterOn = true;
            t.e.params.cutoffHz = 200.0f;
            t.e.params.keyTrack = 0.0f;
            t.e.params.breathToCutoff = 0.5f;
            t.envelope (0, 0, EnvShape::fromAdsr (2.0f, 150.0f, 0.0f, 150.0f), EnvTarget::cutoff, envAmount);
            t.e.params.dynamics = Dynamics::breath;
            t.e.setBreath (breath);
            t.e.noteOn (45, 1.0f, false);
            t.run (1.5);
            return magnitudeAt (t.l, t.at (atSeconds), 2048, 1100.0, sr) / std::max (1.0e-9f, magnitudeAt (t.l, t.at (atSeconds), 2048, 110.0, sr));
        };
        const float softTone = brightness (0.3f, 0.0f, 1.0), loudTone = brightness (1.0f, 0.0f, 1.0);
        const float pluckEarly = brightness (0.3f, 0.6f, 0.01), pluckLate = brightness (0.3f, 0.6f, 1.0);
        std::printf ("      brightness (10th/1st): soft %.4f loud %.4f | env early %.4f late %.4f\n", softTone, loudTone, pluckEarly, pluckLate);
        check (loudTone > softTone * 5.0f, "blowing harder brightens the tone");
        check (pluckEarly > pluckLate * 5.0f, "filter envelope gives a bright pluck that decays");
    }

    {   // breakpoint envelopes: the shape in time, the sustain point, the release, a loop, tempo sync
        EnvShape s;
        s.add (0.0f, 0.0f, 0.0f);  s.add (0.1f, 1.0f, 0.0f);  s.add (0.2f, 0.5f, 0.0f);  s.add (0.4f, 0.0f, 0.0f);
        s.sustain = 2;
        EnvSet set;  set.shape[0] = s;  set.prepare();
        EnvRunner run;
        run.noteOn (set.shape[0]);
        const double step = 1.0 / sr;
        const float smooth = 1.0f - std::exp (-1.0f / (0.0007f * (float) sr));
        std::vector<float> v;
        for (int i = 0; i < (int) sr; ++i) v.push_back (run.tick (set.shape[0], set.k[0], step, smooth));
        run.noteOff (set.shape[0]);
        for (int i = 0; i < (int) sr / 2; ++i) v.push_back (run.tick (set.shape[0], set.k[0], step, smooth));
        const auto at = [&] (double t) { return v[(size_t) (t * sr)]; };
        std::printf ("      envelope: %.3f at 50 ms, %.3f at 100 ms, %.3f at 150 ms, %.3f held, %.3f 100 ms into the release, %.3f after it\n",
                     (double) at (0.05), (double) at (0.1), (double) at (0.15), (double) at (0.9), (double) at (1.1), (double) at (1.3));
        check (closeTo (at (0.05), 0.5f, 0.03f) && closeTo (at (0.1), 1.0f, 0.03f) && closeTo (at (0.15), 0.75f, 0.03f),
               "a breakpoint envelope follows its points in time");
        check (closeTo (at (0.9), 0.5f, 0.01f), "it waits at the sustain point while the note is held");
        check (closeTo (at (1.1), 0.25f, 0.03f) && at (1.3) < 0.01f, "released, it plays on from the sustain point to the end");

        EnvShape bent = s;  bent.curve[1] = 0.8f;
        check (bent.valueAt (0.05f) > s.valueAt (0.05f) + 0.2f, "a positive curve moves fast first");

        EnvShape loop;                                  // up and down every 100 ms while held
        loop.add (0.0f, 0.0f, 0.0f);  loop.add (0.05f, 1.0f, 0.0f);  loop.add (0.1f, 0.0f, 0.0f);
        loop.sustain = 2;  loop.loop = 0;
        EnvSet ls;  ls.shape[0] = loop;  ls.prepare();
        EnvRunner lr;
        lr.noteOn (ls.shape[0]);
        int peaks = 0;  float prev = 0.0f;  bool rising = true;
        for (int i = 0; i < (int) sr; ++i)
        {
            const float x = lr.tick (ls.shape[0], ls.k[0], step, smooth);
            if (rising && x < prev - 1.0e-4f) { ++peaks; rising = false; }
            if (! rising && x > prev + 1.0e-4f) rising = true;
            prev = x;
        }
        std::printf ("      loop: %d peaks in one second (100 ms loop)\n", peaks);
        check (peaks >= 9 && peaks <= 11, "a loop repeats between the loop point and the sustain point while held");

        // synced to the tempo: a rise over one quarter note takes 0.5 s at 120 BPM and 1 s at 60 BPM
        const auto riseTime = [] (double bpm)
        {
            Rig t;
            EnvShape q;  q.add (0.0f, 0.0f, 0.0f);  q.add (1.0f, 1.0f, 0.0f);  q.sustain = 1;  q.sync = true;
            t.envelope (0, 0, q, EnvTarget::level, 1.0f);
            t.e.setTempo (bpm, -1.0);
            t.e.noteOn (69, 1.0f, false);
            t.run (1.5);
            const float full = rms (t.l, t.at (1.3), t.at (1.45));
            for (double at = 0.0; at < 1.5; at += 0.01)
                if (rms (t.l, t.at (at), t.at (at + 0.01)) > 0.5f * full) return at;
            return 99.0;
        };
        const double fast = riseTime (120.0), slow = riseTime (60.0);
        std::printf ("      synced level envelope reaches half level after %.2f s at 120 BPM, %.2f s at 60 BPM\n", fast, slow);
        check (closeTo ((float) fast, 0.25f, 0.03f) && closeTo ((float) slow, 0.5f, 0.03f), "a synced envelope follows the host tempo");
    }

    {   // each oscillator has its own filter: an envelope opens one oscillator's filter and not the other's
        const auto split = [] (int opened)
        {
            Rig t;
            auto& p = t.e.params;
            p.osc[0].wave = Wave::saw;  p.osc[1] = { true, Wave::saw, 1.0f, 1.0f, 0.0f };   // a semitone up, so their harmonics part
            p.filterOn = true;  p.cutoffHz = 250.0f;  p.keyTrack = 0.0f;  p.breathToCutoff = 0.0f;
            EnvShape flat;  flat.add (0.0f, 1.0f, 0.0f);  flat.add (0.01f, 1.0f, 0.0f);  flat.sustain = 1;
            t.envelope (opened, 0, flat, EnvTarget::cutoff, 0.6f);
            t.e.noteOn (45, 1.0f, false);
            t.run (1.0);
            const float first = magnitudeAt (t.l, t.at (0.4), 24000, 1100.0, sr);            // oscillator 1's 10th harmonic
            const float second = magnitudeAt (t.l, t.at (0.4), 24000, 116.5409 * 10.0, sr);  // oscillator 2's
            return second / std::max (1.0e-9f, first);
        };
        const float secondOpen = split (1), firstOpen = split (0);
        std::printf ("      per-oscillator filters: 10th harmonic of osc 2 / osc 1 = %.2f with osc 2's filter opened, %.3f with osc 1's\n",
                     (double) secondOpen, (double) firstOpen);
        check (secondOpen > 5.0f && firstOpen < 0.2f, "each oscillator's envelopes move its own filter only");
    }

    {   // amp ADSR
        Rig t;
        t.e.params.ampAttack = 400.0f;
        t.e.params.ampDecay = 300.0f;
        t.e.params.ampSustain = 0.25f;
        t.e.params.ampRelease = 500.0f;
        t.e.noteOn (69, 1.0f, false);
        t.run (2.0);
        const float early = rms (t.l, t.at (0.04), t.at (0.08)), top = rms (t.l, t.at (0.38), t.at (0.44)), sustain = rms (t.l, t.at (1.8), t.at (2.0));
        t.e.noteOff();
        t.run (1.5);
        const float tail = rms (t.l, t.at (2.1), t.at (2.15)), gone = rms (t.l, t.at (3.2), t.at (3.5));
        std::printf ("      adsr: early %.3f top %.3f sustain %.3f tail %.3f gone %.5f\n", early, top, sustain, tail, gone);
        check (early < top * 0.35f, "attack ramps up over the attack time");
        check (closeTo (sustain / top, 0.25f, 0.06f), "decay settles at the sustain level");
        check (tail > sustain * 0.3f && gone < 1.0e-3f, "release fades out over the release time");
    }

    {   // glide
        Rig t;
        t.e.params.glideMode = GlideMode::legato;
        t.e.params.glideMs = 600.0f;
        t.e.setBreath (1.0f);
        t.e.noteOn (57, 1.0f, false);   t.run (0.5);
        t.e.noteOn (69, 1.0f, true);    t.run (0.12);
        const size_t mid = t.l.size();
        t.run (1.5);
        const float during = pitchHz (t.l, mid, sr), after = pitchHz (t.l, t.at (1.8), sr);
        std::printf ("      glide: during %.1f Hz, after %.1f Hz\n", during, after);
        check (during > 235.0f && during < 420.0f, "legato glide passes through the pitches in between");
        check (closeTo (after, 440.0f, 1.0f), "glide arrives on the new note");

        Rig c;                                           // controller mode: only when the bite sensor asks
        c.e.params.glideMs = 600.0f;
        c.e.setBreath (1.0f);
        c.e.noteOn (57, 1.0f, false);   c.run (0.5);
        c.e.noteOn (69, 1.0f, true);    c.run (0.3);
        check (closeTo (pitchHz (c.l, c.at (0.52), sr), 440.0f, 2.0f), "no glide until the controller asks for it");
        c.e.setControllerGlide (true, 1.0f);
        c.e.noteOn (57, 1.0f, true);    c.run (0.12);
        const size_t cm = c.l.size();
        c.run (0.5);
        const float biting = pitchHz (c.l, cm, sr);
        check (biting > 230.0f && biting < 420.0f, "bite-sensor glide slides between slurred notes");
    }

    {   // pitch bend and vibrato
        Rig t;
        t.e.setBreath (1.0f);
        t.e.noteOn (69, 1.0f, false);
        t.e.setPitchBendSemitones (2.0f);
        t.run (1.0);
        check (closeTo (pitchHz (t.l, t.at (0.5), sr), 493.88f, 0.7f), "+2 semitones of bend reaches B4");
        t.e.setPitchBendSemitones (0.0f);
        t.e.params.octave = -2;
        t.run (1.0);
        check (closeTo (pitchHz (t.l, t.at (1.5), sr), 110.0f, 0.3f), "octave -2 plays two octaves down");
    }

    {   // effects
        Rig t;
        t.e.params.delayOn = true;
        t.e.params.delayTimeMs = 300.0f;
        t.e.params.delayMix = 0.5f;
        t.e.params.delayFeedback = 0.0f;
        t.e.setBreath (1.0f);
        t.e.noteOn (69, 1.0f, false);   t.run (0.1);
        t.e.noteOff();                  t.run (1.0);
        const float gap = rms (t.l, t.at (0.25), t.at (0.29)), echo = rms (t.l, t.at (0.32), t.at (0.39));
        std::printf ("      delay: gap %.5f echo %.4f\n", gap, echo);
        check (gap < 0.002f && echo > 0.02f, "delay repeats the note after the delay time");

        Rig f;
        f.e.params.osc[0].wave = Wave::saw;
        f.e.params.flangerOn = true;
        f.e.setBreath (1.0f);
        f.e.noteOn (57, 1.0f, false);   f.run (2.0);
        double diff = 0.0;
        for (size_t i = f.at (1.0); i < f.at (2.0); ++i) diff += std::abs (f.l[i] - f.r[i]);
        check (diff / (double) sec > 0.01, "flanger widens the sound into stereo");
        check (allFinite (f.l) && allFinite (f.r), "flanger output is finite");

        Rig o;                          // effects off must be exactly dry
        o.e.setBreath (1.0f);
        o.e.noteOn (57, 1.0f, false);   o.run (0.5);
        double d2 = 0.0;
        for (size_t i = 0; i < o.l.size(); ++i) d2 += std::abs (o.l[i] - o.r[i]);
        check (d2 == 0.0, "with effects off, left and right are identical");
    }

    {   // a recording becomes a wave shape
        static constexpr int points = 128;          // static: usable inside the lambda below without capturing (MSVC)
        const double rate = 44100.0;
        auto harmonic = [] (const float* shape, int h)      // magnitude of harmonic h of one cycle
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < points; ++i)
            {
                const double ph = 2.0 * 3.14159265358979 * h * i / points;
                re += shape[i] * std::cos (ph);
                im -= shape[i] * std::sin (ph);
            }
            return 2.0 * std::sqrt (re * re + im * im) / points;
        };

        // a 196 Hz tone with a 2nd harmonic at half level, a plucked attack, a little noise, then a fade
        std::vector<float> rec ((size_t) (rate * 3.0));
        uint32_t seed = 1;
        for (size_t i = 0; i < rec.size(); ++i)
        {
            const double t = (double) i / rate;
            const double env = std::min (1.0, t / 0.02) * (t < 2.0 ? 1.0 : std::max (0.0, 1.0 - (t - 2.0)));
            seed = seed * 1664525u + 1013904223u;
            const double noise = ((double) (int32_t) seed / 2147483648.0) * 0.01;
            rec[i] = (float) (env * (0.6 * std::sin (2.0 * 3.14159265358979 * 196.0 * t)
                                   + 0.3 * std::sin (2.0 * 3.14159265358979 * 392.0 * t + 0.7)) + noise);
        }
        float shape[points] = {};
        const auto found = extractCycle (rec.data(), (int) rec.size(), rate, shape, points);
        const double h1 = harmonic (shape, 1), h2 = harmonic (shape, 2), h3 = harmonic (shape, 3);
        std::printf ("      from a recording: %.2f Hz (confidence %.2f), harmonics %.3f %.3f %.3f, starts at %.3f\n",
                     (double) found.hz, (double) found.confidence, h1, h2, h3, (double) shape[0]);
        check (found.kind == CycleResult::Kind::pitched && closeTo (found.hz, 196.0f, 0.5f), "finds the pitch of a recording");
        check (std::abs (h2 / h1 - 0.5) < 0.05 && h3 < h1 * 0.03, "the extracted cycle has the recording's harmonics");
        float pk = 0.0f;
        for (float v : shape) pk = std::max (pk, std::abs (v));
        check (closeTo (pk, 0.95f, 0.001f) && std::abs (shape[0]) < 0.08f, "the cycle is normalised and starts at a zero crossing");

        // the extracted cycle plays back as a clean tone at the played pitch
        auto table = std::make_unique<Wavetable>();
        table->build (shape, points);
        Rig t;
        t.e.setWavetable (1, table.get());
        t.e.params.osc[0].on = false;
        t.e.params.osc[1] = { true, Wave::custom, 1.0f, 0.0f, 0.0f };
        t.e.setBreath (1.0f);
        t.e.noteOn (69, 1.0f, false);
        t.run (1.0);
        check (closeTo (pitchHz (t.l, t.at (0.5), sr), 440.0f, 1.0f), "a wave made from a recording plays in tune on oscillator 2");

        // no clear pitch: a slice; silence: refused
        for (size_t i = 0; i < rec.size(); ++i) { seed = seed * 1664525u + 1013904223u; rec[i] = (float) ((double) (int32_t) seed / 2147483648.0) * 0.5f; }
        const auto noise = extractCycle (rec.data(), (int) rec.size(), rate, shape, points);
        check (noise.kind == CycleResult::Kind::slice, "noise gives a slice instead of a pitch");
        std::fill (rec.begin(), rec.end(), 0.0f);
        check (extractCycle (rec.data(), (int) rec.size(), rate, shape, points).kind == CycleResult::Kind::silent, "a silent file is refused");
        check (extractCycle (rec.data(), 10, rate, shape, points).kind == CycleResult::Kind::silent, "a tiny file is refused");
    }

    {   // oscillator 1, the tongue: a wavetable synth with up to four voices
        const auto tableRig = [] (Rig& t, int table, float position)
        {
            auto& p = t.e.params;
            p.osc[0].on = true;  p.osc[0].wave = Wave::wavetable;  p.osc[0].level = 1.0f;  p.osc[1].on = false;  p.osc[2].on = false;
            p.wtTable = table;  p.wtPosition = position;
            t.e.setBreath (1.0f);
        };
        // how bright: the share of the level above the 4th harmonic, from the difference signal (a crude high-pass)
        const auto brightness = [] (const Rig& t, size_t from, size_t to)
        {
            double d = 0.0, a = 0.0;
            for (size_t i = from + 1; i < to; ++i) { const double x = t.l[i] - t.l[i - 1]; d += x * x; a += (double) t.l[i] * t.l[i]; }
            return (float) std::sqrt (d / std::max (1.0e-12, a));
        };
        {   // every table plays at the note's pitch, at a sensible level, finite
            bool ok = true;
            for (int table = 0; table < wt::Library::count(); ++table)
            {
                Rig t;  tableRig (t, table, 0.5f);  t.e.noteOn (57, 1.0f, false);  t.run (0.8);
                const float hz = pitchHz (t.l, t.at (0.3), sr), level = rms (t.l, t.at (0.3), t.at (0.7));
                if (! allFinite (t.l) || level < 0.03f || peak (t.l, 0, t.l.size()) > 1.0f || ! closeTo (hz, 220.0f, 2.5f))
                {
                    std::printf ("      table %d: %.2f Hz, rms %.3f\n", table, (double) hz, (double) level);
                    ok = false;
                }
            }
            check (ok, "every wavetable plays in tune at a sensible level");
        }
        {   // Position moves through the table: Basic Shapes goes from a sine to a square
            Rig a, b2;  tableRig (a, 0, 0.0f);  tableRig (b2, 0, 1.0f);
            a.e.noteOn (57, 1.0f, false);  a.run (0.8);  b2.e.noteOn (57, 1.0f, false);  b2.run (0.8);
            const float dull = brightness (a, a.at (0.3), a.at (0.7)), bright = brightness (b2, b2.at (0.3), b2.at (0.7));
            std::printf ("      Basic Shapes: brightness %.3f at the first frame, %.3f at the last\n", (double) dull, (double) bright);
            check (bright > dull * 3.0f, "Position moves through the table (sine to square)");
        }
        {   // an envelope to Position sweeps the table, so the attack is brighter than the held note
            Rig t;  tableRig (t, 0, 0.0f);
            t.envelope (0, 1, EnvShape::fromAdsr (1.0f, 150.0f, 0.0f, 150.0f), EnvTarget::position, 1.0f);
            t.e.noteOn (57, 1.0f, false);  t.run (1.0);
            const float early = brightness (t, t.at (0.005), t.at (0.03)), late = brightness (t, t.at (0.7), t.at (0.95));
            check (early > late * 2.0f, "an envelope to Position sweeps the wavetable");
        }
        {   // voices: one to four, spread apart by Detune; the level stays about the same
            Rig one, four;  tableRig (one, 3, 0.6f);  tableRig (four, 3, 0.6f);
            four.e.params.wtVoices = 4;  four.e.params.wtDetune = 25.0f;
            one.e.noteOn (57, 1.0f, false);  one.run (2.0);  four.e.noteOn (57, 1.0f, false);  four.run (2.0);
            const float l1 = rms (one.l, one.at (0.3), one.at (1.9)), l4 = rms (four.l, four.at (0.3), four.at (1.9));
            float lo = 1.0f, hi = 0.0f;
            for (double at = 0.3; at < 1.9; at += 0.02) { const float m = magnitudeAt (four.l, four.at (at), 960, 220.0, sr); lo = std::min (lo, m); hi = std::max (hi, m); }
            std::printf ("      voices: rms %.3f with one, %.3f with four (spread 25 ct); the fundamental moves %.3f .. %.3f\n",
                         (double) l1, (double) l4, (double) lo, (double) hi);
            check (allFinite (four.l) && peak (four.l, 0, four.l.size()) <= 1.0f && l4 > l1 * 0.5f && l4 < l1 * 1.6f, "four voices keep about the same level");
            check (hi > lo * 1.5f, "spread voices beat against each other (a wide, chorused sound)");
            Rig zero;  tableRig (zero, 3, 0.6f);  zero.e.params.wtVoices = 4;  zero.e.params.wtDetune = 0.0f;
            zero.e.noteOn (57, 1.0f, false);  zero.run (1.0);
            check (allFinite (zero.l) && closeTo (pitchHz (zero.l, zero.at (0.3), sr), 220.0f, 2.0f), "four voices at zero detune are still in tune");
        }
        {   // the Growl bends the wavetable too, and everything at its extreme stays finite
            Rig x;  tableRig (x, 8, 1.0f);
            auto& p = x.e.params;  p.wtVoices = 4;  p.wtDetune = 50.0f;  p.fmAmount = 1.0f;  p.grit = 1.0f;
            p.lfoOn = true;  p.lfoToFm = 1.0f;  p.osc[0].semis = 24.0f;
            x.envelope (0, 0, EnvShape::fromAdsr (1.0f, 100.0f, 1.0f, 100.0f), EnvTarget::position, -1.0f);
            x.envelope (0, 1, EnvShape::fromAdsr (1.0f, 100.0f, 1.0f, 100.0f), EnvTarget::growl, 1.0f);
            x.envelope (0, 2, EnvShape::fromAdsr (1.0f, 100.0f, 1.0f, 100.0f), EnvTarget::pitch, 1.0f);
            x.e.noteOn (108, 1.0f, false);  x.run (1.0);
            check (allFinite (x.l) && peak (x.l, 0, x.l.size()) <= 1.0f, "the wavetable at its extremes stays finite and within full scale");
        }
    }

    {   // the LFO and the growl tools (the Growl, the Vowel filter, Grit)
        const auto mag = [] (Rig& t, double hz) { return magnitudeAt (t.l, t.at (0.5), 24000, hz, sr); };

        {   // LFO to cutoff: the level of a filtered saw moves at the LFO's rate
            Rig t;
            t.e.params.osc[0].wave = Wave::saw;  t.e.params.filterOn = true;  t.e.params.cutoffHz = 300.0f;  t.e.params.breathToCutoff = 0.0f;
            t.e.params.lfoOn = true;  t.e.params.lfoRateHz = 4.0f;  t.e.params.lfoToCutoff = 0.6f;
            t.e.setBreath (1.0f);  t.e.noteOn (57, 1.0f, false);  t.run (2.0);
            float lo = 1.0f, hi = 0.0f;
            for (double at = 0.5; at < 1.9; at += 0.02) { const float r = rms (t.l, t.at (at), t.at (at + 0.02)); lo = std::min (lo, r); hi = std::max (hi, r); }
            check (allFinite (t.l) && hi > lo * 2.0f, "the LFO wobbles the filter");
        }
        {   // tempo sync: a quarter-note LFO at 120 BPM turns twice a second
            Rig t;
            t.e.params.lfoOn = true;  t.e.params.lfoSync = 4;  t.e.params.lfoToAmp = 1.0f;  t.e.setTempo (120.0, -1.0);
            t.e.setBreath (1.0f);  t.e.noteOn (69, 1.0f, false);  t.run (3.0);
            int dips = 0;  bool low = false;
            for (double at = 0.5; at < 2.5; at += 0.01)
            {
                const bool nowLow = rms (t.l, t.at (at), t.at (at + 0.01)) < 0.05f;
                if (nowLow && ! low) ++dips;
                low = nowLow;
            }
            check (dips == 4, "a tempo-synced quarter-note LFO follows the host tempo");
        }
        {   // the Growl: a sine gains sidebands
            Rig a, b2;
            for (auto* t : { &a, &b2 }) { t->e.setBreath (1.0f); }
            b2.e.params.fmAmount = 0.6f;  b2.e.params.fmRatio = 2.0f;
            a.e.noteOn (69, 1.0f, false);  a.run (1.2);  b2.e.noteOn (69, 1.0f, false);  b2.run (1.2);
            check (mag (a, 1320.0) < 0.002f && mag (b2, 1320.0) > 0.02f && allFinite (b2.l), "the Growl adds sidebands to a sine");
        }
        {   // Vowel filter: the mouth position follows the cutoff ("u" has little energy at 2.3 kHz, "i" a lot)
            const auto vowelAt = [&mag] (float cutoff, double hz)
            {
                Rig t;
                t.e.params.osc[0].wave = Wave::saw;  t.e.params.filterOn = true;  t.e.params.filterType = FilterType::vowel;
                t.e.params.cutoffHz = cutoff;  t.e.params.breathToCutoff = 0.0f;  t.e.params.keyTrack = 0.0f;  t.e.params.resonance = 0.6f;
                t.e.setBreath (1.0f);  t.e.noteOn (45, 1.0f, false);  t.run (1.2);          // A2 = 110 Hz: harmonics every 110 Hz
                float e = 0.0f;
                for (double h = hz - 220.0; h <= hz + 220.0; h += 110.0) e += mag (t, h);
                return e;
            };
            // "u" has its second formant at 870 Hz and nothing near 3 kHz; "i" has formants at 2.3 and 3 kHz and nothing at 870
            const float u870 = vowelAt (200.0f, 880.0), i870 = vowelAt (3200.0f, 880.0), u3k = vowelAt (200.0f, 3080.0), i3k = vowelAt (3200.0f, 3080.0);
            std::printf ("      vowel filter: at 870 Hz u %.4f / i %.4f; at 3 kHz u %.4f / i %.4f\n", (double) u870, (double) i870, (double) u3k, (double) i3k);
            check (u870 > i870 * 3.0f && i3k > u3k * 2.0f, "the Vowel filter moves its formants with the cutoff");
        }
        {   // Grit adds harmonics and never exceeds full scale
            Rig a, b2;
            for (auto* t : { &a, &b2 }) t->e.setBreath (1.0f);
            b2.e.params.grit = 1.0f;
            a.e.noteOn (57, 1.0f, false);  a.run (1.0);  b2.e.noteOn (57, 1.0f, false);  b2.run (1.0);
            check (mag (b2, 660.0) > mag (a, 660.0) * 20.0f + 0.01f && peak (b2.l, 0, b2.l.size()) <= 1.0f && allFinite (b2.l), "Grit adds harmonics, safely");
        }
        {   // Spread gives an oscillator a detuned twin: two saws beating
            Rig t;
            t.e.params.osc[0].on = false;  t.e.params.osc[1].on = true;  t.e.params.osc[1].wave = Wave::saw;  t.e.params.osc[1].level = 1.0f;  t.e.params.osc[1].spread = 20.0f;
            t.e.setBreath (1.0f);  t.e.noteOn (57, 1.0f, false);  t.run (2.0);
            float lo = 1.0f, hi = 0.0f;
            for (double at = 0.3; at < 1.9; at += 0.02) { const float m = magnitudeAt (t.l, t.at (at), 960, 220.0, sr); lo = std::min (lo, m); hi = std::max (hi, m); }
            check (hi > lo * 3.0f && allFinite (t.l), "Spread adds a detuned twin (the two beat against each other)");
        }
    }

    {   // regressions found in review
        // a long glide at a high sample rate must land exactly on the note (float pitch used to stall)
        {
            Engine e;
            e.prepare (192000.0);
            e.params.glideMode = GlideMode::legato;
            e.params.glideMs = 2000.0f;
            e.setBreath (1.0f);
            std::vector<float> l ((size_t) 192000 * 22), r (l.size());
            e.noteOn (60, 1.0f, false);
            e.render (l.data(), r.data(), 1000);
            e.noteOn (72, 1.0f, true);
            for (size_t done = 0; done < l.size(); done += 512) e.render (l.data() + done, r.data() + done, 512);
            float lo, hi;
            hzRange (l, l.size() - 96000, l.size(), 192000.0, lo, hi);
            const float cents = 1200.0f * std::log2 (0.5f * (lo + hi) / 523.2511f);
            std::printf ("      long glide at 192 kHz lands %.3f cents from the note\n", (double) cents);
            check (std::abs (cents) < 0.5f, "a 2-second glide at 192 kHz lands on the note");
        }
        // a key press in velocity mode attacks at once, even with heavy breath smoothing
        {
            Rig t;
            t.e.params.dynamics = Dynamics::velocity;
            t.e.params.breathSmoothMs = 60.0f;
            t.e.params.ampAttack = 0.5f;
            t.e.noteOn (69, 1.0f, false);
            t.run (0.006);
            check (peak (t.l, t.at (0.003), t.at (0.006)) > 0.45f, "a velocity note reaches full level within a few milliseconds");
        }
        // switching the flanger back on does not replay old audio
        {
            Rig t;
            t.e.params.osc[0].wave = Wave::saw;
            t.e.params.flangerOn = true;
            t.e.params.flangerFeedback = 0.95f;
            t.e.params.flangerMix = 1.0f;
            t.e.setBreath (1.0f);
            t.e.noteOn (57, 1.0f, false);   t.run (0.5);
            t.e.noteOff();                  t.run (0.5);
            t.e.params.flangerOn = false;   t.run (2.0);
            t.e.params.flangerOn = true;    t.run (1.0);
            check (peak (t.l, t.at (3.0), t.at (4.0)) < 1.0e-4f, "re-enabling the flanger after silence stays silent");
        }
        // changing filter type mid-note crossfades instead of clicking
        {
            Rig t;
            t.e.params.osc[0].wave = Wave::sine;
            t.e.params.filterOn = true;
            t.e.params.filterType = FilterType::lowPass12;
            t.e.params.cutoffHz = 400.0f;
            t.e.params.breathToCutoff = 0.0f;
            t.e.params.keyTrack = 0.0f;
            t.e.setBreath (1.0f);
            t.e.noteOn (45, 1.0f, false);
            t.run (0.5);
            t.e.params.filterType = FilterType::highPass12;
            t.run (0.5);
            float before = 0.0f, during = 0.0f;
            for (size_t i = t.at (0.3); i < t.at (0.5); ++i) before = std::max (before, std::abs (t.l[i] - t.l[i - 1]));
            for (size_t i = t.at (0.5); i < t.at (0.52); ++i) during = std::max (during, std::abs (t.l[i] - t.l[i - 1]));
            std::printf ("      filter type switch: largest step %.4f vs %.4f while steady\n", (double) during, (double) before);
            check (during < before * 1.5f, "switching filter type mid-note does not click");
        }
    }

    {   // extremes: everything maxed stays finite and inside +-1
        Rig t;
        auto& p = t.e.params;
        for (auto& o : p.osc) { o.on = true; o.wave = Wave::saw; o.level = 1.0f; }
        p.osc[1].wave = Wave::square;  p.osc[1].semis = 24.0f;  p.osc[1].detune = 50.0f;
        p.pulseWidth = 0.05f;  p.noiseLevel = 1.0f;  p.octave = 3;
        p.filterOn = true;  p.cutoffHz = 18000.0f;  p.resonance = 1.0f;  p.drive = 1.0f;
        p.breathToCutoff = 1.0f;  p.keyTrack = 1.0f;
        for (int k = 0; k < numOscs; ++k)
        {
            t.envelope (k, 0, EnvShape::fromAdsr (1.0f, 300.0f, 1.0f, 300.0f), EnvTarget::cutoff, 1.0f);
            t.envelope (k, 1, EnvShape::fromAdsr (1.0f, 300.0f, 1.0f, 300.0f), EnvTarget::resonance, 1.0f);
            t.envelope (k, 2, EnvShape::fromAdsr (1.0f, 300.0f, 1.0f, 300.0f), EnvTarget::pitch, 1.0f);
            t.envelope (k, 3, EnvShape::fromAdsr (1.0f, 300.0f, 1.0f, 300.0f), EnvTarget::growl, 1.0f);
        }
        p.flangerOn = true;  p.flangerFeedback = 0.95f;  p.flangerDepth = 1.0f;  p.flangerMix = 1.0f;  p.flangerRate = 8.0f;
        p.delayOn = true;  p.delayFeedback = 0.95f;  p.delayMix = 1.0f;  p.delayTimeMs = 20.0f;
        p.gain = 2.0f;  p.vibratoDepth = 100.0f;
        t.e.setBreath (1.0f);  t.e.setMod (1.0f);  t.e.setBrightness (1.0f);  t.e.setPitchBendSemitones (24.0f);
        const FilterType types[] = { FilterType::ladder24, FilterType::lowPass12, FilterType::bandPass12, FilterType::highPass12, FilterType::notch12 };
        bool ok = true;
        for (auto type : types)
        {
            p.filterType = type;
            t.e.noteOn (120, 1.0f, false);
            t.run (1.0);
            t.e.noteOn (0, 1.0f, false);
            t.run (1.0);
            ok = ok && allFinite (t.l) && allFinite (t.r) && peak (t.l, 0, t.l.size()) <= 1.0f && peak (t.r, 0, t.r.size()) <= 1.0f;
        }
        std::printf ("      extremes: peak %.3f\n", (double) peak (t.l, 0, t.l.size()));
        check (ok, "extreme settings stay finite and never exceed full scale");
    }

    {   // polyphony: with poly on, every key gets a voice (angel II and the tongue); off, one note at a time
        auto chord = [] (bool poly, bool breathController)
        {
            auto t = std::make_unique<Rig>();
            auto& p = t->e.params;
            p.poly = poly;  p.dynamics = Dynamics::automatic;
            p.osc[0].on = false;  p.osc[1].on = true;  p.osc[1].wave = Wave::saw;  p.osc[1].level = 0.8f;  p.osc[2].on = false;
            p.ampRelease = 20.0f;
            t->e.setBreathExpected (breathController);
            if (breathController) t->e.setBreath (0.8f);
            const int notes[] = { 60, 64, 67 };
            for (int i = 0; i < 3; ++i)                    // as the router sends them: the line, then the key
            {
                t->e.noteOn (notes[i], 0.8f, i > 0);
                t->e.keyDown (notes[i], 0.8f);
                t->run (0.05);
            }
            t->run (0.4);
            return std::make_pair (t->e.soundingVoices(), rms (t->l, t->at (0.3), t->at (0.5)));
        };
        const auto polyChord = chord (true, false), monoChord = chord (false, false), windChord = chord (true, true);
        std::printf ("      voices: poly %d, mono %d, wind %d; level poly %.3f mono %.3f\n", polyChord.first, monoChord.first, windChord.first,
                     (double) polyChord.second, (double) monoChord.second);
        check (polyChord.first == 3 && polyChord.second > monoChord.second * 1.3f, "poly on: a held chord sounds every note");
        check (monoChord.first == 1, "poly off: one note at a time");
        check (windChord.first == 1, "a wind controller still plays one line with poly on");
    }

    {   // angel III follows the newest key only; releasing a key releases only its voice
        Rig t;
        auto& p = t.e.params;
        p.poly = true;  p.dynamics = Dynamics::velocity;  p.ampRelease = 10.0f;
        p.osc[0].on = false;  p.osc[1].on = false;  p.osc[2].on = true;  p.osc[2].wave = Wave::sine;  p.osc[2].semis = 0.0f;  p.osc[2].level = 1.0f;
        t.e.keyDown (57, 0.8f);  t.run (0.3);
        t.e.keyDown (69, 0.8f);  t.run (0.5);
        check (closeTo (pitchHz (t.l, t.at (0.45), sr), 440.0f, 2.0f), "angel III plays only the newest held key");
        p.osc[1].on = true;  p.osc[1].wave = Wave::sine;
        t.run (0.2);
        t.e.keyUp (57);  t.run (0.3);
        check (t.e.soundingVoices() == 1, "letting go of one key releases only its voice");
        t.e.keyUp (69);  t.run (0.3);
        check (t.e.soundingVoices() == 0 && rms (t.l, t.now() - t.at (0.05), t.now()) < 1.0e-4f, "and the last key releases to silence");
    }

    {   // the mod wheel: vibrato, and (as set) the LFO waits for it, and it opens the filter
        auto wobble = [] (float wheel)
        {
            Rig t;
            auto& p = t.e.params;
            p.dynamics = Dynamics::velocity;  p.vibratoDepth = 0.0f;
            p.lfoOn = true;  p.lfoShape = LfoShape::sine;  p.lfoRateHz = 4.0f;  p.lfoToAmp = 1.0f;  p.modToLfo = 1.0f;  p.modWheel = wheel;
            t.e.noteOn (69, 1.0f, false);
            t.run (1.5);
            float lo = 1.0f, hi = 0.0f;
            for (double s = 0.5; s < 1.45; s += 0.025)
            {
                const float r = rms (t.l, t.at (s), t.at (s + 0.025));
                lo = std::min (lo, r);  hi = std::max (hi, r);
            }
            return hi - lo;
        };
        const float still = wobble (0.0f), moving = wobble (1.0f);
        check (still < 0.01f && moving > 0.1f, "with Wheel to LFO up, the LFO waits for the mod wheel");

        auto brightness = [] (float wheel)
        {
            Rig t;
            auto& p = t.e.params;
            p.dynamics = Dynamics::velocity;  p.osc[0].wave = Wave::saw;
            p.filterOn = true;  p.filterType = FilterType::lowPass12;  p.cutoffHz = 200.0f;  p.keyTrack = 0.0f;  p.breathToCutoff = 0.0f;
            p.modToCutoff = 1.0f;  p.modWheel = wheel;
            t.e.noteOn (45, 1.0f, false);
            t.run (0.6);
            return magnitudeAt (t.l, t.at (0.3), t.at (0.25), 1100.0, sr);      // the saw's tenth harmonic
        };
        check (brightness (1.0f) > brightness (0.0f) * 10.0f, "the mod wheel opens the filter when Wheel to Cutoff is up");

        Rig t;                                             // a hardware wheel (CC1) and the on-screen wheel: the higher one counts
        t.e.params.modWheel = 0.3f;  t.e.setMod (0.8f);  t.run (0.3);
        check (closeTo (t.e.currentMod(), 0.8f, 0.01f), "the higher of CC1 and the on-screen wheel drives the modulation");
    }

    {   // response time: how long after the event the sound reaches half its level (Init patch, a high note so the
        // level can be read within a fraction of a millisecond)
        auto msToHalf = [] (int which)
        {
            Rig t;
            auto& p = t.e.params;
            size_t event = 0;
            if (which == 0)                                // a key press, no wind controller
            {
                t.run (0.1);  event = t.now();
                t.e.noteOn (100, 1.0f, false);
            }
            else if (which == 1)                           // a wind controller: the note is fingered, then the breath arrives
            {
                t.e.setBreathExpected (true);  t.e.setBreath (0.0f);
                t.run (0.05);
                t.e.noteOn (100, 1.0f, false);
                t.run (0.05);  event = t.now();
                t.e.setBreath (1.0f);
            }
            else                                           // a key press after a wind controller has gone quiet
            {
                t.e.setBreathExpected (true);  t.e.setBreath (0.0f);
                t.run (1.0);  event = t.now();
                t.e.noteOn (100, 1.0f, false);
            }
            t.run (0.3);
            (void) p;
            const float steady = peak (t.l, t.now() - t.at (0.05), t.now());
            for (size_t i = event; i < t.now(); ++i)
                if (std::abs (t.l[i]) >= 0.5f * steady)
                    return 1000.0 * (double) (i - event) / sr;
            return 1.0e9;
        };
        const double key = msToHalf (0), wind = msToHalf (1), keyAfterWind = msToHalf (2);
        std::printf ("      response to half level: key %.2f ms, breath %.2f ms, key after a wind controller %.2f ms\n", key, wind, keyAfterWind);
        check (key <= 3.0, "a key press sounds within 3 ms");
        check (wind <= 3.0, "breath sounds within 3 ms");
        check (keyAfterWind <= 12.0 + 3.0, "a key press after a wind controller went quiet waits 12 ms for breath (no blip on soft attacks), then sounds");
    }

    return finish();
}
