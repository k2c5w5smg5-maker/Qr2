// Magpipes: two more things "From Audio" does with the chosen part of a recording, besides the four sounds of StarMatch.h.
//
// A wavetable (makeTable)
// 1. The pitch: analyse() must find a steady one (a noise, a drum or a chord has none, and nothing is made).
// 2. Where it sounds: from where it starts to where it falls 30 dB under its loudest. A quiet tail would only give frames of
//    noise brought up to full level.
// 3. Up to maxTableFrames moments, spread evenly over that stretch: frame 1 is near the start, the last frame near the end, so
//    playing through Position goes through the recording.
// 4. At each moment, one cycle at the pitch heard there: the pitch is measured again around it (it may drift), then four cycles
//    are read through a Hann window and each harmonic's level and phase is taken at exact multiples of that pitch. Four
//    cycles make the window's nulls fall on the neighbouring harmonics, so they do not leak into each other, and noise
//    between the harmonics is left out. The harmonics up to 0.45 of the sample rate (at most 512) are kept.
// 5. Each cycle is turned so its first harmonic starts like a sine (rising from zero), so the frames line up and blend
//    smoothly; then it is drawn at frameSize (2048) samples from its harmonics. That is the resampling, and it has no DC.
// 6. The whole table is scaled so its loudest sample is at 0.95. (wt::Table::build then matches each frame's level, as it
//    does for every table.)
// That is MAKE WAVETABLE with Detail: Clean. Detail: Full (StarFullTable.h, the default) builds a whole sound around a table.
//
// The preview (previewOf): the chosen part, resampled to the host's rate, with 5 ms fades at either end so it does not click.
// levelPreview then matches its loudness to the plug-in's loudness target (lufs_target, -14 LUFS unless the player moved it):
// the part's integrated loudness (BS.1770, gated, over the whole part) is measured and the part is turned up or down to the
// target. Its peaks are kept under -1 dBFS: a look-ahead limiter takes off up to 6 dB; a part that would need more is turned
// down as a whole. The player (StarProcessor::mixPreview) adds the level knob on top and never lets a peak pass -1 dBFS.
//
// ToolWorker runs either job on a background thread of its own. The message thread starts it, reads whether it is busy and
// takes the result; nothing here touches the audio thread or the parameters.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

#include "StarMatch.h"
#include "../dsp/Loudness.h"

namespace skweepy::star::match
{

inline constexpr int maxTableFrames = 64;           // the most frames a table from audio gets
inline constexpr int maxTableHarmonics = 512;

struct MadeTable
{
    bool ok = false;
    juce::String message;                           // why nothing was made, or what was made
    juce::String name;
    int frames = 0;
    std::vector<float> data;                        // frames * frameSize samples, frame after frame
    float hz = 0.0f;                                // the pitch the cycles were read at (the median)
    int note = -1;
};

namespace detail
{
    // the level and phase of harmonics 1..H of a pitch, read over four cycles around `centre` through a Hann window:
    // x ~ sum Re (A_h e^(i h 2 pi f t)), t counted from the window's start. out[h] = A_h (out[0] is not used).
    inline void harmonics (const float* x, int n, double centre, double hz, double rate, int H, std::vector<std::complex<double>>& out)
    {
        out.assign ((size_t) H + 1, {});
        const double period = rate / hz;
        const int M = std::max (8, (int) std::lround (4.0 * period));
        const int start = juce::jlimit (0, std::max (0, n - M), (int) std::lround (centre - 0.5 * M));
        const int len = std::min (M, n - start);
        if (len < 8) return;
        std::vector<double> w ((size_t) len);
        double wsum = 0.0;
        for (int i = 0; i < len; ++i) { w[(size_t) i] = (0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / len)) * x[start + i];  wsum += 0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / len); }
        if (wsum <= 0.0) return;
        const double omega = 6.283185307179586 * hz / rate;
        for (int h = 1; h <= H; ++h)
        {
            const std::complex<double> step (std::cos (-h * omega), std::sin (-h * omega));
            std::complex<double> z (1.0, 0.0), acc (0.0, 0.0);
            for (int i = 0; i < len; ++i)
            {
                acc += w[(size_t) i] * z;
                z *= step;
                if ((i & 255) == 255) z /= std::abs (z);            // keep the turning phasor on the unit circle
            }
            out[(size_t) h] = 2.0 * acc / wsum;                 // phases from the window's start: makeTable turns each frame by its own first harmonic
        }
    }
}

