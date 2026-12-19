// The Magpipes check tool, package G1: MAKE WAVETABLE's Detail (Full and Clean), and made sounds that keep the wavetable.
// - synthetic recordings (a breathy saw with a click and vibrato, a breathy flute, a plucked bass, a clean saw) are made into a
//   sound with Full and with Clean, a note of each is played through the plug-in, and both are measured against the recording:
//   the spectral centroid, the air against the tone (each part played alone), the attack's transient and the level. Full must
//   be near the recording on all four and nearer than Clean
// - Full is one step of UNDO, says what it set up, and comes back with the project and with a user preset; Clean changes only
//   the table and the oscillator's Wavetable
// - nothing allocates on the audio thread while a Full sound plays or while it is taken in under a held note
// - a made sound (MAKE SOUNDS) loaded after MAKE WAVETABLE keeps the wavetable on its oscillator (and the air); with "keep my
//   wavetable" off, or a table from another file or replaced since, it does not
// - the From Audio tab's Detail chooser and "keep my wavetable" switch do what they say
// With SKWEEPY_G1_WAVS=<folder> it also writes each recording, its Clean sound and its Full sound as WAV files to listen to, and
// with SKWEEPY_G1_DEBUG set it prints what makeFull fitted.
#pragma once

#include "MagpipesCheckF1.h"

namespace magcheck
{

namespace g1
{
    // ---- synthetic recordings -------------------------------------------------------------------------------------------------
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        static Biquad bandPass (double f, double q, double rate)        // RBJ, 0 dB at the peak
        {
            const double w = 6.283185307179586 * f / rate, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            Biquad b;
            b.b0 = al / a0;  b.b1 = 0.0;  b.b2 = -al / a0;  b.a1 = -2.0 * std::cos (w) / a0;  b.a2 = (1.0 - al) / a0;
            return b;
        }
        float run (float x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return (float) y;
        }
    };

    struct Spec
    {
        String name;
        double hz = 220.0;
        std::function<double (int)> harmonic = [] (int h) { return 1.0 / h; };   // each harmonic's amplitude
        double topHz = 10000.0;                     // no harmonics above
        double vibCents = 0.0, vibHz = 5.5;
        std::function<double (double)> semis;       // (H1) when set: the pitch, semitones from hz, at t seconds
        std::function<double (double)> vibDepth;    // (H1) when set: how much of vibCents there is at t seconds (0..1)
        double attackMs = 20.0, hold = 1.6, release = 0.25;
        double decay = 0.0;                         // > 0: the tone dies away with this time constant (s) while held (a pluck)
        double airDb = -100.0, airHz = 3000.0, airQ = 0.8, airAttackMs = 5.0;
        double clickDb = -100.0;                    // a click at the start: its peak against the tone's peak, dB
        double width = 0.0;                         // 0..1: how much of the air differs left and right
        double level = 0.1;                         // the tone's RMS while held
    };

    struct Rec
    {
        Spec spec;
        AudioBuffer<float> audio, tone, air;        // the recording, and its two parts (they add up to it)
        int holdN = 0;                              // samples held
        int note = -1;
    };

