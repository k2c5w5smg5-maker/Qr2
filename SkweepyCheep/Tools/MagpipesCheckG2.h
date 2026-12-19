// The Magpipes check tool, package G2: the From Audio preview's level and the effects' Send as a matrix destination.
// - the preview is matched to the loudness target: a quiet file and a loud file come out within 1.5 dB of each other (and of
//   the target), and no peak passes -1 dBFS, a part full of clicks and the level knob at +6 dB included
// - the level knob changes the level by the dB it is set to; the LUFS meter reads the preview while it plays
// - the synth's sound, and what the loudness stage does to it, are the same with a preview playing as without
// - synth + preview never pass the output ceiling (the limiter's, else -1 dBFS): only the preview is turned down, at once, and
//   comes back smoothly
// - a preview started while the synth sounds is matched to the synth's loudness (its last 3 s), else to the target
// - the level knob is kept with the project (its View), never with a preset
// - nothing allocates on the audio thread while the preview plays and its knob moves
// - FX X / Y / Z Send are matrix destinations 138 to 140, after every older one (whose numbers stay as they were)
// - an LFO routed to FX X Send moves the reverb's amount; at amount 0 the sound is the sound without the row, bit for bit;
//   a row from a macro at full does what the send knob does; a modulator dropped on the send knob makes that matrix row
// Needs MagpipesCheckF1.h (its allocation counter, Run and waitTools) included before it.
#pragma once

#include "MagpipesCheckF1.h"

