// Magpipes: sounds from an audio file. A short recording (one note, a hit, a stab, a pad, a sung vowel: up to 4 s) is
// measured, the factory presets nearest to it by those measurements are found, a few controls are fitted so the result
// comes closer, and four sounds come out to try.
//
// How it works
// 1. Read the chosen part of the file (at most maxSeconds), left and right.
// 2. Measure it (analyse()): is there a steady pitch and which note; the loudness at eight moments after it starts and how
//    fast it rises; the average spectrum in 24 bands from 60 Hz to 12 kHz; where the brightness sits and how it moves in the
//    first second (a filter sweep); how noisy it is; odd against even harmonics; how fast and how deep the loudness and the
//    brightness wobble; how wide it is in stereo. That is numFeatures numbers.
// 3. The same numbers were measured once for every factory preset, playing testNote for testHold seconds, and stored in
//    StarPresetFeatures.h (written by the check tool's --features mode). The presets nearest by a weighted distance are the
//    starting points. Nothing is rendered for this step. Spectra are compared as if both were played at the same note.
// 4. Fit. First straight from the numbers: the amp attack and sustain, the brightness (A8's Brightness move), the noise
//    (Haze) and the wobble (Wobble). Then a small search with real renders on a private engine: the amp envelope's four
//    times and the filter cutoff are nudged up and down, and a nudge is kept when the measured distance to the recording
//    goes down. Each starting point gets at most fitRenders renders.
// 5. Match to Imagine (0..1) sets how much of the fit is kept (all of it at 0) and how much of A8's variation is laid on
//    top (none at 0). Diversity (0..1) sets how far down the list of nearest presets the four starting points reach (at 0
//    all four start from the nearest; at 1 from the 1st, 3rd, 5th and 7th) and how different A8's variations are.
// 6. Each of the four is rendered once more: one that does not sound falls back to its starting preset.
//
// Settings::part chooses what is measured: the whole part, or only its tone or its hits (StarHpss.h splits them). From the
// hits, the distance weighs the attack, the loudness shape and the noise more and the pitch and the harmonics less (Lean).
//
// What it does not do: separate stems (there is no trained model here), several notes at once (one pitch is assumed),
// rebuild the recording's own effects, or copy its tone sample for sample. The four sounds are factory presets moved
// towards the recording, not the recording itself. (StarFromAudioTools.h makes a wavetable from it; that is separate.)
//
// All of it runs on a worker thread (Worker below), never on the audio thread: it has its own Engine, and only reads the
// factory preset list. The message thread only starts, cancels and reads it, and never waits for it.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

#include "../wt/Fft.h"
#include "StarEngine.h"
#include "StarHpss.h"
#include "StarMutate.h"
#include "StarParameters.h"
#include "StarPresetFeatures.h"
#include "StarPresets.h"

namespace skweepy::star::match
{

inline constexpr double maxSeconds = 4.0;          // the longest part of a file that is read
inline constexpr double minSeconds = 0.05;         // shorter than this there is nothing to measure
inline constexpr int testNote = 48;                // the note the factory presets are measured at (C3)
inline constexpr double testHold = 1.5, testLength = 2.5;   // held this long, measured this long
inline constexpr double renderRate = 32000.0;      // the private engine's rate (the bands stop at 12 kHz)
inline constexpr int numVariants = 4;
inline constexpr int fitRenders = 14;              // the most renders the search spends on one starting point
inline constexpr int analysisVersion = 1;          // goes up whenever analyse() changes: the stored table must then be written again

// ---- the chosen part of a file --------------------------------------------------------------------------------------------
// Inside the file and at most maxSeconds long. When it is too long, the end moves (or, with keepEnd, the start).
struct Range { double start = 0.0, end = 0.0;  double length() const { return end - start; } };
inline Range limitRange (double start, double end, double fileSeconds, bool keepEnd = false)
{
    const double len = std::max (0.0, std::isfinite (fileSeconds) ? fileSeconds : 0.0);
    start = juce::jlimit (0.0, len, std::isfinite (start) ? start : 0.0);
    end = juce::jlimit (0.0, len, std::isfinite (end) ? end : len);
    if (end < start) std::swap (start, end);
    if (end - start > maxSeconds)
    {
        if (keepEnd) start = end - maxSeconds;
        else         end = start + maxSeconds;
    }
    return { start, end };
}

// ---- audio --------------------------------------------------------------------------------------------------------------------
struct Clip
{
    std::vector<float> left, right;                 // the same length; right is a copy of left for a mono file
    double rate = 0.0;
    double fileSeconds = 0.0;                       // the whole file's length
    Range range;                                    // the part that was read
    juce::String name, error;
    bool ok() const                                 { return error.isEmpty(); }
    int size() const                                { return (int) left.size(); }
    double seconds() const                          { return rate > 0.0 ? (double) left.size() / rate : 0.0; }
};

// ---- what of the chosen part is used: all of it, its tone or its hits (StarHpss.h) ----------------------------------------------
enum Part { partWhole = 0, partTone, partHits, numParts };
inline const char* partName (int part)             { static const char* n[] = { "Whole", "Tone", "Hits" };  return n[juce::jlimit (0, (int) numParts - 1, part)]; }

// The clip itself (partWhole), or its tone or its hits. Not on the audio thread (it allocates). With `cancel` set midway the
// result is incomplete: check it before use.
inline Clip partOf (const Clip& c, int part, const std::atomic<bool>* cancel = nullptr)
{
    if (part != partTone && part != partHits) return c;
    if (! c.ok() || c.size() == 0) return c;
    Clip out = c;
    std::vector<float> toneL ((size_t) c.size()), toneR ((size_t) c.size()), hitsL ((size_t) c.size()), hitsR ((size_t) c.size());
    const float* in[] = { c.left.data(), c.right.data() };
    float* tone[] = { toneL.data(), toneR.data() };
    float* hits[] = { hitsL.data(), hitsR.data() };
    hpss::split (in, 2, c.size(), c.rate, tone, hits, cancel);
    out.left = part == partTone ? std::move (toneL) : std::move (hitsL);
    out.right = part == partTone ? std::move (toneR) : std::move (hitsR);
    return out;
}

inline juce::StringArray fileExtensions()          { return { "wav", "aif", "aiff", "flac", "mp3", "ogg" }; }

// The file's length in seconds (0 and the reason in error when it cannot be read). Any thread.
inline double fileSeconds (const juce::File& file, juce::String* error = nullptr)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0.0)
    {
        if (error != nullptr) *error = file.existsAsFile() ? "This file can't be read here. Use WAV, AIFF, FLAC or MP3." : "That file is not there.";
        return 0.0;
    }
    return (double) reader->lengthInSamples / reader->sampleRate;
}