// A wavetable from a recording (left and right, n samples at rate): see the top of this file. Any thread but the audio
// thread. With `cancel` set it stops and says "Cancelled.".
inline MadeTable makeTable (const float* left, const float* right, int n, double rate, const juce::String& name,
                            const std::atomic<bool>* cancel = nullptr)
{
    MadeTable t;
    t.name = name.isNotEmpty() ? name : juce::String ("From audio");
    const auto a = analyse (left, right, n, rate);
    if (! a.ok()) { t.message = a.message;  return t; }
    if (! a.pitched())
    {
        t.message = "No steady pitch in the chosen part, so no wavetable: choose one clear note.";
        return t;
    }
    if (right == nullptr) right = left;
    std::vector<float> mid ((size_t) n);
    for (int i = 0; i < n; ++i) mid[(size_t) i] = 0.5f * (left[i] + right[i]);
    const double hz0 = 440.0 * std::exp2 ((a.f[fNote] - 69.0) / 12.0), period0 = rate / hz0;
    t.hz = (float) hz0;
    t.note = a.note();

    // where it sounds: from the start to the last moment no more than 30 dB under the loudest (10 ms steps)
    const int hop = std::max (1, (int) std::lround (rate * 0.01));
    std::vector<float> loud;
    for (int s = 0; s < n; s += hop)
    {
        double e = 0.0;  int c = 0;
        for (int i = s; i < std::min (n, s + hop); ++i) { e += (double) mid[(size_t) i] * mid[(size_t) i];  ++c; }
        loud.push_back (detail::db (c > 0 ? e / c : 0.0));
    }
    const float top = *std::max_element (loud.begin(), loud.end());
    int first = 0, last = (int) loud.size() - 1;
    while (first < last && loud[(size_t) first] < top - 30.0f) ++first;
    while (last > first && loud[(size_t) last] < top - 30.0f) --last;
    double from = first * (double) hop, to = std::min ((double) n, (last + 1) * (double) hop);
    if (to - from < 4.0 * period0)                                // shorter than four cycles where it is loud: widen it, if the part allows
    {
        const double c = 0.5 * (from + to);
        from = std::max (0.0, c - 2.0 * period0);
        to = std::min ((double) n, from + 4.0 * period0);
    }
    if (to - from < 4.0 * period0 - 1.0)
    {
        t.message = "The chosen part is too short for a wavetable at this pitch: choose at least " + juce::String (4.0 / hz0 + 0.01, 2) + " s.";
        return t;
    }
    const double lo = from + 2.0 * period0, hi = std::max (lo, to - 2.0 * period0);
    t.frames = juce::jlimit (1, maxTableFrames, (int) std::floor ((hi - lo) / period0) + 1);

    const int H = std::max (1, std::min ({ maxTableHarmonics, wt::frameSize / 2 - 1, (int) std::floor (0.45 * rate / hz0) }));
    t.data.assign ((size_t) t.frames * (size_t) wt::frameSize, 0.0f);
    std::vector<std::complex<double>> A, buf ((size_t) wt::frameSize);
    std::vector<std::complex<double>> pitchBuf;
    for (int k = 0; k < t.frames; ++k)
    {
        if (cancel != nullptr && cancel->load (std::memory_order_relaxed)) { t.message = "Cancelled.";  t.frames = 0;  t.data.clear();  return t; }
        const double centre = t.frames > 1 ? lo + (hi - lo) * k / (t.frames - 1) : 0.5 * (lo + hi);
        // the pitch here: measured again over about six cycles, kept when it is clear and within a semitone of the median
        double hz = hz0;
        {
            const int w = std::max (64, (int) std::lround (6.0 * period0));
            const int s = juce::jlimit (0, std::max (0, n - w), (int) std::lround (centre - 0.5 * w));
            if (s + w <= n)
            {
                float clarity = 0.0f;
                const double here = detail::pitchOf (mid.data() + s, w, rate, clarity, pitchBuf);
                if (here > 0.0 && clarity >= 0.8f && std::abs (12.0 * std::log2 (here / hz0)) < 1.0) hz = here;
            }
        }
        const int Hk = std::max (1, std::min (H, (int) std::floor (0.45 * rate / hz)));
        detail::harmonics (mid.data(), n, centre, hz, rate, Hk, A);
        // turned so the first harmonic starts like a sine
        const double delta = -1.5707963267948966 - std::arg (A[1]);
        std::fill (buf.begin(), buf.end(), std::complex<double> (0.0, 0.0));
        for (int h = 1; h <= Hk; ++h)
        {
            const auto v = 0.5 * A[(size_t) h] * std::complex<double> (std::cos (h * delta), std::sin (h * delta));
            buf[(size_t) h] = v;
            buf[(size_t) (wt::frameSize - h)] = std::conj (v);
        }
        wt::fft (buf.data(), wt::frameSize, true);                  // not normalised: the sum of the harmonics as they are
        float* out = t.data.data() + (size_t) k * (size_t) wt::frameSize;
        for (int i = 0; i < wt::frameSize; ++i) out[i] = (float) buf[(size_t) i].real();
    }
    float peak = 0.0f;
    for (float x : t.data) peak = std::max (peak, std::abs (x));
    if (! (peak > 1.0e-6f) || ! std::isfinite (peak))
    {
        t.message = "Nothing to hear in the chosen part.";
        t.frames = 0;  t.data.clear();
        return t;
    }
    for (auto& x : t.data) x *= 0.95f / peak;
    t.ok = true;
    t.message = "A wavetable of " + juce::String (t.frames) + (t.frames == 1 ? " frame" : " frames") + " at " + noteName (t.note) + ".";
    return t;
}

