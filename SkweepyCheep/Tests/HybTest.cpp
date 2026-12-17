// Mockingbird: the analysis and the engine, checked by numbers. Framework-free.
#include <cstdio>
#include <string>

#include "hyb/HybEngine.h"
#include "hyb/HybSources.h"

using namespace skweepy::hyb;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    if (! ok) ++failures;
}

static std::shared_ptr<Analysis> builtIn (int i)
{
    const auto x = makeBuiltIn (i);
    return analyse (x.data(), (int) x.size(), builtInRate, builtInNames()[(size_t) i]);
}

static std::vector<float> play (const Analysis* a, const Analysis* b, const Params& p, int note, double seconds, double held)
{
    Engine e;
    e.prepare (44100.0);
    e.setParams (p);
    e.setSounds (a, b);
    e.setBreathUsed (false);
    const int n = (int) (seconds * 44100.0), off = (int) (held * 44100.0);
    std::vector<float> l ((size_t) n), r ((size_t) n);
    e.noteOn (note, 1.0f);
    int pos = 0;
    while (pos < n)
    {
        const int block = std::min (64, n - pos);
        if (pos <= off && off < pos + block) e.noteOff (note);
        e.render (l.data() + pos, r.data() + pos, block);
        pos += block;
    }
    return l;
}

static float rms (const std::vector<float>& x, double from, double to)
{
    double sq = 0.0; int n = 0;
    for (int i = (int) (from * 44100.0); i < (int) (to * 44100.0) && i < (int) x.size(); ++i) { sq += (double) x[(size_t) i] * x[(size_t) i]; ++n; }
    return n > 0 ? (float) std::sqrt (sq / n) : 0.0f;
}

// the spread (standard deviation, in cents) of a curve's pitch between two times
static float centsSpread (const Analysis& s, float from, float to)
{
    double sum = 0.0, sq = 0.0; int n = 0;
    for (int i = 0; i < s.numCycles(); ++i)
        if (s.time[(size_t) i] >= from && s.time[(size_t) i] <= to)
        { const double c = 1200.0 * std::log2 (s.pitch[(size_t) i] / s.basePitch); sum += c; sq += c * c; ++n; }
    if (n < 2) return 0.0f;
    const double mean = sum / n;
    return (float) std::sqrt (std::max (0.0, sq / n - mean * mean));
}

// how fast a curve wobbles between two times: the rate (Hz) with the most energy from 2 to 12 Hz
static float wobbleRate (const std::vector<float>& time, const std::vector<float>& value, float from, float to)
{
    float best = 0.0f; double bestPower = 0.0, mean = 0.0; int n = 0;
    for (size_t i = 0; i < time.size(); ++i) if (time[i] >= from && time[i] <= to) { mean += value[i]; ++n; }
    if (n < 4) return 0.0f;
    mean /= n;
    for (float hz = 2.0f; hz <= 12.0f; hz += 0.1f)
    {
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < time.size(); ++i)
            if (time[i] >= from && time[i] <= to) { re += (value[i] - mean) * std::cos (6.2831853 * hz * time[i]); im += (value[i] - mean) * std::sin (6.2831853 * hz * time[i]); }
        if (re * re + im * im > bestPower) { bestPower = re * re + im * im; best = hz; }
    }
    return best;
}

static double correlation (const float* x, const float* y, int n)
{
    double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
    for (int i = 0; i < n; ++i) { xy += (double) x[i] * y[i]; xx += (double) x[i] * x[i]; yy += (double) y[i] * y[i]; }
    return xy / std::sqrt (xx * yy);
}

