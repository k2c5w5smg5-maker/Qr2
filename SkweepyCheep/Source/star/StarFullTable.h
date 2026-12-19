// Magpipes: MAKE WAVETABLE's Detail choice. Clean is the table alone (makeTable in StarFromAudioTools.h, as it always was).
// Full, the default, builds a whole sound around a table, so it holds up next to the recording instead of sounding thin.
//
// How Full works (makeFull)
// 1. The split. Every two cycles, four cycles of the recording are read through a Hann window at the pitch heard there, and
//    each harmonic's level and phase is taken. Those harmonics are drawn back over the same stretch, and the stretches are
//    blended (overlap-add). That is the tone. The recording minus the tone is the air: breath, noise, the attack's click, and
//    whatever moves too fast to be a harmonic.
// 2. The table: up to maxFullFrames frames. A one-shot envelope moves Position from the first frame to the last over the length
//    of the held note, falling along its curve. Frame k is read at the moment that envelope has gone k/(F-1) of the way, so
//    the table plays through the recording in its own time. The curve is fastest at the start, so the attack gets the most
//    frames. Each frame is one cycle at the pitch heard there, drawn from its harmonics (as makeTable does).
// 3. The amp envelope, fitted to the recording's loudness every 2.5 ms (over whole cycles, so a steady tone does not ripple):
//    the attack to its top, then the decay time, sustain and curve that come closest, and the release from its tail. The key
//    is taken to go up where the loudness starts to fall much faster than it did while held. When the air starts sooner than
//    the whole (a click, a breath), the attack is as fast as the air's.
// 4. The tone's level: when the tone's share of the loudness moves (an attack slower than the amp envelope's, or a fall the
//    amp envelope lacks), an envelope on the oscillator's level follows that share.
// 5. The air (when it is less than 28 dB under the tone): a noise source whose spectrum comes closest to the air's (seven
//    kinds of noise, their Colour and their Pitch, against the air in third-octave bands), and an envelope on its level that
//    follows the air's share of the loudness. A click at the start shows up as a short peak of that envelope.
// 6. Vibrato: when the pitch heard every two cycles wobbles clearly, an LFO moves the pitch at that rate and depth.
// 7. Width: a recording wider than wideFrom (side against mid) gets two unison voices, spread by its width, barely detuned.
// 8. The levels. The sound is played twice on a private engine, once without the air and once without the tone, and both are
//    split as in step 1. The oscillator's level and the air's amount are then set so the tone and the air each come out with
//    the recording's own energy. The same split measures the recording and the sound, so its small errors cancel.
//
// applyLayer() writes a Layer into a sound: on its own (Full: the whole sound), or onto a sound MAKE SOUNDS made, where it adds
// the table, the sweep, the air and the vibrato in the oscillator chosen and in what that sound leaves free.
//
// Included from StarFromAudioTools.h after makeTable (it uses MadeTable, detail::harmonics and StarMatch.h's measurements).
// Any thread but the audio thread: it allocates, and makeFull renders on an engine of its own.
#pragma once

namespace skweepy::star::match
{

enum Detail { detailFull = 0, detailClean, numDetails };
inline const char* detailName (int d)               { return d == detailClean ? "Clean" : "Full"; }
inline constexpr int maxFullFrames = 128;           // the most frames Full gives a table
inline constexpr float airFloorDb = -28.0f;         // air further under the tone than this is left out
inline constexpr float wideFrom = 0.15f;            // side against mid from which Full adds a second unison voice

// An envelope as the engine runs it with a straight attack (the attack shape cancels the curve): ms, and levels 0..1.
struct EnvShape
{
    float attack = 1.0f, decay = 300.0f, sustain = 1.0f, release = 200.0f, curve = 0.5f;
    static float bow4 (float x, float c)            { const float x2 = x * x;  return x * (1.0f - c) + c * x2 * x2; }   // as the engine's
    float at (float t) const                        // t ms after the note starts, while it is held
    {
        if (t < attack) return t / std::max (0.1f, attack);
        const float x = (t - attack) / std::max (0.1f, decay);
        return x >= 1.0f ? sustain : sustain + (1.0f - sustain) * bow4 (1.0f - x, curve);
    }
    float after (float from, float t) const         // t ms after the key goes up, from the level it had then
    {
        const float x = t / std::max (0.1f, release);
        return x >= 1.0f ? 0.0f : from * bow4 (1.0f - x, curve);
    }
};

// What Full adds besides the table, for applyLayer
struct Layer
{
    bool ok = false;
    bool full = false;                              // false: a Clean table (only the oscillator and its tuning)
    int osc = 0;
    int note = -1;                                  // the key at which it sounds at the recording's pitch
    float fine = 0.0f;                              // cents from that key to the recording's pitch
    float level = 0.8f;                             // the oscillator's level (with a tone envelope: that envelope's amount)
    bool sweep = false;                             // Position swept through the frames by a one-shot envelope
    float sweepMs = 0.0f, sweepCurve = 0.0f;
    EnvShape amp;
    bool toneEnv = false;                           // an envelope on the oscillator's level
    EnvShape tone;
    bool air = false;                               // a noise source for the air
    int noiseType = 0;
    float noiseColour = 0.5f, noisePitch = 0.0f;
    float airAmount = 0.0f;                         // the noise level at the top of its envelope
    EnvShape airEnv;
    float airDb = -100.0f;                          // the air against the tone in the recording, dB
    bool vibrato = false;
    float vibHz = 0.0f, vibSemis = 0.0f;            // its rate and how far it goes either way
    float width = 0.0f;                             // the recording's side against mid
    bool tooLoud = false;                           // the recording is louder than one oscillator plays at full level
};

namespace detail
{
    // ---- 1. the split -------------------------------------------------------------------------------------------------------------
    struct ToneSplit
    {
        std::vector<float> tone, air;               // n samples each: the harmonic part and the rest (0 outside from..to)
        std::vector<float> semis;                   // the pitch at each point, semitones from hz0
        double pointRate = 0.0;                     // points per second
    };