namespace magcheck
{

namespace g2
{
    // 2 s files at 48 kHz, for the preview
    inline AudioBuffer<float> quietChord()                  // a soft saw chord, peaks about -30 dBFS
    {
        AudioBuffer<float> b (2, (int) (2.0 * sr));
        const double hz[] = { 220.0, 277.18, 329.63 };
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, env = std::min (1.0, t / 0.05) * (0.7 + 0.3 * std::exp (-t * 2.0));
            double x = 0.0;
            for (double f : hz) for (int h = 1; h * f < 8000.0; ++h) x += std::sin (6.283185307179586 * f * h * t) / h;
            b.setSample (0, i, (float) (0.006 * env * x));
            b.setSample (1, i, (float) (0.006 * env * x));
        }
        return b;
    }
    inline AudioBuffer<float> loudNoise()                   // a bass tone under bright noise, peaks near 0 dBFS
    {
        AudioBuffer<float> b (2, (int) (2.0 * sr));
        Random r (11);
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                b.setSample (c, i, (float) (0.5 * std::sin (6.283185307179586 * 55.0 * i / sr) + 0.45 * (r.nextFloat() * 2.0f - 1.0f)));
        const float m = b.getMagnitude (0, b.getNumSamples());
        b.applyGain (0.98f / m);
        return b;
    }
    inline AudioBuffer<float> clicks()                      // a very quiet tone with hard clicks at 0.95: far more peak than loudness
    {
        AudioBuffer<float> b (2, (int) (2.0 * sr));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float x = 0.002f * (float) std::sin (6.283185307179586 * 330.0 * i / sr);
            if (i % 12000 < 3) x = (i % 12000 == 1) ? -0.95f : 0.95f;
            b.setSample (0, i, x);  b.setSample (1, i, x);
        }
        return b;
    }

    // a fresh processor previews `file` with the level knob at `levelDb`: what came out while it played, and the meter
    struct Heard
    {
        AudioBuffer<float> out { 2, 0 };
        float lufs = skweepy::loud::silentLufs, peak = 0.0f, meterBefore = 0.0f, meterDuring = 0.0f, meterAfter = 0.0f, matchDb = 0.0f;
        bool played = false;
    };
    inline Heard preview (const File& file, float levelDb, bool moveKnob = false, int* allocations = nullptr)
    {
        Heard h;
        StarProcessor p;
        f1::Run run (p);
        run.blocks (4);
        h.meterBefore = p.loudness.read().momentary;
        p.setPreviewLevelDb (levelDb);
        p.previewFromAudio (file, 0.0, 2.0);
        h.played = f1::waitTools (p) && p.isPreviewPlaying();
        h.matchDb = p.getPreviewMatchDb();
        const int start = run.out.getNumSamples(), len = (int) (2.0 * sr) / block;
        for (int k = 0; k < len; ++k)
        {
            if (moveKnob) p.setPreviewLevelDb (levelDb - 3.0f * (float) (k % 2));
            run.blocks (1, allocations != nullptr);
            if (k == (int) (1.5 * sr) / block) h.meterDuring = p.loudness.read().momentary;
        }
        if (allocations != nullptr) *allocations = run.allocations;
        h.out.setSize (2, run.out.getNumSamples() - start);
        for (int c = 0; c < 2; ++c) h.out.copyFrom (c, 0, run.out, c, start, h.out.getNumSamples());
        h.lufs = match::loudnessOf (h.out, sr);
        h.peak = h.out.getMagnitude (0, h.out.getNumSamples());
        run.blocks ((int) (1.0 * sr) / block);
        h.meterAfter = p.loudness.read().momentary;
        return h;
    }
    inline float rmsDb (const AudioBuffer<float>& b)
    {
        double e = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) e += (double) b.getSample (c, i) * b.getSample (c, i);
        return (float) (10.0 * std::log10 (std::max (1.0e-20, e / (2.0 * b.getNumSamples()))));
    }

    // Init with a reverb in X (send `send`, return 0.8), a held note, and whatever `extra` sets: what came out
    inline AudioBuffer<float> reverbTake (float send, const std::function<void (StarProcessor&)>& extra, double hold = 4.0)
    {
        StarProcessor p;
        p.initPatch();
        setParam (p, "fxX_type", (float) fxReverb);
        setParam (p, "fxX_mix", 0.8f);
        setParam (p, "fxX_p1", 0.2f);                       // a small room: a short tail, so the send's movement is heard
        setParam (p, "fxX_send", send);
        // Mod 1: a 0.5 Hz sine LFO, both ways
        setParam (p, pid::mod (0, "type"), (float) mtLfo);  setParam (p, pid::mod (0, "shape"), 0.0f);  setParam (p, pid::mod (0, "sync"), 0.0f);
        setParam (p, pid::mod (0, "rate"), 0.5f);  setParam (p, pid::mod (0, "level"), 1.0f);  setParam (p, pid::mod (0, "bipolar"), 1.0f);
        if (extra) extra (p);
        Player t (p);
        t.on (48, 110);
        t.run (hold);
        return t.out;
    }
    // how much the loudness of `wet` moves from one 50 ms window to the next, over 0.5 s to the end: (largest - smallest) / mean
    inline float swing (const AudioBuffer<float>& wet)
    {
        const int w = (int) (0.05 * sr);
        float lo = 1.0e9f, hi = 0.0f;  double sum = 0.0;  int n = 0;
        for (int s = (int) (0.5 * sr); s + w <= wet.getNumSamples(); s += w)
        {
            const float r = 0.5f * (wet.getRMSLevel (0, s, w) + wet.getRMSLevel (1, s, w));
            lo = jmin (lo, r);  hi = jmax (hi, r);  sum += r;  ++n;
        }
        return n > 0 && sum > 0.0 ? (hi - lo) / (float) (sum / n) : 0.0f;
    }
}