inline MadeTable makeTable (const Clip& c, const std::atomic<bool>* cancel = nullptr)
{
    if (! c.ok()) { MadeTable t;  t.message = c.error;  return t; }
    return makeTable (c.left.data(), c.right.data(), c.size(), c.rate, c.name, cancel);
}

} // namespace skweepy::star::match

#include "StarFullTable.h"                          // Detail: Full, a whole sound around the table (it uses what is above)

namespace skweepy::star::match
{

// ---- the preview ----------------------------------------------------------------------------------------------------------------
struct PreviewAudio
{
    juce::AudioBuffer<float> audio;                 // two channels
    double rate = 0.0;                              // its sample rate (the host's when it was made)
    float peak = 0.0f;                              // its largest sample (linear): the player keeps it under previewCeilingDb
    bool levelled = false;                          // matched to a loudness by levelPreview (else: the file's own level)
    float targetLufs = -14.0f;                      // levelled: the loudness it was matched to
    float fileLufs = loud::silentLufs;              // levelled: the part's own loudness as read
    float matchDb = 0.0f;                           // levelled: the gain levelling gave it (target - own loudness, less any cut for its peaks)
    float limitedDb = 0.0f;                         // levelled: how far the limiter pulled its loudest peak down (0 or less)
};

inline constexpr float previewCeilingDb = -1.0f;   // the preview's peaks never go past this (dBFS)
inline constexpr float previewMaxLimitDb = 6.0f;   // the most the limiter may take off them; a part that needs more is turned down

// The integrated loudness of a buffer (LUFS, both channels as BS.1770 sums them). A part under 400 ms, which the gated
// reading cannot measure, is read as the K-weighted power of the whole part.
inline float loudnessOf (const juce::AudioBuffer<float>& b, double rate)
{
    const int n = b.getNumSamples(), c = std::min (2, b.getNumChannels());
    if (n == 0 || c == 0 || rate <= 0.0) return loud::silentLufs;
    const float* ch[2] = { b.getReadPointer (0), b.getReadPointer (c > 1 ? 1 : 0) };
    auto meter = std::make_unique<loud::LoudnessMeter>();
    meter->prepare (rate, c);
    meter->process (ch, c, n);
    if (meter->getIntegrated() > -70.0f) return meter->getIntegrated();
    double e = 0.0;
    for (int j = 0; j < c; ++j)
    {
        loud::KWeighting k;
        k.prepare (rate);
        for (int i = 0; i < n; ++i) { const double y = k.run ((double) ch[j][i]);  e += y * y; }
    }
    return (float) loud::toLufs (e / (double) n);
}

// the true peak of a buffer (linear: the largest of the samples and the points between them)
inline float truePeakOf (const juce::AudioBuffer<float>& b)
{
    float m = 0.0f;
    for (int j = 0; j < std::min (2, b.getNumChannels()); ++j)
    {
        loud::TruePeak tp;
        const float* x = b.getReadPointer (j);
        for (int i = 0; i < b.getNumSamples(); ++i) m = std::max (m, tp.push (x[i]));
        for (int i = 0; i < loud::TruePeak::taps; ++i) m = std::max (m, tp.push (0.0f));
    }
    return m;
}

// Matches a preview to `targetLufs` (see the top of this file). Not on the audio thread. Silence is left as it is.
inline void levelPreview (PreviewAudio& p, float targetLufs)
{
    const int n = p.audio.getNumSamples();
    p.peak = n > 0 ? p.audio.getMagnitude (0, n) : 0.0f;
    if (n == 0 || p.rate <= 0.0) return;
    p.levelled = true;
    p.targetLufs = targetLufs;
    p.fileLufs = loudnessOf (p.audio, p.rate);
    p.matchDb = 0.0f;  p.limitedDb = 0.0f;
    if (! (p.fileLufs > -70.0f)) return;                          // nothing to hear: not brought up
    float gainDb = juce::jlimit (-60.0f, 60.0f, targetLufs - p.fileLufs);
    const float peakDb = loud::gainToDb (truePeakOf (p.audio));
    const float over = peakDb + gainDb - previewCeilingDb;        // how far its peaks would pass the ceiling
    if (over > previewMaxLimitDb) gainDb -= over - previewMaxLimitDb;
    p.audio.applyGain (loud::dbToGain (gainDb));
    const float ceiling = 0.999f * loud::dbToGain (previewCeilingDb);    // a hair under, so rounding never lands on it
    if (peakDb + gainDb > previewCeilingDb)                       // the limiter, run over the whole part with its delay taken out
    {
        const float before = p.audio.getMagnitude (0, n);
        loud::PeakLimiter lim;
        lim.prepare (p.rate, 2);
        const int lat = lim.latency(), total = n + lat;
        juce::AudioBuffer<float> work (2, total);
        work.clear();
        for (int c = 0; c < 2; ++c) work.copyFrom (c, 0, p.audio, std::min (c, p.audio.getNumChannels() - 1), 0, n);
        for (int at = 0; at < total; at += 512)
        {
            float* ch[2] = { work.getWritePointer (0, at), work.getWritePointer (1, at) };
            lim.process (ch, 2, std::min (512, total - at), ceiling);
        }
        for (int c = 0; c < p.audio.getNumChannels(); ++c) p.audio.copyFrom (c, 0, work, std::min (c, 1), lat, n);
        p.limitedDb = loud::gainToDb (p.audio.getMagnitude (0, n) / std::max (1.0e-9f, before));
    }
    if (const float m = p.audio.getMagnitude (0, n); m > ceiling)  // and a plain cap, so no sample passes it
    {
        p.audio.applyGain (ceiling / m);
        gainDb += loud::gainToDb (ceiling / m);
    }
    p.matchDb = gainDb;
    p.peak = p.audio.getMagnitude (0, n);
}

// The clip at `hostRate` (as it is when hostRate is 0 or the same), with 5 ms fades at either end. Not on the audio thread.
inline std::unique_ptr<PreviewAudio> previewOf (const Clip& c, double hostRate)
{
    auto p = std::make_unique<PreviewAudio>();
    if (! c.ok() || c.size() == 0 || c.rate <= 0.0) return p;
    const double target = hostRate > 0.0 ? hostRate : c.rate;
    const double ratio = c.rate / target;                           // input samples per output sample
    const int outN = std::max (1, (int) std::floor ((double) c.size() / ratio));
    p->audio.setSize (2, outN);
    p->rate = target;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto& in = ch == 0 ? c.left : c.right;
        float* out = p->audio.getWritePointer (ch);
        if (std::abs (ratio - 1.0) < 1.0e-12) { std::copy (in.begin(), in.begin() + std::min ((int) in.size(), outN), out);  continue; }
        juce::WindowedSincInterpolator interp;
        std::vector<float> padded (in.begin(), in.end());
        padded.resize (in.size() + 256, 0.0f);                      // what the interpolator reads past the end
        interp.process (ratio, padded.data(), out, outN, (int) padded.size(), 0);
    }
    const int fade = std::min (outN / 2, (int) std::lround (target * 0.005));
    for (int i = 0; i < fade; ++i)
    {
        const float g = (float) i / (float) fade;
        for (int ch = 0; ch < 2; ++ch) { p->audio.getWritePointer (ch)[i] *= g;  p->audio.getWritePointer (ch)[outN - 1 - i] *= g; }
    }
    p->peak = p->audio.getMagnitude (0, outN);
    return p;
}