    inline ToneSplit splitTone (const float* x, int n, double rate, double hz0, int from, int to, const std::atomic<bool>* cancel = nullptr)
    {
        ToneSplit s;
        s.tone.assign ((size_t) std::max (0, n), 0.0f);
        s.air.assign ((size_t) std::max (0, n), 0.0f);
        from = juce::jlimit (0, std::max (0, n), from);
        to = juce::jlimit (from, std::max (0, n), to);
        if (to <= from || hz0 <= 0.0 || rate <= 0.0) return s;
        const double period = rate / hz0;
        const int M = std::max (16, (int) std::lround (4.0 * period)), hop = std::max (1, M / 2);
        s.pointRate = rate / hop;
        std::vector<double> w ((size_t) M), wx ((size_t) M), acc ((size_t) n, 0.0), wsum ((size_t) n, 0.0), y ((size_t) M);
        double wTotal = 0.0;
        for (int i = 0; i < M; ++i) { w[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / M);  wTotal += w[(size_t) i]; }
        const int pw = std::max (64, (int) std::lround (3.0 * period));
        std::vector<std::complex<double>> pbuf;
        double hz = hz0;
        for (int st = from - M + hop; st < to; st += hop)
        {
            if (cancel != nullptr && cancel->load (std::memory_order_relaxed)) return s;
            // the pitch here: over three cycles, kept when clear and within a semitone and a half of hz0 (else the last one)
            if (n >= pw)
            {
                const int ps = juce::jlimit (0, n - pw, st + M / 2 - pw / 2);
                float clarity = 0.0f;
                const double here = pitchOf (x + ps, pw, rate, clarity, pbuf);
                if (here > 0.0 && clarity >= 0.6f && std::abs (12.0 * std::log2 (here / hz0)) < 1.5) hz = here;
            }
            s.semis.push_back ((float) (12.0 * std::log2 (hz / hz0)));
            for (int i = 0; i < M; ++i) { const int at = st + i;  wx[(size_t) i] = at >= 0 && at < n ? w[(size_t) i] * x[at] : 0.0; }
            std::fill (y.begin(), y.end(), 0.0);
            const int H = std::max (1, std::min (maxTableHarmonics, (int) std::floor (0.45 * rate / hz)));
            for (int h = 1; h <= H; ++h)
            {
                const double th = 6.283185307179586 * h * hz / rate, k = 2.0 * std::cos (th);
                double s1 = 0.0, s2 = 0.0;                                   // Goertzel: the window's sum at this frequency
                for (int i = 0; i < M; ++i) { const double s0 = wx[(size_t) i] + k * s1 - s2;  s2 = s1;  s1 = s0; }
                const std::complex<double> e (std::cos (th), -std::sin (th));
                const auto X = (s1 - e * s2) * std::polar (1.0, -th * (M - 1));
                const auto A = 2.0 * X / wTotal;                               // x ~ Re (A e^(i th i)) over the window
                double c0 = std::abs (A) * std::cos (std::arg (A)), c1 = std::abs (A) * std::cos (std::arg (A) + th);
                for (int i = 0; i < M; ++i) { y[(size_t) i] += c0;  const double c2 = k * c1 - c0;  c0 = c1;  c1 = c2; }
            }
            for (int i = 0; i < M; ++i)
                if (const int at = st + i; at >= 0 && at < n) { acc[(size_t) at] += w[(size_t) i] * y[(size_t) i];  wsum[(size_t) at] += w[(size_t) i]; }
        }
        for (int i = from; i < to; ++i)
        {
            const float t = wsum[(size_t) i] > 1.0e-9 ? (float) (acc[(size_t) i] / wsum[(size_t) i]) : 0.0f;
            s.tone[(size_t) i] = t;
            s.air[(size_t) i] = x[i] - t;
        }
        return s;
    }

    inline double energy (const std::vector<float>& x, int from, int to)
    {
        double e = 0.0;
        for (int i = std::max (0, from); i < std::min ((int) x.size(), to); ++i) e += (double) x[(size_t) i] * x[(size_t) i];
        return e;
    }

    // a window of whole periods at least `least` samples long, so that a steady tone's RMS does not ripple
    inline int periodWindow (double period, double least)
    {
        return std::max (1, (int) std::lround (period * std::ceil (least / std::max (1.0, period))));
    }

    // the RMS every `hop` samples over `win` samples (2 hops when 0), from `from` for `count` points
    inline std::vector<float> rmsCurve (const float* x, int n, int from, int count, int hop, int win = 0)
    {
        std::vector<float> c ((size_t) std::max (0, count), 0.0f);
        if (win <= 0) win = 2 * hop;
        for (int k = 0; k < count; ++k)
        {
            const int centre = from + k * hop + hop / 2;
            double e = 0.0;  int m = 0;
            for (int i = std::max (0, centre - win / 2); i < std::min (n, centre - win / 2 + win); ++i) { e += (double) x[i] * x[i];  ++m; }
            c[(size_t) k] = m > 0 ? (float) std::sqrt (e / m) : 0.0f;
        }
        return c;
    }