    inline Rec record (const Spec& s)
    {
        Rec r;
        r.spec = s;
        const int n = (int) ((s.hold + s.release + 0.15) * sr);
        r.holdN = (int) (s.hold * sr);
        r.note = roundToInt (69.0 + 12.0 * std::log2 (s.hz / 440.0));
        r.tone.setSize (2, n);  r.air.setSize (2, n);  r.audio.setSize (2, n);
        r.tone.clear();  r.air.clear();
        const auto env = [&s] (double t, double attackMs)
        {
            double e = t * 1000.0 < attackMs ? t * 1000.0 / attackMs : 1.0;
            if (s.decay > 0.0) e *= std::exp (-t / s.decay);
            if (t > s.hold) e *= std::exp (-(t - s.hold) / (s.release / 5.0));
            return e;
        };
        double phase = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double f = s.semis == nullptr && s.vibDepth == nullptr
                                 ? s.hz * std::exp2 (s.vibCents / 1200.0 * std::sin (6.283185307179586 * s.vibHz * t))
                                 : s.hz * std::exp2 ((s.semis != nullptr ? s.semis (t) / 12.0 : 0.0)
                                                     + s.vibCents * (s.vibDepth != nullptr ? s.vibDepth (t) : 1.0) / 1200.0 * std::sin (6.283185307179586 * s.vibHz * t));
            phase += f / sr;
            double x = 0.0;
            for (int h = 1; h * s.hz < s.topHz; ++h) x += s.harmonic (h) * std::sin (6.283185307179586 * h * phase);
            r.tone.setSample (0, i, (float) (x * env (t, s.attackMs)));
        }
        r.tone.copyFrom (1, 0, r.tone, 0, 0, n);
        const double toneRms = r.tone.getRMSLevel (0, 0, r.holdN), gain = s.level / std::max (1.0e-9, toneRms);
        r.tone.applyGain ((float) gain);
        if (s.airDb > -90.0 || s.clickDb > -90.0)
        {
            Random rnd (11);
            auto bpC = Biquad::bandPass (s.airHz, s.airQ, sr), bpL = bpC, bpR = bpC;
            for (int i = 0; i < n; ++i)
            {
                const float c = bpC.run (rnd.nextFloat() * 2.0f - 1.0f), l = bpL.run (rnd.nextFloat() * 2.0f - 1.0f), rr = bpR.run (rnd.nextFloat() * 2.0f - 1.0f);
                const double e = env (i / sr, s.airAttackMs);
                r.air.setSample (0, i, (float) (e * ((1.0 - s.width) * c + s.width * l)));
                r.air.setSample (1, i, (float) (e * ((1.0 - s.width) * c + s.width * rr)));
            }
            const double airRms = 0.5 * (r.air.getRMSLevel (0, 0, r.holdN) + r.air.getRMSLevel (1, 0, r.holdN));
            r.air.applyGain (s.airDb > -90.0 ? (float) (s.level * std::pow (10.0, s.airDb / 20.0) / std::max (1.0e-9, airRms)) : 0.0f);
            if (s.clickDb > -90.0)
            {
                const float peak = r.tone.getMagnitude (0, 0, r.holdN), amp = peak * (float) std::pow (10.0, s.clickDb / 20.0);
                Random rc (5);
                for (int i = 0; i < (int) (0.006 * sr); ++i)
                {
                    const float v = amp * (rc.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-i / (0.0012 * sr));
                    for (int ch = 0; ch < 2; ++ch) r.air.addSample (ch, i, v);
                }
            }
        }
        for (int ch = 0; ch < 2; ++ch)
        {
            r.audio.copyFrom (ch, 0, r.tone, ch, 0, n);
            r.audio.addFrom (ch, 0, r.air, ch, 0, n);
        }
        return r;
    }

    inline Spec breathySaw()
    {
        Spec s;  s.name = "breathy saw";
        s.hz = 220.0;  s.vibCents = 25.0;  s.vibHz = 5.5;  s.attackMs = 25.0;  s.hold = 1.6;  s.release = 0.3;
        s.airDb = -12.0;  s.airHz = 3000.0;  s.airQ = 0.8;  s.clickDb = 6.0;  s.width = 0.5;
        return s;
    }
    inline Spec breathyFlute()
    {
        Spec s;  s.name = "breathy flute";
        s.hz = 523.25;  s.harmonic = [] (int h) { return h == 1 ? 1.0 : h == 2 ? 0.25 : h == 3 ? 0.12 : h == 4 ? 0.04 : 0.0; };
        s.vibCents = 15.0;  s.vibHz = 5.0;  s.attackMs = 70.0;  s.hold = 1.4;  s.release = 0.2;
        s.airDb = -9.0;  s.airHz = 1800.0;  s.airQ = 0.6;  s.airAttackMs = 15.0;
        return s;
    }
    inline Spec pluckedBass()
    {
        Spec s;  s.name = "plucked bass";
        s.hz = 110.0;  s.harmonic = [] (int h) { return 1.0 / (h * (1.0 + h / 12.0)); };
        s.attackMs = 3.0;  s.decay = 0.5;  s.hold = 1.2;  s.release = 0.15;
        s.airDb = -32.0;  s.airHz = 2500.0;  s.airQ = 0.7;  s.clickDb = 4.0;
        return s;
    }
    inline Spec cleanSaw()
    {
        Spec s;  s.name = "clean saw";
        s.hz = 110.0;  s.attackMs = 10.0;  s.hold = 1.4;  s.release = 0.2;
        return s;
    }

    // ---- measuring ------------------------------------------------------------------------------------------------------------
    struct Measures { double centroid = 0.0, airDb = -60.0, transientDb = 0.0, levelDb = -200.0; };

    inline std::vector<float> midOf (const AudioBuffer<float>& b)
    {
        std::vector<float> m ((size_t) b.getNumSamples());
        for (int i = 0; i < b.getNumSamples(); ++i) m[(size_t) i] = 0.5f * (b.getSample (0, i) + b.getSample (b.getNumChannels() > 1 ? 1 : 0, i));
        return m;
    }
    // power-weighted mean frequency (Hz, 50 Hz to 16 kHz) over [from, to), 2048-sample Hann frames, half overlapped
    inline double centroidOf (const AudioBuffer<float>& b, int from, int to)
    {
        const auto m = midOf (b);
        const int N = 2048;
        std::vector<std::complex<double>> buf ((size_t) N);
        double sw = 0.0, sf = 0.0;
        for (int s = from; s + N <= to; s += N / 2)
        {
            for (int i = 0; i < N; ++i) buf[(size_t) i] = (0.5 - 0.5 * std::cos (6.283185307179586 * i / N)) * m[(size_t) (s + i)];
            skweepy::wt::fft (buf.data(), N, false);
            for (int k = 1; k < N / 2; ++k)
            {
                const double f = k * sr / N;
                if (f < 50.0 || f > 16000.0) continue;
                const double p = std::norm (buf[(size_t) k]);
                sw += p;  sf += p * f;
            }
        }
        return sw > 0.0 ? sf / sw : 0.0;
    }
    inline double energyOf (const AudioBuffer<float>& b, int from, int to)
    {
        double e = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = std::max (0, from); i < std::min (b.getNumSamples(), to); ++i) e += (double) b.getSample (c, i) * b.getSample (c, i);
        return e;
    }
    inline double levelDb (const AudioBuffer<float>& b, int from, int to)
    {
        return 10.0 * std::log10 (std::max (1.0e-20, energyOf (b, from, to) / (2.0 * std::max (1, to - from))));
    }
    // the loudest 1 ms in the first 30 ms against the middle of the 1 ms levels from 100 ms to 600 ms, dB
    inline double transientOf (const AudioBuffer<float>& b, int from, int to)
    {
        const auto m = midOf (b);
        const int w = (int) (0.001 * sr);
        const auto rmsAt = [&] (int s) { double e = 0.0;  for (int i = s; i < s + w && i < (int) m.size(); ++i) e += (double) m[(size_t) i] * m[(size_t) i];  return std::sqrt (e / w); };
        double peak = 0.0;
        for (int s = from; s < from + (int) (0.03 * sr); s += w / 4) peak = std::max (peak, rmsAt (s));
        std::vector<double> body;
        for (int s = from + (int) (0.1 * sr); s < std::min (to, from + (int) (0.6 * sr)); s += w) body.push_back (rmsAt (s));
        if (body.empty()) return 0.0;
        std::nth_element (body.begin(), body.begin() + (long) body.size() / 2, body.end());
        return 20.0 * std::log10 (std::max (1.0e-12, peak) / std::max (1.0e-12, body[body.size() / 2]));
    }
    inline Measures measureRecording (const Rec& r)
    {
        Measures m;
        m.centroid = centroidOf (r.audio, 0, r.holdN);
        m.airDb = std::max (-60.0, 10.0 * std::log10 (std::max (1.0e-30, energyOf (r.air, 0, r.holdN)) / std::max (1.0e-30, energyOf (r.tone, 0, r.holdN))));
        m.transientDb = transientOf (r.audio, 0, r.holdN);
        m.levelDb = levelDb (r.audio, 0, r.holdN);
        return m;
    }
    // a note of the processor's sound: `note` held `hold` seconds, then let go
    inline AudioBuffer<float> playNote (StarProcessor& p, int note, double hold, double tail = 0.4)
    {
        Player t (p);
        t.on (note, 100);  t.run (hold);  t.off (note);  t.run (tail);
        return t.out;
    }
    struct Made { Measures m;  AudioBuffer<float> audio; };
    // the sound measured as the recording is: the whole, then the tone alone (both noises off) and the air alone (every oscillator off)
    inline Made measureSound (StarProcessor& p, int note, double hold)
    {
        Made made;
        const int holdN = (int) (hold * sr);
        made.audio = playNote (p, note, hold);
        std::array<float, numNoise> noiseWas {};
        std::array<float, numWt> oscWas {};
        for (int k = 0; k < numNoise; ++k) { noiseWas[(size_t) k] = getParam (p, pid::noise (k, "on"));  setParam (p, pid::noise (k, "on"), 0.0f); }
        const auto tone = playNote (p, note, hold);
        for (int k = 0; k < numNoise; ++k) setParam (p, pid::noise (k, "on"), noiseWas[(size_t) k]);
        for (int k = 0; k < numWt; ++k) { oscWas[(size_t) k] = getParam (p, pid::osc (k, "on"));  setParam (p, pid::osc (k, "on"), 0.0f); }
        const auto air = playNote (p, note, hold);
        for (int k = 0; k < numWt; ++k) setParam (p, pid::osc (k, "on"), oscWas[(size_t) k]);
        made.m.centroid = centroidOf (made.audio, 0, holdN);
        made.m.airDb = std::max (-60.0, 10.0 * std::log10 (std::max (1.0e-30, energyOf (air, 0, holdN)) / std::max (1.0e-30, energyOf (tone, 0, holdN))));
        made.m.transientDb = transientOf (made.audio, 0, holdN);
        made.m.levelDb = levelDb (made.audio, 0, holdN);
        return made;
    }
    inline String describe (const Measures& m)
    {
        return "centroid " + String (roundToInt (m.centroid)) + " Hz, air " + String (m.airDb, 1) + " dB, transient " + String (m.transientDb, 1) + " dB, level " + String (m.levelDb, 1) + " dB";
    }
    // the processor's From Audio wavetable job, waited for and taken in
    inline bool makeTable (StarProcessor& p, const File& f, double seconds, int osc, int detail, int part = match::partWhole)
    {
        p.makeWavetableFromAudio (f, 0.0, seconds, osc, part, detail);
        return f1::waitTools (p, 120.0) && p.wasWavetableFromAudioMade();
    }
}

