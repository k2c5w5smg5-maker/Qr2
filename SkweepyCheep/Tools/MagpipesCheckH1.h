// The Magpipes check tool, package H1: what MAKE WAVETABLE's Full could not do before.
// - the air is the recording's own: a noise of the type Recorded plays it, its spectrum is nearer the recording's air than the
//   nearest noise kind's, it carries on (looped) for a note held longer than the recording, and a pluck (whose air is mostly
//   its attack) still gets a noise kind
// - how the pitch moves: a scoop into the note, a vibrato that starts late and grows, and a slow drift are each found and set
//   up (a one-shot envelope on the pitch, the LFO's Delay and Fade In, a delayed envelope), and a steady note gets none of them;
//   the scoop is heard
// - UNDO after MAKE WAVETABLE gives back the oscillator's wavetable and the noise's air from before (REDO brings the made ones
//   back, and the made sounds keep them again), for Full and for Clean
// - "keep my wavetable" and what MAKE WAVETABLE made are saved with the project (the air in the sound itself): a reopened
//   project keeps the switch, and its made sounds keep the made wavetable
#pragma once

#include "MagpipesCheckG1.h"

namespace magcheck
{

namespace h1
{
    // the dB in third-octave bands from 200 Hz to 12 kHz of channel 0, over [from, to)
    inline std::vector<double> bandsDb (const AudioBuffer<float>& b, int from, int to)
    {
        std::vector<std::array<double, 3>> hz;
        std::vector<double> power;
        match::detail::bandPower (b.getReadPointer (0), from, std::min (to, b.getNumSamples()), sr, hz, power);
        std::vector<double> db;
        for (size_t k = 0; k < power.size(); ++k) if (hz[k][1] >= 200.0 && hz[k][1] <= 12000.0) db.push_back (10.0 * std::log10 (std::max (1.0e-30, power[k])));
        return db;
    }
    // how far two spectra differ in shape: the RMS of their dB difference after its mean is taken out
    inline double shapeError (const std::vector<double>& a, const std::vector<double>& b)
    {
        const size_t n = std::min (a.size(), b.size());
        if (n == 0) return 100.0;
        double mean = 0.0;
        for (size_t k = 0; k < n; ++k) mean += a[k] - b[k];
        mean /= (double) n;
        double e = 0.0;
        for (size_t k = 0; k < n; ++k) { const double d = a[k] - b[k] - mean;  e += d * d; }
        return std::sqrt (e / (double) n);
    }
    // third-octave band powers (200 Hz to 12 kHz) from an averaged 8192-point Blackman-Harris spectrum: fine enough that a quiet
    // band is not swamped by a loud one beside it
    inline std::vector<std::pair<double, double>> fineBands (const AudioBuffer<float>& b, int from, int to)
    {
        const int N = 8192;
        to = std::min (to, b.getNumSamples());
        std::vector<double> psd ((size_t) N / 2 + 1, 0.0), w ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            const double t = 6.283185307179586 * i / N;
            w[(size_t) i] = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2.0 * t) - 0.01168 * std::cos (3.0 * t);
        }
        std::vector<std::complex<double>> buf ((size_t) N);
        for (int s = from; s + N <= to; s += N / 4)
        {
            for (int i = 0; i < N; ++i) buf[(size_t) i] = w[(size_t) i] * b.getSample (0, s + i);
            skweepy::wt::fft (buf.data(), N, false);
            for (int k = 0; k <= N / 2; ++k) psd[(size_t) k] += std::norm (buf[(size_t) k]);
        }
        std::vector<std::pair<double, double>> bands;
        for (double c = 200.0; c <= 12000.0; c *= std::pow (2.0, 1.0 / 3.0))
        {
            const double lo = c / std::pow (2.0, 1.0 / 6.0), hi = c * std::pow (2.0, 1.0 / 6.0);
            double e = 0.0;
            for (int k = (int) std::ceil (lo * N / sr); k < (int) std::ceil (hi * N / sr) && k <= N / 2; ++k) e += psd[(size_t) k];
            bands.push_back ({ c, e });
        }
        return bands;
    }
    // per band (200 Hz to 12 kHz): the band's centre and how much louder `a` is than `b` there, in dB
    inline std::vector<std::pair<double, double>> bandDiffs (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from, int to)
    {
        const auto pa = fineBands (a, from, to), pb = fineBands (b, from, to);
        std::vector<std::pair<double, double>> d;
        for (size_t k = 0; k < std::min (pa.size(), pb.size()); ++k)
            d.push_back ({ pa[k].first, 10.0 * std::log10 (std::max (1.0e-30, pa[k].second) / std::max (1.0e-30, pb[k].second)) });
        return d;
    }
    // how far off the bands under `top` Hz are, once the overall level difference (the median over all bands) is taken out
    inline double lowBandError (const std::vector<std::pair<double, double>>& d, double top)
    {
        std::vector<double> all;
        for (auto& [c, v] : d) all.push_back (v);
        if (all.empty()) return 100.0;
        std::nth_element (all.begin(), all.begin() + (long) all.size() / 2, all.end());
        const double offset = all[all.size() / 2];
        double e = 0.0;  int m = 0;
        for (auto& [c, v] : d) if (c < top) { e += std::abs (v - offset);  ++m; }
        return m > 0 ? e / m : 100.0;
    }
    // the mean dB change of the bands from lo to hi Hz
    inline double bandChange (const std::vector<std::pair<double, double>>& d, double lo, double hi)
    {
        double e = 0.0;  int m = 0;
        for (auto& [c, v] : d) if (c >= lo && c < hi) { e += v;  ++m; }
        return m > 0 ? e / m : 0.0;
    }
    // the pitch (semitones from hz) heard in channel 0 around `at` seconds
    inline double semisAt (const AudioBuffer<float>& b, double at, double hz)
    {
        const int w = std::max (64, (int) std::lround (3.0 * sr / hz));
        const int s = juce::jlimit (0, b.getNumSamples() - w, (int) std::lround (at * sr) - w / 2);
        float clarity = 0.0f;
        std::vector<std::complex<double>> buf;
        const double f = match::detail::pitchOf (b.getReadPointer (0) + s, w, sr, clarity, buf);
        return f > 0.0 ? 12.0 * std::log2 (f / hz) : -100.0;
    }
    inline int recordedNoise (StarProcessor& p)          // the noise that plays the made air, or -1
    {
        const auto s = p.getSound();
        for (int k = 0; k < numNoise; ++k)
            if (s.on (pid::noise (k, "on")) && roundToInt (s.get (pid::noise (k, "type"))) == ntRecorded && p.getUserAir (k) != nullptr) return k;
        return -1;
    }
    inline bool sameAir (const dsp::AirSample* a, const dsp::AirSample* b)
    {
        if (a == nullptr || b == nullptr) return a == b;
        if (a->data.size() != b->data.size() || a->loopFrom != b->loopFrom || a->loopTo != b->loopTo || a->rate != b->rate) return false;
        for (size_t i = 0; i < a->data.size(); ++i) if (! a4::exact (a->data[i], b->data[i])) return false;
        return true;
    }
    // a breathy note whose air has two resonances (as a mouth or a tube shapes breath), at airDb against the tone
    inline g1::Rec resonantBreath (double airDb)
    {
        g1::Spec s;  s.name = "resonant breath";
        s.hz = 262.0;  s.attackMs = 40.0;  s.hold = 1.4;  s.release = 0.25;
        auto r = g1::record (s);
        const int n = r.audio.getNumSamples();
        Random rnd (23);
        auto lo = g1::Biquad::bandPass (1200.0, 5.0, sr), hi = g1::Biquad::bandPass (4200.0, 4.0, sr);
        auto lo2 = lo, hi2 = hi;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            double e = std::min (1.0, t / 0.03);
            if (t > s.hold) e *= std::exp (-(t - s.hold) / (s.release / 5.0));
            const float w1 = rnd.nextFloat() * 2.0f - 1.0f, w2 = rnd.nextFloat() * 2.0f - 1.0f;
            r.air.setSample (0, i, (float) (e * (lo.run (w1) + 0.7f * hi.run (w1) + 0.04f * w1)));
            r.air.setSample (1, i, (float) (e * (lo2.run (w2) + 0.7f * hi2.run (w2) + 0.04f * w2)));
        }
        const double airRms = r.air.getRMSLevel (0, 0, r.holdN), toneRms = r.tone.getRMSLevel (0, 0, r.holdN);
        r.air.applyGain ((float) (toneRms * std::pow (10.0, airDb / 20.0) / std::max (1.0e-9, airRms)));
        for (int ch = 0; ch < 2; ++ch) { r.audio.copyFrom (ch, 0, r.tone, ch, 0, n);  r.audio.addFrom (ch, 0, r.air, ch, 0, n); }
        return r;
    }
    inline g1::Spec moving (const String& name, double hz, double hold)
    {
        g1::Spec s;  s.name = name;
        s.hz = hz;  s.attackMs = 15.0;  s.hold = hold;  s.release = 0.25;
        s.airDb = -24.0;  s.airHz = 2500.0;  s.airQ = 0.7;
        return s;
    }
}

