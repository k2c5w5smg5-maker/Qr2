// Plays simulated controller data through the MIDI router into the engine (no JUCE needed).
// The NuRAD streams below follow what the official firmware sends (see docs/NURAD.md).
#include "midi/MidiRouter.h"
#include "TestUtil.h"

#include <memory>

using namespace skweepy;
using namespace test;

namespace
{
    constexpr double sr = 48000.0;

    struct Rig
    {
        std::unique_ptr<Engine> owned = std::make_unique<Engine>();   // on the heap: see EngineTest.cpp
        Engine& e = *owned;
        MidiRouter m;
        MidiRouter::Settings settings;
        std::vector<float> l, r;

        Rig()                                    { e.prepare (sr); m.prepare (sr); m.applySettings (settings, e); }

        void run (double seconds)
        {
            const size_t n = (size_t) (seconds * sr + 0.5), start = l.size();
            l.resize (start + n);
            r.resize (start + n);
            for (size_t done = 0; done < n; done += 64)
            {
                const int chunk = (int) std::min<size_t> (64, n - done);
                m.applySettings (settings, e);
                m.flush (e);
                e.render (l.data() + start + done, r.data() + start + done, chunk);
                m.advance (chunk);
            }
        }
        size_t now() const                       { return l.size(); }
        size_t at (double seconds) const         { return (size_t) (seconds * sr); }

        void msg (int status, int d1, int d2 = 0) { m.handleMessage ((uint8_t) status, (uint8_t) d1, (uint8_t) d2, e); }
        void cc (int number, int value, int ch = 0)   { msg (0xB0 | ch, number, value); }
        void on (int note, int vel, int ch = 0)       { msg (0x90 | ch, note, vel); }
        void off (int note, int ch = 0)               { msg (0x90 | ch, note, 0); }            // the NuRAD's note-off
        void bend (int value14, int ch = 0)           { msg (0xE0 | ch, value14 & 0x7F, (value14 >> 7) & 0x7F); }
        void pressure (int value, int ch = 0)         { msg (0xD0 | ch, value); }

        // A tongued NuRAD note: breath rises for ~20 ms, THEN the note-on arrives; breath settles at `level`.
        void nuradAttack (int note, int level, int breathCc = 2)
        {
            for (int i = 1; i <= 3; ++i) { sendBreath (breathCc, level * i / 4); run (0.006); }
            sendBreath (breathCc, level);
            on (note, std::max (1, level));
        }
        void nuradRelease (int note, int breathCc = 2)
        {
            off (note);
            run (0.003);
            sendBreath (breathCc, 0);
        }
        void sendBreath (int breathCc, int value)
        {
            if (breathCc < 0) pressure (value); else cc (breathCc, value);
        }
    };
}