inline void wavetableDetailChecks()
{
    std::cout << "---- G1: MAKE WAVETABLE's Detail (Full, Clean), and made sounds that keep the wavetable" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_g1_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();

    // ---- Full against Clean against the recording, for four recordings
    struct Row { String name;  g1::Measures rec, full, clean;  bool click = false, air = false;  double ms = 0.0;  String said; };
    std::vector<Row> rows;
    for (const auto& spec : { g1::breathySaw(), g1::breathyFlute(), g1::pluckedBass(), g1::cleanSaw() })
    {
        const auto rec = g1::record (spec);
        const auto file = temp.getChildFile (spec.name + ".wav");
        a9::writeAudio (file, rec.audio, sr);
        const double seconds = rec.audio.getNumSamples() / sr;
        Row row;
        row.name = spec.name;
        row.rec = g1::measureRecording (rec);
        row.click = spec.clickDb > -90.0;
        row.air = spec.airDb > -90.0 || row.click;
        if (std::getenv ("SKWEEPY_G1_DEBUG") != nullptr)
        {
            const auto fm = match::makeFull (rec.audio.getReadPointer (0), rec.audio.getReadPointer (1), rec.audio.getNumSamples(), sr, "dbg", 0);
            const auto& L = fm.layer;
            const auto e = [] (const match::EnvShape& x) { return "[a " + String (x.attack, 1) + " d " + String (x.decay, 1) + " s " + String (x.sustain, 2) + " r " + String (x.release, 1) + " c " + String (x.curve, 2) + "]"; };
            say ("DBG level " + String (L.level, 3) + " air " + String (L.airAmount, 3) + " airDb " + String (L.airDb, 1) + " noise " + String (L.noiseType) + "/" + String (L.noiseColour, 2) + "/" + String (L.noisePitch, 0)
                 + " amp " + e (L.amp) + " toneEnv " + String ((int) L.toneEnv) + e (L.tone) + " airEnv " + e (L.airEnv) + " vib " + String (L.vibHz, 2) + "/" + String (L.vibSemis, 3)
                 + " sweep " + String (L.sweepMs, 0) + "/" + String (L.sweepCurve, 2) + " width " + String (L.width, 2) + " fine " + String (L.fine, 1));
        }
        {
            StarProcessor p;
            const auto t0 = Time::getMillisecondCounterHiRes();
            const bool made = g1::makeTable (p, file, seconds, 0, match::detailFull);
            row.ms = Time::getMillisecondCounterHiRes() - t0;
            row.said = p.getWavetableFromAudioMessage();
            auto m = g1::measureSound (p, rec.note, spec.hold);
            row.full = m.m;
            if (! made) row.full.levelDb = -200.0;
            if (const char* env = std::getenv ("SKWEEPY_G1_WAVS"))
            {
                const File folder { String (env) };
                folder.createDirectory();
                a9::writeAudio (folder.getChildFile ("g1_" + spec.name.replace (" ", "_") + "_1_recording.wav"), rec.audio, sr);
                a9::writeAudio (folder.getChildFile ("g1_" + spec.name.replace (" ", "_") + "_3_full.wav"), m.audio, sr);
            }
        }
        {
            StarProcessor p;
            g1::makeTable (p, file, seconds, 0, match::detailClean);
            auto m = g1::measureSound (p, rec.note, spec.hold);
            row.clean = m.m;
            if (const char* env = std::getenv ("SKWEEPY_G1_WAVS"))
                a9::writeAudio (File (String (env)).getChildFile ("g1_" + spec.name.replace (" ", "_") + "_2_clean.wav"), m.audio, sr);
        }
        say (row.name + " (" + String (row.ms / 1000.0, 1) + " s): \"" + row.said + "\"");
        say ("   recording: " + g1::describe (row.rec));
        say ("   Full:      " + g1::describe (row.full));
        say ("   Clean:     " + g1::describe (row.clean));
        rows.push_back (row);
    }
    for (const auto& row : rows)
    {
        const auto cErr = [&] (const g1::Measures& m) { return std::abs (m.centroid / std::max (1.0, row.rec.centroid) - 1.0); };
        const auto aErr = [&] (const g1::Measures& m) { return std::abs (m.airDb - row.rec.airDb); };
        const auto tErr = [&] (const g1::Measures& m) { return std::abs (m.transientDb - row.rec.transientDb); };
        const auto lErr = [&] (const g1::Measures& m) { return std::abs (m.levelDb - row.rec.levelDb); };
        const auto score = [&] (const g1::Measures& m) { return cErr (m) / 0.2 + std::min (10.0, aErr (m) / 4.0) + tErr (m) / 3.0 + lErr (m) / 3.0; };
        const bool hasAir = row.rec.airDb > -40.0;
        const bool airOk = hasAir ? aErr (row.full) <= 4.0 : row.full.airDb <= -40.0;
        check (cErr (row.full) <= 0.2 && airOk && tErr (row.full) <= 3.0 && lErr (row.full) <= 3.0,
               "G1: Full from the " + row.name + " sounds like it: centroid " + String (cErr (row.full) * 100.0, 1) + " % off (at most 20), air " + String (aErr (row.full), 1)
                   + " dB off (at most 4" + (hasAir ? String() : String (", and none added")) + "), transient " + String (tErr (row.full), 1) + " dB off (at most 3), level "
                   + String (lErr (row.full), 1) + " dB off (at most 3)");
        check (score (row.full) < score (row.clean) && cErr (row.full) <= cErr (row.clean) + 0.01 && aErr (row.full) <= aErr (row.clean) + 0.5,
               "G1: Full is nearer the " + row.name + " than Clean (score " + String (score (row.full), 2) + " against " + String (score (row.clean), 2)
                   + "; the centroid and the air no further off)");
    }

    const auto sameTable = [] (const Table* a, const Table* b)
    {
        if (a == nullptr || b == nullptr || a->numFrames != b->numFrames) return false;
        for (int f = 0; f < a->numFrames; ++f)
            for (int i = 0; i < skweepy::wt::mipSize (0); ++i) if (! a4::exact (a->data (f, 0)[i], b->data (f, 0)[i])) return false;
        return true;
    };
    const auto routesTo = [] (const mutate::Sound& s, int dst)
    {
        for (int k = 0; k < numSlots; ++k)
            if (s.whole (pid::slot (k, "dst")) == dst && s.whole (pid::slot (k, "src")) >= sMod1 && s.whole (pid::slot (k, "src")) < sMod1 + numMod && std::abs (s.get (pid::slot (k, "amt"))) > 0.0f) return true;
        return false;
    };
    const auto airNoise = [] (const mutate::Sound& s)       // the noise that is on, or -1
    {
        for (int k = 0; k < numNoise; ++k) if (s.on (pid::noise (k, "on"))) return k;
        return -1;
    };
    const auto rec = g1::record (g1::breathySaw());
    const double seconds = rec.audio.getNumSamples() / sr;
    const auto sawFile = temp.getChildFile ("Breathy Saw.wav");
    const auto fluteRec = g1::record (g1::breathyFlute());
    const auto fluteFile = temp.getChildFile ("Breathy Flute.wav");
    a9::writeAudio (sawFile, rec.audio, sr);
    a9::writeAudio (fluteFile, fluteRec.audio, sr);
    const int userSlot = Tables::userIndex();

    // ---- Full in the processor: what it sets up, one step of UNDO, the project and a user preset
    {
        StarProcessor p;
        p.setUserPresetFolder (temp);
        p.loadFactoryPreset (20);
        const auto before = p.getSound();
        const bool made = g1::makeTable (p, sawFile, seconds, 1, match::detailFull);
        const auto after = p.getSound();
        const auto said = p.getWavetableFromAudioMessage();
        const int nz = airNoise (after);
        const bool ownAir = nz >= 0 && roundToInt (after.get (pid::noise (nz, "type"))) == ntRecorded && p.getUserAir (nz) != nullptr
                            && p.getUserAir (nz) == p.getMadeLayer().airSample;
        const bool setUp = made && roundToInt (after.get (pid::osc (1, "table"))) == userSlot && after.on (pid::osc (1, "on")) && nz >= 0
                           && routesTo (after, oscDest (1, odPos)) && ownAir && routesTo (after, dPitch)
                           && p.getUserWavetableName (1) == "Breathy Saw" && p.getDisplayTable (1) != nullptr && p.getDisplayTable (1)->numFrames > match::maxTableFrames;
        say ("Full into Osc 2 over a factory preset: \"" + said + "\"");
        check (setUp && said.startsWith ("Full") && said.contains ("Osc 2") && said.contains ("Air: Noise") && said.contains ("Mod") && said.contains ("vibrato"),
               "G1: Full puts a table of more than 64 frames into Osc 2, sweeps its Position with a mod, plays the recording's own air on a noise (type Recorded), adds the vibrato, and says what it set up");
        const bool canUndo = p.undoManager.canUndo();
        p.undoManager.undo();
        const bool undone = p.getSound() == before;
        p.undoManager.redo();
        const bool redone = p.getSound() == after;
        check (canUndo && undone && redone, "G1: Full is one step of UNDO: one UNDO gives back the sound as it was, REDO brings Full back");

        MemoryBlock state;
        p.getStateInformation (state);
        StarProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        const bool project = q.getSound() == after && sameTable (p.getDisplayTable (1), q.getDisplayTable (1)) && q.getUserWavetableName (1) == "Breathy Saw";
        const auto saved = p.saveUserPreset ("G1 Full Saw");
        StarProcessor r;
        r.setUserPresetFolder (temp);
        const bool preset = saved.wasOk() && r.loadUserPreset ("G1 Full Saw") && sameTable (p.getDisplayTable (1), r.getDisplayTable (1));
        bool presetSound = preset;
        const auto rs = r.getSound();
        for (int i = 0; i < rs.size() && presetSound; ++i) if (! match::keeps (i)) presetSound = a4::exact (rs.v[(size_t) i], after.v[(size_t) i]);
        check (project && presetSound, "G1: a Full sound comes back exactly (its table and every setting) with the project and with a user preset loaded into a new instance");

        // Clean: only the table and the oscillator's Wavetable
        StarProcessor c;
        c.loadFactoryPreset (20);
        auto expect = c.getSound();
        g1::makeTable (c, sawFile, seconds, 0, match::detailClean);
        expect.set (pid::osc (0, "table"), (float) userSlot);
        check (c.wasWavetableFromAudioMade() && c.getSound() == expect && ! c.getWavetableFromAudioMessage().startsWith ("Full"),
               "G1: Clean changes nothing but Osc 1's Wavetable (the table alone, as before): \"" + c.getWavetableFromAudioMessage() + "\"");
    }

    // ---- the audio thread: nothing allocates while a Full sound is taken in under a held note, or while it plays
    {
        StarProcessor p;
        f1::Run run (p);
        MidiBuffer on;
        on.addEvent (MidiMessage::noteOn (1, rec.note, (uint8) 100), 0);
        run.blocks (8, false, &on);
        g1::makeTable (p, sawFile, seconds, 0, match::detailFull);
        run.allocations = 0;
        run.blocks (24, true);
        const int under = run.allocations;
        MidiBuffer again;
        again.addEvent (MidiMessage::noteOff (1, rec.note), 0);
        again.addEvent (MidiMessage::noteOn (1, rec.note, (uint8) 100), 8);
        const int from = run.out.getNumSamples();
        run.blocks (300, true, &again);
        float pk = 0.0f;  bool fin = true;
        for (int ch = 0; ch < 2; ++ch) for (int i = from; i < run.out.getNumSamples(); ++i) { fin = fin && std::isfinite (run.out.getSample (ch, i));  pk = std::max (pk, std::abs (run.out.getSample (ch, i))); }
        check (under == 0 && run.allocations == 0 && fin && pk > 0.01f,
               "G1: nothing allocates on the audio thread while a Full sound is taken in under a held note (" + String (under) + ") or while it plays a new note ("
                   + String (run.allocations - under) + "), and it sounds");
    }

    // ---- MAKE SOUNDS after MAKE WAVETABLE: the made sounds keep the wavetable
    {
        StarProcessor p;
        p.setUserPresetFolder (temp);
        int rev = p.getFromAudioRevision();
        p.makeFromAudio (sawFile, 0.0, seconds, { 0.0f, 0.5f, 7u });
        const bool sounds = a9::waitFor (p, rev, 120.0) && p.getFromAudioResult().ok;
        g1::makeTable (p, sawFile, seconds, 1, match::detailFull);
        const auto* tab = p.getDisplayTable (1);
        const int airType = airNoise (p.getSound()) >= 0 ? roundToInt (p.getSound().get (pid::noise (airNoise (p.getSound()), "type"))) : -1;
        const auto res = p.getFromAudioResult();
        bool keptAll = sounds && tab != nullptr && p.isWavetableKept() && p.getKeptWavetableOsc() == 1;
        String why;
        for (int k = 0; k < match::numVariants && keptAll; ++k)
        {
            const auto was = p.getSound();
            p.auditionFromAudio (k);
            const auto s = p.getSound();
            int nz = -1;                                    // the noise that plays the made air (the sound's own noise may be on too)
            for (int q = 0; q < numNoise; ++q)
                if (s.on (pid::noise (q, "on")) && roundToInt (s.get (pid::noise (q, "type"))) == airType && p.getUserAir (q) == p.getMadeLayer().airSample) nz = q;
            const bool kept = roundToInt (s.get (pid::osc (1, "table"))) == userSlot && s.on (pid::osc (1, "on")) && p.getDisplayTable (1) == tab
                              && p.getUserWavetableName (1) == "Breathy Saw" && routesTo (s, oscDest (1, odPos)) && nz >= 0 && airType == ntRecorded
                              && p.getFromAudioAuditioned() == k;
            // the variant's own settings stay where the wavetable leaves them alone (its filter, say)
            const float cut = res.variant[(size_t) k].sound.get (pid::fil ("cutoff"));
            const bool own = std::abs (s.get (pid::fil ("cutoff")) - cut) <= 1.0e-3f * std::max (1.0f, std::abs (cut));
            const auto heard = a9::hear (p, res.variant[(size_t) k].playNote);
            p.undoManager.undo();
            const bool undone = p.getSound() == was;
            p.undoManager.redo();
            if (! (kept && own && undone && heard.finite && heard.peak > 0.01f))
            {
                keptAll = false;
                why = "sound " + String (k + 1) + ": table " + String (roundToInt (s.get (pid::osc (1, "table")))) + " on " + String ((int) s.on (pid::osc (1, "on")))
                      + " same table " + String ((int) (p.getDisplayTable (1) == tab)) + " swept " + String ((int) routesTo (s, oscDest (1, odPos))) + " noise " + String (nz)
                      + " chosen " + String (p.getFromAudioAuditioned()) + " own " + String ((int) own) + " undo " + String ((int) undone) + " peak " + String (heard.peak, 3);
            }
            if (k == 1) say ("sound 2 with the wavetable kept: Osc 2 table " + String (roundToInt (s.get (pid::osc (1, "table")))) + ", air on Noise " + String (nz + 1) + ", peak " + String (heard.peak, 3));
        }
        check (keptAll, "G1: after MAKE WAVETABLE, each of the four made sounds keeps the wavetable on Osc 2 (swept, with its air), keeps its own settings elsewhere, "
                        "sounds, shows as chosen, and is one step of UNDO" + (why.isNotEmpty() ? " (not " + why + ")" : String()));

        p.setKeepWavetable (false);
        p.auditionFromAudio (2);
        const bool offOld = ! p.isWavetableKept() && roundToInt (p.getSound().get (pid::osc (1, "table"))) == roundToInt (res.variant[2].sound.get (pid::osc (1, "table"))) && p.getFromAudioAuditioned() == 2;
        p.setKeepWavetable (true);
        rev = p.getFromAudioRevision();
        p.makeFromAudio (fluteFile, 0.0, fluteRec.audio.getNumSamples() / sr, { 0.0f, 0.5f, 7u });
        a9::waitFor (p, rev, 120.0);
        p.auditionFromAudio (0);
        const auto res2 = p.getFromAudioResult();
        const bool otherFile = res2.ok && ! p.isWavetableKept() && roundToInt (p.getSound().get (pid::osc (1, "table"))) == roundToInt (res2.variant[0].sound.get (pid::osc (1, "table")));
        rev = p.getFromAudioRevision();
        p.makeFromAudio (sawFile, 0.0, seconds, { 0.0f, 0.5f, 7u });
        a9::waitFor (p, rev, 120.0);
        const bool back = p.isWavetableKept();
        const auto other = temp.getChildFile ("Other Cycle.wav");
        AudioBuffer<float> cyc (1, 2048);
        for (int i = 0; i < 2048; ++i) cyc.setSample (0, i, (float) std::sin (6.283185307179586 * i / 2048.0));
        a9::writeAudio (other, cyc, sr);
        const bool loaded = p.loadUserWavetable (1, other).wasOk();
        const bool replaced = loaded && ! p.isWavetableKept();
        check (offOld && otherFile && back && replaced,
               "G1: with \"keep my wavetable\" off a made sound brings its own wavetable; a sound made from another file, or a table replaced since, does not keep it");
    }

    // ---- the tab: Detail (Full first) and "keep my wavetable" (on)
    {
        StarProcessor p;
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::SidePanel*> panels;
        if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
        if (ed == nullptr || panels.size() != 1) { check (false, "G1: the editor holds one side panel");  temp.deleteRecursively();  return; }
        auto* fa = &panels[0]->audio;
        const auto refresh = [&] { ed->refreshForTests();  ed->refreshForTests(); };
        ed->setSidePanel (true, StarEditor::sideFromAudio);
        refresh();
        bool inside = true;
        for (Component* comp : { (Component*) &fa->detailPick, (Component*) &fa->keepTable, (Component*) &fa->oscPick, (Component*) &fa->makeTable })
            inside = inside && fa->getLocalBounds().contains (comp->getBounds()) && b8::shownIn (*comp, ed);
        const bool overlap = fa->detailPick.getBounds().intersects (fa->makeTable.getBounds()) || fa->detailPick.getBounds().intersects (fa->oscPick.getBounds())
                             || fa->keepTable.getBounds().intersects (fa->variant[3]->getBounds());
        check (inside && ! overlap && fa->detailPick.getNumItems() == match::numDetails && fa->detailPick.getText() == "Full" && fa->keepTable.getToggleState() && p.getKeepWavetable(),
               "G1: FROM AUDIO shows Detail (Full, Clean; Full first) and \"Keep my wavetable\" (on), inside the tab and clear of each other");
        fa->loadFile (sawFile);
        fa->wave.setRange (0.0, seconds);
        const auto run = [&]
        {
            fa->makeTable.onClick();
            const auto until = Time::getMillisecondCounterHiRes() + 120000.0;
            while (p.isMakingWavetable() && Time::getMillisecondCounterHiRes() < until) { Thread::sleep (5);  refresh(); }
            refresh();
        };
        fa->detailPick.setSelectedId (match::detailClean + 1, sendNotificationSync);
        run();
        const bool clean = ! fa->tableSaid.startsWith ("Full") && airNoise (p.getSound()) < 0 && roundToInt (getParam (p, pid::osc (0, "table"))) == userSlot;
        fa->detailPick.setSelectedId (match::detailFull + 1, sendNotificationSync);
        run();
        const bool full = fa->tableSaid.startsWith ("Full") && airNoise (p.getSound()) >= 0;
        say ("the tab says: \"" + fa->tableSaid + "\"");
        {   // AIR and LOW AIR: shown, inside the tab, clear of the rest, and they turn the made air's noise's Volume and Low Air
            const int nz = p.getMadeAirNoise();
            bool inAir = true;
            for (Component* comp : { (Component*) &fa->airVol, (Component*) &fa->airLow })
                inAir = inAir && fa->getLocalBounds().contains (comp->getBounds()) && b8::shownIn (*comp, ed)
                        && ! comp->getBounds().intersects (fa->makeTable.getBounds()) && ! comp->getBounds().intersects (fa->oscPick.getBounds())
                        && ! comp->getBounds().intersects (fa->keepTable.getBounds());
            const bool enabled = nz >= 0 && fa->airVol.isEnabled() && fa->airLow.isEnabled();
            fa->airVol.setValue (-6.0, sendNotificationSync);
            fa->airLow.setValue (-9.0, sendNotificationSync);
            const float vol = nz >= 0 ? getParam (p, pid::noise (nz, "vol")) : 99.0f, low = nz >= 0 ? getParam (p, pid::noise (nz, "low")) : 99.0f;
            setParam (p, pid::noise (std::max (0, nz), "vol"), 3.0f);                  // and they follow the parameter
            refresh();
            const bool follows = std::abs (fa->airVol.getValue() - 3.0) < 0.05;
            setParam (p, pid::noise (std::max (0, nz), "vol"), 0.0f);
            setParam (p, pid::noise (std::max (0, nz), "low"), 0.0f);
            refresh();
            bool onPanel = true;                                                          // every noise has Volume and Low Air on the Noise pop-up
            std::function<bool (Component&, const String&)> has = [&has] (Component& c, const String& id)   // anywhere in the editor, pop-ups included
            {
                if (auto* arc = dynamic_cast<gui::ArcControl*> (&c); arc != nullptr && arc->paramId() == id) return true;
                for (auto* child : c.getChildren()) if (has (*child, id)) return true;
                return false;
            };
            for (int k = 0; k < numNoise; ++k)
                for (const char* what : { "vol", "low" }) onPanel = onPanel && has (*ed, pid::noise (k, what));
            if (const char* dir = std::getenv ("SKWEEPY_SHOT_DIR"))                         // pictures of the tab and the Noise pop-up, to look at
            {
                fa->airVol.setValue (-6.0, sendNotificationSync);
                fa->airLow.setValue (-9.0, sendNotificationSync);
                refresh();
                const auto shoot = [dir] (Component& c, const String& name)
                {
                    auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
                    const auto f = File (dir).getChildFile (name);
                    f.deleteFile();
                    FileOutputStream out (f);
                    PNGImageFormat().writeImageToStream (image, out);
                };
                shoot (fa->getParentComponent() != nullptr ? *fa->getParentComponent() : (Component&) *fa, "from_audio_tab.png");
                std::function<Component* (Component&)> findVol = [&findVol] (Component& c) -> Component*     // Noise 1's Volume knob, then its panel
                {
                    if (auto* arc = dynamic_cast<gui::ArcControl*> (&c); arc != nullptr && arc->paramId() == pid::noise (0, "vol")) return &c;
                    for (auto* child : c.getChildren()) if (auto* f = findVol (*child)) return f;
                    return nullptr;
                };
                if (auto* knob = findVol (*ed))
                    if (auto* box = knob->getParentComponent(); box != nullptr && box->getParentComponent() != nullptr)
                    {
                        auto* panel = box->getParentComponent();
                        if (panel->getWidth() < 200 || panel->getHeight() < 100) panel->setSize (1160, 300);
                        shoot (*panel, "noise_panel.png");
                    }
                setParam (p, pid::noise (nz, "vol"), 0.0f);
                setParam (p, pid::noise (nz, "low"), 0.0f);
                refresh();
            }
            say ("AIR and LOW AIR turn Noise " + String (nz + 1) + ": Volume " + String (vol, 1) + " dB, Low Air " + String (low, 1) + " dB (inside " + String ((int) inAir)
                 + ", on " + String ((int) enabled) + ", follows " + String ((int) follows) + ", on the panel " + String ((int) onPanel) + ")");
            check (inAir && enabled && std::abs (vol + 6.0f) < 0.05f && std::abs (low + 9.0f) < 0.05f && follows && onPanel,
                   "From Audio: AIR and LOW AIR sit under MAKE WAVETABLE, clear of the rest, turn the Volume and Low Air of the noise that plays the made air (and follow them), "
                   "and every noise has Volume and Low Air on its panel");
        }
        fa->keepTable.setToggleState (false, dontSendNotification);
        fa->keepTable.onClick();
        const bool off = ! p.getKeepWavetable();
        fa->keepTable.setToggleState (true, dontSendNotification);
        fa->keepTable.onClick();
        check (clean && full && off && p.getKeepWavetable(), "G1: Detail chooses what MAKE WAVETABLE does (Clean: the table alone; Full: the sound around it), and the switch sets whether made sounds keep it");
        base.reset();
    }
    temp.deleteRecursively();
}

} // namespace magcheck