// Reads the chosen part (limited by limitRange) of a WAV, AIFF, FLAC, MP3 or Ogg file. Only that part is read, however long
// the file is. Call it from the worker, not the message thread (a long MP3 takes a moment to open).
inline Clip readClip (const juce::File& file, double start, double end)
{
    Clip c;
    c.name = file.getFileNameWithoutExtension();
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->numChannels == 0)
    {
        c.error = file.existsAsFile() ? "This file can't be read here. Use WAV, AIFF, FLAC or MP3." : "That file is not there.";
        return c;
    }
    c.rate = reader->sampleRate;
    c.fileSeconds = (double) reader->lengthInSamples / c.rate;
    c.range = limitRange (start, end, c.fileSeconds);
    const auto first = (juce::int64) std::floor (c.range.start * c.rate);
    const int n = (int) std::max<juce::int64> (0, std::min<juce::int64> (reader->lengthInSamples - first, (juce::int64) std::llround (c.range.length() * c.rate)));
    if (n <= 0) { c.error = "The chosen part is empty.";  return c; }
    juce::AudioBuffer<float> buf ((int) std::min (2u, reader->numChannels), n);
    buf.clear();
    reader->read (&buf, 0, n, first, true, buf.getNumChannels() > 1);
    c.left.assign (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    const float* r = buf.getReadPointer (buf.getNumChannels() > 1 ? 1 : 0);
    c.right.assign (r, r + n);
    for (int ch = 0; ch < 2; ++ch)                          // nothing that is not a number goes further
        for (auto& x : ch == 0 ? c.left : c.right) if (! std::isfinite (x)) x = 0.0f;
    return c;
}

// ---- the measurements ---------------------------------------------------------------------------------------------------------
inline constexpr int numBands = 24, numLoudPoints = 8;
inline constexpr float bandLowHz = 60.0f, bandHighHz = 12000.0f;
inline constexpr float loudPointTimes[numLoudPoints] = { 0.05f, 0.15f, 0.3f, 0.6f, 1.0f, 1.4f, 1.8f, 2.2f };   // s after the start
inline constexpr float missing = -2.0f;            // a loudness point after the recording ends

enum Feature
{
    fPitched = 0,                                   // 1: a steady pitch was found (the share of the sound that has one)
    fNote,                                          // its note (MIDI; 0 when none)
    fSteady,                                        // how far the pitch wanders around that note, semitones (0..2)
    fAttack,                                        // log2 of the seconds from the start to the loudest moment's level
    fLoud0,                                         // numLoudPoints: loudness at loudPointTimes, dB under the loudest / 60 (-1..0)
    fBand0 = fLoud0 + numLoudPoints,                // numBands: the average spectrum, dB under its loudest band / 60 (-1..0)
    fCentroid = fBand0 + numBands,                  // where the brightness sits: log2 Hz
    fSweep,                                         // how it moves in the first second: octaves per second
    fNoise,                                         // flatness in dB, plus 60, / 60 (0..1: about 0.2 for clean tones, 0.95 for white noise)
    fOddEven,                                       // odd against even harmonics, dB / 20 (0 without a pitch)
    fLoudWobble, fLoudRate,                         // the loudness's wobble: depth (dB / 6) and log2 of its rate in Hz (0: none found)
    fBrightWobble, fBrightRate,                     // the brightness's wobble: depth (octaves / 0.3) and log2 rate
    fWidth,                                         // stereo width: side against mid, 0..1
    numFeatures
};
using Features = std::array<float, numFeatures>;

struct Analysis
{
    Features f {};
    juce::String message;                           // empty when the recording could be measured
    bool ok() const                                 { return message.isEmpty(); }
    double seconds = 0.0, onset = 0.0, noteOff = 0.0;   // its length; where the sound starts; where its last fall starts
    float peakDb = -200.0f;
    bool pitched() const                            { return f[fPitched] > 0.5f; }
    int note() const                                { return pitched() ? juce::roundToInt (f[fNote]) : -1; }
};

namespace detail
{
    inline int nextPow2 (int n)                     { int p = 1; while (p < n) p <<= 1; return p; }
    inline float db (double power)                  { return (float) (10.0 * std::log10 (std::max (power, 1.0e-20))); }

    // the slope of y over x by least squares
    inline float slope (const std::vector<float>& x, const std::vector<float>& y)
    {
        const size_t n = std::min (x.size(), y.size());
        if (n < 3) return 0.0f;
        double mx = 0, my = 0;
        for (size_t i = 0; i < n; ++i) { mx += x[i];  my += y[i]; }
        mx /= (double) n;  my /= (double) n;
        double sxy = 0, sxx = 0;
        for (size_t i = 0; i < n; ++i) { sxy += (x[i] - mx) * (y[i] - my);  sxx += (x[i] - mx) * (x[i] - mx); }
        return sxx > 1.0e-12 ? (float) (sxy / sxx) : 0.0f;
    }