inline void fullLimitsChecks()
{
    std::cout << "---- H1: MAKE WAVETABLE's Full: the recording's own air, how the pitch moves, UNDO of the table, the project" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_h1_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();
    const auto write = [&temp] (const g1::Rec& r, const String& name)
    {
        const auto f = temp.getChildFile (name + ".wav");
        a9::writeAudio (f, r.audio, sr);
        return f;
    };

    // ---- 1. the recording's own air
    const auto flute = g1::record (g1::breathyFlute());
    const auto fluteFile = write (flute, "Breathy Flute");
    const double fluteSeconds = flute.audio.getNumSamples() / sr;
    for (const bool resonant : { true, false })
    {
        const auto rec = resonant ? h1::resonantBreath (-10.0) : flute;
        const auto file = resonant ? write (rec, "Resonant Breath") : fluteFile;
        StarProcessor p;
        const bool made = g1::makeTable (p, file, rec.audio.getNumSamples() / sr, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        const int nz = h1::recordedNoise (p);
        const bool placed = made && L.recordedAir && L.airSample != nullptr && nz >= 0 && p.getUserAir (nz) == L.airSample
                            && p.getWavetableFromAudioMessage().contains ("recording's own air");
        // the air alone (every oscillator off) against the recording's air, and against the nearest noise kind played the same way
        for (int k = 0; k < numWt; ++k) setParam (p, pid::osc (k, "on"), 0.0f);
        const double hold = rec.spec.hold;
        const auto own = g1::playNote (p, rec.note, hold);
        const int from = (int) (0.1 * sr), to = (int) (hold * sr);
        const auto want = h1::bandsDb (rec.air, from, to);
        const double ownErr = h1::shapeError (h1::bandsDb (own, from, to), want);
        if (nz >= 0)
        {
            setParam (p, pid::noise (nz, "type"), (float) L.noiseType);
            setParam (p, pid::noise (nz, "color"), L.noiseColour);
            setParam (p, pid::noise (nz, "pitch"), L.noisePitch);
        }
        const auto kind = g1::playNote (p, rec.note, hold);
        const double kindErr = h1::shapeError (h1::bandsDb (kind, from, to), want);
        say (rec.spec.name + "'s air: its own " + String (ownErr, 2) + " dB from the recording's spectrum, the nearest noise kind (" + String (noiseNames()[(size_t) L.noiseType]) + ") "
             + String (kindErr, 2) + " dB");
        if (resonant)
        {
            check (placed && ownErr <= 2.0 && ownErr < 0.5 * kindErr,
                   "H1: Full plays the recording's own air on a noise of the type Recorded, and keeps its character: air with two resonances comes out within 2 dB of the "
                   "recording's spectrum, less than half as far off as the nearest noise kind");
            continue;
        }
        check (placed && ownErr <= 2.0, "H1: a breathy flute's own air (smooth, so a noise kind is near it too) comes out within 2 dB of the recording's spectrum");
        {   // the air under the lowest notes (below twice the fundamental), where the tone is loudest
            const double lowErr = h1::lowBandError (h1::bandDiffs (own, rec.air, from, to), 2.0 * rec.spec.hz);
            say ("the air under the lowest notes (below " + String (2.0 * rec.spec.hz, 0) + " Hz): " + String (lowErr, 2) + " dB off the recording's on average");
            check (placed && lowErr <= 1.5, "H1: the air under the lowest notes, beside the loudest harmonics, comes out within 1.5 dB of the recording's (on average)");
        }

        // held three times as long as the recording: the air carries on, as loud late as early, and stays clean
        if (nz >= 0)                                                  // back to the recording's own air, as Full set it
        {
            setParam (p, pid::noise (nz, "type"), (float) ntRecorded);
            setParam (p, pid::noise (nz, "color"), 1.0f);
            setParam (p, pid::noise (nz, "pitch"), 0.0f);
        }
        const auto longNote = g1::playNote (p, flute.note, 3.0 * hold);
        const auto rmsOf = [&longNote] (double a, double b) { return longNote.getRMSLevel (0, (int) (a * sr), (int) ((b - a) * sr)); };
        const double early = rmsOf (0.4, 1.2), late = rmsOf (3.0 * hold - 0.8, 3.0 * hold);
        // a click is a step far bigger than the noise's own steps: the largest against the 99th percentile while the note is held
        float jump = 0.0f;  bool finite = true;
        std::vector<float> steps;
        for (int i = 1; i < longNote.getNumSamples(); ++i)
        {
            finite = finite && std::isfinite (longNote.getSample (0, i));
            if (i > (int) (0.3 * sr) && i < (int) (3.0 * hold * sr)) steps.push_back (std::abs (longNote.getSample (0, i) - longNote.getSample (0, i - 1)));
        }
        for (auto st : steps) jump = std::max (jump, st);
        std::nth_element (steps.begin(), steps.begin() + (long) (0.99 * (double) steps.size()), steps.end());
        const float typical = steps.empty() ? 1.0f : steps[(size_t) (0.99 * (double) steps.size())];
        const double ratioDb = 20.0 * std::log10 (std::max (1.0e-9, late) / std::max (1.0e-9, early));
        say ("air held " + String (3.0 * hold, 1) + " s: late against early " + String (ratioDb, 1) + " dB, largest step " + String (jump, 3) + " (the noise's own steps reach "
             + String (typical, 3) + " 99 % of the time)");
        check (finite && std::abs (ratioDb) <= 3.0 && jump < 3.0f * typical,
               "H1: the recording's air carries on (looped) for a note held three times as long, as loud late as early (within 3 dB) and without a jump");

        // blown for 40 seconds, the air alone: it never runs out, stays as loud, and never repeats (no copy of itself one loop later)
        if (nz >= 0)
        {
            std::array<float, numWt> oscWas {};
            for (int k = 0; k < numWt; ++k) { oscWas[(size_t) k] = getParam (p, pid::osc (k, "on"));  setParam (p, pid::osc (k, "on"), 0.0f); }
            const double secs = 40.0;
            const auto airOnly = g1::playNote (p, flute.note, secs);
            const auto air = p.getUserAir (nz);
            const float* x = airOnly.getReadPointer (0);
            double lo = 1.0e9, hi = 0.0;
            for (double t = 1.0; t + 1.0 <= secs; t += 1.0)
            {
                const double r = airOnly.getRMSLevel (0, (int) (t * sr), (int) sr);
                lo = std::min (lo, r);  hi = std::max (hi, r);
            }
            const double spreadDb = 20.0 * std::log10 (std::max (1.0e-9, hi) / std::max (1.0e-9, lo));
            const auto corrAt = [&] (int lag)
            {
                double xy = 0.0, xx = 0.0, yy = 0.0;
                for (int i = (int) (5.0 * sr); i + lag < (int) ((secs - 1.0) * sr); ++i)
                {
                    xy += (double) x[i] * x[i + lag];  xx += (double) x[i] * x[i];  yy += (double) x[i + lag] * x[i + lag];
                }
                return xy / std::max (1.0e-12, std::sqrt (xx * yy));
            };
            double repeat = 0.0;
            int period = 0;
            if (air != nullptr && air->loopTo > air->loopFrom)
            {
                period = (int) std::lround ((air->loopTo - air->loopFrom) * sr / air->rate);
                for (int m = 1; m <= 3; ++m)
                    for (int d = -3; d <= 3; ++d) repeat = std::max (repeat, std::abs (corrAt (m * period + d)));
            }
            say ("air blown " + String (secs, 0) + " s: louder and quieter seconds within " + String (spreadDb, 1) + " dB, its likeness to itself one, two and three loops ("
                 + String (period / sr, 2) + " s) later " + String (repeat, 3) + " (a plain loop gives about 1)");
            check (period > 0 && lo > 1.0e-4 && spreadDb <= 3.0 && repeat < 0.15,
                   "H1: blown for 40 seconds the recording's air never runs out, keeps its level (every second within 3 dB of the others) and never repeats itself");

            // Low Air and Volume, on the air alone
            const double hz0 = flute.spec.hz;
            const auto plain = g1::playNote (p, flute.note, 2.0);
            setParam (p, pid::noise (nz, "low"), -12.0f);
            const auto lowered = g1::playNote (p, flute.note, 2.0);
            setParam (p, pid::noise (nz, "low"), 6.0f);
            const auto raised = g1::playNote (p, flute.note, 2.0);
            setParam (p, pid::noise (nz, "low"), 0.0f);
            setParam (p, pid::noise (nz, "vol"), -6.0f);
            const auto quieter = g1::playNote (p, flute.note, 2.0);
            setParam (p, pid::noise (nz, "vol"), 0.0f);
            for (int k = 0; k < numWt; ++k) setParam (p, pid::osc (k, "on"), oscWas[(size_t) k]);
            const int a0 = (int) (0.3 * sr), a1 = (int) (1.9 * sr);
            const auto dLow = h1::bandDiffs (lowered, plain, a0, a1), dHigh = h1::bandDiffs (raised, plain, a0, a1);
            const double lowDown = h1::bandChange (dLow, 0.0, 1.4 * hz0), restDown = h1::bandChange (dLow, 5.0 * hz0, 20000.0);
            const double lowUp = h1::bandChange (dHigh, 0.0, 1.4 * hz0), restUp = h1::bandChange (dHigh, 5.0 * hz0, 20000.0);
            const double volDb = 20.0 * std::log10 (std::max (1.0e-9, (double) quieter.getRMSLevel (0, a0, a1 - a0)) / std::max (1.0e-9, (double) plain.getRMSLevel (0, a0, a1 - a0)));
            say ("Low Air -12 dB: under the lowest notes " + String (lowDown, 1) + " dB, above " + String (5.0 * hz0, 0) + " Hz " + String (restDown, 2) + " dB; +6 dB: "
                 + String (lowUp, 1) + " and " + String (restUp, 2) + " dB; Volume -6 dB: " + String (volDb, 2) + " dB");
            check (air != nullptr && air->hasLow() && lowDown <= -9.0 && lowDown >= -14.0 && std::abs (restDown) <= 0.5 && lowUp >= 4.5 && lowUp <= 7.0 && std::abs (restUp) <= 0.5
                       && std::abs (volDb + 6.0) <= 0.3,
                   "H1: Low Air turns the air under the lowest notes down and up by about its amount and leaves the rest alone, and the noise's Volume turns the air down by its amount");
        }
    }
    {
        const auto pluck = g1::record (g1::pluckedBass());
        const auto f = write (pluck, "Plucked Bass");
        StarProcessor p;
        const bool made = g1::makeTable (p, f, pluck.audio.getNumSamples() / sr, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        check (made && L.air && ! L.recordedAir && h1::recordedNoise (p) < 0,
               "H1: a pluck, whose air is mostly its attack, gets a noise kind with an envelope (not the recording's air): \"" + p.getWavetableFromAudioMessage() + "\"");
    }

    // ---- 2. how the pitch moves
    {
        auto spec = h1::moving ("scoop", 330.0, 1.2);
        spec.semis = [] (double t) { return t < 0.09 ? -1.2 * (1.0 - t / 0.09) * (1.0 - t / 0.09) : 0.0; };
        const auto r = g1::record (spec);
        const auto f = write (r, "Scoop");
        StarProcessor p;
        g1::makeTable (p, f, r.audio.getNumSamples() / sr, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        const auto heard = g1::playNote (p, r.note, spec.hold);
        const double startS = h1::semisAt (heard, 0.02, spec.hz), heldS = h1::semisAt (heard, 0.5, spec.hz), recStart = h1::semisAt (r.audio, 0.02, spec.hz);
        say ("scoop: found " + String ((int) L.scoop) + ", from " + String (L.scoopSemis, 2) + " semitones over " + String (L.scoopEnv.decay, 0) + " ms; heard at 20 ms "
             + String (startS, 2) + " (the recording " + String (recStart, 2) + "), at 0.5 s " + String (heldS, 2) + "; \"" + p.getWavetableFromAudioMessage() + "\"");
        check (L.scoop && L.scoopSemis <= -0.6f && L.scoopSemis >= -1.8f && L.scoopEnv.decay >= 15.0f && L.scoopEnv.decay <= 300.0f
                   && startS < heldS - 0.25 && std::abs (heldS) <= 0.15 && p.getWavetableFromAudioMessage().contains ("slides in"),
               "H1: a note that slides up into its pitch gets a one-shot envelope on the pitch, and the made sound slides in too");
    }
    {
        auto spec = h1::moving ("late vibrato", 262.0, 2.0);
        spec.vibCents = 35.0;  spec.vibHz = 5.5;
        spec.vibDepth = [] (double t) { return t < 0.45 ? 0.0 : std::min (1.0, (t - 0.45) / 0.3); };
        const auto r = g1::record (spec);
        const auto f = write (r, "Late Vibrato");
        StarProcessor p;
        g1::makeTable (p, f, r.audio.getNumSamples() / sr, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        const auto s = p.getSound();
        int lfo = -1;
        for (int m = 0; m < numMod; ++m) if (roundToInt (s.get (pid::mod (m, "type"))) == mtLfo && s.get (pid::mod (m, "ldelay")) > 0.0f) lfo = m;
        say ("late vibrato: " + String (L.vibHz, 2) + " Hz, " + String (L.vibSemis, 3) + " semitones, delay " + String (L.vibDelayMs, 0) + " ms, growing over " + String (L.vibFadeMs, 0) + " ms");
        check (L.vibrato && L.vibDelayMs >= 250.0f && L.vibDelayMs <= 650.0f && L.vibFadeMs >= 80.0f && L.vibFadeMs <= 700.0f && L.vibSemis >= 0.2f && L.vibSemis <= 0.55f && lfo >= 0
                   && std::abs (s.get (pid::mod (lfo, "fade")) - L.vibFadeMs) <= 1.0f,
               "H1: a vibrato that starts late and grows gets the LFO's Delay and Fade In, at its full depth");
    }
    {
        // a vibrato that speeds up from 4.5 to 7.5 Hz between 0.4 and 1.8 s
        auto spec = h1::moving ("speeding vibrato", 262.0, 2.4);
        const auto rateAt = [] (double t) { return t < 0.4 ? 4.5 : t < 1.8 ? 4.5 + 3.0 * (t - 0.4) / 1.4 : 7.5; };
        spec.semis = [rateAt] (double t)
        {
            double ph = 0.0;                                       // cycles so far, the integral of the rate
            const double dt = 0.0005;
            for (double u = 0.0; u < t; u += dt) ph += rateAt (u) * dt;
            return 0.3 * std::sin (6.283185307179586 * ph);
        };
        const auto r = g1::record (spec);
        const auto f = write (r, "Speeding Vibrato");
        StarProcessor p;
        g1::makeTable (p, f, r.audio.getNumSamples() / sr, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        const auto heard = g1::playNote (p, r.note, spec.hold);
        const auto heardRate = [&] (const AudioBuffer<float>& b, double a, double z)          // upward crossings of the mean pitch
        {
            std::vector<double> y;
            for (double t = a; t < z; t += 0.004) y.push_back (h1::semisAt (b, t, spec.hz));
            double mean = 0.0;
            for (auto v : y) mean += v;
            mean /= (double) y.size();
            std::vector<double> ups;
            for (size_t i = 1; i < y.size(); ++i)
                if (y[i - 1] < mean && y[i] >= mean) ups.push_back (a + 0.004 * ((double) i - 1.0 + (mean - y[i - 1]) / (y[i] - y[i - 1])));
            return ups.size() >= 2 ? (double) (ups.size() - 1) / (ups.back() - ups.front()) : 0.0;
        };
        const double recEarly = heardRate (r.audio, 0.15, 0.75), recLate = heardRate (r.audio, 1.75, 2.35);
        const double early = heardRate (heard, 0.15, 0.75), late = heardRate (heard, 1.75, 2.35);
        say ("speeding vibrato: found " + String ((int) L.vibRamp) + ", " + String (L.vibHz, 2) + " Hz to " + String (L.vibHzTo, 2) + " Hz from " + String (L.vibRampFromMs, 0)
             + " ms over " + String (L.vibRampMs, 0) + " ms; heard " + String (early, 2) + " Hz early and " + String (late, 2) + " Hz late (the recording " + String (recEarly, 2)
             + " and " + String (recLate, 2) + "); \"" + p.getWavetableFromAudioMessage() + "\"");
        check (L.vibRamp && std::abs (early / recEarly - 1.0) <= 0.12 && std::abs (late / recLate - 1.0) <= 0.12 && p.getWavetableFromAudioMessage().contains ("speeds up"),
               "H1: a vibrato that speeds up gets an envelope on its LFO's rate, and the made sound's vibrato is as fast as the recording's early and late (within 12 %)");
    }
    {
        auto spec = h1::moving ("drift", 247.0, 2.0);
        spec.semis = [] (double t) { return t < 0.5 ? 0.0 : t < 1.6 ? -0.35 * (t - 0.5) / 1.1 : -0.35; };
        const auto r = g1::record (spec);
        const auto f = write (r, "Drift");
        StarProcessor p;
        g1::makeTable (p, f, r.audio.getNumSamples() / sr, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        const auto heard = g1::playNote (p, r.note, spec.hold);
        const double early = h1::semisAt (heard, 0.4, spec.hz), late = h1::semisAt (heard, 1.85, spec.hz);
        say ("drift: found " + String ((int) L.drift) + ", " + String (L.driftSemis, 2) + " semitones from " + String (L.driftFromMs, 0) + " ms over " + String (L.driftMs, 0)
             + " ms; heard " + String (early, 2) + " at 0.4 s and " + String (late, 2) + " at 1.85 s");
        check (L.drift && L.driftSemis <= -0.15f && L.driftSemis >= -0.5f && late < early - 0.15 && std::abs (early) <= 0.15,
               "H1: a held pitch that sinks slowly gets a delayed envelope on the pitch, and the made sound sinks too");
    }
    {
        StarProcessor p;
        g1::makeTable (p, fluteFile, fluteSeconds, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        check (! L.scoop && ! L.drift && ! L.vibRamp && L.vibDelayMs == 0.0f && L.vibFadeMs == 0.0f,
               "H1: a steady note gets no scoop, no drift, no late vibrato and no change of vibrato speed (scoop " + String ((int) L.scoop) + " drift " + String ((int) L.drift) + ")");
    }

    // ---- 3. UNDO gives back the table and the air from before
    const auto saw = g1::record (g1::breathySaw());
    const auto sawFile = write (saw, "Breathy Saw");
    const double sawSeconds = saw.audio.getNumSamples() / sr;
    {
        StarProcessor p;
        g1::makeTable (p, sawFile, sawSeconds, 1, match::detailClean);                // a table of its own on Osc 2 first
        const auto* cleanTable = p.getDisplayTable (1);
        const auto cleanName = p.getUserWavetableName (1);
        g1::makeTable (p, fluteFile, fluteSeconds, 1, match::detailFull);
        const auto L = p.getMadeLayer();
        const int nz = h1::recordedNoise (p);
        const auto* fullTable = p.getDisplayTable (1);
        const bool madeFull = p.getUserWavetableName (1) == "Breathy Flute" && nz >= 0 && fullTable != cleanTable;
        p.undoManager.undo();
        const bool back = p.getUserWavetableName (1) == cleanName && p.getDisplayTable (1) == cleanTable && (nz < 0 || p.getUserAir (nz) == nullptr);
        p.undoManager.redo();
        const bool again = p.getUserWavetableName (1) == "Breathy Flute" && p.getDisplayTable (1) == fullTable && nz >= 0 && p.getUserAir (nz) == L.airSample;
        int rev = p.getFromAudioRevision();
        p.makeFromAudio (fluteFile, 0.0, fluteSeconds, { 0.0f, 0.5f, 7u });
        const bool keptAfterRedo = a9::waitFor (p, rev, 120.0) && p.isWavetableKept();
        p.undoManager.undo();                                                        // back past Full ...
        p.undoManager.undo();                                                        // ... and past Clean: no table at all
        const bool none = p.getUserWavetableName (1).isEmpty();
        say ("UNDO: Full's table gone " + String ((int) back) + ", REDO back " + String ((int) again) + ", kept by the made sounds " + String ((int) keptAfterRedo) + ", Clean's undone too " + String ((int) none));
        check (madeFull && back && again && keptAfterRedo && none,
               "H1: UNDO after MAKE WAVETABLE gives back the oscillator's wavetable and the noise's air from before (Full and Clean), and REDO brings the made ones back for the made sounds to keep");
    }

    // ---- 4. the project keeps "keep my wavetable" and what MAKE WAVETABLE made
    {
        StarProcessor p;
        p.setUserPresetFolder (temp);
        g1::makeTable (p, fluteFile, fluteSeconds, 0, match::detailFull);
        const auto L = p.getMadeLayer();
        const int nz = h1::recordedNoise (p);
        p.setKeepWavetable (false);
        MemoryBlock off;
        p.getStateInformation (off);
        StarProcessor q;
        q.setStateInformation (off.getData(), (int) off.getSize());
        const bool switchOff = ! q.getKeepWavetable();
        p.setKeepWavetable (true);
        MemoryBlock on;
        p.getStateInformation (on);
        StarProcessor r;
        r.setKeepWavetable (false);
        r.setStateInformation (on.getData(), (int) on.getSize());
        const bool switchOn = r.getKeepWavetable();
        const auto& RL = r.getMadeLayer();
        const bool layer = RL.ok && RL.full && RL.recordedAir && RL.osc == L.osc && RL.note == L.note && std::abs (RL.fine - L.fine) < 1.0e-3f && RL.vibrato == L.vibrato
                           && h1::sameAir (RL.airSample.get(), L.airSample.get()) && nz >= 0 && h1::sameAir (r.getUserAir (nz).get(), p.getUserAir (nz).get());
        int rev = r.getFromAudioRevision();
        r.makeFromAudio (fluteFile, 0.0, fluteSeconds, { 0.0f, 0.5f, 7u });
        const bool kept = a9::waitFor (r, rev, 120.0) && r.isWavetableKept() && r.auditionFromAudio (0) && h1::recordedNoise (r) >= 0;
        const auto saved = p.saveUserPreset ("H1 Air");
        StarProcessor u;
        u.setUserPresetFolder (p.getUserPresetFolder());
        const bool preset = saved.wasOk() && u.loadUserPreset ("H1 Air") && nz >= 0 && h1::sameAir (u.getUserAir (nz).get(), p.getUserAir (nz).get());
        say ("project: switch off kept " + String ((int) switchOff) + ", on kept " + String ((int) switchOn) + ", made table kept " + String ((int) layer)
             + ", made sounds keep it " + String ((int) kept) + ", the air in a user preset " + String ((int) preset));
        check (switchOff && switchOn && layer && kept && preset,
               "H1: \"keep my wavetable\" and what MAKE WAVETABLE made come back with the project (the made sounds keep the table), and the air comes back with a user preset");
    }
    temp.deleteRecursively();
}

} // namespace magcheck