int main()
{
    {   // factory NuRAD: CC2 breath, slurs, tonguing
        Rig t;
        t.nuradAttack (72, 100);
        t.run (0.5);
        check (t.m.activeBreathSource() == BreathSource::cc2, "CC2 is recognised as breath immediately");
        check (t.e.isBreathDriven(), "NuRAD notes are breath-driven with zero setup");
        check (! t.m.mpeActive(), "a single-channel controller is not treated as MPE");
        const float loud = rms (t.l, t.at (0.3), t.at (0.5));
        check (closeTo (pitchHz (t.l, t.at (0.2), sr), 523.25f, 0.8f), "NuRAD note 72 plays C5");

        t.cc (2, 30);  t.run (0.4);                                  // player eases off
        const float soft = rms (t.l, t.now() - 9600, t.now());
        check (soft < loud * 0.45f && soft > 0.01f, "easing the breath lowers the level");

        // slur: new note-on first, old note-off 2 ms later
        const size_t slurAt = t.now();
        t.cc (2, 100);
        t.on (76, 100);
        t.run (0.002);
        t.off (72);
        t.run (0.5);
        check (closeTo (pitchHz (t.l, slurAt + 9600, sr), 659.26f, 1.0f), "slur moves to the new note");
        float dip = 1.0f;
        for (size_t i = slurAt + 480; i < slurAt + 2400; i += 240) dip = std::min (dip, rms (t.l, i, i + 240));
        check (dip > soft * 0.8f, "a slur does not retrigger or drop the note");

        t.nuradRelease (76);
        t.run (0.3);
        check (rms (t.l, t.now() - 4800, t.now()) < 1.0e-4f, "end of breath silences the note");

        t.nuradAttack (74, 90);                                      // tongue the next one
        t.run (0.3);
        check (rms (t.l, t.now() - 4800, t.now()) > 0.1f, "the next tongued note sounds");
        t.nuradRelease (74);
        t.run (0.2);

        // housekeeping the firmware can send must be harmless
        t.cc (7, 100);  t.cc (11, 127);  t.msg (0xC0, 5);
        t.nuradAttack (72, 100);
        t.run (0.3);
        check (t.m.activeBreathSource() == BreathSource::cc2 && rms (t.l, t.now() - 4800, t.now()) > 0.1f,
               "CC7/CC11 resets and program changes do not disturb playing");
        t.cc (123, 0);                                               // panic
        for (int n = 0; n < 128; ++n) t.off (n);
        t.run (0.3);
        check (rms (t.l, t.now() - 4800, t.now()) < 1.0e-4f, "panic (CC123 + all note-offs) silences everything");
    }

    {   // slur back down: releasing the upper note returns to the one still held
        Rig t;
        t.nuradAttack (60, 100);  t.run (0.2);
        t.on (64, 100);           t.run (0.2);                       // both held (e.g. a keyboard)
        t.off (64);               t.run (0.4);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 261.63f, 0.5f), "releasing a slurred note falls back to the held one");
        t.off (60);               t.run (0.2);

        // duplicate stream (USB + DIN both connected): every message twice
        t.cc (2, 100);  t.cc (2, 100);
        t.on (67, 100);  t.run (0.2);
        const size_t before = t.now();
        t.on (67, 100);  t.run (0.2);
        float dip = 1.0f;
        for (size_t i = before; i < before + 2400; i += 240) dip = std::min (dip, rms (t.l, i, i + 240));
        check (dip > 0.2f, "a duplicated note-on does not retrigger");
        t.off (67);  t.off (67);  t.run (0.5);                       // breath is still up: only the note-off can stop it
        check (rms (t.l, t.now() - 4800, t.now()) < 1.0e-4f, "duplicated note-offs leave nothing stuck");
    }

    {   // pitch bend pads, lever vibrato, bite glide, lip sensor
        Rig t;
        t.nuradAttack (69, 127);
        t.bend (16383);  t.run (0.5);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 493.88f, 1.0f), "full pad bend is +2 semitones at the default range");
        t.bend (0);      t.run (0.5);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 392.0f, 1.0f), "full down bend is -2 semitones");
        t.bend (8192);   t.run (0.3);
        t.settings.bendRange = 12.0f;
        t.bend (8192 + 4096);  t.run (0.5);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 622.25f, 1.5f), "the bend range knob rescales pitch bend");
        t.settings.bendRange = 2.0f;
        t.bend (8192);   t.run (0.3);

        // no glide at rest
        size_t mark = t.now();
        t.on (81, 127);  t.run (0.002);  t.off (69);  t.run (0.3);
        check (closeTo (pitchHz (t.l, mark + 1200, sr), 880.0f, 3.0f), "slurs are instant while the bite sensor is at rest");
        // bite: CC65 = 127 then CC5 = pressure
        t.cc (65, 127);  t.cc (5, 127);
        mark = t.now();
        t.on (69, 127);  t.run (0.002);  t.off (81);  t.run (1.5);
        const float gliding = instantHz (t.l, mark + t.at (0.03), sr);
        std::printf ("      bite glide: %.1f Hz 30 ms into an octave slur\n", (double) gliding);
        check (gliding > 460.0f && gliding < 860.0f, "biting makes slurs glide");
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 440.0f, 1.0f), "the glide lands on the target note");
        t.cc (5, 0);  t.cc (65, 0);                                  // release
        mark = t.now();
        t.on (81, 127);  t.run (0.002);  t.off (69);  t.run (0.3);
        check (closeTo (pitchHz (t.l, mark + 1200, sr), 880.0f, 3.0f), "releasing the bite turns glide off again");

        // lip sensor -> vibrato (CC1 on current firmware, CC4 on older)
        t.run (0.5);
        float lo, hi;
        hzRange (t.l, t.now() - 19200, t.now(), sr, lo, hi);
        check (hi - lo < 1.0f, "no vibrato while the lip sensor is untouched");
        t.cc (1, 127);  t.run (1.0);
        hzRange (t.l, t.now() - 24000, t.now(), sr, lo, hi);
        std::printf ("      lip vibrato (CC1): %.1f .. %.1f Hz around 880\n", (double) lo, (double) hi);
        check (lo < 866.0f && hi > 894.0f && lo > 850.0f && hi < 910.0f, "lip sensor (CC1) adds about +-35 cents of vibrato");
        t.cc (1, 0);  t.run (0.3);
        t.cc (4, 127);  t.run (1.0);
        hzRange (t.l, t.now() - 24000, t.now(), sr, lo, hi);
        check (lo < 866.0f && hi > 894.0f, "older firmware's lip sensor CC4 does the same");
        t.cc (4, 0);
    }

    {   // glide mode "ON" sends only CC5; "SWO" sends only CC65
        Rig t;
        t.nuradAttack (69, 127);  t.run (0.2);
        t.cc (5, 100);
        size_t mark = t.now();
        t.on (81, 127);  t.run (0.002);  t.off (69);  t.run (0.5);
        const float a = instantHz (t.l, mark + t.at (0.03), sr);
        check (a > 460.0f && a < 860.0f, "CC5 alone is enough to glide");
        Rig u;
        u.nuradAttack (69, 127);  u.run (0.2);
        u.cc (65, 127);
        mark = u.now();
        u.on (81, 127);  u.run (0.002);  u.off (69);  u.run (0.5);
        const float b = instantHz (u.l, mark + u.at (0.03), sr);
        check (b > 460.0f && b < 860.0f, "CC65 alone glides at the knob's time");
    }

    {   // keyboards: velocity, with wheels and aftertouch that must NOT be mistaken for breath
        Rig t;
        for (int i = 0; i < 6; ++i)
        {
            t.cc (1, 40 + i);                                        // mod wheel wiggle right before each note
            t.on (60 + i, 100);
            t.run (0.1);
            t.pressure (90);  t.run (0.05);                          // lean into the key
            t.pressure (0);
            t.off (60 + i);
            t.run (0.02);                                            // fast playing: next key within 80 ms
        }
        check (t.m.activeBreathSource() == BreathSource::automatic, "keyboard mod wheel and aftertouch are not taken for breath");
        t.on (60, 100);  t.run (0.3);
        check (! t.e.isBreathDriven() && rms (t.l, t.now() - 4800, t.now()) > 0.1f, "keyboard notes sound by velocity");
    }

    {   // NuRAD set to another breath destination: found automatically after a couple of tongued notes
        const int alternatives[] = { 11, 7, -1 };                    // -1 = channel aftertouch
        const BreathSource expected[] = { BreathSource::cc11, BreathSource::cc7, BreathSource::aftertouch };
        const char* names[] = { "CC11 breath is auto-detected", "CC7 breath is auto-detected", "aftertouch breath is auto-detected" };
        for (int k = 0; k < 3; ++k)
        {
            Rig t;
            for (int n = 0; n < 3; ++n)
            {
                t.nuradAttack (72, 110, alternatives[k]);
                t.run (0.15);
                t.nuradRelease (72, alternatives[k]);
                t.run (0.1);
            }
            t.nuradAttack (72, 110, alternatives[k]);
            t.run (0.2);
            const float loud = rms (t.l, t.now() - 4800, t.now());
            t.sendBreath (alternatives[k], 20);
            t.run (0.3);
            const float soft = rms (t.l, t.now() - 4800, t.now());
            check (t.m.activeBreathSource() == expected[k] && t.e.isBreathDriven() && soft < loud * 0.4f, names[k]);
        }

        Rig manual;                                                  // or picked by hand
        manual.settings.breathSource = BreathSource::cc74;
        manual.cc (74, 127);
        manual.on (60, 100);  manual.run (0.3);
        const float loud = rms (manual.l, manual.now() - 4800, manual.now());
        manual.cc (74, 10);   manual.run (0.3);
        check (manual.m.activeBreathSource() == BreathSource::cc74 && rms (manual.l, manual.now() - 4800, manual.now()) < loud * 0.3f,
               "a breath source chosen by hand is used");
    }

    {   // 14-bit breath (BR+): CC2 coarse, then CC34 fine
        Rig t;
        t.settings.breathSource = BreathSource::cc2;
        t.e.params.breathSmoothMs = 1.0f;
        t.cc (2, 64);  t.cc (34, 0);
        t.on (69, 100);  t.run (0.3);
        const float coarse = rms (t.l, t.now() - 4800, t.now());
        t.cc (34, 127);  t.run (0.3);
        const float fine = rms (t.l, t.now() - 4800, t.now());
        std::printf ("      hi-res breath: %.5f -> %.5f\n", (double) coarse, (double) fine);
        check (fine > coarse * 1.005f && fine < coarse * 1.03f, "the fine byte of 14-bit breath adds resolution");
    }

    {   // MPE announced by an MPE Configuration Message
        Rig t;
        t.cc (101, 0);  t.cc (100, 6);  t.cc (6, 15);                // RPN 6 on channel 1: 15 member channels
        t.run (0.001);                                               // applied once everything at that instant is in
        check (t.m.mpeActive(), "an MPE configuration message switches MPE on");
        t.on (69, 100, 1);
        t.pressure (100, 1);
        t.bend (8192 + 8192 / 48, 1);                                // +1 semitone at the 48-semitone default
        t.run (0.5);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 466.16f, 1.0f), "per-note bend uses the 48-semitone MPE range");
        check (t.e.isBreathDriven() && t.m.activeBreathSource() == BreathSource::aftertouch, "MPE pressure drives the level");
        t.bend (16383, 0);                                           // master channel: +2 semitones on top
        t.run (0.5);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 523.25f, 1.5f), "master-channel bend adds to per-note bend");
        const float loud = rms (t.l, t.now() - 4800, t.now());
        t.pressure (20, 1);  t.run (0.3);
        check (rms (t.l, t.now() - 4800, t.now()) < loud * 0.4f, "easing MPE pressure lowers the level");
        t.pressure (127, 5);  t.run (0.2);                           // pressure on some other channel
        check (rms (t.l, t.now() - 4800, t.now()) < loud * 0.4f, "another channel's pressure does not affect this note");
        t.off (69, 1);  t.run (0.2);

        t.bend (8192, 0);
        t.cc (101, 0, 1);  t.cc (100, 0, 1);  t.cc (6, 12, 1);       // pitch-bend sensitivity 12 on the member channels
        t.pressure (100, 2);
        t.on (69, 100, 2);
        t.bend (8192 + 8192 / 12, 2);
        t.run (0.5);
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 466.16f, 1.5f), "a pitch-bend range sent by the controller is honoured");
    }

    {   // MPE without a configuration message (e.g. a host in MPE mode): spotted from rotating channels
        Rig t;
        t.on (60, 100, 1);  t.run (0.05);  t.off (60, 1);  t.run (0.05);
        t.on (62, 100, 2);  t.run (0.05);
        check (! t.m.mpeActive(), "notes on different channels one after another are not MPE (a controller whose channel changed)");
        t.on (64, 100, 3);  t.run (0.05);
        check (t.m.mpeActive(), "overlapping notes on different member channels switch MPE on");
        t.off (62, 2);  t.off (64, 3);

        Rig nurad;                                                   // a NuRAD moved to channel 5 stays a plain controller
        nurad.cc (2, 100, 4);
        nurad.on (69, 100, 4);
        nurad.bend (16383, 4);
        nurad.run (0.5);
        check (! nurad.m.mpeActive() && closeTo (pitchHz (nurad.l, nurad.now() - 12000, sr), 493.88f, 1.0f),
               "a controller on another single channel keeps the normal bend range");

        Rig forced;
        forced.settings.mpeMode = MpeMode::off;
        forced.run (0.01);                                           // settings are applied at the start of a block
        forced.on (60, 100, 1);  forced.off (60, 1);  forced.on (62, 100, 2);
        check (! forced.m.mpeActive(), "MPE can be forced off");
    }

    {   // on-screen keyboard after the wind controller went quiet
        Rig t;
        t.nuradAttack (72, 100);  t.run (0.3);
        t.nuradRelease (72);      t.run (1.0);
        t.on (60, 100);           t.run (0.3);
        check (! t.e.isBreathDriven() && rms (t.l, t.now() - 4800, t.now()) > 0.1f, "clicked keys still sound after playing the NuRAD");
        t.off (60);               t.run (0.3);
        t.nuradAttack (72, 100);  t.run (0.3);
        check (t.e.isBreathDriven(), "...and the NuRAD is breath-driven again straight away");
    }

    {   // Gate Hold: note stays on, only breath shapes it
        Rig t;
        t.settings.breathSource = BreathSource::automatic;
        t.cc (2, 1);  t.cc (2, 0);
        t.on (69, 1);
        t.run (0.5);
        check (rms (t.l, t.now() - 4800, t.now()) < 0.01f, "a held note with no breath is (near) silent");
        t.cc (2, 110);  t.run (0.3);
        check (rms (t.l, t.now() - 4800, t.now()) > 0.2f, "...and speaks as soon as breath arrives");
    }

    {   // regressions found in review
        // the NuRAD's channel changed between phrases (standalone app keeps channels): still not MPE
        Rig t;
        t.nuradAttack (69, 120);  t.run (0.2);  t.nuradRelease (69);  t.run (0.2);
        t.cc (2, 120, 1);  t.on (69, 100, 1);  t.run (0.1);  t.off (69, 1);  t.run (0.1);
        t.cc (2, 120, 2);  t.on (69, 100, 2);  t.bend (8192 + 1638, 2);  t.run (0.5);
        check (! t.m.mpeActive() && closeTo (pitchHz (t.l, t.now() - 12000, sr), 449.5f, 1.5f),
               "a NuRAD moved to another channel keeps its +-2 semitone bend (lever vibrato stays 0.4 st)");
    }
    {   // poly mode / Live legato: note-off and next note-on at the same instant is a slur
        Rig t;
        t.e.params.glideMode = GlideMode::legato;
        t.e.params.glideMs = 300.0f;
        t.cc (2, 110);
        const size_t chordAt = t.now();
        t.on (57, 100);  t.on (69, 100);                             // chord sent at once: 69 is the melody
        t.run (0.315);
        float lo, hi;
        hzRange (t.l, chordAt + t.at (0.01), chordAt + t.at (0.03), sr, lo, hi);
        std::printf ("      chord start, 10-30 ms in: %.1f .. %.1f Hz\n", (double) lo, (double) hi);
        check (lo > 436.0f && hi < 444.0f, "a chord's melody note starts on its own pitch, not gliding from the chord");
        const float steady = rms (t.l, t.now() - 2400, t.now());
        const size_t at = t.now();
        t.off (57);  t.off (69);  t.on (60, 100);  t.on (72, 100);   // all at one instant
        t.run (1.2);
        float dip = 1.0f;
        for (size_t i = at; i < at + 4800; i += 240) dip = std::min (dip, rms (t.l, i, i + 240));
        check (dip > steady * 0.7f, "a same-instant note-off/note-on slur does not drop or re-attack the note");
        check (closeTo (pitchHz (t.l, t.now() - 12000, sr), 523.25f, 1.5f), "...and lands on the new melody note");
        t.off (60);  t.off (72);  t.run (0.2);
        check (rms (t.l, t.now() - 2400, t.now()) < 1.0e-4f, "...and the phrase still ends when everything is released");
    }
    {   // breath auto-detection: needs consecutive evidence, forgets, and can be reset
        Rig t;
        for (int n = 0; n < 2; ++n)
        {
            t.cc (11, 100);  t.run (0.01);  t.on (60 + n, 100);  t.run (0.1);  t.off (60 + n);  t.run (0.1);   // pedal moved before a note
            t.on (65, 100);  t.run (0.1);  t.off (65);  t.run (0.1);                                           // ...but not before this one
        }
        check (t.m.activeBreathSource() == BreathSource::automatic, "an expression pedal touched now and then is not taken for breath");

        Rig u;
        for (int n = 0; n < 3; ++n) { u.nuradAttack (72, 110, 11);  u.run (0.15);  u.nuradRelease (72, 11);  u.run (0.1); }
        check (u.m.activeBreathSource() == BreathSource::cc11, "breath on CC11 is found");
        for (int n = 0; n < 4; ++n) { u.on (60, 100);  u.run (0.1);  u.off (60);  u.run (0.1); }       // then keys only
        check (u.m.activeBreathSource() == BreathSource::automatic, "...and forgotten once notes come with no breath around them");
        u.on (60, 90);  u.run (0.3);
        check (rms (u.l, u.now() - 4800, u.now()) > 0.1f, "...so keyboard notes are heard again");
        u.off (60);

        Rig v;
        v.settings.breathSource = BreathSource::cc11;  v.run (0.01);
        v.settings.breathSource = BreathSource::automatic;  v.run (0.01);
        check (v.m.activeBreathSource() == BreathSource::automatic, "setting Breath Source back to Auto listens afresh");
    }
    {   // MPE configuration message in any order (VST3 delivers same-instant CCs in parameter order)
        Rig t;
        t.cc (6, 15);  t.cc (100, 6);  t.cc (101, 0);
        t.run (0.001);
        check (t.m.mpeActive(), "an MPE configuration message works whatever order its parts arrive in");
        t.cc (99, 1);  t.cc (98, 8);  t.cc (6, 3);                   // an NRPN afterwards is not a new zone
        t.run (0.001);
        check (t.m.mpeActive(), "a later NRPN is not mistaken for MPE configuration");
        t.cc (6, 0);  t.cc (101, 0);  t.cc (100, 6);                 // zone removed, again out of order
        t.run (0.001);
        check (! t.m.mpeActive(), "removing the zone switches MPE off");
    }
    {   // fixed NuRAD velocity: the note-on comes before the breath; no loud blip at the start
        Rig t;
        t.nuradAttack (72, 100);  t.run (0.3);  t.nuradRelease (72);  t.run (0.6);   // breath source known, then a rest
        const size_t at = t.now();
        t.on (69, 100);                                              // fixed velocity 100
        for (int v = 2; v <= 12; v += 3) { t.run (0.006);  t.cc (2, v); }
        t.run (0.2);
        const float start = peak (t.l, at, at + (size_t) (0.03 * sr)), settled = peak (t.l, t.now() - 2400, t.now());
        std::printf ("      soft attack with fixed velocity: start peak %.3f, settled %.3f\n", (double) start, (double) settled);
        check (start < settled * 1.5f, "a soft attack with fixed velocity has no loud blip at the start");
    }
    {   // switching the NuRAD from glide mode SW to SWO (CC65 only) still glides
        Rig t;
        t.nuradAttack (69, 127);  t.run (0.2);
        t.cc (65, 127);  t.cc (5, 100);  t.run (0.05);  t.cc (5, 0);  t.cc (65, 0);  t.run (0.05);   // SW: bite and release
        t.cc (65, 127);                                              // SWO: switch only
        const size_t mark = t.now();
        t.on (81, 127);  t.run (0.002);  t.off (69);  t.run (0.5);
        const float mid = instantHz (t.l, mark + t.at (0.03), sr);
        check (mid > 460.0f && mid < 860.0f, "glide works after changing the NuRAD's glide mode");
    }

    check (true, "done");
    return finish();
}