    // a curve's wobble, sampled at `frameRate`: the spread around its straight line, and the rate of its clearest repeat
    // between 0.7 and 15 Hz (0 when nothing repeats clearly)
    inline void wobble (std::vector<float> y, double frameRate, float& depth, float& rateLog2)
    {
        depth = 0.0f;  rateLog2 = 0.0f;
        const int n = (int) y.size();
        if (n < 8 || frameRate <= 0.0) return;
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i) x[(size_t) i] = (float) i;
        const float b = slope (x, y);
        double mean = 0;
        for (int i = 0; i < n; ++i) mean += y[(size_t) i] - b * (float) i;
        mean /= n;
        double var = 0;
        for (int i = 0; i < n; ++i) { y[(size_t) i] = (float) (y[(size_t) i] - b * (float) i - mean);  var += (double) y[(size_t) i] * y[(size_t) i]; }
        depth = (float) std::sqrt (var / n);
        if (var <= 1.0e-12) return;
        const int lo = std::max (2, (int) std::floor (frameRate / 15.0)), hi = std::min (n / 2, (int) std::ceil (frameRate / 0.7));
        std::vector<double> r ((size_t) std::max (0, hi + 2), 0.0);
        for (int lag = lo - 1; lag <= hi + 1 && lag < n; ++lag)
        {
            double s = 0;
            for (int i = 0; i + lag < n; ++i) s += (double) y[(size_t) i] * y[(size_t) (i + lag)];
            r[(size_t) lag] = s / var * (double) n / (double) (n - lag);
        }
        int best = -1;  double bestR = 0.35;
        for (int lag = lo; lag <= hi && lag + 1 < (int) r.size(); ++lag)
            if (r[(size_t) lag] > bestR && r[(size_t) lag] >= r[(size_t) (lag - 1)] && r[(size_t) lag] >= r[(size_t) (lag + 1)]) { best = lag;  bestR = r[(size_t) lag]; }
        if (best > 0) rateLog2 = (float) std::log2 (frameRate / best);
    }

    // the pitch of one stretch by the normalised square difference (autocorrelation by FFT); 0 when it has none.
    // clarity: how sure (0..1)
    inline float pitchOf (const float* x, int w, double rate, float& clarity, std::vector<std::complex<double>>& buf)
    {
        clarity = 0.0f;
        const int n = nextPow2 (2 * w);
        buf.assign ((size_t) n, {});
        for (int i = 0; i < w; ++i) buf[(size_t) i] = x[i];
        wt::fft (buf.data(), n, false);
        for (auto& c : buf) c = std::norm (c);
        wt::fft (buf.data(), n, true);
        const int minLag = std::max (2, (int) std::floor (rate / 2000.0)), maxLag = w / 2;
        if (maxLag <= minLag + 2) return 0.0f;
        std::vector<float> nsdf ((size_t) maxLag + 1, 0.0f);
        double m = 0;
        for (int i = 0; i < w; ++i) m += 2.0 * (double) x[i] * x[i];
        if (m <= 1.0e-12) return 0.0f;
        for (int t = 0; t <= maxLag; ++t)
        {
            if (t > 0) m -= (double) x[t - 1] * x[t - 1] + (double) x[w - t] * x[w - t];
            nsdf[(size_t) t] = m > 1.0e-12 ? (float) (2.0 * buf[(size_t) t].real() / (double) n / m) : 0.0f;
        }
        // the key maxima: the highest point between each rise above zero and the next fall below it
        std::vector<int> keys;
        int t = 1;
        while (t < maxLag && nsdf[(size_t) t] > 0.0f) ++t;         // past the first fall
        while (t < maxLag)
        {
            while (t < maxLag && nsdf[(size_t) t] <= 0.0f) ++t;
            int best = -1;
            while (t < maxLag && nsdf[(size_t) t] > 0.0f) { if (t >= minLag && (best < 0 || nsdf[(size_t) t] > nsdf[(size_t) best])) best = t;  ++t; }
            if (best > 0) keys.push_back (best);
        }
        if (keys.empty()) return 0.0f;
        float top = 0.0f;
        for (int k : keys) top = std::max (top, nsdf[(size_t) k]);
        int pick = keys.front();
        for (int k : keys) if (nsdf[(size_t) k] >= 0.9f * top) { pick = k;  break; }
        float lag = (float) pick;
        if (pick > 0 && pick < maxLag)
        {
            const float a = nsdf[(size_t) pick - 1], b = nsdf[(size_t) pick], c = nsdf[(size_t) pick + 1], d = a - 2.0f * b + c;
            if (std::abs (d) > 1.0e-9f) lag += juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / d);
        }
        clarity = nsdf[(size_t) pick];
        return lag > 0.0f ? (float) (rate / lag) : 0.0f;
    }
}