    // ---- envelope fits ------------------------------------------------------------------------------------------------------------
    // y: a curve from the note's start, a point every dt ms (point k at (k + 0.5) dt), its top at 1 over the held part; the key
    // goes up at point heldTo. The attack runs to where it first reaches 95 % of its top; then the decay's sustain, time and curve
    // that come closest; then the release from what follows heldTo, when it falls (else `release`).
    inline EnvShape fitShape (const std::vector<float>& y, float dt, int heldTo, float release)
    {
        EnvShape e;
        e.release = release;
        const int n = (int) y.size();
        heldTo = juce::jlimit (1, std::max (1, n), heldTo);
        if (n < 2) return e;
        float top = 0.0f;
        for (int i = 0; i < heldTo; ++i) top = std::max (top, y[(size_t) i]);
        if (! (top > 0.0f)) return e;
        int pa = 0;
        while (pa < heldTo - 1 && y[(size_t) pa] < 0.95f * top) ++pa;
        e.attack = std::max (0.5f, (pa + 0.5f) * dt / 0.95f);
        const auto t = [dt] (int k) { return (k + 0.5f) * dt; };
        // the sustain: the median of the last third of the held part
        std::vector<float> tail;
        for (int i = pa + 2 * (heldTo - pa) / 3; i < heldTo; ++i) tail.push_back (y[(size_t) i] / top);
        float med = 1.0f;
        if (! tail.empty()) { std::nth_element (tail.begin(), tail.begin() + (long) tail.size() / 2, tail.end());  med = tail[tail.size() / 2]; }
        double best = 1.0e30;
        EnvShape trial = e;
        for (float sc : { 0.8f, 0.9f, 1.0f, 1.1f, 1.25f })
            for (int di = 0; di < 40; ++di)
                for (float c : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                {
                    trial.sustain = juce::jlimit (0.0f, 1.0f, med * sc);
                    trial.decay = 2.0f * std::pow (7500.0f, (float) di / 39.0f);
                    trial.curve = c;
                    double err = 0.0;
                    for (int k = pa; k < heldTo; ++k) { const double d = trial.at (t (k)) - y[(size_t) k] / top;  err += d * d; }
                    if (err < best) { best = err;  e.sustain = trial.sustain;  e.decay = trial.decay;  e.curve = trial.curve; }
                }
        // the release, from the tail after the key goes up (when there is one and it falls)
        if (n - heldTo >= 8)
        {
            const float from = e.at (heldTo * dt), last = y[(size_t) n - 1] / top;
            if (from > 0.0f && last < 0.5f * from)
            {
                double bestR = 1.0e30;
                for (int ri = 0; ri < 40; ++ri)
                {
                    trial = e;
                    trial.release = 2.0f * std::pow (7500.0f, (float) ri / 39.0f);
                    double err = 0.0;
                    for (int k = heldTo; k < n; ++k) { const double d = trial.after (from, t (k) - heldTo * dt) - y[(size_t) k] / top;  err += d * d; }
                    if (err < bestR) { bestR = err;  e.release = trial.release; }
                }
            }
        }
        return e;
    }

    // ---- 5. the colour of the air ---------------------------------------------------------------------------------------------------
    inline std::complex<double> onePole (double b, double a, std::complex<double> zi)   { return b / (1.0 - a * zi); }   // b / (1 - a z^-1)

    // The power (relative) of dsp::Noise type `type` at `colour`, f Hz, its generator running at fs: the same filters as its code
    inline double noiseShape (int type, float colour, double f, double fs)
    {
        const double om = 6.283185307179586 * std::min (f, 0.4999 * fs) / fs;
        const std::complex<double> zi (std::cos (om), -std::sin (om));
        std::complex<double> h (1.0, 0.0);
        switch (type)
        {
            case ntPink:   h = 0.3 * (onePole (0.0990460, 0.99765, zi) + onePole (0.2965164, 0.96300, zi) + onePole (1.0526913, 0.57000, zi) + 0.1848);  break;
            case ntBrown:  h = 3.5 * onePole (0.02 / 1.02, 1.0 / 1.02, zi);  break;
            case ntViolet: h = 0.7 * (1.0 - zi);  break;
            case ntHiss:   h = 1.2 * (1.0 - onePole (0.35, 0.65, zi));  break;
            case ntRumble: { const auto p = onePole (0.004, 0.996, zi);  h = 60.0 * p * p;  break; }
            case ntWind:                                                       // a band-pass (k = 0.25) at 300 Hz x 12^colour
            {
                const double fc = juce::jlimit (60.0, 0.3 * fs, 300.0 * std::pow (12.0, (double) colour));
                const double u = std::tan (3.141592653589793 * std::min (f, 0.4999 * fs) / fs) / std::tan (3.141592653589793 * fc / fs);
                return 0.81 * u * u / ((1.0 - u * u) * (1.0 - u * u) + 0.0625 * u * u);
            }
            default:       break;                                              // white
        }
        const double c = 0.02 + 0.98 * (double) colour * colour;               // Colour: a one-pole low-pass
        h *= onePole (c, 1.0 - c, zi);
        return std::norm (h);
    }
    // ... with its Pitch p <= 0: the generator steps 2^(p/12) times a sample and is read between its steps (straight lines)
    inline double noiseAt (int type, float colour, float pitch, double f, double os)
    {
        if (pitch > -1.0e-4f) return noiseShape (type, colour, f, os);
        const double s = std::exp2 (pitch / 12.0), g = s * os;
        double phi = std::fmod (f, g);
        if (phi > 0.5 * g) phi = g - phi;
        const double x = 3.141592653589793 * f / g, sinc = x < 1.0e-9 ? 1.0 : std::sin (x) / x;
        return noiseShape (type, colour, phi / s, os) * sinc * sinc * sinc * sinc;
    }

    struct NoiseFit { int type = ntWhite;  float colour = 0.5f, pitch = 0.0f;  double error = 0.0; };

    // the noise (type, Colour, Pitch) nearest in shape to `power` (one value per band of `bandHz`: low, middle, high)
    inline NoiseFit fitNoise (const std::vector<std::array<double, 3>>& bandHz, const std::vector<double>& power, double os)
    {
        NoiseFit fit;
        std::vector<double> r, wgt;
        std::vector<size_t> use;
        double top = -300.0;
        for (size_t b = 0; b < power.size(); ++b) if (power[b] > 0.0) top = std::max (top, 10.0 * std::log10 (power[b]));
        for (size_t b = 0; b < power.size(); ++b)
            if (power[b] > 0.0)
            {
                const double db = 10.0 * std::log10 (power[b]);
                use.push_back (b);  r.push_back (db);  wgt.push_back (db >= top - 40.0 ? 1.0 : 0.2);
            }
        if (use.size() < 3) return fit;
        double best = 1.0e30;
        std::vector<double> c (use.size());
        for (float pitch = 0.0f; pitch >= -36.0f; pitch -= 3.0f)
            for (int type : { (int) ntWhite, (int) ntPink, (int) ntBrown, (int) ntViolet, (int) ntWind, (int) ntHiss, (int) ntRumble })
                for (int ci = 0; ci <= 40; ++ci)
                {
                    const float colour = (float) ci / 40.0f;
                    double sw = 0.0, sd = 0.0;
                    for (size_t j = 0; j < use.size(); ++j)
                    {
                        const auto& hz = bandHz[use[j]];
                        const double p = (noiseAt (type, colour, pitch, hz[0], os) + noiseAt (type, colour, pitch, hz[1], os) + noiseAt (type, colour, pitch, hz[2], os)) / 3.0;
                        c[j] = 10.0 * std::log10 (std::max (p, 1.0e-30));
                        sw += wgt[j];  sd += wgt[j] * (r[j] - c[j]);
                    }
                    const double g = sd / sw;
                    double err = 0.0;
                    for (size_t j = 0; j < use.size(); ++j) { const double d = r[j] - c[j] - g;  err += wgt[j] * d * d; }
                    if (err < best) { best = err;  fit.type = type;  fit.colour = colour;  fit.pitch = pitch; }
                }
        fit.error = best;
        return fit;
    }

    // the power of x[from..to) in third-octave bands from 100 Hz up to 0.45 of the rate (Welch, Hann windows of about 85 ms)
    inline void bandPower (const float* x, int from, int to, double rate, std::vector<std::array<double, 3>>& bandHz, std::vector<double>& power)
    {
        bandHz.clear();  power.clear();
        const int N = rate >= 32000.0 ? 4096 : 2048, len = to - from;
        if (len < N / 2) return;
        std::vector<double> avg ((size_t) N / 2 + 1, 0.0), w ((size_t) N);
        for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / N);
        std::vector<std::complex<double>> buf ((size_t) N);
        int count = 0;
        for (int s = from; s + N / 2 <= to; s += N / 2)
        {
            for (int i = 0; i < N; ++i) buf[(size_t) i] = s + i < to ? w[(size_t) i] * x[s + i] : 0.0;
            wt::fft (buf.data(), N, false);
            for (int k = 0; k <= N / 2; ++k) avg[(size_t) k] += std::norm (buf[(size_t) k]);
            ++count;
        }
        const double binHz = rate / N;
        for (int k = -10; ; ++k)
        {
            const double fc = 1000.0 * std::exp2 (k / 3.0), lo = fc * std::exp2 (-1.0 / 6.0), hi = fc * std::exp2 (1.0 / 6.0);
            if (hi >= 0.45 * rate) break;
            double sum = 0.0;  int m = 0;
            for (int b = (int) std::ceil (lo / binHz); b < hi / binHz && b <= N / 2; ++b) { sum += avg[(size_t) b];  ++m; }
            if (m == 0) { const int b = juce::jlimit (0, N / 2, (int) std::lround (fc / binHz));  sum = avg[(size_t) b];  m = 1; }
            bandHz.push_back ({ lo, fc, hi });
            power.push_back (sum / m / std::max (1, count));
        }
    }

