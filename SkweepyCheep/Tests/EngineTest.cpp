// Offline checks of the sound engine (no JUCE needed).
#include "dsp/SynthEngine.h"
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

        Rig()                               { e.prepare (sr); }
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
            t.e.params.filterEnvAmount = envAmount;
            t.e.params.fltDecay = 150.0f;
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

    {   // the sampler: oscillator 1 plays a recording, pitched by the notes, between two movable markers
        auto makeSine = [] (double hz, double rate, double seconds, double silentFirst = 0.0)
        {
            auto sample = std::make_unique<SampleData>();
            sample->sampleRate = rate;
            sample->data.resize ((size_t) (rate * seconds));
            for (size_t i = 0; i < sample->data.size(); ++i)
            {
                const double t = (double) i / rate;
                sample->data[i] = t < silentFirst ? 0.0f : (float) (0.8 * std::sin (2.0 * 3.14159265358979 * hz * t));
            }
            return sample;
        };
        auto sampler = [] (Rig& t, const SampleData* sample)
        {
            t.e.setSample (sample);
            t.e.params.osc[0].wave = Wave::sample;
            t.e.params.sampleRoot = 57.0f;                  // A3 = 220.5 Hz
            t.e.setBreath (1.0f);
        };

        {   // pitch follows the notes, whatever the recording's own sample rate
            const double rates[] = { 22050.0, 44100.0, 96000.0 };
            for (double rate : rates)
            {
                const auto sample = makeSine (220.5, rate, 2.0);
                Rig t;
                sampler (t, sample.get());
                t.e.noteOn (57, 1.0f, false);   t.run (0.6);
                const float same = pitchHz (t.l, t.at (0.3), sr);
                t.e.noteOn (69, 1.0f, true);    t.run (0.6);
                const float octave = pitchHz (t.l, t.now() - 16384 - 1000, sr);
                char msg[100];
                std::snprintf (msg, sizeof msg, "a %.0f Hz-rate recording plays at its own pitch on its root and an octave up an octave higher", rate);
                std::printf ("      sampler at %.0f Hz source: %.2f Hz on the root note, %.2f Hz an octave up\n", rate, (double) same, (double) octave);
                check (closeTo (same, 220.5f, 0.6f) && closeTo (octave, 441.0f, 1.2f), msg);
            }
        }

        {   // markers: the sound plays only the part between them; a one-shot stops at the end marker
            const auto sample = makeSine (220.5, 44100.0, 2.0, 1.0);       // 1 s of silence, then 1 s of tone
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = false;
            t.e.params.sampleStart = 0.5f;  t.e.params.sampleEnd = 0.75f;   // 0.5 s of the tone (a quarter of the 2 s recording)
            t.e.noteOn (57, 1.0f, false);   t.run (1.0);
            check (rms (t.l, t.at (0.05), t.at (0.2)) > 0.15f, "playing starts at the start marker (the silent first half is skipped)");
            check (rms (t.l, t.at (0.4), t.at (0.48)) > 0.15f, "it plays right up to the end marker");
            check (rms (t.l, t.at (0.6), t.at (0.95)) < 1.0e-3f, "a one-shot stops at the end marker");
            check (t.e.samplePlayhead() < 0.0f, "and the playhead goes away");

            // markers given the wrong way round still select the region between them
            Rig u;
            sampler (u, sample.get());
            u.e.params.sampleLoop = false;
            u.e.params.sampleStart = 0.75f;  u.e.params.sampleEnd = 0.5f;
            u.e.noteOn (57, 1.0f, false);   u.run (1.0);
            check (rms (u.l, u.at (0.05), u.at (0.2)) > 0.15f && rms (u.l, u.at (0.6), u.at (0.95)) < 1.0e-3f, "markers crossed over still select the part between them");
        }

        {   // loops stay going without a click at the seam, and the playhead stays between the markers
            const auto sample = makeSine (220.5, 44100.0, 1.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = true;
            t.e.params.sampleStart = 0.25f;  t.e.params.sampleEnd = 0.7f;
            t.e.noteOn (57, 1.0f, false);
            float lowest = 1.0f, highest = 0.0f, worstStep = 0.0f;
            for (int block = 0; block < 400; ++block)
            {
                t.run (0.01);
                const float head = t.e.samplePlayhead();
                lowest = std::min (lowest, head);  highest = std::max (highest, head);
            }
            for (size_t i = t.at (0.5) + 1; i < t.l.size(); ++i) worstStep = std::max (worstStep, std::abs (t.l[i] - t.l[i - 1]));
            std::printf ("      loop: playhead %.3f .. %.3f, largest step %.3f\n", (double) lowest, (double) highest, (double) worstStep);
            check (rms (t.l, t.l.size() - 4800, t.l.size()) > 0.15f, "a looped recording keeps sounding");
            check (lowest >= 0.249f && highest <= 0.701f, "the playhead stays between the markers");
            check (worstStep < 0.07f, "the loop point does not click");
        }

        {   // markers can be moved while a note sounds
            const auto sample = makeSine (220.5, 44100.0, 2.0, 1.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = true;
            t.e.params.sampleStart = 0.0f;  t.e.params.sampleEnd = 0.5f;     // the silent half
            t.e.noteOn (57, 1.0f, false);   t.run (0.5);
            check (rms (t.l, t.at (0.1), t.at (0.5)) < 1.0e-3f, "the silent part plays silence");
            t.e.params.sampleStart = 0.5f;  t.e.params.sampleEnd = 1.0f;     // slide both markers onto the tone
            t.run (0.5);
            check (rms (t.l, t.now() - 4800, t.now()) > 0.15f, "sliding the markers while playing moves straight onto the new part");
            t.e.params.sampleEnd = 0.52f;                                   // squeeze to a sliver
            t.run (0.5);
            check (allFinite (t.l) && rms (t.l, t.now() - 4800, t.now()) > 0.05f, "squeezing the region to a sliver keeps playing, safely");
            t.e.params.sampleStart = 0.9f;  t.e.params.sampleEnd = 0.9f;     // markers on top of each other
            t.run (0.3);
            check (allFinite (t.l), "markers on top of each other are safe");
        }

        {   // a slur does not restart the recording; a new note does
            const auto sample = makeSine (220.5, 44100.0, 2.0, 1.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = false;
            t.e.params.sampleStart = 0.4f;  t.e.params.sampleEnd = 1.0f;
            t.e.noteOn (57, 1.0f, false);   t.run (0.3);
            const float before = t.e.samplePlayhead();
            t.e.noteOn (60, 1.0f, true);    t.run (0.01);
            const float after = t.e.samplePlayhead();
            check (after > before, "a slur carries on through the recording");
            t.e.noteOff();                  t.run (0.5);
            t.e.noteOn (57, 1.0f, false);   t.run (0.01);
            check (t.e.samplePlayhead() < before, "a new note starts again from the start marker");
        }

        {   // nothing loaded, or a recording too short to use: silence, not a crash
            Rig t;
            t.e.params.osc[0].wave = Wave::sample;
            t.e.setBreath (1.0f);
            t.e.noteOn (60, 1.0f, false);   t.run (0.3);
            check (allFinite (t.l) && rms (t.l, 0, t.l.size()) < 1.0e-6f && t.e.samplePlayhead() < 0.0f, "the Sample wave with nothing loaded is silent");
            SampleData tiny;
            tiny.data.assign (5, 0.5f);
            t.e.setSample (&tiny);
            t.run (0.3);
            check (allFinite (t.l), "a recording of a few samples is safe");
        }

        {   // a full minute is fine: no allocation per note, bounded cost
            const auto sample = makeSine (220.5, 96000.0, 60.0);
            Rig t;
            sampler (t, sample.get());
            t.e.noteOn (57, 1.0f, false);   t.run (2.0);
            check (allFinite (t.l) && closeTo (pitchHz (t.l, t.at (1.0), sr), 220.5f, 0.6f), "a one-minute recording plays");
        }

        auto worstStep = [] (const std::vector<float>& b, size_t from, size_t to)
        {
            float w = 0.0f;
            for (size_t i = from + 1; i < to; ++i)
                w = std::max (w, std::abs (b[i] - b[i - 1]));
            return w;
        };

        {   // the loop seam is judged on a slow sine, smooth everywhere: any seam error shows as a step
            const auto sample = makeSine (3.0, 44100.0, 2.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.4f;  t.e.params.sampleEnd = 0.45f;
            t.e.noteOn (57, 1.0f, false);  t.run (4.0);
            check (worstStep (t.l, t.at (0.3), t.now()) < 0.01f, "the loop seam of a slow sine is smooth");
        }

        {   // the end of a one-shot does not click
            const auto sample = makeSine (220.5, 44100.0, 2.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = false;  t.e.params.sampleStart = 0.0f;  t.e.params.sampleEnd = 0.2f;
            t.e.noteOn (57, 1.0f, false);   t.run (1.0);
            check (worstStep (t.l, t.at (0.3), t.at (0.5)) < 0.03f, "a one-shot stops without a click");
        }

        {   // late in a one-minute recording the pitch is still exact (the position is a double)
            const auto sample = makeSine (220.5, 96000.0, 60.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.90f;  t.e.params.sampleEnd = 1.0f;
            t.e.noteOn (60, 1.0f, false);  t.run (3.0);
            const float hz = pitchHz (t.l, t.at (1.0), sr);
            check (closeTo (hz, 262.2f, 0.8f) && rms (t.l, t.at (1.0), t.at (2.0)) > 0.15f, "pitch is exact in the last tenth of a one-minute recording");
        }

        {   // oscillator 1's own tuning, the Octave knob, pitch bend and glide all move the sampler
            const auto sample = makeSine (220.5, 44100.0, 2.0);
            {   Rig t;  sampler (t, sample.get());  t.e.params.osc[0].semis = 12.0f;  t.e.noteOn (57, 1.0f, false);  t.run (0.6);
                check (closeTo (pitchHz (t.l, t.at (0.3), sr), 441.0f, 1.5f), "oscillator 1 +12 semitones plays the recording an octave up"); }
            {   Rig t;  sampler (t, sample.get());  t.e.params.octave = 1;  t.e.noteOn (57, 1.0f, false);  t.run (0.6);
                check (closeTo (pitchHz (t.l, t.at (0.3), sr), 441.0f, 1.5f), "the Octave knob transposes the sampler"); }
            {   Rig t;  sampler (t, sample.get());  t.e.setPitchBendSemitones (12.0f);  t.e.noteOn (57, 1.0f, false);  t.run (1.0);
                check (closeTo (pitchHz (t.l, t.at (0.5), sr), 441.0f, 2.0f), "pitch bend bends the sampler"); }
            {   Rig t;  sampler (t, sample.get());  t.e.params.glideMode = GlideMode::legato;  t.e.params.glideMs = 400.0f;
                t.e.noteOn (57, 1.0f, false);  t.run (0.2);  t.e.noteOn (69, 1.0f, true);  t.run (0.15);
                const float hz = instantHz (t.l, t.now() - 400, sr);
                check (hz > 250.0f && hz < 425.0f, "a legato glide slides the sampler's pitch"); }
        }

        {   // markers pinned at the very ends of the recording
            const auto sample = makeSine (220.5, 44100.0, 2.0);
            const float pairs[][2] = { { 1.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.999f, 1.0f } };
            bool fine = true;
            for (auto& pair : pairs)
            {
                Rig t;
                sampler (t, sample.get());
                t.e.params.sampleLoop = true;  t.e.params.sampleStart = pair[0];  t.e.params.sampleEnd = pair[1];
                t.e.noteOn (57, 1.0f, false);  t.run (0.5);
                fine = fine && allFinite (t.l) && peak (t.l, t.at (0.1), t.now()) < 1.001f;
            }
            check (fine, "markers pinned at either end of the recording are safe");

            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = false;  t.e.params.sampleStart = 1.0f;  t.e.params.sampleEnd = 1.0f;
            t.e.noteOn (57, 1.0f, false);   t.run (0.5);
            check (rms (t.l, t.at (0.3), t.now()) < 0.01f, "a one-shot with both markers at the end finishes (no held value)");
        }

        {   // a different recording while a note is held starts from its own start marker
            const auto a = makeSine (220.5, 44100.0, 2.0);
            const auto b = makeSine (330.0, 44100.0, 3.0);
            Rig t;
            sampler (t, a.get());
            t.e.params.sampleLoop = true;
            t.e.noteOn (57, 1.0f, false);   t.run (0.7);
            const size_t swapAt = t.now();
            t.e.setSample (b.get());        // what the audio thread does at the top of the next block
            t.run (0.3);
            const float head = t.e.samplePlayhead();
            check (allFinite (t.l) && head >= 0.0f && head < 0.2f, "a new recording restarts from the start marker instead of a stale position");
            check (worstStep (t.l, swapAt - 200, swapAt + 200) < 0.4f, "swapping the recording mid-note does not slam");
        }

        {   // a one-shot that has finished while the key is held comes back to life with a new recording
            const auto a = makeSine (220.5, 44100.0, 2.0);
            const auto b = makeSine (330.0, 44100.0, 3.0);
            Rig t;
            sampler (t, a.get());
            t.e.params.sampleLoop = false;  t.e.params.sampleStart = 0.0f;  t.e.params.sampleEnd = 0.2f;
            t.e.noteOn (57, 1.0f, false);   t.run (1.0);
            t.e.setSample (b.get());        t.run (0.5);
            check (rms (t.l, t.at (1.2), t.now()) > 0.1f, "loading a new recording while a one-shot note is held plays it");
        }

        {   // moving the end marker back past a finished one-shot's stop revives it
            const auto sample = makeSine (220.5, 44100.0, 2.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = false;  t.e.params.sampleStart = 0.0f;  t.e.params.sampleEnd = 0.1f;
            t.e.noteOn (57, 1.0f, false);   t.run (0.6);
            const float silent = rms (t.l, t.at (0.4), t.now());
            t.e.params.sampleEnd = 0.9f;    t.run (0.4);
            check (silent < 1.0e-3f && rms (t.l, t.now() - 4800, t.now()) > 0.15f, "dragging the end marker on past a finished one-shot makes it play on");
        }

        {   // a fast retrigger while the last note rings fades instead of jumping
            const auto sample = makeSine (220.5, 44100.0, 4.0);
            Rig t;
            sampler (t, sample.get());
            t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.1f;  t.e.params.sampleEnd = 0.9f;
            t.e.params.ampRelease = 1.0f;
            t.e.noteOn (57, 1.0f, false);   t.run (1.0);
            t.e.noteOff();                  t.run (0.05);
            t.e.noteOn (57, 1.0f, false);   t.run (0.5);
            const float steady = worstStep (t.l, t.at (0.5), t.at (0.9));
            check (worstStep (t.l, t.at (1.0), t.at (1.2)) < steady * 3.0f + 0.01f, "re-triggering a ringing note does not click");
        }

        {   // dragging the markers while a loop plays stays free of big jumps (60 steps a second)
            const auto sample = makeSine (220.5, 44100.0, 4.0);
            float steady;
            {   Rig t;  sampler (t, sample.get());  t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.1f;  t.e.params.sampleEnd = 0.9f;
                t.e.noteOn (57, 1.0f, false);  t.run (1.0);  steady = worstStep (t.l, t.at (0.5), t.now()); }
            {   Rig t;  sampler (t, sample.get());  t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.1f;  t.e.params.sampleEnd = 0.9f;
                t.e.noteOn (57, 1.0f, false);  t.run (0.6);
                const size_t from = t.now();
                for (int i = 0; i < 60; ++i) { t.e.params.sampleEnd = 0.9f - 0.01f * (float) i;  t.run (1.0 / 60.0); }
                check (allFinite (t.l) && worstStep (t.l, from, t.now()) < steady * 4.0f + 0.05f, "dragging the end marker while a loop plays is smooth"); }
            {   Rig t;  sampler (t, sample.get());  t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.1f;  t.e.params.sampleEnd = 0.9f;
                t.e.noteOn (57, 1.0f, false);  t.run (0.6);
                const size_t from = t.now();
                for (int i = 0; i < 60; ++i) { t.e.params.sampleStart = 0.1f + 0.0083f * (float) i;  t.run (1.0 / 60.0); }
                check (allFinite (t.l) && worstStep (t.l, from, t.now()) < steady * 4.0f + 0.05f, "dragging the start marker while a loop plays is smooth"); }
        }

        {   // a loop that covers whole cycles of the tone keeps the tone's own pitch
            for (int cycles = 1; cycles <= 8; cycles *= 2)
            {
                const auto sample = makeSine (220.5, 44100.0, 2.0);              // one period = 200 samples
                const float len = (float) ((double) cycles * 200.0 / (2.0 * 44100.0));
                Rig t;
                sampler (t, sample.get());
                t.e.params.sampleLoop = true;  t.e.params.sampleStart = 0.25f;  t.e.params.sampleEnd = 0.25f + len;
                t.e.noteOn (57, 1.0f, false);  t.run (1.2);
                char msg[100];
                std::snprintf (msg, sizeof msg, "a loop of %d whole period(s) keeps the tone in tune", cycles);
                check (closeTo (pitchHz (t.l, t.at (0.5), sr), 220.5f, 1.5f), msg);
            }
        }
    }

    {   // the LFO, the growl tools (FM operator, Vowel filter, Grit) and the four-operator FM bank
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
        {   // FM operator on the oscillators: a sine gains sidebands
            Rig a, b2;
            for (auto* t : { &a, &b2 }) { t->e.setBreath (1.0f); }
            b2.e.params.fmAmount = 0.6f;  b2.e.params.fmRatio = 2.0f;
            a.e.noteOn (69, 1.0f, false);  a.run (1.2);  b2.e.noteOn (69, 1.0f, false);  b2.run (1.2);
            check (mag (a, 1320.0) < 0.002f && mag (b2, 1320.0) > 0.02f && allFinite (b2.l), "the FM operator adds sidebands to a sine");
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
        const auto fmRig = [] (Rig& t)
        {
            t.e.params.osc[0].on = false;  t.e.params.osc[1].on = true;  t.e.params.osc[1].wave = Wave::fm;  t.e.params.osc[1].level = 1.0f;
            t.e.params.fm.op[0].ratio = 1.0f;  t.e.params.fm.op[0].out = 1.0f;      // oscillator 2 plays operators A and B
            t.e.setBreath (1.0f);
        };
        {   // one carrier is a plain sine at the note
            Rig t;  fmRig (t);  t.e.noteOn (69, 1.0f, false);  t.run (1.2);
            check (closeTo (pitchHz (t.l, t.at (0.5), sr), 440.0f, 0.5f) && mag (t, 880.0) < mag (t, 440.0) * 0.01f, "one FM carrier is a clean sine at the note");
        }
        {   // B modulating A at ratio 2 gives odd-ish sidebands (f, 3f, 5f); feedback gives a full series
            Rig t;  fmRig (t);  t.e.params.fm.op[1].ratio = 2.0f;  t.e.params.fm.matrix[1][0] = 0.5f;
            t.e.noteOn (69, 1.0f, false);  t.run (1.2);
            check (mag (t, 1320.0) > 0.02f && mag (t, 880.0) < mag (t, 1320.0) * 0.2f && allFinite (t.l), "a 2:1 modulator adds the odd sidebands");
            Rig f;  fmRig (f);  f.e.params.fm.matrix[0][0] = 0.6f;
            f.e.noteOn (69, 1.0f, false);  f.run (1.2);
            check (mag (f, 880.0) > 0.02f && mag (f, 1320.0) > 0.01f && allFinite (f.l), "operator feedback bends the sine toward a sawtooth");
        }
        {   // a fixed-frequency operator ignores the note
            Rig t;  fmRig (t);  t.e.params.fm.op[0].ratio = 0.0f;  t.e.params.fm.op[0].offset = 1000.0f;
            t.e.noteOn (45, 1.0f, false);  t.run (1.2);
            check (closeTo (pitchHz (t.l, t.at (0.5), sr), 1000.0f, 2.0f), "ratio 0 with an offset is a fixed frequency");
        }
        {   // breath sensitivity: blowing harder brightens the tone
            const auto bright = [&mag, &fmRig] (float breathLevel)
            {
                Rig t;  fmRig (t);  t.e.params.fm.op[1].ratio = 1.0f;  t.e.params.fm.op[1].breath = 1.0f;  t.e.params.fm.matrix[1][0] = 0.6f;
                t.e.setBreath (breathLevel);  t.e.noteOn (69, 1.0f, false);  t.run (1.2);
                return mag (t, 2200.0) + mag (t, 2640.0) + mag (t, 3080.0);          // the 5th to 7th harmonics
            };
            check (bright (1.0f) > bright (0.3f) * 3.0f, "breath sensitivity on a modulator makes harder blowing brighter");
        }
        {   // the two angels are separate FM voices with their own pitch
            Rig t;  fmRig (t);  t.e.params.osc[2].on = true;  t.e.params.osc[2].wave = Wave::fm;  t.e.params.osc[2].level = 1.0f;  t.e.params.osc[2].semis = 7.0f;
            t.e.params.fm.op[2].out = 1.0f;
            t.e.noteOn (69, 1.0f, false);  t.run (1.2);
            check (mag (t, 440.0) > 0.05f && mag (t, 659.26) > 0.05f, "each angel plays its own FM pair at its own pitch");
        }
        {   // an angel can be switched between subtractive and FM while a note sounds, without a click
            Rig t;
            t.e.params.osc[0].on = false;  t.e.params.osc[1].on = true;  t.e.params.osc[1].wave = Wave::saw;  t.e.params.osc[1].level = 1.0f;
            t.e.params.fm.op[0].out = 1.0f;  t.e.params.fm.op[1].ratio = 2.0f;  t.e.params.fm.matrix[1][0] = 0.4f;
            t.e.setBreath (1.0f);  t.e.noteOn (57, 1.0f, false);  t.run (0.5);
            const auto worst = [&t] (size_t from, size_t to) { float w = 0.0f; for (size_t i = from + 1; i < to; ++i) w = std::max (w, std::abs (t.l[i] - t.l[i - 1])); return w; };
            const float sawStep = worst (t.at (0.2), t.at (0.5));
            size_t at1 = t.now();  t.e.params.osc[1].wave = Wave::fm;   t.run (0.5);
            size_t at2 = t.now();  t.e.params.osc[1].wave = Wave::saw;  t.run (0.5);
            const float toFm = worst (at1 - 10, at1 + 600), toSaw = worst (at2 - 10, at2 + 600);
            std::printf ("      live switch: saw's own largest step %.3f; switching to FM %.3f, back to saw %.3f\n", (double) sawStep, (double) toFm, (double) toSaw);
            check (toFm <= sawStep * 1.2f + 0.01f && toSaw <= sawStep * 1.2f + 0.01f && rms (t.l, at1 + 4800, at2) > 0.05f, "switching an angel between subtractive and FM mid-note does not click");
        }
        {   // Spread gives an oscillator a detuned twin: two saws beating
            Rig t;
            t.e.params.osc[0].on = false;  t.e.params.osc[1].on = true;  t.e.params.osc[1].wave = Wave::saw;  t.e.params.osc[1].level = 1.0f;  t.e.params.osc[1].spread = 20.0f;
            t.e.setBreath (1.0f);  t.e.noteOn (57, 1.0f, false);  t.run (2.0);
            float lo = 1.0f, hi = 0.0f;
            for (double at = 0.3; at < 1.9; at += 0.02) { const float m = magnitudeAt (t.l, t.at (at), 960, 220.0, sr); lo = std::min (lo, m); hi = std::max (hi, m); }
            check (hi > lo * 3.0f && allFinite (t.l), "Spread adds a detuned twin (the two beat against each other)");
        }
        {   // a modulator's envelope shapes the tone over time; everything at once stays finite
            Rig t;  fmRig (t);  t.e.params.fm.op[1].ratio = 3.0f;  t.e.params.fm.op[1].decay = 80.0f;  t.e.params.fm.op[1].sustain = 0.0f;
            t.e.params.fm.matrix[1][0] = 0.7f;
            t.e.noteOn (69, 1.0f, false);  t.run (1.2);
            const float early = magnitudeAt (t.l, t.at (0.005), 2400, 1760.0, sr), late = magnitudeAt (t.l, t.at (0.8), 2400, 1760.0, sr);
            check (early > late * 5.0f, "a modulator's own envelope gives a bright attack that mellows");
            Rig x;  fmRig (x);  x.e.params.osc[2].on = true;  x.e.params.osc[2].wave = Wave::fm;
            for (int i = 0; i < numFmOps; ++i)
            {
                x.e.params.fm.op[i].ratio = 16.0f;  x.e.params.fm.op[i].offset = 4000.0f;  x.e.params.fm.op[i].out = 1.0f;  x.e.params.fm.op[i].key = 1.0f;
                for (int j = 0; j < numFmOps; ++j) x.e.params.fm.matrix[i][j] = 1.0f;
            }
            x.e.params.grit = 1.0f;  x.e.params.fmAmount = 1.0f;  x.e.params.lfoOn = true;  x.e.params.lfoToFm = 1.0f;
            x.e.noteOn (108, 1.0f, false);  x.run (1.0);
            check (allFinite (x.l) && peak (x.l, 0, x.l.size()) <= 1.0f, "every FM setting at its extreme stays finite and within full scale");
        }
    }

    {   // granular mode for the sampler
        const auto sine = [] (double hz, double rate, double seconds)
        {
            auto s = std::make_unique<SampleData>(); s->sampleRate = rate; s->data.resize ((size_t) (rate * seconds));
            for (size_t i = 0; i < s->data.size(); ++i) s->data[i] = (float) (0.8 * std::sin (2.0 * 3.14159265358979 * hz * (double) i / rate));
            return s;
        };
        const auto rec = sine (220.5, 44100.0, 2.0);
        const auto grains = [&rec] (Rig& t)
        {
            t.e.setSample (rec.get());  t.e.params.osc[0].on = true;  t.e.params.osc[0].wave = Wave::sample;  t.e.params.osc[1].on = false;
            t.e.params.sampleRoot = 57.0f;  t.e.params.grainOn = true;  t.e.setBreath (1.0f);
        };
        {   Rig t;  grains (t);  t.e.params.grainSpray = 0.0f;  t.e.params.grainPitch = 0.0f;  t.e.params.grainSizeMs = 120.0f;  t.e.params.grainDensity = 40.0f;
            t.e.noteOn (57, 1.0f, false);  t.run (1.5);
            const float hz = pitchHz (t.l, t.at (0.5), sr);
            std::printf ("      grains on a 220.5 Hz recording, root note: %.1f Hz\n", (double) hz);
            check (allFinite (t.l) && rms (t.l, t.at (0.3), t.at (1.4)) > 0.05f && closeTo (hz, 220.5f, 3.0f), "grains play the recording at the note's pitch");
            Rig u;  grains (u);  u.e.params.grainSpray = 0.0f;  u.e.params.grainSizeMs = 120.0f;  u.e.params.grainDensity = 40.0f;
            u.e.noteOn (69, 1.0f, false);  u.run (1.5);
            check (closeTo (pitchHz (u.l, u.at (0.5), sr), 441.0f, 6.0f), "an octave up, the grains are an octave up"); }
        {   // a frozen cloud keeps sounding long after the recording would have ended
            Rig t;  grains (t);  t.e.params.grainScan = 0.0f;  t.e.params.sampleStart = 0.4f;  t.e.params.sampleEnd = 0.45f;
            t.e.noteOn (57, 1.0f, false);  t.run (4.0);
            check (rms (t.l, t.at (3.0), t.at (4.0)) > 0.05f && allFinite (t.l), "Scan at 0 freezes the cloud: it sounds as long as the note"); }
        {   // the extremes stay finite and within full scale, and the level does not explode with density
            Rig a;  grains (a);  a.e.params.grainDensity = 150.0f;  a.e.params.grainSizeMs = 500.0f;  a.e.params.grainSpray = 1.0f;  a.e.params.grainPitch = 24.0f;  a.e.params.grainScan = -2.0f;
            a.e.noteOn (84, 1.0f, false);  a.run (2.0);
            Rig b2;  grains (b2);  b2.e.params.grainDensity = 2.0f;  b2.e.params.grainSizeMs = 5.0f;
            b2.e.noteOn (40, 1.0f, false);  b2.run (2.0);
            std::printf ("      grain extremes: dense rms %.3f peak %.3f; sparse rms %.3f\n", (double) rms (a.l, a.at (0.5), a.at (2.0)), (double) peak (a.l, 0, a.l.size()), (double) rms (b2.l, b2.at (0.5), b2.at (2.0)));
            check (allFinite (a.l) && allFinite (b2.l) && peak (a.l, 0, a.l.size()) <= 1.0f && peak (b2.l, 0, b2.l.size()) <= 1.0f, "grain extremes stay finite and within full scale"); }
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
        p.breathToCutoff = 1.0f;  p.filterEnvAmount = 1.0f;  p.keyTrack = 1.0f;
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

    {   // loading another recording while a note fades out must not give that note a second attack
        auto make = [] (double hz)
        {
            auto s = std::make_unique<SampleData>();  s->sampleRate = sr;  s->data.resize ((size_t) (sr * 2.0));
            for (size_t i = 0; i < s->data.size(); ++i) s->data[i] = 0.8f * (float) std::sin (6.283185307179586 * hz * (double) i / sr);
            return s;
        };
        const auto first = make (220.0), second = make (1760.0);
        Rig t;
        auto& p = t.e.params;  p.osc[0].on = true;  p.osc[0].wave = Wave::sample;  p.sampleLoop = true;  p.sampleRoot = 57.0f;
        p.ampRelease = 400.0f;  p.dynamics = Dynamics::velocity;
        t.e.setSample (first.get());
        t.e.noteOn (57, 1.0f, false);  t.run (0.3);
        t.e.noteOff();  t.run (0.05);                                     // the note is fading out...
        const float before = magnitudeAt (t.l, t.now() - 2400, 2400, 220.0, sr);
        t.e.setSample (second.get());                                     // ...and the next recording arrives
        t.run (0.1);
        const float tail1760 = magnitudeAt (t.l, t.now() - 4800, 4800, 1760.0, sr);
        std::printf ("      the fading note: 220 Hz %.4f before the swap; 1760 Hz of the new recording afterwards %.5f\n", (double) before, (double) tail1760);
        check (before > 0.01f && tail1760 < 0.001f, "a fading note does not restart on the next recording (no second attack)");
        Rig u;                                                              // a held note still follows the new recording from its start
        auto& q = u.e.params;  q.osc[0].on = true;  q.osc[0].wave = Wave::sample;  q.sampleLoop = true;  q.sampleRoot = 57.0f;  q.dynamics = Dynamics::velocity;
        u.e.setSample (first.get());  u.e.noteOn (57, 1.0f, false);  u.run (0.3);  u.e.setSample (second.get());  u.run (0.3);
        check (magnitudeAt (u.l, u.now() - 4800, 4800, 1760.0, sr) > 0.05f, "a held note carries on with the new recording");
    }

    return finish();
}