// Measures a recording (left and right, n samples at rate). Any thread; about 10 ms per second of sound.
inline Analysis analyse (const float* left, const float* right, int n, double rate)
{
    Analysis a;
    a.f.fill (0.0f);
    for (int i = 0; i < numLoudPoints; ++i) a.f[(size_t) (fLoud0 + i)] = missing;
    for (int i = 0; i < numBands; ++i) a.f[(size_t) (fBand0 + i)] = -1.0f;
    a.seconds = rate > 0.0 ? n / rate : 0.0;
    if (left == nullptr || n <= 0 || rate <= 0.0 || a.seconds < minSeconds)
    {
        a.message = "The chosen part is too short: choose at least " + juce::String (minSeconds, 2) + " s.";
        return a;
    }
    if (right == nullptr) right = left;
    std::vector<float> mid ((size_t) n);
    for (int i = 0; i < n; ++i) mid[(size_t) i] = 0.5f * (left[i] + right[i]);

    // the loudness every 5 ms, over 10 ms
    const int hop = std::max (1, (int) std::lround (rate * 0.005));
    std::vector<float> loud;
    for (int s = 0; s < n; s += hop)
    {
        double e = 0;  int c = 0;
        for (int i = std::max (0, s - hop); i < std::min (n, s + hop); ++i) { e += (double) mid[(size_t) i] * mid[(size_t) i];  ++c; }
        loud.push_back (detail::db (c > 0 ? e / c : 0.0));
    }
    const double loudRate = rate / hop;
    a.peakDb = *std::max_element (loud.begin(), loud.end());
    if (a.peakDb < -60.0f) { a.message = "Nothing to hear in the chosen part.";  return a; }
    const auto frameAt = [&] (double t) { return juce::jlimit (0, (int) loud.size() - 1, (int) std::lround (t * loudRate)); };
    int onset = 0;
    while (loud[(size_t) onset] < a.peakDb - 40.0f) ++onset;
    int top = onset;
    while (loud[(size_t) top] < a.peakDb - 1.0f) ++top;
    a.onset = onset / loudRate;
    a.f[fAttack] = (float) std::log2 (std::max (0.002, (top - onset) / loudRate));
    for (int i = 0; i < numLoudPoints; ++i)
    {
        const double t = a.onset + loudPointTimes[i];
        if (t > a.seconds - 0.01) continue;
        const int c = frameAt (t);
        double sum = 0;  int cnt = 0;
        for (int k = std::max (0, c - 2); k <= std::min ((int) loud.size() - 1, c + 2); ++k) { sum += loud[(size_t) k];  ++cnt; }
        a.f[(size_t) (fLoud0 + i)] = juce::jlimit (-1.0f, 0.0f, (float) (sum / cnt - a.peakDb) / 60.0f);
    }
    int last = (int) loud.size() - 1;
    while (last > onset && loud[(size_t) last] < a.peakDb - 20.0f) --last;
    a.noteOff = last / loudRate;
    if (a.noteOff > a.seconds - 0.1) a.noteOff = a.seconds;
    {   // the loudness's wobble while the note is held
        const int from = frameAt (a.onset + 0.15), to = frameAt (a.noteOff);
        if ((to - from) / loudRate >= 0.6)
        {
            float d, r;
            detail::wobble (std::vector<float> (loud.begin() + from, loud.begin() + to), loudRate, d, r);
            a.f[fLoudWobble] = juce::jlimit (0.0f, 2.0f, d / 6.0f);
            a.f[fLoudRate] = r;
        }
    }

    // the spectrum every 16 ms, over 64 ms
    const int sWin = std::max (16, (int) std::lround (rate * 0.064)), sN = detail::nextPow2 (sWin), sHop = std::max (1, (int) std::lround (rate * 0.016));
    const int bins = sN / 2;
    std::vector<float> hann ((size_t) sWin);
    for (int i = 0; i < sWin; ++i) hann[(size_t) i] = 0.5f - 0.5f * std::cos (6.283185307f * (float) i / (float) (sWin - 1));
    const double binHz = rate / sN;
    const int b0 = std::max (1, (int) std::ceil (bandLowHz / binHz)), b1 = std::min (bins - 1, (int) std::floor (bandHighHz / binHz));
    std::array<float, numBands + 1> edge {};
    for (int k = 0; k <= numBands; ++k) edge[(size_t) k] = bandLowHz * std::pow (bandHighHz / bandLowHz, (float) k / numBands);
    struct Frame { double t, energy; float centroid, flatness; };
    std::vector<Frame> frames;
    std::vector<std::vector<float>> power;
    std::vector<std::complex<double>> buf;
    for (int s = 0; s < std::max (1, n - sWin + 1); s += sHop)
    {
        buf.assign ((size_t) sN, {});
        for (int i = 0; i < sWin && s + i < n; ++i) buf[(size_t) i] = mid[(size_t) (s + i)] * hann[(size_t) i];
        wt::fft (buf.data(), sN, false);
        std::vector<float> p ((size_t) bins);
        double e = 0, wsum = 0, lsum = 0, logp = 0, lin = 0;
        for (int b = 0; b < bins; ++b) { p[(size_t) b] = (float) std::norm (buf[(size_t) b]);  e += p[(size_t) b]; }
        for (int b = b0; b <= b1; ++b)
        {
            const double pb = (double) p[(size_t) b] + 1.0e-12;
            wsum += pb;  lsum += pb * std::log2 (b * binHz);
            logp += std::log (pb);  lin += pb;
        }
        const int cnt = std::max (1, b1 - b0 + 1);
        frames.push_back ({ (s + 0.5 * sWin) / rate, e, wsum > 0 ? (float) (lsum / wsum) : 0.0f, lin > 0 ? (float) (std::exp (logp / cnt) / (lin / cnt)) : 0.0f });
        power.push_back (std::move (p));
    }
    double eMax = 0;
    for (auto& fr : frames) eMax = std::max (eMax, fr.energy);
    std::vector<double> avg ((size_t) bins, 0.0);
    double cw = 0, csum = 0, flat = 0;  int active = 0;
    std::vector<float> st, sc, cent;
    for (size_t i = 0; i < frames.size(); ++i)
    {
        const auto& fr = frames[i];
        if (fr.energy < eMax * 1.0e-4) { cent.push_back (cent.empty() ? fr.centroid : cent.back());  continue; }     // 40 dB under the loudest
        for (int b = 0; b < bins; ++b) avg[(size_t) b] += power[i][(size_t) b];
        cw += fr.energy;  csum += fr.energy * fr.centroid;  flat += fr.flatness;  ++active;
        cent.push_back (fr.centroid);
        if (fr.t >= a.onset && fr.t <= a.onset + 1.0) { st.push_back ((float) fr.t);  sc.push_back (fr.centroid); }
    }
    if (active > 0)
    {
        std::array<double, numBands> band {};
        for (int k = 0; k < numBands; ++k)
        {
            double sum = 0;  int cnt = 0;
            for (int b = b0; b <= b1; ++b) if (b * binHz >= edge[(size_t) k] && b * binHz < edge[(size_t) k + 1]) { sum += avg[(size_t) b];  ++cnt; }
            if (cnt == 0)                           // narrower than a bin: read the spectrum at the band's middle
            {
                const double at = std::sqrt (edge[(size_t) k] * edge[(size_t) k + 1]) / binHz;
                const int i0 = juce::jlimit (0, bins - 2, (int) at);
                const double fr = juce::jlimit (0.0, 1.0, at - i0);
                sum = avg[(size_t) i0] * (1.0 - fr) + avg[(size_t) i0 + 1] * fr;  cnt = 1;
            }
            band[(size_t) k] = sum / cnt;
        }
        const double bMax = *std::max_element (band.begin(), band.end());
        for (int k = 0; k < numBands; ++k)
            a.f[(size_t) (fBand0 + k)] = juce::jlimit (-1.0f, 0.0f, (detail::db (band[(size_t) k]) - detail::db (bMax)) / 60.0f);
        a.f[fCentroid] = cw > 0 ? (float) (csum / cw) : 10.0f;
        a.f[fNoise] = juce::jlimit (0.0f, 1.0f, (detail::db (flat / active) + 60.0f) / 60.0f);
        a.f[fSweep] = juce::jlimit (-6.0f, 6.0f, detail::slope (st, sc));
        {   // the brightness's wobble while the note is held
            std::vector<float> held;
            for (size_t i = 0; i < frames.size() && i < cent.size(); ++i)
                if (frames[i].t >= a.onset + 0.15 && frames[i].t <= a.noteOff) held.push_back (cent[i]);
            if ((double) held.size() * sHop / rate >= 0.6)
            {
                float d, r;
                detail::wobble (held, rate / sHop, d, r);
                a.f[fBrightWobble] = juce::jlimit (0.0f, 2.0f, d / 0.3f);
                a.f[fBrightRate] = r;
            }
        }
    }

    // the pitch every 20 ms, over 50 ms (down to 40 Hz), where the sound is no more than 30 dB under its loudest
    {
        const int w = std::max (32, (int) std::lround (rate * 0.05)), pHop = std::max (1, (int) std::lround (rate * 0.02));
        std::vector<float> notes;  int tried = 0;
        for (int s = 0; s + w <= n; s += pHop)
        {
            if (loud[(size_t) frameAt ((s + 0.5 * w) / rate)] < a.peakDb - 30.0f) continue;
            ++tried;
            float clarity = 0.0f;
            const float hz = detail::pitchOf (mid.data() + s, w, rate, clarity, buf);
            if (hz > 30.0f && clarity >= 0.8f) notes.push_back (69.0f + 12.0f * std::log2 (hz / 440.0f));
        }
        const float share = tried > 0 ? (float) notes.size() / (float) tried : 0.0f;
        if (share >= 0.5f)
        {
            auto sorted = notes;
            std::nth_element (sorted.begin(), sorted.begin() + (long) sorted.size() / 2, sorted.end());
            const float median = sorted[sorted.size() / 2];
            double dev = 0;
            for (float x : notes) dev += std::abs (x - median);
            a.f[fPitched] = 1.0f;
            a.f[fNote] = median;
            a.f[fSteady] = juce::jlimit (0.0f, 2.0f, (float) (dev / (double) notes.size()));
            const double f0 = 440.0 * std::exp2 ((median - 69.0) / 12.0);
            if (f0 * 9.5 < rate * 0.5 && active > 0)
            {
                const auto harmonic = [&] (int h)
                {
                    const int c = (int) std::lround (h * f0 / binHz), r = std::max (1, (int) std::lround (h * f0 * 0.03 / binHz));
                    double m = 0;
                    for (int b = std::max (1, c - r); b <= std::min (bins - 1, c + r); ++b) m = std::max (m, avg[(size_t) b]);
                    return m;
                };
                const double odd = harmonic (3) + harmonic (5) + harmonic (7) + harmonic (9), even = harmonic (2) + harmonic (4) + harmonic (6) + harmonic (8);
                a.f[fOddEven] = juce::jlimit (-1.5f, 1.5f, (detail::db (odd) - detail::db (even)) / 20.0f);
            }
        }
        else a.f[fPitched] = share;                 // under one half: no pitch, and how much of one there was
    }

    {   // stereo width over the sounding part
        double side = 0, m = 0;
        for (int i = std::min (n - 1, (int) (a.onset * rate)); i < n; ++i)
        {
            const double s = 0.5 * (left[i] - right[i]), c = 0.5 * (left[i] + right[i]);
            side += s * s;  m += c * c;
        }
        a.f[fWidth] = m > 1.0e-12 ? juce::jlimit (0.0f, 1.0f, (float) std::sqrt (side / m)) : (side > 0 ? 1.0f : 0.0f);
    }
    return a;
}