    // one frame: a cycle at the pitch heard around `centre`, drawn at frameSize from its harmonics and turned like makeTable's
    inline void drawFrame (const float* mid, int n, double rate, double centre, double hz0, float* out,
                           std::vector<std::complex<double>>& A, std::vector<std::complex<double>>& buf, std::vector<std::complex<double>>& pitchBuf)
    {
        const double period0 = rate / hz0;
        double hz = hz0;
        const int w = std::max (64, (int) std::lround (6.0 * period0));
        const int s = juce::jlimit (0, std::max (0, n - w), (int) std::lround (centre - 0.5 * w));
        if (s + w <= n)
        {
            float clarity = 0.0f;
            const double here = pitchOf (mid + s, w, rate, clarity, pitchBuf);
            if (here > 0.0 && clarity >= 0.8f && std::abs (12.0 * std::log2 (here / hz0)) < 1.0) hz = here;
        }
        const int H = std::max (1, std::min ({ maxTableHarmonics, wt::frameSize / 2 - 1, (int) std::floor (0.45 * rate / hz) }));
        harmonics (mid, n, centre, hz, rate, H, A);
        const double delta = -1.5707963267948966 - std::arg (A[1]);
        buf.assign ((size_t) wt::frameSize, std::complex<double> (0.0, 0.0));
        for (int h = 1; h <= H; ++h)
        {
            const auto v = 0.5 * A[(size_t) h] * std::complex<double> (std::cos (h * delta), std::sin (h * delta));
            buf[(size_t) h] = v;
            buf[(size_t) (wt::frameSize - h)] = std::conj (v);
        }
        wt::fft (buf.data(), wt::frameSize, true);
        for (int i = 0; i < wt::frameSize; ++i) out[i] = (float) buf[(size_t) i].real();
    }

    // where a one-shot envelope falling from 1 to 0 along `curve` (its value v = bow4 (1 - x)) has gone a share u of the way: x
    inline double sweepPlace (double u, float curve)
    {
        double lo = 0.0, hi = 1.0;
        for (int i = 0; i < 40; ++i)
        {
            const double x = 0.5 * (lo + hi);
            if (1.0 - EnvShape::bow4 ((float) (1.0 - x), curve) < u) lo = x; else hi = x;
        }
        return 0.5 * (lo + hi);
    }