// ---- the worker -----------------------------------------------------------------------------------------------------------------
// One background thread for one kind of job. start() hands it a job and returns at once (a job already running is cancelled
// and the new one follows). take() hands the message thread the finished result, once. Only the destructor waits for it.
class ToolWorker final : private juce::Thread
{
public:
    enum Kind { wavetable = 0, preview };
    struct Job
    {
        Kind kind = wavetable;
        juce::File file;
        double start = 0.0, end = maxSeconds;
        int part = partWhole;                       // the whole part, its tone or its hits
        int osc = 0;                                // a wavetable: the oscillator it is for
        int detail = detailFull;                    // a wavetable: Full (a whole sound around it) or Clean (the table alone)
        double hostRate = 0.0;                      // a preview: the rate to play it at
        float targetLufs = -14.0f;                  // a preview: the loudness it is matched to (levelPreview)
        bool level = true;                          // a preview: match its loudness (false: the file's own level)
    };
    struct Result
    {
        Kind kind = wavetable;
        bool ok = false;
        juce::String message;
        int osc = 0, part = partWhole;
        Range range;
        juce::String fileName;
        MadeTable table;                            // a wavetable job
        int detail = detailFull;                    // ... made Full or Clean
        Layer layer;                                // ... Full: what goes around the table (layer.ok)
        std::unique_ptr<PreviewAudio> preview;      // a preview job
    };