inline Analysis analyse (const Clip& c)   { return analyse (c.left.data(), c.right.data(), c.size(), c.rate); }

// ---- comparing two sets of measurements ---------------------------------------------------------------------------------------
// The spectrum and the brightness moved to where they would be at testNote (a recording of A2 compared with presets
// measured at C3), so the search compares tone, not pitch.
inline Features atTestNote (Features f)
{
    if (f[fPitched] <= 0.5f || f[fNote] <= 0.0f) return f;
    const float shift = ((float) testNote - f[fNote]) / 12.0f;                  // octaves
    const float perBand = std::log2 (bandHighHz / bandLowHz) / numBands;
    std::array<float, numBands> b {};
    for (int k = 0; k < numBands; ++k)
    {
        const float at = juce::jlimit (0.0f, (float) (numBands - 1), (float) k - shift / perBand);
        const int i = std::min (numBands - 2, (int) at);
        const float fr = at - (float) i;
        b[(size_t) k] = f[(size_t) (fBand0 + i)] * (1.0f - fr) + f[(size_t) (fBand0 + i + 1)] * fr;
    }
    for (int k = 0; k < numBands; ++k) f[(size_t) (fBand0 + k)] = b[(size_t) k];
    f[fCentroid] += shift;
    return f;
}

// How much each group of measurements counts in the distance. All 1 for the whole part and the tone (the distance is then
// exactly what it always was). From the hits the attack, the loudness shape and the noise count more and the pitch and
// harmonics less: a hit is about how it starts and fades and how noisy it is.
struct Lean { float pitch = 1.0f, envelope = 1.0f, noise = 1.0f, tone = 1.0f; };
inline Lean leanFor (int part)                     { return part == partHits ? Lean { 0.3f, 2.0f, 2.0f, 0.6f } : Lean {}; }

// A weighted distance (0: the same). Loudness points one of them lacks are left out.
inline float distance (const Features& a, const Features& b, const Lean& lean = {})
{
    double d = 0;
    const auto add = [&d] (float x, float y, float scale, float weight) { const float t = (x - y) / scale;  d += (double) weight * t * t; };
    add (std::min (1.0f, a[fPitched]), std::min (1.0f, b[fPitched]), 0.5f, 1.0f * lean.pitch);
    if (a[fPitched] > 0.5f && b[fPitched] > 0.5f) add (a[fSteady], b[fSteady], 0.5f, 0.3f * lean.pitch);
    add (a[fAttack], b[fAttack], 1.5f, 1.0f * lean.envelope);
    for (int i = 0; i < numLoudPoints; ++i)
        if (a[(size_t) (fLoud0 + i)] > missing + 0.5f && b[(size_t) (fLoud0 + i)] > missing + 0.5f) add (a[(size_t) (fLoud0 + i)], b[(size_t) (fLoud0 + i)], 0.15f, 1.0f * lean.envelope);
    for (int k = 0; k < numBands; ++k) add (a[(size_t) (fBand0 + k)], b[(size_t) (fBand0 + k)], 0.2f, 0.5f * lean.tone);
    add (a[fCentroid], b[fCentroid], 0.5f, 2.0f * lean.tone);
    add (a[fSweep], b[fSweep], 1.5f, 1.0f * lean.tone);
    add (a[fNoise], b[fNoise], 0.15f, 1.0f * lean.noise);
    add (a[fOddEven], b[fOddEven], 0.5f, 0.5f * lean.pitch);
    add (a[fLoudWobble], b[fLoudWobble], 0.3f, 0.5f * lean.tone);
    add (a[fBrightWobble], b[fBrightWobble], 0.3f, 0.5f * lean.tone);
    if (a[fLoudWobble] > 0.2f && b[fLoudWobble] > 0.2f) add (a[fLoudRate], b[fLoudRate], 1.0f, 0.25f * lean.tone);
    if (a[fBrightWobble] > 0.2f && b[fBrightWobble] > 0.2f) add (a[fBrightRate], b[fBrightRate], 1.0f, 0.25f * lean.tone);
    add (a[fWidth], b[fWidth], 0.25f, 0.5f * lean.tone);
    return (float) std::sqrt (d);
}

// ---- the stored measurements of the factory presets (StarPresetFeatures.h) ---------------------------------------------------
inline bool tableIsCurrent (const std::vector<StarPreset>& factory)
{
    if (stored::version != analysisVersion || stored::width != numFeatures || stored::count != (int) factory.size()) return false;
    for (int i = 0; i < stored::count; ++i) if (factory[(size_t) i].name != stored::names[i]) return false;
    return true;
}
inline Features storedFeatures (int preset)
{
    Features f {};
    if (juce::isPositiveAndBelow (preset, stored::count) && stored::width == numFeatures)
        for (int k = 0; k < numFeatures; ++k) f[(size_t) k] = stored::values[(size_t) (preset * numFeatures + k)];
    return f;
}