inline void previewLevelSendChecks()
{
    using namespace g2;
    std::cout << "---- G2: the preview's level and meter, and FX Send as a matrix destination" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_g2_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();
    const auto quietFile = temp.getChildFile ("Quiet Chord.wav"), loudFile = temp.getChildFile ("Loud Noise.wav"), clickFile = temp.getChildFile ("Clicks.wav");
    const bool written = a9::writeAudio (quietFile, quietChord(), sr) && a9::writeAudio (loudFile, loudNoise(), sr) && a9::writeAudio (clickFile, clicks(), sr);
    const float target = StarProcessor().loudness.targetLufs(), ceiling = std::pow (10.0f, -1.0f / 20.0f);

    // ---- the preview's loudness: matched to the target
    {
        const auto quietIn = match::loudnessOf (quietChord(), sr), loudIn = match::loudnessOf (loudNoise(), sr);
        const auto q = preview (quietFile, 0.0f), l = preview (loudFile, 0.0f);
        say ("the files: quiet " + String (quietIn, 1) + " LUFS, peak " + String (quietChord().getMagnitude (0, (int) (2.0 * sr)), 3) + "; loud " + String (loudIn, 1)
             + " LUFS, peak " + String (loudNoise().getMagnitude (0, (int) (2.0 * sr)), 3) + "; the target " + String (target, 1) + " LUFS");
        say ("previewed: quiet " + String (q.lufs, 2) + " LUFS (matched by " + String (q.matchDb, 2) + " dB, peak " + String (q.peak, 3) + "), loud " + String (l.lufs, 2)
             + " LUFS (matched by " + String (l.matchDb, 2) + " dB, peak " + String (l.peak, 3) + "): " + String (std::abs (q.lufs - l.lufs), 2) + " dB apart");
        check (written && q.played && l.played && std::abs (q.lufs - l.lufs) <= 1.5f && std::abs (q.lufs - target) <= 1.5f && std::abs (l.lufs - target) <= 1.5f
                   && std::abs (quietIn - loudIn) > 20.0f,
               "a quiet file and a loud file (" + String (std::abs (quietIn - loudIn), 0) + " dB apart) preview within 1.5 dB of each other, at the loudness target");

        const auto c = preview (clickFile, 0.0f), cUp = preview (clickFile, 6.0f), lUp = preview (loudFile, 6.0f);
        say ("peaks: quiet " + String (q.peak, 4) + ", loud " + String (l.peak, 4) + ", clicks " + String (c.peak, 4) + " (" + String (c.lufs, 1) + " LUFS, matched by "
             + String (c.matchDb, 1) + " dB), clicks at +6 dB " + String (cUp.peak, 4) + ", loud at +6 dB " + String (lUp.peak, 4) + "; the ceiling " + String (ceiling, 4));
        check (q.peak < ceiling && l.peak < ceiling && c.peak < ceiling && cUp.peak < ceiling && lUp.peak < ceiling && c.played && c.peak > 0.5f,
               "no peak of the preview passes -1 dBFS: a part full of clicks, and the level knob at +6 dB, included");

        // ---- the level knob
        const auto lDown6 = preview (loudFile, -6.0f), lDown12 = preview (loudFile, -12.0f), qUp6 = preview (quietFile, 6.0f);
        const float at0 = rmsDb (l.out), d6 = rmsDb (lDown6.out) - at0, d12 = rmsDb (lDown12.out) - at0, u6 = rmsDb (qUp6.out) - rmsDb (q.out);
        const float roomUp = jmin (6.0f, 20.0f * std::log10 (0.999f * ceiling / jmax (1.0e-9f, q.peak)));    // what the quiet one's peaks allow
        say ("the level knob: -6 dB gives " + String (d6, 2) + " dB, -12 dB gives " + String (d12, 2) + " dB (loud file); +6 dB gives " + String (u6, 2)
             + " dB (quiet file; its peaks allow " + String (roomUp, 2) + " dB)");
        check (std::abs (d6 + 6.0f) < 0.1f && std::abs (d12 + 12.0f) < 0.1f && std::abs (u6 - roomUp) < 0.1f,
               "the preview's level knob changes its level by the dB it is set to (above 0 only as far as the peaks allow)");

        // ---- the meter
        say ("the LUFS meter (momentary): before " + String (l.meterBefore, 1) + ", 1.5 s into the loud file's preview " + String (l.meterDuring, 1) + ", a second after it ended "
             + String (l.meterAfter, 1));
        check (l.meterBefore < -100.0f && std::abs (l.meterDuring - target) < 2.0f && l.meterAfter < -60.0f,
               "the LUFS meter reads the preview while it plays (at the target), and falls back once it has ended");

        // ---- nothing allocates
        int allocations = -1;
        const auto moved = preview (loudFile, -2.0f, true, &allocations);
        check (moved.played && allocations == 0, "nothing allocates on the audio thread while the preview plays and its level knob moves every block ("
                                                  + String (allocations) + " allocations)");
    }

    // ---- the synth's own sound: the same with a preview playing, and the loudness stage does the same to it
    {
        const auto run = [&] (bool notes, bool withPreview, float levelDb, float& gainOut, float& integratedOut, float& duckOut)
        {
            StarProcessor p;
            p.loadFactoryPreset (3);
            setParam (p, "lufs_auto", 1.0f);  setParam (p, "lufs_speed", 2.0f);  setParam (p, "lufs_limit", 1.0f);
            Player t (p);
            p.setPreviewLevelDb (levelDb);
            if (withPreview) { p.previewFromAudio (loudFile, 0.0, 2.0);  f1::waitTools (p); }
            const int ns[] = { 36, 43, 39, 48 };
            duckOut = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                if (notes) t.on (ns[k], 110);
                for (int b = 0; b < 3; ++b) { t.run (0.1);  duckOut = jmin (duckOut, p.getPreviewDuckDb()); }
                if (notes) t.off (ns[k]);
                for (int b = 0; b < 2; ++b) { t.run (0.1);  duckOut = jmin (duckOut, p.getPreviewDuckDb()); }
            }
            gainOut = p.loudness.read().gain;
            integratedOut = p.loudness.read().integrated;
            return t.out;
        };
        float g1 = 0, g2v = 0, g3 = 0, i1 = 0, i2 = 0, i3 = 0, d1 = 0, d2 = 0, d3 = 0;
        // the preview turned down 18 dB: the sum never reaches the ceiling, so what is added is exactly the preview
        const auto synth = run (true, false, 0.0f, g1, i1, d1), both = run (true, true, -18.0f, g2v, i2, d2), alone = run (false, true, -18.0f, g3, i3, d3);
        float worst = synth.getNumSamples() == both.getNumSamples() && both.getNumSamples() == alone.getNumSamples() ? 0.0f : 1.0e9f;
        for (int c = 0; c < 2 && worst < 1.0f; ++c)
            for (int i = 0; i < synth.getNumSamples(); ++i) worst = jmax (worst, std::abs (both.getSample (c, i) - alone.getSample (c, i) - synth.getSample (c, i)));
        say ("auto level on, limiter on, preview at -18 dB: the synth's auto gain " + String (g1, 3) + " dB alone, " + String (g2v, 3) + " dB with the preview playing; with the preview the meter reads "
             + String (i2, 1) + " LUFS integrated against " + String (i1, 1) + "; turned down by at most " + String (d2, 2) + " dB; (synth + preview) - preview against the synth alone: at most " + String (worst, 8));
        check (std::abs (g1 - g2v) <= 0.0f && worst < 1.0e-5f && d2 >= 0.0f && alone.getMagnitude (0, alone.getNumSamples()) > 0.01f && i2 > i1,
               "the synth's sound, and what the auto level and limiter do to it, are the same with a preview playing; only the meter hears the preview");
    }

    // ---- the sum under the ceiling: only the preview is turned down, at once, and comes back smoothly
    {
        // limiter on at -3 dBTP (or off: -1 dBFS), a loud preset played hard, the loud file at +6 dB on top
        const auto run = [&] (bool notes, bool withPreview, bool limiterOn, float& duckOut)
        {
            StarProcessor p;
            p.loadFactoryPreset (3);
            setParam (p, "master", 6.0f);
            setParam (p, "lufs_limit", limiterOn ? 1.0f : 0.0f);  setParam (p, "lufs_ceiling", -3.0f);
            Player t (p);
            p.setPreviewLevelDb (6.0f);
            if (withPreview) { p.previewFromAudio (loudFile, 0.0, 2.0);  f1::waitTools (p); }
            duckOut = 0.0f;
            const int ns[] = { 36, 43, 39, 48 };
            for (int k = 0; k < 4; ++k)
            {
                if (notes) { t.on (ns[k], 127);  t.on (ns[k] + 12, 127); }
                for (int b = 0; b < 3; ++b) { t.run (0.1);  duckOut = jmin (duckOut, p.getPreviewDuckDb()); }
                if (notes) { t.off (ns[k]);  t.off (ns[k] + 12); }
                for (int b = 0; b < 2; ++b) { t.run (0.1);  duckOut = jmin (duckOut, p.getPreviewDuckDb()); }
            }
            return t.out;
        };
        for (const bool limiterOn : { true, false })
        {
            float d1 = 0, d2 = 0, d3 = 0;
            const auto synth = run (true, false, limiterOn, d1), both = run (true, true, limiterOn, d2), alone = run (false, true, limiterOn, d3);
            const float top = 0.999f * std::pow (10.0f, (limiterOn ? -3.0f : -1.0f) / 20.0f);
            const int n = jmin (synth.getNumSamples(), jmin (both.getNumSamples(), alone.getNumSamples()));
            // every sample: the sum under the ceiling (or, where the synth alone is over it, no louder than the synth); what was
            // added is the preview times a turn-down between 0 and 1, the same on both sides; the turn-down rises slowly
            float over = 0.0f, ratioLo = 1.0f, ratioHi = 0.0f, sides = 0.0f, rise = 0.0f, lastR = -1.0f;
            for (int i = 0; i < n; ++i)
            {
                float r[2] = { -1.0f, -1.0f };
                for (int c = 0; c < 2; ++c)
                {
                    const float s = synth.getSample (c, i), o = both.getSample (c, i), a = alone.getSample (c, i);
                    over = jmax (over, std::abs (o) - jmax (top, std::abs (s)));
                    if (std::abs (a) > 0.02f) { r[c] = (o - s) / a;  ratioLo = jmin (ratioLo, r[c]);  ratioHi = jmax (ratioHi, r[c]); }
                }
                if (r[0] >= 0.0f && r[1] >= 0.0f) sides = jmax (sides, std::abs (r[0] - r[1]));
                if (r[0] >= -0.5f)
                {
                    if (lastR >= 0.0f) rise = jmax (rise, r[0] - lastR);
                    lastR = r[0];
                }
            }
            const float synthPeak = synth.getMagnitude (0, n), sumPeak = both.getMagnitude (0, n), previewPeak = alone.getMagnitude (0, n);
            say (String (limiterOn ? "limiter on (-3 dBTP)" : "limiter off (-1 dBFS)") + ": synth peak " + String (synthPeak, 4) + ", preview alone " + String (previewPeak, 4)
                 + ", the sum " + String (sumPeak, 4) + " against the ceiling " + String (top, 4) + "; the preview turned down by up to " + String (d2, 1) + " dB; at most "
                 + String (over, 7) + " over; what was added / the preview: " + String (ratioLo, 4) + " to " + String (ratioHi, 4) + ", sides " + String (sides, 5)
                 + " apart, rising by at most " + String (rise, 5) + " a sample");
            check (over <= 1.0e-6f && d2 < -3.0f && ratioLo >= -1.0e-4f && ratioHi <= 1.0f + 1.0e-4f && sides < 2.0e-3f && rise < 0.01f && synthPeak > 0.5f * top,
                   String ("the synth and the preview together stay under the output ceiling (") + (limiterOn ? "the limiter's -3 dBTP" : "-1 dBFS with the limiter off")
                   + "): only the preview is turned down, at once, and comes back smoothly");
        }
    }

    // ---- matched to the synth while it plays
    {
        // `master` sets how loud the synth is; the preview starts 3.5 s into a held chord (or after 3.5 s of silence)
        const auto run = [&] (bool notes, bool withPreview, float master, float& matchedTo, bool& toSynth, float& duck)
        {
            StarProcessor p;
            p.loadFactoryPreset (3);
            setParam (p, "master", master);
            Player t (p);
            if (notes) { t.on (43, 100);  t.on (50, 100); }
            t.run (3.5);
            if (withPreview) { p.previewFromAudio (quietFile, 0.0, 2.0);  f1::waitTools (p); }
            duck = 0.0f;
            for (int b = 0; b < 19; ++b) { t.run (0.1);  duck = jmin (duck, p.getPreviewDuckDb()); }
            matchedTo = p.getPreviewMatchLufs();  toSynth = p.isPreviewMatchedToSynth();
            return t.out;
        };
        const int from = (int) (3.5 * sr), len = (int) (1.9 * sr);
        const auto part = [&] (const AudioBuffer<float>& a, const AudioBuffer<float>* minusThis, int at, int count)
        {
            AudioBuffer<float> b (2, count);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < count; ++i) b.setSample (c, i, a.getSample (c, at + i) - (minusThis != nullptr ? minusThis->getSample (c, at + i) : 0.0f));
            return b;
        };
        String said;
        bool allOk = true;
        for (const float master : { -12.0f, 0.0f })
        {
            float m0 = 0, m1 = 0, d0 = 0, d1 = 0;  bool s0 = false, s1 = false;
            const auto synth = run (true, false, master, m0, s0, d0), both = run (true, true, master, m1, s1, d1);
            const float synthBefore = match::loudnessOf (part (synth, nullptr, from - (int) (3.0 * sr), (int) (3.0 * sr)), sr);
            const float previewHeard = match::loudnessOf (part (both, &synth, from, len), sr);
            said << "master " << String (master, 0) << " dB: the synth " << String (synthBefore, 1) << " LUFS over the 3 s before, the preview matched to " << String (m1, 1)
                 << (s1 ? " (the synth's)" : " (the target)") << " and heard at " << String (previewHeard, 1) << " LUFS; ";
            allOk = allOk && s1 && std::abs (m1 - synthBefore) < 1.5f && std::abs (previewHeard - m1) < 1.5f && d1 >= 0.0f;
        }
        float mq = 0, dq = 0;  bool sq = true;
        const auto silent = run (false, true, 0.0f, mq, sq, dq);
        const float heardQuiet = match::loudnessOf (part (silent, nullptr, from, len), sr);
        say (said + "with the synth silent: matched to " + String (mq, 1) + (sq ? " (the synth's)" : " (the target)") + ", heard at " + String (heardQuiet, 1) + " LUFS");
        check (allOk && ! sq && std::abs (mq - target) < 1.0e-4f && std::abs (heardQuiet - target) < 1.5f,
               "a preview started while the synth sounds is matched to the synth's loudness (its last 3 s); with the synth silent, to the target");
    }

    // ---- the level knob is kept with the project, never with a preset
    {
        StarProcessor p;
        p.setUserPresetFolder (temp);
        const bool untouched = ! p.getViewSettingNames().contains ("previewLevel");
        p.setPreviewLevelDb (-7.5f);
        MemoryBlock project;
        p.getStateInformation (project);
        StarProcessor q;
        q.setStateInformation (project.getData(), (int) project.getSize());
        const float back = q.getPreviewLevelDb();
        // a preset: saved without it, and loading one leaves the knob alone
        const bool savedPreset = p.saveUserPreset ("G2 Level").wasOk();
        const auto presetText = temp.getChildFile ("G2 Level.skmp").loadFileAsString();
        StarProcessor r;
        r.setUserPresetFolder (temp);
        r.setPreviewLevelDb (-3.0f);
        const bool loaded = r.loadUserPreset ("G2 Level");
        r.loadFactoryPreset (5);
        const float afterPresets = r.getPreviewLevelDb();
        // a project without the setting brings 0 dB; at 0 dB nothing is saved
        q.setPreviewLevelDb (0.0f);
        MemoryBlock plain;
        q.getStateInformation (plain);
        r.setStateInformation (plain.getData(), (int) plain.getSize());
        const bool zeroed = std::abs (r.getPreviewLevelDb()) < 1.0e-9f && ! q.getViewSettingNames().contains ("previewLevel");
        say ("the knob at -7.5 dB: a project brings back " + String (back, 2) + " dB; the user preset " + String (presetText.contains ("previewLevel") ? "holds" : "does not hold")
             + " it; after loading it and a factory preset the knob stays at " + String (afterPresets, 2) + " dB");
        check (untouched && std::abs (back + 7.5f) < 1.0e-6f && savedPreset && presetText.isNotEmpty() && ! presetText.contains ("previewLevel") && loaded
                   && std::abs (afterPresets + 3.0f) < 1.0e-6f && zeroed,
               "the preview's level knob is saved with the project (in its View), never with a preset, and a preset load leaves it alone");

        // the tab shows a project's level
        std::unique_ptr<AudioProcessorEditor> base (q.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::SidePanel*> panels;
        if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
        bool shows = false;
        if (ed != nullptr && panels.size() == 1)
        {
            ed->setSidePanel (true, StarEditor::sideFromAudio);
            ed->refreshForTests();
            q.setStateInformation (project.getData(), (int) project.getSize());
            ed->refreshForTests();
            shows = std::abs (panels[0]->audio.level.getValue() + 7.5) < 1.0e-6;
        }
        check (shows, "the From Audio tab's level knob shows the level a project brings");
    }

    // ---- Send as a matrix destination: where the new destinations are, and that the older ones kept their numbers
    {
        const auto& n = destNames();
        const bool older = dPitch == 1 && dOsc0 == 2 && n[2] == "Osc 1 Pitch" && dPm1Pitch == 22 && n[22] == "PM 1 Pitch" && dIns0 == 30 && n[30] == "Insert A Control 1"
                           && dCutoff == 39 && dAmp == 43 && dFx0 == 48 && n[48] == "FX X Control 1" && fxDest (0, 2) == 50 && n[50] == "FX X Mix" && fxDest (2, 2) == 56
                           && n[56] == "FX Z Mix" && dModRate0 == 57 && n[57] == "Mod 1 Rate" && dOscMore0 == 65 && n[65] == "Osc 3 Pitch" && dUniPos == 125 && dFilFm == 126
                           && dOscFilter0 == 127 && n[127] == "Osc 1 Filter" && dNoise1Pitch == 135 && dAuxLevel == 137 && n[137] == "Aux Level";
        const bool added = dFxSend0 == 138 && numDests == 141 && (int) n.size() == numDests && n[138] == "FX X Send" && n[139] == "FX Y Send" && n[140] == "FX Z Send"
                           && fxSendDest (1) == 139;
        StarProcessor p;
        auto* choice = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (pid::slot (0, "dst")));
        const bool listed = choice != nullptr && choice->choices.size() == numDests && choice->choices[dFxSend0 + 2] == "FX Z Send" && choice->choices[dAuxLevel] == "Aux Level";
        const bool mapped = assign::destOfParam ("fxX_send") == dFxSend0 && assign::destOfParam ("fxY_send") == dFxSend0 + 1 && assign::destOfParam ("fxZ_send") == dFxSend0 + 2
                            && assign::destOfParam ("fxX_mix") == fxDest (0, 2) && assign::wayOf ("fxX_send") == assign::wayAdd && std::abs (destScale (dFxSend0) - 1.0f) < 1.0e-9f;
        say ("FX X / Y / Z Send are destinations " + String (dFxSend0) + ", " + String (dFxSend0 + 1) + " and " + String (dFxSend0 + 2) + " of " + String (numDests - 1)
             + "; Aux Level stays " + String (dAuxLevel) + ", FX X Mix " + String (fxDest (0, 2)) + ", Filter Cutoff " + String (dCutoff));
        check (older && added, "FX X Send, FX Y Send and FX Z Send come after every older matrix destination (138 to 140), and every older one keeps its number and name");
        check (listed && mapped, "every matrix row's destination list ends with them, and destOfParam takes the send knobs to them (added in 0..1, like the mix)");

        // the macro names: a macro that feeds the send is called after it
        setParam (p, "fxX_type", (float) fxReverb);
        setParam (p, "m01_src", (float) (sMacro1 + 1));  setParam (p, "m01_dst", (float) dFxSend0);  setParam (p, "m01_amt", 0.4f);
        MemoryBlock saved;
        p.getStateInformation (saved);                          // a project with no names saved: they come from what the macros move
        String name;
        if (auto xml = AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize()))
        {
            if (auto* names = xml->getChildByName ("Names")) xml->removeChildElement (names, true);
            MemoryBlock without;  AudioProcessor::copyXmlToBinary (*xml, without);
            StarProcessor q;
            q.setStateInformation (without.getData(), (int) without.getSize());
            name = q.getMacroName (1);
        }
        say ("Macro 2 routed to FX X Send (a reverb) is called \"" + name + "\"");
        check (name == "Reverb Send", "a macro routed to a send is named after it (\"Reverb Send\")");
    }

    // ---- an LFO routed to FX X Send moves the reverb's amount
    {
        const auto row = [] (int src, float amt) { return [src, amt] (StarProcessor& p)
        {
            setParam (p, "m01_src", (float) src);  setParam (p, "m01_dst", (float) dFxSend0);  setParam (p, "m01_amt", amt);
        }; };
        const auto dry = reverbTake (0.0f, nullptr), still = reverbTake (0.5f, nullptr), none = reverbTake (0.5f, row (sMod1, 0.0f)), moving = reverbTake (0.5f, row (sMod1, 0.5f));
        const auto wetStill = f2::minus (still, dry), wetMoving = f2::minus (moving, dry);
        const float sStill = swing (wetStill), sMoving = swing (wetMoving), apart = f2::rmsOf (f2::minus (moving, still)), dryLevel = f2::rmsOf (dry);
        say ("the reverb's sound (out - dry) moves by " + String (sStill, 2) + " of its mean with Send still at 50 %, by " + String (sMoving, 2) + " with the LFO on it; "
             + "the LFO changes the output by " + String (apart, 4) + " rms (the dry sound " + String (dryLevel, 4) + "); amount 0 against no row: " + String (f2::maxDiff (none, still)));
        check (sMoving > 1.0f && sMoving > 3.0f * sStill && apart > 0.05f * dryLevel,
               "an LFO routed to FX X Send audibly moves the reverb's amount up and down");
        check (f2::maxDiff (none, still) <= 0.0f, "with amount 0 the row leaves the sound exactly as it is today, bit for bit");
        // a row from a macro at full does what turning the send knob does
        const auto byRow = reverbTake (0.8f, [&] (StarProcessor& p) { setParam (p, pid::macro (0), 1.0f);  row (sMacro1, -0.5f) (p); });
        const auto byKnob = reverbTake (0.3f, [] (StarProcessor& p) { setParam (p, pid::macro (0), 1.0f); });
        say ("Send 80 % with a row from Macro 1 (at full) of -0.5 against Send 30 %: at most " + String (f2::maxDiff (byRow, byKnob), 7) + " apart");
        check (f2::maxDiff (byRow, byKnob) < 1.0e-4f, "a matrix row to FX X Send moves the send just as the knob does");
    }

    // ---- drag to assign: a modulator dropped on the send knob makes a matrix row to FX X Send
    {
        StarProcessor p;
        p.initPatch();
        setParam (p, "fxX_type", (float) fxReverb);
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        int how = 0, rowAt = -1;
        if (ed != nullptr)
        {
            ed->setSize (StarEditor::baseWidth, StarEditor::baseHeight);
            ed->refreshForTests();
            how = ed->assign (sMod1, "fxX_send");
            for (int k = 0; k < numSlots && rowAt < 0; ++k)
                if (roundToInt (getParam (p, pid::slot (k, "src"))) == sMod1 && roundToInt (getParam (p, pid::slot (k, "dst"))) == dFxSend0) rowAt = k;
        }
        say ("Mod 1 dropped on the send knob: " + String (how == 1 ? "a matrix row" : how == 2 ? "a MAP route" : "nothing") + (rowAt >= 0 ? " (row " + String (rowAt + 1) + ")" : String()));
        check (ed != nullptr && how == 1 && rowAt >= 0 && ed->assignmentsOn ("fxX_send") > 0, "a modulator dropped on the send knob makes a matrix row to FX X Send (a solid arc)");
    }

    // ---- the From Audio tab: the level knob beside play and stop
    {
        StarProcessor p;
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::SidePanel*> panels;
        if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
        bool ok = false;
        String where;
        if (ed != nullptr && panels.size() == 1)
        {
            auto* fa = &panels[0]->audio;
            ed->setSidePanel (true, StarEditor::sideFromAudio);
            ed->refreshForTests();
            auto& k = fa->level;
            const auto kb = k.getBounds(), sb = fa->stop.getBounds(), pb = fa->play.getBounds();
            where = kb.toString() + " beside stop at " + sb.toString();
            const bool placed = b8::shownIn (k, ed) && kb.getX() >= sb.getRight() && kb.getX() - sb.getRight() < 12 && std::abs (kb.getCentreY() - sb.getCentreY()) <= 2
                                && ! kb.intersects (sb) && ! kb.intersects (pb) && fa->getLocalBounds().contains (kb);
            const bool range = std::abs (k.getMinimum() + 24.0) < 1.0e-9 && std::abs (k.getMaximum() - 6.0) < 1.0e-9 && std::abs (k.getValue()) < 1.0e-9
                               && std::abs (p.getPreviewLevelDb()) < 1.0e-9f;
            k.setValue (-7.5, sendNotificationSync);
            const bool sets = std::abs (p.getPreviewLevelDb() + 7.5f) < 1.0e-6f && k.getTooltip().contains ("-7.5 dB");
            k.setValue (0.0, sendNotificationSync);
            ok = placed && range && sets && std::abs (p.getPreviewLevelDb()) < 1.0e-9f;
        }
        say ("the level knob at " + where);
        check (ok, "the From Audio tab has a preview level knob beside play and stop (-24 to +6 dB, 0 = matched) that sets the preview's level");
    }
    temp.deleteRecursively();
}

} // namespace magcheck