    ToolWorker() : juce::Thread ("Magpipes from audio tools") {}
    ~ToolWorker() override
    {
        signalThreadShouldExit();
        stopFlag.store (true);
        notify();
        stopThread (10000);
    }

    void start (const Job& job)
    {
        {
            const juce::ScopedLock sl (lock);
            pending = job;
            hasPending = true;
            stopFlag.store (true);
            busy.store (true);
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
    // the finished result, once: true and `out` filled when there is one the caller has not taken
    bool take (Result& out)
    {
        const juce::ScopedLock sl (lock);
        if (! ready) return false;
        out = std::move (result);
        result = Result();
        ready = false;
        return true;
    }

    // The job itself, on whatever thread calls it (the worker; the check tool may call it directly).
    static Result run (const Job& job, const std::atomic<bool>* cancel)
    {
        Result r;
        r.kind = job.kind;  r.osc = job.osc;  r.part = job.part;  r.detail = job.detail;
        const auto clip = readClip (job.file, job.start, job.end);
        r.range = clip.range;  r.fileName = clip.name;
        if (! clip.ok()) { r.message = clip.error;  return r; }
        const auto used = partOf (clip, job.part, cancel);
        if (cancel != nullptr && cancel->load()) { r.message = "Cancelled.";  return r; }
        if (job.kind == wavetable)
        {
            const auto name = clip.name + (job.part == partWhole ? juce::String() : " (" + juce::String (partName (job.part)) + ")");
            if (job.detail == detailClean) r.table = makeTable (used.left.data(), used.right.data(), used.size(), used.rate, name, cancel);
            else
            {
                auto full = makeFull (used.left.data(), used.right.data(), used.size(), used.rate, name, job.osc, cancel);
                r.table = std::move (full.table);
                r.layer = full.layer;
            }
            r.ok = r.table.ok;
            r.message = r.table.message;
        }
        else
        {
            r.preview = previewOf (used, job.hostRate);
            if (job.level) levelPreview (*r.preview, job.targetLufs);
            r.ok = r.preview->audio.getNumSamples() > 0;
            if (! r.ok) r.message = "The chosen part could not be read.";
        }
        return r;
    }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            Job job;
            bool have = false;
            {
                const juce::ScopedLock sl (lock);
                if (hasPending) { job = pending;  hasPending = false;  have = true;  stopFlag.store (false); }
                else busy.store (false);
            }
            if (! have) { wait (-1);  continue; }
            auto r = run (job, &stopFlag);
            const juce::ScopedLock sl (lock);
            if (hasPending) continue;                        // a newer job waits: this one is dropped
            result = std::move (r);
            ready = true;
            busy.store (false);
        }
    }

    juce::CriticalSection lock;
    Job pending;
    bool hasPending = false, ready = false;
    Result result;
    std::atomic<bool> stopFlag { false }, busy { false };

    JUCE_DECLARE_NON_COPYABLE (ToolWorker)
};

} // namespace skweepy::star::match