struct Neighbour { int preset = -1;  float distance = 0.0f; };
// the `count` stored presets nearest to `target`, nearest first
inline std::vector<Neighbour> nearest (const Features& target, int count, const Lean& lean = {})
{
    std::vector<Neighbour> all;
    if (stored::width != numFeatures) return all;
    const auto t = atTestNote (target);
    for (int i = 0; i < stored::count; ++i) all.push_back ({ i, distance (t, atTestNote (storedFeatures (i)), lean) });
    std::stable_sort (all.begin(), all.end(), [] (const Neighbour& a, const Neighbour& b) { return a.distance < b.distance; });
    if ((int) all.size() > count) all.resize ((size_t) std::max (0, count));
    return all;
}

// ---- rendering a sound on a private engine ------------------------------------------------------------------------------------
// The sound plays `note` (velocity 100) for `hold` seconds and is recorded for `length` seconds. The performers play their
// default patterns; nothing else (the MAP, the pad, the user's wavetables, the loudness controls) takes part. False when
// cancelled. Any thread but the audio thread: `engine` is the caller's own.
inline bool render (Engine& engine, const mutate::Sound& s, int note, double hold, double length, double rate,
                    std::vector<float>& left, std::vector<float>& right, const std::atomic<bool>* cancel = nullptr)
{
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size() && i < s.v.size(); ++i) defs[i].set (engine.params, s.v[i]);
    for (int p = 0; p < numPerf; ++p)
        for (int q = 0; q < perfPatterns; ++q)
            for (int k = 0; k < perfSteps; ++k)
            {
                engine.params.perf[(size_t) p].value[(size_t) q][(size_t) k] = defaultPerfValue (q, k);
                engine.params.perf[(size_t) p].slope[(size_t) q][(size_t) k] = defaultPerfSlope (q, k);
            }
    engine.prepare (rate);
    engine.setTempo (120.0, -1.0);
    const int total = std::max (1, (int) std::lround (length * rate)), off = (int) std::lround (juce::jlimit (0.0, length, hold) * rate);
    left.assign ((size_t) total, 0.0f);  right.assign ((size_t) total, 0.0f);
    engine.noteOn (juce::jlimit (0, 127, note), 100.0f / 127.0f, 0);
    bool released = false;
    for (int pos = 0; pos < total;)
    {
        if (cancel != nullptr && cancel->load (std::memory_order_relaxed)) return false;
        int len = std::min (256, total - pos);
        if (! released && off < pos + len) len = std::max (0, off - pos);
        if (len == 0) { engine.noteOff (juce::jlimit (0, 127, note));  released = true;  continue; }
        engine.render (left.data() + pos, right.data() + pos, len);
        pos += len;
    }
    return true;
}

// The measurements a factory preset is stored with: testNote held testHold seconds, measured over testLength seconds.
inline Analysis measurePreset (Engine& engine, const StarPreset& preset)
{
    std::vector<float> l, r;
    render (engine, mutate::Sound (preset.values), testNote, testHold, testLength, renderRate, l, r);
    return analyse (l.data(), r.data(), (int) l.size(), renderRate);
}

// ---- making the four sounds ---------------------------------------------------------------------------------------------------
// What loading one of them never writes: the master level, the voices, the macros, the wind controller's settings, the bend
// range, the loudness controls, the pad and the animator. Everything else comes from the sound made.
inline bool keeps (const juce::String& id)
{
    static const char* exact[] = { "master", "voices", "bendrange", "wind", "breathlevel", "breathsmooth", "breathbright", "lipvib", "remote", "xy_x", "xy_y" };
    for (auto* e : exact) if (id == e) return true;
    for (auto* p : { "macro", "anim_", "lufs_" }) if (id.startsWith (p)) return true;
    return false;
}
inline bool keeps (int index)
{
    static const std::vector<bool> mask = []
    {
        std::vector<bool> m;
        for (const auto& d : paramDefs()) m.push_back (keeps (d.id));
        return m;
    }();
    return index >= 0 && index < (int) mask.size() && mask[(size_t) index];
}

struct Settings
{
    float imagine = 0.0f;                           // Match to Imagine, 0..1: 0 keeps all of the fit and adds no variation
    float diversity = 0.5f;                         // 0..1: how far apart the four starting points and variations are
    juce::uint32 seed = 1;                          // the same file, range, settings and seed give the same four sounds
    int part = partWhole;                           // what of the chosen part is measured: Part (whole, tone or hits)
};

struct Variant
{
    mutate::Sound sound;                            // the whole sound (keeps() says what loading it leaves alone)
    int preset = -1;                                // the factory preset it started from
    juce::String presetName;
    int playNote = testNote;                        // the key at which it sounds at the recording's pitch (testNote without a pitch)
    float distance = 0.0f;                          // measured distance to the recording after the fit (lower: closer)
    float startDistance = 0.0f;                     // the same for its starting preset, unchanged
};

struct Result
{
    bool ok = false;
    juce::String message;                           // why nothing was made ("Cancelled." when cancelled); a note when ok
    juce::String fileName;
    Range range;                                    // the part that was used
    double fileSeconds = 0.0;
    int note = -1;                                  // the recording's note (MIDI), -1 without a pitch
    std::vector<Neighbour> nearest;                 // the nearest presets, nearest first (at most 8)
    std::array<Variant, numVariants> variant;
    double millis = 0.0;                            // how long it took
    int renders = 0;                                // how many renders it used
};

// a note's name as the keyboard on the screen and the macro strip write it: middle C (60) is C3, so 45 is A1. (It said C4 once,
// which named every key an octave higher than the keyboard does.) A sound with a strong sub an octave down reads as the sub.
inline juce::String noteName (int midi)            { return midi < 0 ? juce::String ("none") : juce::MidiMessage::getMidiNoteName (midi, true, true, 3); }

namespace detail
{
    struct Fitter
    {
        const Features& target;
        int note;
        double hold, length;
        const std::atomic<bool>* cancel;
        Engine& engine;
        int& renders;
        std::vector<float> l, r;
        Lean lean {};