int main()
{
    std::vector<std::shared_ptr<Analysis>> s;
    for (int i = 0; i < (int) builtInNames().size(); ++i) s.push_back (builtIn (i));
    enum { pluck, bowed, flute, voice, brass, organ };

    // ---- taking the sounds apart
    for (size_t i = 0; i < s.size(); ++i)
    {
        const auto& a = *s[i];
        std::printf ("      %-6s pitch %.2f Hz, %d cycles over %.2f s, attack %.0f ms (+%.0f ms overlap), pitch spread %.1f cents\n", a.name.c_str(), a.basePitch,
                     a.numCycles(), a.duration, a.attackSeconds * 1000.0f, a.attackOverlap * 1000.0f, centsSpread (a, 0.0f, 10.0f));
        check (a.pitched && std::abs (a.basePitch / 220.0f - 1.0f) < 0.01f, a.name + ": its pitch is found (220 Hz within 1%)");
        check (a.numCycles() > 200 && a.numCycles() <= maxCycles && a.duration > 1.5f, a.name + ": it is cut into cycles");
        check (a.attackSeconds >= 0.005f && a.attackSeconds <= 0.25f && ! a.attack.empty(), a.name + ": it has an attack sample of a sensible length");
        float top = 0.0f; bool finite = true;
        for (float v : a.amp) { top = std::max (top, v); finite = finite && std::isfinite (v); }
        for (float v : a.pitch) finite = finite && std::isfinite (v) && v > 20.0f;
        check (finite && std::abs (top - 1.0f) < 1.0e-4f, a.name + ": its curves are finite, the amp curve peaks at 1");
    }
    {
        const float vib = wobbleRate (s[bowed]->time, s[bowed]->pitch, 1.2f, 2.1f);
        const float spread = centsSpread (*s[bowed], 1.2f, 2.1f);
        std::printf ("      bowed vibrato: %.1f Hz, spread %.1f cents (made with 5.5 Hz, +-22 cents = 15.6 cents spread)\n", vib, spread);
        check (std::abs (vib - 5.5f) < 0.3f && spread > 12.0f && spread < 19.0f, "the bowed sound's vibrato is in its pitch curve, at the right rate and width");
        const float flat = centsSpread (*s[organ], 0.2f, 2.0f);
        const float trem = wobbleRate (s[organ]->time, s[organ]->amp, 0.2f, 2.0f);
        std::printf ("      organ: pitch spread %.2f cents, tremolo %.1f Hz\n", flat, trem);
        check (flat < 2.0f, "the organ's pitch curve is flat (under 2 cents)");
        check (std::abs (trem - 7.0f) < 0.3f, "the organ's 7 Hz tremolo is in its amp curve");
        check (s[pluck]->amp.front() > 0.8f && s[pluck]->amp.back() < 0.2f, "the pluck's amp curve decays");
        check (s[voice]->pitch.front() < s[voice]->basePitch * 0.985f, "the voice's pitch curve starts with its glide up");
    }

    // ---- putting one sound back together: all four sliders on A
    for (int i : { (int) pluck, (int) bowed, (int) voice, (int) organ })
    {
        Params p; p.advanced = true; p.loopMode = loopOff; p.gain = 1.0f;
        const auto original = makeBuiltIn (i);
        float peak = 0.0f; for (float v : original) peak = std::max (peak, std::abs (v));
        size_t lead = 0; while (lead < original.size() && std::abs (original[lead]) < 0.003f * peak) ++lead;
        lead = lead > 32 ? lead - 32 : 0;
        const auto out = play (s[(size_t) i].get(), s[(size_t) i].get(), p, 57, 2.4, 2.3);
        // compare loudness over time (50 ms steps)
        std::vector<float> e1, e2;
        for (double t = 0.0; t < 2.0; t += 0.05)
        {
            double a1 = 0.0, a2 = 0.0;
            for (int k = (int) (t * 44100); k < (int) ((t + 0.05) * 44100); ++k)
            { const float u = original[lead + (size_t) k] / peak; a1 += u * u; a2 += out[(size_t) k] * out[(size_t) k]; }
            e1.push_back ((float) std::sqrt (a1)); e2.push_back ((float) std::sqrt (a2));
        }
        const double shape = correlation (e1.data(), e2.data(), (int) e1.size());
        double l1 = 0.0, l2 = 0.0; for (size_t k = 0; k < e1.size(); ++k) { l1 += e1[k] * e1[k]; l2 += e2[k] * e2[k]; }
        const double dB = 10.0 * std::log10 (l2 / l1);
        // and the waveform itself, a stretch in the middle, allowing for a small drift in time
        double wave = -1.0;
        const int at = 44100 / 2, len = 2048;
        for (int lag = -400; lag <= 400; ++lag) wave = std::max (wave, correlation (original.data() + lead + (size_t) (at + lag), out.data() + at, len));
        std::printf ("      %-6s rebuilt: loudness shape %.3f, level %+.2f dB, waveform match %.3f\n", builtInNames()[(size_t) i].c_str(), shape, dB, wave);
        check (shape > 0.97 && std::abs (dB) < 1.5, builtInNames()[(size_t) i] + " put back together has the original's loudness over time");
        check (wave > (i == (int) pluck ? 0.8 : 0.9), builtInNames()[(size_t) i] + " put back together has the original's waveform");
    }

    // ---- hybrids
    auto reanalyse = [] (const std::vector<float>& x) { return analyse (x.data(), (int) x.size(), 44100.0, "out"); };
    {
        Params p; p.advanced = true; p.gain = 1.0f; p.loopMode = loopOff;
        auto flatOut = reanalyse (play (s[organ].get(), s[bowed].get(), p, 57, 2.4, 2.3));
        p.pitchMix = 1.0f;
        auto vibOut = reanalyse (play (s[organ].get(), s[bowed].get(), p, 57, 2.4, 2.3));
        const float before = centsSpread (*flatOut, 1.2f, 2.0f), after = centsSpread (*vibOut, 1.2f, 2.0f), rate = wobbleRate (vibOut->time, vibOut->pitch, 1.2f, 2.0f);
        std::printf ("      organ cycles: pitch spread %.1f cents; with the bowed pitch curve %.1f cents at %.1f Hz\n", before, after, rate);
        check (before < 2.5f && after > 12.0f && std::abs (rate - 5.5f) < 0.4f, "PITCH on B: the organ's cycles take on the bowed sound's vibrato");
        p.pitchAmount = 2.0f;
        const float doubled = centsSpread (*reanalyse (play (s[organ].get(), s[bowed].get(), p, 57, 2.4, 2.3)), 1.2f, 2.0f);
        std::printf ("      pitch amount 200%%: %.1f cents\n", doubled);
        check (doubled > after * 1.8f && doubled < after * 2.2f, "pitch amount 200% doubles the curve's width");
        // the wave is still the organ's: tremolo and all
        check (std::abs (wobbleRate (vibOut->time, vibOut->amp, 0.3f, 2.0f) - 7.0f) < 0.4f, "... while keeping the organ's own tremolo");
    }
    {
        Params p; p.advanced = true; p.gain = 1.0f; p.loopMode = loopOff; p.ampMix = 1.0f;
        const auto out = play (s[organ].get(), s[pluck].get(), p, 57, 2.4, 2.3);
        const float early = rms (out, 0.1, 0.3), late = rms (out, 1.6, 1.8);
        std::printf ("      organ cycles with the pluck's amp curve: %.3f early, %.3f late\n", early, late);
        check (late < early * 0.35f, "AMP on B: the organ's cycles die away like the pluck");
        p.ampAmount = 0.0f;
        const auto level = play (s[organ].get(), s[pluck].get(), p, 57, 2.4, 2.3);
        check (std::abs (rms (level, 0.3, 0.5) / rms (level, 1.6, 1.8) - 1.0f) < 0.1f, "amp amount 0 gives a flat loudness");
    }
    {
        Params p; p.advanced = true; p.gain = 1.0f; p.atkMix = 1.0f;
        const auto withB = play (s[bowed].get(), s[organ].get(), p, 57, 0.3, 0.25);
        p.atkMix = 0.0f;
        const auto withA = play (s[bowed].get(), s[organ].get(), p, 57, 0.3, 0.25);
        p.attackLevel = 0.0f;
        const auto none = play (s[bowed].get(), s[organ].get(), p, 57, 0.3, 0.25);
        const float eb = rms (withB, 0.0, 0.006), ea = rms (withA, 0.0, 0.006), en = rms (none, 0.0, 0.003);
        std::printf ("      first 6 ms: with the organ's click %.3f, with the bowed start %.3f; no attack sample, first 3 ms %.4f\n", eb, ea, en);
        check (eb > ea * 3.0f, "ATTACK on B: the bowed note starts with the organ's key click");
        const int n = std::min ((int) s[organ]->attack.size(), 300);
        check (correlation (withB.data(), s[organ]->attack.data(), n) > 0.95, "... and those samples are the organ's attack sample");
    }
    {
        // cycles: the three ways of making a hybrid wave
        Params p; p.advanced = true; p.gain = 1.0f; p.attackLevel = 0.0f; p.ampAmount = 0.0f; p.pitchAmount = 0.0f; p.cycMix = 0.5f;
        const Analysis* A = s[flute].get(); const Analysis* B = s[brass].get();
        auto jump = [] (const std::vector<float>& x) { float j = 0.0f; for (size_t i = 22050; i + 1 < 44100; ++i) j = std::max (j, std::abs (x[i + 1] - x[i])); return j; };
        // strength of the tone at half the played pitch (110 Hz), relative to the whole
        auto half = [] (const std::vector<float>& x)
        {
            double re = 0.0, im = 0.0, all = 0.0;
            for (int i = 22050; i < 44100; ++i) { re += x[(size_t) i] * std::cos (6.2831853 * 110.0 * i / 44100.0); im += x[(size_t) i] * std::sin (6.2831853 * 110.0 * i / 44100.0); all += x[(size_t) i] * x[(size_t) i]; }
            return std::sqrt ((re * re + im * im) / 22050.0 * 2.0 / all);
        };
        p.cycMix = 0.0f; const auto onlyA = play (A, B, p, 57, 1.0, 0.95);
        p.cycMix = 1.0f; const auto onlyB = play (A, B, p, 57, 1.0, 0.95);
        p.cycMix = 0.5f;
        p.cycMode = cycleBlend;      const auto blend = play (A, B, p, 57, 1.0, 0.95);
        p.cycMode = cycleAlternate;  const auto alt = play (A, B, p, 57, 1.0, 0.95);
        p.cycMode = cycleSplice;     const auto splice = play (A, B, p, 57, 1.0, 0.95);
        std::vector<float> mixed (blend.size());
        for (size_t i = 0; i < mixed.size(); ++i) mixed[i] = 0.5f * (onlyA[i] + onlyB[i]);
        check (correlation (blend.data() + 22050, mixed.data() + 22050, 8192) > 0.999, "CYCLES blend: the two cycles crossfaded, sample for sample");
        std::printf ("      tone at half the pitch: blend %.4f, alternate %.4f; largest step: A %.3f, B %.3f, alternate %.3f, splice %.3f\n", half (blend), half (alt), jump (onlyA), jump (onlyB), jump (alt), jump (splice));
        check (half (alt) > 0.05 && half (blend) < 0.01, "CYCLES alternate: every other cycle is B's (a tone appears an octave down)");
        // splice: the first half of each cycle is A's, the second half B's
        int start = 30000; while (start < 40000 && ! (onlyA[(size_t) start - 1] < 0.0f && onlyA[(size_t) start] >= 0.0f)) ++start;   // not exact: just look at halves of periods
        const double period = 44100.0 / 220.0;
        double likeA = 0.0, likeB = 0.0; int count = 0;
        // find the cycle start by brute force: the lag where the splice matches A in the first 40% of a cycle best
        double best = -2.0; int bestLag = 0;
        for (int lag = 0; lag < (int) period; ++lag)
        {
            double c = 0.0;
            for (int k = 0; k < 20; ++k) c += correlation (splice.data() + 30000 + lag + (int) (k * period), onlyA.data() + 30000 + lag + (int) (k * period), (int) (period * 0.4));
            if (c > best) { best = c; bestLag = lag; }
        }
        for (int k = 0; k < 20; ++k)
        {
            const int at = 30000 + bestLag + (int) (k * period);
            likeA += correlation (splice.data() + at + (int) (period * 0.05), onlyA.data() + at + (int) (period * 0.05), (int) (period * 0.38));
            likeB += correlation (splice.data() + at + (int) (period * 0.57), onlyB.data() + at + (int) (period * 0.57), (int) (period * 0.38));
            ++count;
        }
        std::printf ("      splice at 50%%: first half matches A %.3f, second half matches B %.3f\n", likeA / count, likeB / count);
        check (likeA / count > 0.98 && likeB / count > 0.98, "CYCLES splice: each cycle is A's first half joined to B's second half");
        check (jump (alt) < 2.5f * std::max (jump (onlyA), jump (onlyB)) && jump (splice) < 2.5f * std::max (jump (onlyA), jump (onlyB)), "the joins do not click");
        (void) start;
    }

    // ---- playing
    {
        Params p; p.advanced = true; p.gain = 1.0f; p.attackLevel = 0.0f;
        for (int note : { 33, 45, 69, 81, 93 })
        {
            const auto out = reanalyse (play (s[bowed].get(), s[bowed].get(), p, note, 1.2, 1.1));
            const float want = 440.0f * std::pow (2.0f, (note - 69) / 12.0f);
            if (std::abs (out->basePitch / want - 1.0f) > 0.01f) std::printf ("      note %d: %.1f Hz, wanted %.1f\n", note, out->basePitch, want);
            check (std::abs (out->basePitch / want - 1.0f) < 0.01f, "note " + std::to_string (note) + " plays at its pitch");
        }
        // a held note goes round the loop: still sounding long after the 2.6 s recording has ended
        p.loopMode = loopPingPong;
        const auto longNote = play (s[pluck].get(), s[pluck].get(), p, 57, 6.0, 5.9);
        check (rms (longNote, 5.0, 5.8) > 0.0f, "a held note keeps sounding past the end of the recording (loop)");
        p.loopMode = loopOff;
        const auto once = play (s[organ].get(), s[organ].get(), p, 57, 6.0, 5.9);
        check (rms (once, 5.0, 5.8) < 1.0e-4f && rms (once, 1.0, 2.0) > 0.01f, "with the loop off the note ends with the recording");
        // release
        p.loopMode = loopPingPong; p.releaseMs = 100.0f;
        const auto rel = play (s[organ].get(), s[organ].get(), p, 57, 1.5, 0.5);
        check (rms (rel, 0.3, 0.5) > 0.01f && rms (rel, 1.0, 1.4) < 1.0e-3f, "a released note dies away");
        // mono legato: the second note does not restart the sound
        Engine e; e.prepare (44100.0); p.mono = true; p.attackLevel = 1.0f; e.setParams (p); e.setSounds (s[organ].get(), s[organ].get()); e.setBreathUsed (false);
        std::vector<float> l (44100), r (44100);
        e.noteOn (57, 1.0f); e.render (l.data(), r.data(), 22050);
        e.noteOn (64, 1.0f); e.render (l.data() + 22050, r.data() + 22050, 22050);
        const float click = rms (std::vector<float> (l.begin() + 22050, l.end()), 0.0, 0.003), body = rms (l, 0.3, 0.45);
        check (click < body * 2.0f, "mono: a slurred note has no second attack");
        // breath
        Engine eb; eb.prepare (44100.0); p.mono = false; eb.setParams (p); eb.setSounds (s[organ].get(), s[organ].get());
        eb.setBreath (0.0f); eb.noteOn (57, 1.0f); eb.render (l.data(), r.data(), 22050);
        const float silent = rms (l, 0.1, 0.4);
        eb.setBreath (1.0f); eb.render (l.data(), r.data(), 22050);
        check (silent < 1.0e-3f && rms (l, 0.2, 0.45) > 0.01f, "breath sets the level once a breath controller is seen");
    }

    // ---- sounds that are not one clean note
    {
        std::vector<float> noise (44100); uint32_t seed = 1;
        for (auto& v : noise) { seed = seed * 1664525u + 1013904223u; v = (float) ((seed >> 8) & 0xffff) / 32768.0f - 1.0f; }
        const auto an = analyse (noise.data(), (int) noise.size(), 44100.0, "noise");
        check (! an->pitched && ! an->empty(), "noise: no pitch is claimed, and it is still cut into slices that can be played");
        Params p; p.advanced = true;
        const auto out = play (an.get(), s[organ].get(), p, 57, 0.5, 0.4);
        bool finite = true; for (float v : out) finite = finite && std::isfinite (v);
        check (finite && rms (out, 0.1, 0.3) > 0.0f, "... and playing it gives finite sound");
        std::vector<float> silence (44100, 0.0f);
        const auto none = analyse (silence.data(), (int) silence.size(), 44100.0, "silence");
        check (none->empty(), "silence: nothing to cut");
        const auto alone = play (nullptr, s[organ].get(), p, 57, 0.5, 0.4);
        check (rms (alone, 0.1, 0.3) > 0.01f, "with only one sound loaded it plays that one");
        const auto nothing = play (nullptr, nullptr, p, 57, 0.2, 0.1);
        check (rms (nothing, 0.0, 0.2) < 1.0e-9f, "with no sound loaded it is silent");
        // a recording at another sample rate and pitch
        std::vector<float> high (48000 * 2);
        for (size_t i = 0; i < high.size(); ++i) high[i] = 0.5f * (float) (std::sin (6.2831853 * 523.25 * i / 48000.0) + 0.3 * std::sin (6.2831853 * 1046.5 * i / 48000.0));
        const auto hi = analyse (high.data(), (int) high.size(), 48000.0, "c5");
        check (hi->pitched && std::abs (hi->basePitch / 523.25f - 1.0f) < 0.005f, "a C5 at 48 kHz is found at 523 Hz");
        const auto played = reanalyse (play (hi.get(), hi.get(), p, 57, 1.0, 0.9));
        check (std::abs (played->basePitch / 220.0f - 1.0f) < 0.01f, "... and plays at the key's pitch, not the recording's");
        // a lopsided wave (a pulse: its mean is not zero) with seconds of digital silence after it, as a note bounced
        // from a project is. The silence is not sound: it must not be cut into cycles or move the middle pitch.
        std::vector<float> bounced (44100 * 6, 0.0f);
        for (int i = 0; i < 110250; ++i)
        {
            const double ph = std::fmod (220.0 * i / 44100.0, 1.0);
            const float edge = std::min (1.0f, std::min (i, 110249 - i) / 441.0f);
            double v = 0.0;
            for (int h = 1; h <= 12; ++h) v += std::cos (6.2831853 * h * ph) / 12.0;
            bounced[(size_t) i] = edge * (float) (0.25 + 0.6 * v);
        }
        const auto bn = analyse (bounced.data(), (int) bounced.size(), 44100.0, "bounced");
        check (bn->pitched && std::abs (bn->basePitch / 220.0f - 1.0f) < 0.005f && bn->duration < 2.6f,
               "a note with silence after it: only the note is cut into cycles, its middle pitch is the note's (220 Hz)");
        Params q; q.advanced = true; q.pitchMix = 1.0f; q.cycMix = 1.0f; q.ampMix = 1.0f;
        const auto inTune = reanalyse (play (s[organ].get(), bn.get(), q, 57, 1.2, 1.1));
        check (std::abs (1200.0f * std::log2 (inTune->basePitch / 220.0f)) < 8.0f, "... and with its pitch curve on, a key still plays in tune");
        // the same note with a quiet hiss after it (too loud to be dropped as silence): the hiss has no pitch of its own,
        // so the pitch curve stays where the note left it
        uint32_t hs = 7;
        for (size_t i = 110250; i < bounced.size(); ++i) { hs = hs * 1664525u + 1013904223u; bounced[i] = 0.006f * ((float) ((hs >> 8) & 0xffff) / 32768.0f - 1.0f); }
        const auto hissy = analyse (bounced.data(), (int) bounced.size(), 44100.0, "hissy");
        float farthest = 0.0f;
        for (float hz : hissy->pitch) farthest = std::max (farthest, std::abs (1200.0f * std::log2 (hz / 220.0f)));
        check (std::abs (hissy->basePitch / 220.0f - 1.0f) < 0.005f && farthest < 30.0f,
               "a note with hiss after it: the hiss does not bend the pitch curve or move the middle pitch");
    }

    std::printf (failures == 0 ? "\nALL PASSED\n" : "\n%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