    inline void resetGroup (mutate::Sound& s, const juce::String& prefix)
    {
        const auto& d = paramDefs();
        for (size_t i = 0; i < d.size(); ++i) if (d[i].id.startsWith (prefix)) s.v[i] = d[i].def;
    }
    inline void setEnvMod (mutate::Sound& s, int m, const EnvShape& e, int trig)
    {
        resetGroup (s, "mod" + juce::String (m + 1) + "_");
        s.set (pid::mod (m, "type"), (float) mtEnv);
        s.set (pid::mod (m, "attack"), e.attack);
        s.set (pid::mod (m, "hold"), 0.0f);
        s.set (pid::mod (m, "decay"), e.decay);
        s.set (pid::mod (m, "sustain"), e.sustain);
        s.set (pid::mod (m, "release"), e.release);
        s.set (pid::mod (m, "curve"), e.curve);
        s.set (pid::mod (m, "ashape"), -e.curve);                          // a straight attack
        s.set (pid::mod (m, "vel"), 0.0f);
        s.set (pid::mod (m, "trig"), (float) trig);
    }
}

// What applyLayer put where (-1: not placed), and what to say about it
struct Placed
{
    int sweepMod = -1, toneMod = -1, airMod = -1, vibMod = -1, noise = -1;
    juce::StringArray said;
};

// Writes a layer into `s`.
// whole: Full's own sound. Every other oscillator and both noises go off, the filter goes off, and the amp envelope and the
//        unison come from the layer. Call it on a plain sound (mutate::Sound()), so every modulator and matrix row is free.
// else:  onto a sound MAKE SOUNDS made: the oscillator gets the table (in Standard mode, tuned so it sounds at the recording's
//        pitch when that sound's key is played: keyOffset semitones above the key) at `level`, and the sweep, the air and the
//        vibrato go into modulators, matrix rows and a noise that the sound leaves free. Its envelope, filter and effects stay.
// busyMods: bit m set when Mod m+1 is used outside the parameters (by the MAP), so it is not taken.
inline Placed applyLayer (mutate::Sound& s, const Layer& L, bool whole, juce::uint32 busyMods = 0, int keyOffset = 0, float level = -1.0f)
{
    Placed P;
    if (! L.ok) return P;
    const int o = juce::jlimit (0, numWt - 1, L.osc);
    const juce::String oscName = "Osc " + juce::String (o + 1);
    std::vector<int> takenSlots;
    juce::uint32 takenMods = busyMods;
    const auto modFree = [&s] (int m)
    {
        const int src = sMod1 + m;
        for (int k = 0; k < numSlots; ++k)
            if ((s.whole (pid::slot (k, "src")) == src && s.whole (pid::slot (k, "dst")) != dNone) || s.whole (pid::slot (k, "via")) == src) return false;
        for (int k = 0; k < 2; ++k) if (s.whole (pid::modAudio (k)) == src) return false;
        return true;
    };
    const auto takeMod = [&] () -> int
    {
        for (int m = 0; m < numMod; ++m)
            if ((takenMods & (1u << m)) == 0 && modFree (m)) { takenMods |= 1u << m;  return m; }
        return -1;
    };
    const auto route = [&] (int src, int dst, float amount) -> bool
    {
        for (int k = 0; k < numSlots; ++k)
        {
            if (std::find (takenSlots.begin(), takenSlots.end(), k) != takenSlots.end()) continue;
            if (s.whole (pid::slot (k, "src")) != sNone && s.whole (pid::slot (k, "dst")) != dNone) continue;
            takenSlots.push_back (k);
            s.set (pid::slot (k, "src"), (float) src);
            s.set (pid::slot (k, "dst"), (float) dst);
            s.set (pid::slot (k, "amt"), juce::jlimit (-1.0f, 1.0f, amount));
            s.set (pid::slot (k, "via"), (float) sNone);
            return true;
        }
        return false;
    };
    const auto O = [o] (const char* what) { return pid::osc (o, what); };

    if (whole)
    {
        for (int k = 0; k < numWt; ++k) s.set (pid::osc (k, "on"), 0.0f);
        for (int k = 0; k < numNoise; ++k) s.set (pid::noise (k, "on"), 0.0f);
        s.set (pid::fil ("on"), 0.0f);
        s.set (pid::amp ("delay"), 0.0f);
        s.set (pid::amp ("attack"), L.amp.attack);
        s.set (pid::amp ("hold"), 0.0f);
        s.set (pid::amp ("decay"), L.amp.decay);
        s.set (pid::amp ("sustain"), L.amp.sustain);
        s.set (pid::amp ("release"), L.amp.release);
        s.set (pid::amp ("curve"), L.amp.curve);
        s.set (pid::amp ("ashape"), -L.amp.curve);
        s.set (pid::amp ("peak"), 1.0f);
        s.set (pid::amp ("hold2"), 0.0f);
        if (L.width > wideFrom)
        {
            s.set ("unison", 2.0f);
            s.set ("unidetune", 0.04f);
            s.set ("unispread", juce::jlimit (0.2f, 1.0f, L.width * 1.5f));
        }
    }

    // the oscillator: the table, in Standard mode, tuned to the recording
    s.set (O ("on"), 1.0f);
    s.set (O ("table"), (float) Tables::userIndex());
    if (L.full || whole)
    {
        for (const char* w : { "mode", "a", "b", "rev", "inv", "strong" }) s.set (O (w), 0.0f);
        s.set (O ("interp"), 1.0f);
        s.set (O ("key"), 1.0f);
    }
    {
        const int octave = keyOffset / 12;
        s.set (O ("oct"), (float) juce::jlimit (-4, 4, octave));
        s.set (O ("semi"), (float) juce::jlimit (-12, 12, keyOffset - 12 * octave));
        s.set (O ("fine"), L.fine);
    }
    const float oscLevel = level >= 0.0f ? level : L.level;
    const float airAmount = level >= 0.0f && L.level > 1.0e-6f ? std::min (1.0f, L.airAmount * level / L.level) : L.airAmount;
    juce::String table = oscName + " plays it";

    // Position through the recording
    if (L.full)
    {
        // whatever already moves this oscillator's Position would pull it off the recording's time
        for (int k = 0; k < numSlots; ++k)
            if (s.whole (pid::slot (k, "dst")) == oscDest (o, odPos)) s.set (pid::slot (k, "dst"), (float) dNone);
        bool swept = false;
        if (L.sweep)
            if (const int m = takeMod(); m >= 0)
            {
                if (route (sMod1 + m, oscDest (o, odPos), -1.0f))
                {
                    EnvShape e;
                    e.attack = 0.0f;  e.decay = L.sweepMs;  e.sustain = 0.0f;  e.release = 50.0f;  e.curve = L.sweepCurve;
                    detail::setEnvMod (s, m, e, mtrOneShot);
                    s.set (O ("pos"), 1.0f);
                    P.sweepMod = m;
                    swept = true;
                    table << ", swept by Mod " << (m + 1);
                }
                else takenMods &= ~(1u << m);
            }
        if (! swept) s.set (O ("pos"), L.sweep ? 0.3f : 0.0f);
    }
    // its level, or an envelope on it that follows the tone's share of the loudness
    s.set (O ("level"), juce::jlimit (0.0f, 1.0f, oscLevel));
    if (whole && L.toneEnv)
        if (const int m = takeMod(); m >= 0)
        {
            if (route (sMod1 + m, oscDest (o, odLevel), oscLevel))
            {
                detail::setEnvMod (s, m, L.tone, mtrGate);
                s.set (O ("level"), 0.0f);
                P.toneMod = m;
                table << ", level by Mod " << (m + 1);
            }
            else takenMods &= ~(1u << m);
        }
    P.said.add (table + ".");

    // the air: a noise, and an envelope on its level
    if (L.full && L.air)
    {
        int k = -1;
        for (int j = 0; j < numNoise && k < 0; ++j) if (whole || ! s.on (pid::noise (j, "on"))) k = j;
        if (k >= 0)
        {
            detail::resetGroup (s, "n" + juce::String (k + 1) + "_");
            s.set (pid::noise (k, "on"), 1.0f);
            s.set (pid::noise (k, "type"), (float) L.noiseType);
            s.set (pid::noise (k, "color"), L.noiseColour);
            s.set (pid::noise (k, "pitch"), L.noisePitch);
            s.set (pid::noise (k, "level"), juce::jlimit (0.0f, 1.0f, airAmount * L.airEnv.sustain));
            P.noise = k;
            juce::String air = "Air: Noise " + juce::String (k + 1) + " (" + juce::String (noiseNames()[(size_t) L.noiseType]) + ")";
            if (const int m = takeMod(); m >= 0)
            {
                if (route (sMod1 + m, k == 0 ? dNoise1Level : dNoise2Level, airAmount))
                {
                    detail::setEnvMod (s, m, L.airEnv, mtrGate);
                    s.set (pid::noise (k, "level"), 0.0f);
                    P.airMod = m;
                    air << ", by Mod " << (m + 1);
                }
                else takenMods &= ~(1u << m);
            }
            P.said.add (air + ".");
        }
        else P.said.add ("Both noises are in use, so no air.");
    }

    // vibrato: an LFO on the pitch
    if (L.full && L.vibrato)
        if (const int m = takeMod(); m >= 0)
        {
            if (route (sMod1 + m, dPitch, L.vibSemis / destScale (dPitch)))
            {
                detail::resetGroup (s, "mod" + juce::String (m + 1) + "_");
                s.set (pid::mod (m, "type"), (float) mtLfo);
                s.set (pid::mod (m, "shape"), 0.0f);                          // sine
                s.set (pid::mod (m, "sync"), 0.0f);                           // free, in Hz
                s.set (pid::mod (m, "rate"), L.vibHz);
                s.set (pid::mod (m, "bipolar"), 1.0f);
                s.set (pid::mod (m, "retrig"), 1.0f);
                P.vibMod = m;
                P.said.add ("Mod " + juce::String (m + 1) + ": vibrato " + juce::String (L.vibHz, 1) + " Hz.");
            }
            else takenMods &= ~(1u << m);
        }
    if (whole)
    {
        P.said.add ("Amp envelope set.");
        if (L.width > wideFrom) P.said.add ("Unison 2.");
    }
    return P;
}

// ---- making it ----------------------------------------------------------------------------------------------------------------------
struct FullMade
{
    MadeTable table;
    Layer layer;
};

// The sound played with the table in its oscillator, on `engine` (the caller's own). See match::render.
inline bool renderWithTable (Engine& engine, const mutate::Sound& s, const wt::Table* table, int osc, int note, double hold, double length,
                             double rate, std::vector<float>& left, std::vector<float>& right, const std::atomic<bool>* cancel = nullptr)
{
    for (int k = 0; k < numWt; ++k) engine.setUserTable (k, k == osc ? table : nullptr);
    const bool ok = render (engine, s, note, hold, length, rate, left, right, cancel);
    for (int k = 0; k < numWt; ++k) engine.setUserTable (k, nullptr);
    return ok;
}

// A table and a whole sound around it from a recording (left and right, n samples at rate), for oscillator `osc`. See the top
// of this file. With `cancel` set it stops and says "Cancelled.".
inline FullMade makeFull (const float* left, const float* right, int n, double rate, const juce::String& name, int osc,
                          const std::atomic<bool>* cancel = nullptr)
{
    FullMade made;
    auto& t = made.table;
    auto& L = made.layer;
    t.name = name.isNotEmpty() ? name : juce::String ("From audio");
    const auto cancelled = [cancel] { return cancel != nullptr && cancel->load (std::memory_order_relaxed); };
    const auto stop = [&made] { made.table = MadeTable();  made.table.message = "Cancelled.";  made.layer = Layer();  return made; };
    const auto a = analyse (left, right, n, rate);
    if (! a.ok()) { t.message = a.message;  return made; }
    if (! a.pitched()) { t.message = "No steady pitch in the chosen part, so no wavetable: choose one clear note.";  return made; }
    if (right == nullptr) right = left;
    std::vector<float> mid ((size_t) n);
    for (int i = 0; i < n; ++i) mid[(size_t) i] = 0.5f * (left[i] + right[i]);
    const double hz0 = 440.0 * std::exp2 ((a.f[fNote] - 69.0) / 12.0), period = rate / hz0;
    t.hz = (float) hz0;
    t.note = a.note();

    // where it starts, where the key would go up (the start of its last fall), and where it has faded 45 dB
    const int onset = juce::jlimit (0, n, (int) std::floor (a.onset * rate));
    int heldTo = juce::jlimit (onset, n, (int) std::lround (a.noteOff * rate));
    if (heldTo - onset < 4.0 * period) heldTo = std::min (n, onset + (int) std::ceil (4.0 * period));
    if (heldTo - onset < 4.0 * period - 1.0)
    {
        t.message = "The chosen part is too short for a wavetable at this pitch: choose at least " + juce::String (4.0 / hz0 + 0.01, 2) + " s.";
        return made;
    }
    int soundTo = heldTo;
    {
        const int hop = std::max (1, (int) std::lround (rate * 0.01));
        std::vector<float> loud;
        for (int s = 0; s < n; s += hop)
        {
            double e = 0.0;  int c = 0;
            for (int i = s; i < std::min (n, s + hop); ++i) { e += (double) mid[(size_t) i] * mid[(size_t) i];  ++c; }
            loud.push_back (detail::db (c > 0 ? e / c : 0.0));
        }
        const float top = *std::max_element (loud.begin(), loud.end());
        int last = (int) loud.size() - 1;
        while (last > 0 && loud[(size_t) last] < top - 45.0f) --last;
        soundTo = juce::jlimit (heldTo, n, (last + 1) * hop);
    }
    // analyse's guess at the key going up is where the sound has fallen 20 dB, often inside the release: move it to where the
    // loudness starts to fall much faster than it did while held (over 20 ms steps, 5 ms apart)
    {
        const int hop = std::max (1, (int) std::lround (rate * 0.005)), win = detail::periodWindow (period, 0.010 * rate);
        const int count = std::max (0, (soundTo - onset) / hop);
        const auto loud = detail::rmsCurve (mid.data(), n, onset, count, hop, win);
        const auto dbAt = [&] (int k) { return 20.0 * std::log10 (std::max (1.0e-9f, loud[(size_t) juce::jlimit (0, std::max (0, count - 1), k)])); };
        const double perSecond = rate / (4.0 * hop);
        const auto slope = [&] (int k) { return (dbAt (k) - dbAt (k - 4)) * perSecond; };      // dB/s over the 20 ms to point k
        const int first = (int) std::lround (0.15 * rate / hop) + 4;
        int kOff = (heldTo - onset) / hop;
        if (count > 0 && kOff - 8 > first)
        {
            std::vector<double> body;
            for (int k = first; k <= kOff - 8; ++k) body.push_back (slope (k));
            std::nth_element (body.begin(), body.begin() + (long) body.size() / 2, body.end());
            const double held = std::min (0.0, body[body.size() / 2]), steep = std::min (3.0 * held, held - 30.0);
            while (kOff < count - 1 && slope (kOff + 1) > steep) ++kOff;
            while (kOff > first && slope (kOff) < steep) --kOff;
            kOff = std::max (0, kOff - 2);                                                      // the window's half
            heldTo = juce::jlimit (onset + (int) std::ceil (4.0 * period), soundTo, onset + kOff * hop);
        }
    }

    // 1. the split, from the start to where it has faded
    const auto sp = detail::splitTone (mid.data(), n, rate, hz0, onset, soundTo, cancel);
    if (cancelled()) return stop();
    const double eTone = detail::energy (sp.tone, onset, heldTo), eAir = detail::energy (sp.air, onset, heldTo);
    if (! (eTone > 1.0e-12)) { t.message = "Nothing to hear in the chosen part.";  return made; }

    // 2. the table, its frames where the sweep plays them
    const double heldSeconds = (heldTo - onset) / rate;
    L.sweep = heldTo - onset >= 8.0 * period;
    L.sweepCurve = heldSeconds > 0.6 ? 0.7f : 0.35f;
    L.sweepMs = (float) (heldSeconds * 1000.0);
    t.frames = L.sweep ? juce::jlimit (2, maxFullFrames, (int) std::floor (heldSeconds * hz0) + 1) : 1;
    t.data.assign ((size_t) t.frames * (size_t) wt::frameSize, 0.0f);
    {
        std::vector<std::complex<double>> A, buf, pitchBuf;
        const double lo = onset + 2.0 * period, hi = std::max (lo, heldTo - 2.0 * period);
        for (int k = 0; k < t.frames; ++k)
        {
            if (cancelled()) return stop();
            double centre = 0.5 * (lo + hi);
            if (t.frames > 1)
            {
                const double x = detail::sweepPlace ((double) k / (t.frames - 1), L.sweepCurve);
                centre = juce::jlimit (lo, hi, onset + x * (heldTo - onset));
            }
            detail::drawFrame (mid.data(), n, rate, centre, hz0, t.data.data() + (size_t) k * (size_t) wt::frameSize, A, buf, pitchBuf);
        }
        float peak = 0.0f;
        for (float x : t.data) peak = std::max (peak, std::abs (x));
        if (! (peak > 1.0e-6f) || ! std::isfinite (peak)) { t = MadeTable();  t.message = "Nothing to hear in the chosen part.";  return made; }
        for (auto& x : t.data) x *= 0.95f / peak;
    }

    // 3. the amp envelope, from the loudness every 2.5 ms
    const float dt = 2.5f;
    const int hopS = std::max (1, (int) std::lround (rate * dt * 0.001));
    const int points = std::max (1, (soundTo - onset) / hopS), heldPoints = juce::jlimit (1, points, (int) std::lround ((heldTo - onset) / (double) hopS));
    const int winS = detail::periodWindow (period, 2.0 * hopS);
    auto whole = detail::rmsCurve (mid.data(), n, onset, points, hopS, winS);
    float wholeTop = 0.0f;
    for (int k = 0; k < heldPoints; ++k) wholeTop = std::max (wholeTop, whole[(size_t) k]);
    if (! (wholeTop > 0.0f)) { t = MadeTable();  t.message = "Nothing to hear in the chosen part.";  return made; }
    for (auto& v : whole) v /= wholeTop;
    L.amp = detail::fitShape (whole, dt, heldPoints, 120.0f);
    L.airDb = (float) (10.0 * std::log10 (std::max (eAir, 1.0e-30) / eTone));
    L.air = L.airDb > airFloorDb;
    // when the air starts sooner than the whole (a click or a breath before the tone), the amp envelope opens as fast as the
    // air does and the tone gets an attack of its own (step 4)
    const auto ownTop = [heldPoints] (std::vector<float> c)
    {
        float top = 0.0f;
        for (int k = 0; k < std::min ((int) c.size(), heldPoints); ++k) top = std::max (top, c[(size_t) k]);
        for (auto& v : c) v = top > 0.0f ? v / top : 0.0f;
        return c;
    };
    if (L.air)
    {
        const auto airAlone = detail::fitShape (ownTop (detail::rmsCurve (sp.air.data(), n, onset, points, hopS)), dt, heldPoints, L.amp.release);
        if (airAlone.attack < L.amp.attack) L.amp.attack = airAlone.attack;
    }
    // each part's share of the loudness the amp envelope gives: the tone's against its middle while held (at most 1), the
    // air's against its top (a click is its top)
    const auto share = [&] (const std::vector<float>& part, bool byTop)
    {
        const auto c = detail::rmsCurve (part.data(), n, onset, points, hopS, byTop ? 0 : winS);   // noise needs no whole periods
        std::vector<float> r ((size_t) points, 0.0f);
        const float settled = std::max (20.0f, 2.0f * L.amp.attack);
        std::vector<float> body;
        for (int k = 0; k < points; ++k)
        {
            const float model = k < heldPoints ? L.amp.at ((k + 0.5f) * dt) : L.amp.after (L.amp.at (heldPoints * dt), (k + 0.5f - heldPoints) * dt);
            r[(size_t) k] = model > 0.02f ? c[(size_t) k] / (wholeTop * model) : (k > 0 ? r[(size_t) k - 1] : 0.0f);
            if (k < heldPoints && (k + 0.5f) * dt > settled) body.push_back (r[(size_t) k]);
        }
        float top = 0.0f;
        if (byTop)
            for (int k = 1; k + 1 < heldPoints; ++k) top = std::max (top, (r[(size_t) k - 1] + r[(size_t) k] + r[(size_t) k + 1]) / 3.0f);
        else if (! body.empty())
        {
            std::nth_element (body.begin(), body.begin() + (long) body.size() / 2, body.end());
            top = body[body.size() / 2];
        }
        for (auto& v : r) v = top > 0.0f ? std::min (1.0f, v / top) : 0.0f;
        return r;
    };
    // 4. the tone's level, when its share moves: an attack slower than the amp envelope's, or a fall the amp envelope lacks
    {
        const auto tone = detail::fitShape (share (sp.tone, false), dt, heldPoints, L.amp.release);
        L.toneEnv = tone.attack > L.amp.attack + std::max (5.0f, 0.5f * L.amp.attack) || tone.sustain < 0.7f;
        if (L.toneEnv) L.tone = tone;
    }
    // 5. the air
    if (L.air)
    {
        L.airEnv = detail::fitShape (share (sp.air, true), dt, heldPoints, L.amp.release);
        std::vector<std::array<double, 3>> bands;
        std::vector<double> power;
        detail::bandPower (sp.air.data(), onset, heldTo, rate, bands, power);
        const auto fit = detail::fitNoise (bands, power, 2.0 * rate);
        L.noiseType = fit.type;  L.noiseColour = fit.colour;  L.noisePitch = fit.pitch;
    }
    if (cancelled()) return stop();
    // 6. vibrato, from the pitch while it is held (after its first 0.15 s)
    {
        std::vector<float> track;
        for (size_t k = 0; k < sp.semis.size(); ++k)
        {
            const double at = onset + (k + 0.5) / std::max (1.0e-9, sp.pointRate) * rate;      // roughly where point k sits
            if (at >= onset + 0.15 * rate && at < heldTo) track.push_back (sp.semis[k]);
        }
        if ((double) track.size() / std::max (1.0e-9, sp.pointRate) >= 0.5)
        {
            float depth = 0.0f, rateLog2 = 0.0f;
            detail::wobble (track, sp.pointRate, depth, rateLog2);
            if (rateLog2 > 1.0f && depth >= 0.03f)                                          // faster than 2 Hz, and at least 4 cents either way
            {
                L.vibrato = true;
                L.vibHz = std::exp2 (rateLog2);
                L.vibSemis = juce::jlimit (0.0f, 2.0f, depth * 1.41421356f);
            }
        }
    }
    // 7. width
    L.width = a.f[fWidth];

    // 8. the levels: the sound played without its air and without its tone, each split as the recording was
    L.ok = true;  L.full = true;
    L.osc = juce::jlimit (0, numWt - 1, osc);
    L.note = t.note;
    L.fine = (float) (100.0 * (a.f[fNote] - t.note));
    L.level = 0.5f;
    L.airAmount = 0.5f;
    {
        mutate::Sound s;
        applyLayer (s, L, true);
        std::vector<std::vector<double>> frames ((size_t) t.frames, std::vector<double> ((size_t) wt::frameSize));
        for (int k = 0; k < t.frames; ++k)
            for (int i = 0; i < wt::frameSize; ++i) frames[(size_t) k][(size_t) i] = t.data[(size_t) k * wt::frameSize + (size_t) i];
        auto table = std::make_unique<wt::Table>();
        table->build (t.name.toStdString(), frames);
        auto engine = std::make_unique<Engine>();
        const double hold = heldSeconds, length = std::min (maxSeconds, (soundTo - onset) / rate) + 0.05;
        const int heldN = heldTo - onset;
        std::vector<float> l, r, m;
        const auto parts = [&] (const mutate::Sound& v, double& tone, double& air)
        {
            if (! renderWithTable (*engine, v, table.get(), L.osc, L.note, hold, length, rate, l, r, cancel)) return false;
            m.resize (l.size());
            for (size_t i = 0; i < l.size(); ++i) m[i] = 0.5f * (l[i] + r[i]);
            const auto ps = detail::splitTone (m.data(), (int) m.size(), rate, hz0, 0, std::min ((int) m.size(), heldN), cancel);
            tone = detail::energy (ps.tone, 0, heldN);  air = detail::energy (ps.air, 0, heldN);
            return ! cancelled();
        };
        double hh = 0.0, nh = 0.0, hn = 0.0, nn = 0.0;
        auto toneOnly = s;
        for (int k = 0; k < numNoise; ++k) toneOnly.set (pid::noise (k, "on"), 0.0f);
        if (! parts (toneOnly, hh, nh)) return stop();
        double A = hh > 1.0e-30 ? eTone / hh : 1.0, B = 0.0;
        if (L.air)
        {
            auto airOnly = s;
            for (int k = 0; k < numWt; ++k) airOnly.set (pid::osc (k, "on"), 0.0f);
            if (! parts (airOnly, hn, nn)) return stop();
            // A hh + B hn = eTone and A nh + B nn = eAir: what the split of each part hears of the other is taken into account
            const double det = hh * nn - hn * nh;
            if (std::abs (det) > 1.0e-30)
            {
                A = (eTone * nn - hn * eAir) / det;
                B = (hh * eAir - eTone * nh) / det;
            }
            if (! (A > 0.0)) A = hh > 1.0e-30 ? eTone / hh : 1.0;
            if (! (B > 0.0)) B = nn > 1.0e-30 ? std::max (0.0, eAir - A * nh) / nn : 0.0;
        }
        const float level = (float) (L.level * std::sqrt (A)), amount = (float) (L.airAmount * std::sqrt (B));
        L.tooLoud = level > 1.12f;                                                           // more than 1 dB short
        L.level = juce::jlimit (0.0f, 1.0f, level);
        L.airAmount = juce::jlimit (0.0f, 1.0f, amount);
        if (L.air && ! (L.airAmount > 0.0f)) L.air = false;
    }
    t.ok = true;
    t.message = "A wavetable of " + juce::String (t.frames) + (t.frames == 1 ? " frame" : " frames") + " at " + noteName (t.note) + ".";
    return made;
}

} // namespace skweepy::star::match