        // the distance from the recording to `s` played at `note`; -1 when cancelled or silent
        float measure (const mutate::Sound& s, bool* sounds = nullptr)
        {
            ++renders;
            if (! match::render (engine, s, note, hold, length, renderRate, l, r, cancel)) return -1.0f;
            const auto a = analyse (l.data(), r.data(), (int) l.size(), renderRate);
            bool fine = a.ok();
            float peak = 0.0f;
            for (size_t i = 0; i < l.size(); ++i)
            {
                if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) { fine = false;  break; }
                peak = std::max (peak, std::max (std::abs (l[i]), std::abs (r[i])));
            }
            fine = fine && peak > 1.0e-4f && peak < 1.0f;
            if (sounds != nullptr) *sounds = fine;
            return fine ? distance (target, a.f, lean) : 1.0e6f;
        }
    };

    // a parameter nudged on a log scale (times and the cutoff) or straight (the sustain)
    struct Knob { juce::String id;  bool log;  float step; };

    inline float lerpSound (int i, float from, float to, float t)
    {
        const auto& d = paramDefs()[(size_t) i];
        if (d.kind != ParamDef::real) return t >= 0.5f ? to : from;
        const float a = d.range.convertTo0to1 (from), b = d.range.convertTo0to1 (to);
        return d.range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, a + (b - a) * t));
    }
}

// The direct part of the fit: what the measurements say straight away, against the starting preset's own measurements.
inline mutate::Sound directFit (const mutate::Sound& start, const Features& target, const Features& presetF)
{
    auto s = start;
    const auto t = atTestNote (target), p = atTestNote (presetF);
    if (std::abs (t[fAttack] - p[fAttack]) > 0.5f)                                    // the attack: by the ratio of the two
    {
        const float ms = s.get ("amp_attack");
        s.set ("amp_attack", juce::jlimit (0.0f, 4000.0f, (ms + 1.0f) * std::exp2 (t[fAttack] - p[fAttack]) - 1.0f));
    }
    const int at1s = fLoud0 + 4;                                                       // the loudness a second in: the sustain
    if (t[(size_t) at1s] > missing + 0.5f && p[(size_t) at1s] > missing + 0.5f)
    {
        const float ratio = std::pow (10.0f, 3.0f * (t[(size_t) at1s] - p[(size_t) at1s]));   // 60 dB per unit, as amplitude
        s.set ("amp_sustain", juce::jlimit (0.0f, 1.0f, s.get ("amp_sustain") * ratio));
    }
    const float bright = t[fCentroid] - p[fCentroid];                                  // octaves brighter or darker
    if (std::abs (bright) > 0.15f) mutate::applyCharacter (s, mutate::chBrightness, juce::jlimit (-1.0f, 1.0f, bright / 3.0f));
    const float noise = t[fNoise] - p[fNoise];
    if (std::abs (noise) > 0.1f) mutate::applyCharacter (s, mutate::chHaze, juce::jlimit (-0.6f, 0.6f, noise * 2.0f));
    const float wob = (t[fBrightWobble] - p[fBrightWobble]) + (t[fLoudWobble] - p[fLoudWobble]);
    if (wob > 0.3f) mutate::applyCharacter (s, mutate::chWobble, juce::jlimit (0.0f, 0.8f, wob * 0.5f));
    return s;
}

// Makes the four sounds from a measured recording. `factory` is the processor's preset list (the stored table must be
// current for it). progress (0..1) and cancel may be null. Any thread but the audio thread.
inline Result make (const Analysis& target, const std::vector<StarPreset>& factory, const Settings& settings,
                    std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
{
    const auto started = juce::Time::getMillisecondCounterHiRes();
    Result res;
    const auto setProgress = [progress] (float x) { if (progress != nullptr) progress->store (juce::jlimit (0.0f, 1.0f, x)); };
    const auto cancelled = [cancel] { return cancel != nullptr && cancel->load (std::memory_order_relaxed); };
    const auto finish = [&] (const juce::String& message) { res.message = message;  res.millis = juce::Time::getMillisecondCounterHiRes() - started;  return res; };
    if (! target.ok()) return finish (target.message);
    if (! tableIsCurrent (factory)) return finish ("The stored preset measurements are out of date (run the check tool with --features).");
    res.note = target.note();
    const auto lean = leanFor (settings.part);
    res.nearest = nearest (target.f, 8, lean);
    if (res.nearest.empty()) return finish ("No presets to compare with.");
    setProgress (0.1f);

    const float imagine = juce::jlimit (0.0f, 1.0f, settings.imagine), diversity = juce::jlimit (0.0f, 1.0f, settings.diversity);
    std::array<int, numVariants> rank {};
    for (int k = 0; k < numVariants; ++k) rank[(size_t) k] = std::min ((int) res.nearest.size() - 1, juce::roundToInt ((float) k * diversity * 2.0f));

    auto engine = std::make_unique<Engine>();
    const double length = std::min (maxSeconds, std::max (0.3, target.seconds - target.onset));
    const double hold = juce::jlimit (0.05, length, target.noteOff - target.onset);
    std::vector<int> fitted;                                     // the ranks fitted so far, and what came of them
    std::vector<mutate::Sound> fittedSound;
    std::vector<float> fittedDistance, startDistance;
    std::vector<int> fittedNote;
    const float perStart = 0.75f / numVariants;

    for (int k = 0; k < numVariants; ++k)
    {
        if (cancelled()) return finish ("Cancelled.");
        const int rk = rank[(size_t) k];
        auto found = std::find (fitted.begin(), fitted.end(), rk);
        if (found == fitted.end())
        {
            const int preset = res.nearest[(size_t) rk].preset;
            const auto pf = storedFeatures (preset);
            // the key that makes it sound at the recording's note: its own note at testNote tells how far it sits from the key
            int key = testNote;
            if (target.pitched())
            {
                const int offset = pf[fPitched] > 0.5f ? juce::roundToInt (pf[fNote]) - testNote : 0;
                key = juce::jlimit (12, 115, target.note() - offset);
            }
            detail::Fitter fit { target.f, key, hold, length, cancel, *engine, res.renders, {}, {}, lean };
            const mutate::Sound start (factory[(size_t) preset].values);
            const float d0 = fit.measure (start);
            if (d0 < 0.0f) return finish ("Cancelled.");
            auto best = directFit (start, target.f, pf);
            float bestD = fit.measure (best);
            if (bestD < 0.0f) return finish ("Cancelled.");
            if (bestD > d0) { best = start;  bestD = d0; }
            // the search: each knob up and down by its step; then half steps
            std::vector<detail::Knob> knobs { { "amp_attack", true, 1.0f }, { "amp_decay", true, 1.0f }, { "amp_sustain", false, 0.2f }, { "amp_release", true, 1.0f } };
            if (best.on ("fil_on")) knobs.push_back ({ "fil_cutoff", true, 1.0f });
            int spent = 2;
            for (int round = 0; round < 2 && spent < fitRenders; ++round)
                for (auto& kn : knobs)
                {
                    for (int dir : { 1, -1 })
                    {
                        if (spent >= fitRenders) break;
                        auto trial = best;
                        const float x = best.get (kn.id), step = kn.step * (round == 0 ? 1.0f : 0.5f) * (float) dir;
                        trial.set (kn.id, kn.log ? (x + 1.0f) * std::exp2 (step) - 1.0f : x + step);
                        if (trial == best) continue;
                        ++spent;
                        const float d = fit.measure (trial);
                        if (d < 0.0f) return finish ("Cancelled.");
                        setProgress (0.1f + perStart * ((float) fitted.size() + (float) spent / fitRenders));
                        if (d < bestD) { best = trial;  bestD = d;  break; }
                    }
                }
            fitted.push_back (rk);  fittedSound.push_back (best);  fittedDistance.push_back (bestD);  startDistance.push_back (d0);  fittedNote.push_back (key);
            found = fitted.end() - 1;
        }
        const size_t at = (size_t) (found - fitted.begin());
        auto& v = res.variant[(size_t) k];
        v.preset = res.nearest[(size_t) rk].preset;
        v.presetName = factory[(size_t) v.preset].name;
        v.playNote = fittedNote[at];
        v.startDistance = startDistance[at];
        // Match to Imagine: the fit, less of it towards Imagine, and A8's variation on top
        const mutate::Sound start (factory[(size_t) v.preset].values);
        v.sound = fittedSound[at];
        if (imagine > 0.0f)
        {
            for (int i = 0; i < v.sound.size(); ++i)
                v.sound.v[(size_t) i] = mutate::legal (i, detail::lerpSound (i, fittedSound[at].v[(size_t) i], start.v[(size_t) i], imagine));
            v.sound = mutate::variation (v.sound, settings.seed, k, { imagine, diversity, mutate::allGroups });
        }
        v.distance = fittedDistance[at];
        setProgress (0.1f + perStart * (float) (k + 1));
    }

    // every one must sound: render each once more, and one that does not goes back to its starting preset
    for (int k = 0; k < numVariants; ++k)
    {
        if (cancelled()) return finish ("Cancelled.");
        auto& v = res.variant[(size_t) k];
        detail::Fitter fit { target.f, v.playNote, hold, length, cancel, *engine, res.renders, {}, {}, lean };
        bool sounds = false;
        const float d = fit.measure (v.sound, &sounds);
        if (d < 0.0f) return finish ("Cancelled.");
        if (! sounds) { v.sound = mutate::Sound (factory[(size_t) v.preset].values);  v.distance = v.startDistance; }
        else v.distance = d;
        setProgress (0.85f + 0.15f * (float) (k + 1) / numVariants);
    }
    res.ok = true;
    return finish (target.pitched() ? "Pitch " + noteName (res.note) + "." : juce::String ("No steady pitch."));
}

// The same, from the chosen part of a file
inline Result make (const juce::File& file, double start, double end, const std::vector<StarPreset>& factory, const Settings& settings,
                    std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
{
    const auto started = juce::Time::getMillisecondCounterHiRes();
    const auto clip = readClip (file, start, end);
    Result res;
    if (! clip.ok()) res.message = clip.error;
    else if (cancel != nullptr && cancel->load()) res.message = "Cancelled.";
    else
    {
        const auto used = partOf (clip, settings.part, cancel);       // the whole part, or its tone or its hits
        if (cancel != nullptr && cancel->load()) res.message = "Cancelled.";
        else res = make (analyse (used), factory, settings, progress, cancel);
    }
    res.fileName = clip.name;
    res.range = clip.range;
    res.fileSeconds = clip.fileSeconds;
    res.millis = juce::Time::getMillisecondCounterHiRes() - started;
    return res;
}

// ---- the worker ---------------------------------------------------------------------------------------------------------------
// One background thread. start() hands it a job and returns at once; a job already running is cancelled and the new one
// follows. cancel() stops the running job (it ends with "Cancelled."). The message thread reads progress, busy and the result
// whenever it likes; nothing here waits for the worker except the destructor.
class Worker final : private juce::Thread
{
public:
    explicit Worker (const std::vector<StarPreset>& presets) : juce::Thread ("Magpipes from audio"), factory (presets) {}
    ~Worker() override
    {
        signalThreadShouldExit();
        stopFlag.store (true);
        notify();
        stopThread (10000);
    }

    struct Job { juce::File file;  double start = 0.0, end = maxSeconds;  Settings settings; };

    void start (const Job& job)
    {
        {
            const juce::ScopedLock sl (lock);
            pending = job;
            hasPending = true;
            stopFlag.store (true);                            // whatever runs stops; the new job comes next
            busy.store (true);
            progress.store (0.0f);
        }
        if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
        notify();
    }
    void cancel()
    {
        const juce::ScopedLock sl (lock);
        hasPending = false;
        stopFlag.store (true);
    }
    bool isBusy() const                              { return busy.load(); }
    float getProgress() const                        { return progress.load(); }
    int getRevision() const                          { return revision.load(); }      // goes up when a job ends (made or not)
    Result getResult() const                         { const juce::ScopedLock sl (lock);  return result; }
    juce::Thread::ThreadID getThreadId() const       { return workerId.load(); }      // for the check tool

private:
    void run() override
    {
        workerId.store (juce::Thread::getCurrentThreadId());
        while (! threadShouldExit())
        {
            Job job;
            {
                const juce::ScopedLock sl (lock);
                if (hasPending) { job = pending;  hasPending = false;  stopFlag.store (false); }
                else
                {
                    busy.store (false);
                    job.file = juce::File();
                }
            }
            if (job.file == juce::File()) { wait (-1);  continue; }
            auto r = make (job.file, job.start, job.end, factory, job.settings, &progress, &stopFlag);
            {
                const juce::ScopedLock sl (lock);
                if (hasPending) continue;                     // a newer job is waiting: this one is not shown
                result = std::move (r);
                if (result.ok) progress.store (1.0f);
                busy.store (false);
            }
            revision.fetch_add (1);
        }
    }

    const std::vector<StarPreset>& factory;
    juce::CriticalSection lock;
    Job pending;
    bool hasPending = false;
    Result result;
    std::atomic<bool> stopFlag { false }, busy { false };
    std::atomic<float> progress { 0.0f };
    std::atomic<int> revision { 0 };
    std::atomic<juce::Thread::ThreadID> workerId { nullptr };

    JUCE_DECLARE_NON_COPYABLE (Worker)
};

} // namespace skweepy::star::match
