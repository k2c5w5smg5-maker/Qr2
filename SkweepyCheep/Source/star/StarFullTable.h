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
// 5. The air (when it is less than 28 dB under the tone): the recording's own air, played by a noise source of the type
//    Recorded (makeAir). It is divided by the amp envelope, so that envelope gives it back its own rise and fall, and the
//    held part's second half loops (crossfaded) for as long as the key is held. A click at the start stays a click.
// 6. The pitch, from a pitch point every 5 ms: vibrato, when it wobbles clearly (an LFO at that rate and depth, with the
//    LFO's Delay and Fade In when the wobble starts late or grows, and an envelope on its rate when it speeds up or slows down); a scoop, when the note starts off its pitch and slides in
//    (a one-shot envelope on the pitch, fitted to the slide); and a drift, when the held pitch moves slowly by more than a
//    tenth of a semitone (an envelope that waits, then rises along the drift).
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
inline constexpr float maxAirAttackShare = 0.5f;    // air with more of its energy in its attack (a pluck's) is played by a noise kind
inline constexpr float maxAirTonal = 0.6f;          // air with more of its energy at the harmonics is the tone's leftovers: a noise kind plays it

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
    float airTonal = 0.0f;                          // the share of the air's energy at the tone's harmonics (noise: about 0.4)
    bool recordedAir = false;                       // the air is the recording's own (noise type Recorded), not a noise kind
    std::shared_ptr<const dsp::AirSample> airSample;
    bool vibrato = false;
    float vibHz = 0.0f, vibSemis = 0.0f;            // its rate and how far it goes either way
    float vibDelayMs = 0.0f, vibFadeMs = 0.0f;      // the wobble starts this late, and grows to its depth over this long
    bool vibRamp = false;                           // the wobble changes speed: from vibHz to vibHzTo, from vibRampFromMs over vibRampMs
    float vibHzTo = 0.0f, vibRampFromMs = 0.0f, vibRampMs = 0.0f;
    bool scoop = false;                             // the note slides into its pitch
    float scoopSemis = 0.0f;                        // from this far off (semitones, + above)
    EnvShape scoopEnv;                              // falling from 1 to 0 along the slide (attack ~0, sustain 0)
    bool drift = false;                             // the held pitch moves slowly
    float driftSemis = 0.0f, driftFromMs = 0.0f, driftMs = 0.0f;   // by this much, starting this late, over this long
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

    // The share of x[from..to)'s energy within a fifth of the harmonic spacing of hz0's harmonics (Welch, Hann windows of at
    // least eight cycles). Noise gives about 0.4; what is left of a tone gives more.
    inline float harmonicShare (const float* x, int from, int to, double rate, double hz0)
    {
        int N = 1024;
        while (N < 8.0 * rate / hz0 && N < 32768) N *= 2;
        if (to - from < N / 2 || hz0 <= 0.0) return 0.0f;
        std::vector<double> w ((size_t) N), avg ((size_t) N / 2 + 1, 0.0);
        for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / N);
        std::vector<std::complex<double>> buf ((size_t) N);
        for (int s = from; s + N / 2 <= to; s += N / 2)
        {
            for (int i = 0; i < N; ++i) buf[(size_t) i] = s + i < to ? w[(size_t) i] * x[s + i] : 0.0;
            wt::fft (buf.data(), N, false);
            for (int k = 0; k <= N / 2; ++k) avg[(size_t) k] += std::norm (buf[(size_t) k]);
        }
        const double binHz = rate / N;
        double near = 0.0, all = 0.0;
        for (int k = 1; k <= N / 2 && k * binHz < 0.45 * rate; ++k)
        {
            const double f = k * binHz, h = f / hz0, off = std::abs (h - std::round (h));
            all += avg[(size_t) k];
            if (std::round (h) >= 1.0 && off <= 0.2) near += avg[(size_t) k];
        }
        return all > 0.0 ? (float) (near / all) : 0.0f;
    }

    // The split reads four cycles at a time, so over the first two cycles after the onset its tone rises too slowly and the
    // air holds what it missed of the tone. There the air is taken again against a tone read from the first four cycles and
    // shaped by the amp envelope (phase-true, so it cancels), sliding back to the split's air over the next two cycles.
    inline void fixAttackAir (const float* x, int n, double rate, double hz0, int onset, int to, const EnvShape& amp, std::vector<float>& air)
    {
        const double period = rate / hz0;
        const int M = std::max (8, (int) std::lround (4.0 * period));
        if (onset + M > std::min (n, to)) return;
        const int H = std::max (1, std::min (maxTableHarmonics, (int) std::floor (0.45 * rate / hz0)));
        std::vector<std::complex<double>> A;
        harmonics (x, n, onset + 0.5 * M, hz0, rate, H, A);             // its window starts at the onset
        double ew = 0.0, wsum = 0.0;                                     // the amp envelope's mean under that window
        for (int i = 0; i < M; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / M);
            ew += w * amp.at ((float) ((i + 0.5) / rate * 1000.0));  wsum += w;
        }
        if (! (ew > 1.0e-6)) return;
        const double norm = wsum / ew, omega = 6.283185307179586 * hz0 / rate;
        for (int i = 0; i < M; ++i)
        {
            double tone = 0.0;
            for (int h = 1; h <= H; ++h) tone += std::real (A[(size_t) h] * std::polar (1.0, h * omega * i));
            tone *= amp.at ((float) ((i + 0.5) / rate * 1000.0)) * norm;
            const double fix = x[onset + i] - tone;
            const double w = i < M / 2 ? 1.0 : 0.5 + 0.5 * std::cos (3.141592653589793 * (i - M / 2) / std::max (1, M - M / 2));
            air[(size_t) (onset + i)] = (float) (w * fix + (1.0 - w) * air[(size_t) (onset + i)]);
        }
    }

    // The split takes the air's share at each harmonic into the tone (and leaves a little of the tone there): near every
    // harmonic of hz0 the air's spectrum dips or bumps. Over x[from..to), frame by frame (Hann windows of at least six cycles,
    // overlapping by three quarters), each bin within a quarter of the spacing of a harmonic gets the mean level of the bins
    // between that harmonic and the next, keeping its phase; under the fundamental no bin is louder than those just above it.
    inline void fillHarmonics (std::vector<float>& x, int from, int to, double rate, double hz0)
    {
        // A Blackman-Harris window (its leakage is 92 dB down past 4 bins) over at least 16 periods, so the harmonics are 16 bins
        // apart: the bins between two harmonics hold air only, even beside the loud lowest harmonics. Each harmonic's bins
        // (within 0.3 of the spacing) get the air's level from the bins either side of it, at the same energy.
        int N = 1024;
        while (N < 16.0 * rate / hz0 && N < 32768) N *= 2;
        const double binHz = rate / N;
        if (hz0 < 8.0 * binHz || to - from < N) return;
        const int hop = N / 4;
        std::vector<double> w ((size_t) N), out ((size_t) (to - from + N), 0.0), norm ((size_t) (to - from + N), 0.0);
        for (int i = 0; i < N; ++i)
        {
            const double t = 6.283185307179586 * i / N;
            w[(size_t) i] = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2.0 * t) - 0.01168 * std::cos (3.0 * t);
        }
        std::vector<std::complex<double>> buf ((size_t) N);
        std::vector<double> mag ((size_t) N / 2 + 1);
        const auto gapRms = [&] (double a, double b)                          // the RMS magnitude of the bins from a to b (in harmonics)
        {
            double sum = 0.0;  int m = 0;
            for (int k = std::max (1, (int) std::ceil (a * hz0 / binHz)); k <= (int) std::floor (b * hz0 / binHz) && k <= N / 2; ++k) { sum += mag[(size_t) k] * mag[(size_t) k];  ++m; }
            return m > 0 ? std::sqrt (sum / m) : -1.0;
        };
        const auto setTo = [&] (int k, double level)
        {
            const double a = mag[(size_t) k];
            buf[(size_t) k] = a > 1.0e-20 ? buf[(size_t) k] * (level / a) : std::complex<double> (level, 0.0);
            if (k < N / 2) buf[(size_t) (N - k)] = std::conj (buf[(size_t) k]);
        };
        for (int s = from - N + hop; s < to; s += hop)
        {
            for (int i = 0; i < N; ++i) { const int at = s + i;  buf[(size_t) i] = at >= from && at < to ? w[(size_t) i] * x[(size_t) at] : 0.0; }
            wt::fft (buf.data(), N, false);
            for (int k = 0; k <= N / 2; ++k) mag[(size_t) k] = std::abs (buf[(size_t) k]);
            std::vector<double> gaps;                                         // gaps[h]: the air between harmonic h and h + 1
            for (int h = 0; (h + 0.5) * hz0 < 0.5 * rate; ++h) gaps.push_back (gapRms (h + 0.35, h + 0.65));
            {   // under the fundamental the split cannot tell the tone's swell from air: no louder there than between the
                // first two harmonics
                const double cap = gaps.size() > 1 ? gaps[1] : -1.0;
                if (cap >= 0.0)
                    for (int k = 1; k < (int) std::ceil (0.7 * hz0 / binHz) && k < N / 2; ++k)
                        if (mag[(size_t) k] > cap) setTo (k, cap);
                buf[0] = 0.0;
            }
            for (int h = 1; h < (int) gaps.size(); ++h)
            {
                const double below = gaps[(size_t) h - 1], above = gaps[(size_t) h];
                if (below < 0.0 && above < 0.0) continue;
                const double level = below < 0.0 ? above : above < 0.0 ? below : std::sqrt (below * above);
                for (int k = (int) std::ceil ((h - 0.3) * hz0 / binHz); k <= (int) std::floor ((h + 0.3) * hz0 / binHz) && k <= N / 2; ++k)
                    if (k > 0) setTo (k, level);
            }
            wt::fft (buf.data(), N, true);
            for (int i = 0; i < N; ++i)
                if (const int at = s + i; at >= from && at < to)
                {
                    out[(size_t) (at - from)] += w[(size_t) i] * buf[(size_t) i].real() / N;   // (the inverse FFT does not divide by N)
                    norm[(size_t) (at - from)] += w[(size_t) i] * w[(size_t) i];
                }
        }
        for (int i = from; i < to; ++i) if (norm[(size_t) (i - from)] > 1.0e-6) x[(size_t) i] = (float) (out[(size_t) (i - from)] / norm[(size_t) (i - from)]);
    }

    // the part of x under hz (a 2nd-order low-pass run forward and back: 24 dB an octave, half the level at hz, no delay, and x
    // minus it is the rest exactly)
    inline std::vector<float> lowPart (const std::vector<float>& x, double hz, double rate)
    {
        std::vector<double> y (x.begin(), x.end());
        const double w0 = 6.283185307179586 * juce::jlimit (10.0, 0.45 * rate, hz) / rate, al = std::sin (w0) / (2.0 * 0.7071067811865476), c = std::cos (w0);
        const double a0 = 1.0 + al, b0 = (1.0 - c) * 0.5 / a0, b1 = (1.0 - c) / a0, b2 = b0, a1 = -2.0 * c / a0, a2 = (1.0 - al) / a0;
        for (int dir = 0; dir < 2; ++dir)
            {
                double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
                const int n = (int) y.size();
                for (int j = 0; j < n; ++j)
                {
                    const int i = dir == 0 ? j : n - 1 - j;
                    const double in = y[(size_t) i], o = b0 * in + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                    x2 = x1;  x1 = in;  y2 = y1;  y1 = o;
                    y[(size_t) i] = o;
                }
            }
        return std::vector<float> (y.begin(), y.end());
    }

    // ---- 5. the recording's own air -----------------------------------------------------------------------------------------------
    // The air from `from` to `to` (the held part, at most maxSeconds), divided by the amp envelope `amp` (so that envelope
    // gives it back its rise and fall), its second half looped with an equal-power crossfade, at 0.3 RMS in the loop.
    // Its part under the lowest notes (below 2 x hz0: the fundamental and up to the second harmonic) is kept as well, so Low Air
    // can turn it up or down.
    inline std::shared_ptr<const dsp::AirSample> makeAir (const float* air, int from, int to, double rate, const EnvShape& amp, double hz0)
    {
        const int len = std::min (to - from, (int) std::floor (maxSeconds * rate));
        if (len < (int) (0.05 * rate) || rate <= 0.0) return nullptr;
        auto a = std::make_shared<dsp::AirSample>();
        a->rate = rate;
        a->data.resize ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            const float model = amp.at ((float) ((i + 0.5) / rate * 1000.0));
            a->data[(size_t) i] = air[from + i] / std::max (0.05f, model);
        }
        a->loopFrom = (int) (0.45 * len);
        a->loopTo = len;
        const int X = std::max (1, std::min ((a->loopTo - a->loopFrom) / 3, (int) (0.04 * rate)));
        for (int j = 0; j < X; ++j)                                                // before loopTo, slide into what comes before loopFrom
        {
            const double t = (j + 0.5) / X, wIn = std::sin (1.5707963267948966 * t), wOut = std::cos (1.5707963267948966 * t);
            auto& y = a->data[(size_t) (a->loopTo - X + j)];
            y = (float) (wOut * y + wIn * a->data[(size_t) (a->loopFrom - X + j)]);
        }
        double e = 0.0;
        for (int i = a->loopFrom; i < a->loopTo; ++i) e += (double) a->data[(size_t) i] * a->data[(size_t) i];
        const double rms = std::sqrt (e / std::max (1, a->loopTo - a->loopFrom));
        if (! (rms > 1.0e-9) || ! std::isfinite (rms)) return nullptr;
        const float g = (float) (0.3 / rms);
        for (auto& y : a->data) y *= g;
        if (hz0 > 0.0)
        {
            a->lowHz = 2.0 * hz0;
            a->low = lowPart (a->data, a->lowHz, rate);
        }
        return a;
    }

    // ---- 6. how the pitch moves ---------------------------------------------------------------------------------------------------
    inline std::vector<float> movingAverage (const std::vector<float>& x, int w)
    {
        const int n = (int) x.size(), h = std::max (0, w / 2);
        std::vector<float> y ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const int a = std::max (0, i - h), b = std::min (n - 1, i + h);
            double s = 0.0;
            for (int j = a; j <= b; ++j) s += x[(size_t) j];
            y[(size_t) i] = (float) (s / (b - a + 1));
        }
        return y;
    }
    inline float meanOf (const std::vector<float>& x, int a, int b)       // over [a, b)
    {
        a = juce::jlimit (0, (int) x.size(), a);  b = juce::jlimit (a, (int) x.size(), b);
        if (b <= a) return x.empty() ? 0.0f : x[(size_t) std::min (a, (int) x.size() - 1)];
        double s = 0.0;
        for (int i = a; i < b; ++i) s += x[(size_t) i];
        return (float) (s / (b - a));
    }

    // From a pitch point every 5 ms over the held part (semitones from hz0): the vibrato's delay and growth (when L.vibrato),
    // the scoop and the drift. `base`: the pitch the table is tuned to (where the drift starts, else the held pitch).
    inline void pitchMoves (const float* mid, int n, double rate, double hz0, int onset, int heldTo, Layer& L, float& base)
    {
        base = 0.0f;
        const double dtMs = 5.0, period = rate / hz0;
        const int hop = std::max (1, (int) std::lround (rate * dtMs * 0.001)), pw = std::max (64, (int) std::lround (3.0 * period));
        if (n < pw || heldTo - onset < 4 * hop) return;
        std::vector<float> pt;
        std::vector<bool> clear;
        std::vector<std::complex<double>> buf;
        for (int c = onset; c < heldTo; c += hop)
        {
            const int ps = juce::jlimit (0, n - pw, c - pw / 2 + hop / 2);
            float clarity = 0.0f;
            const double hz = pitchOf (mid + ps, pw, rate, clarity, buf);
            const bool ok = hz > 0.0 && clarity >= 0.5f && std::abs (12.0 * std::log2 (hz / hz0)) < 4.0;
            pt.push_back (ok ? (float) (12.0 * std::log2 (hz / hz0)) : 0.0f);
            clear.push_back (ok);
        }
        const int N = (int) pt.size();
        int first = 0;
        while (first < N && ! clear[(size_t) first]) ++first;
        if (first >= N) return;
        for (int i = 0; i < first; ++i) pt[(size_t) i] = pt[(size_t) first];     // the unclear points hold the nearest clear one
        for (int i = first + 1; i < N; ++i) if (! clear[(size_t) i]) pt[(size_t) i] = pt[(size_t) i - 1];
        const double heldMs = N * dtMs;
        const auto at = [dtMs] (int i) { return (float) ((i + 0.5) * dtMs); };

        // the slow pitch: averaged over one vibrato cycle (else 60 ms), and a quicker one for the start (at most 25 ms)
        const int wSlow = L.vibrato && L.vibHz > 0.0f ? std::max (3, (int) std::lround (1000.0 / L.vibHz / dtMs)) : 12;
        const auto slow = movingAverage (pt, wSlow);
        const auto quick = movingAverage (pt, std::min (wSlow, 5));

        // the drift: the slow pitch at 30 % and at 90 % of the held part, when it is long enough
        const int iA = (int) (0.3 * N), iB = (int) (0.9 * N);
        const float cA = meanOf (slow, iA - N / 20, iA + N / 20 + 1), cB = meanOf (slow, iB - N / 20, iB + N / 20 + 1);
        std::vector<float> mids (slow.begin() + iA, slow.begin() + std::max (iA + 1, iB));
        std::nth_element (mids.begin(), mids.begin() + (long) mids.size() / 2, mids.end());
        const float held = mids[mids.size() / 2];
        if (heldMs >= 600.0 && std::abs (cB - cA) >= 0.12f)
        {
            L.drift = true;
            L.driftSemis = juce::jlimit (-2.0f, 2.0f, cB - cA);
            L.driftFromMs = at (iA);
            L.driftMs = at (iB) - at (iA);
            base = cA;
        }
        else base = held;

        // the scoop: how far off the note starts (the first 15 ms), and the slide from there, over the first 30 %
        {
            const float startOff = meanOf (quick, 0, 3) - base;
            const float least = std::max (0.15f, L.vibrato ? 1.2f * L.vibSemis : 0.0f);
            const int span = std::max (4, (int) (0.3 * N));
            if (std::abs (startOff) >= least)
            {
                std::vector<float> y ((size_t) span);
                for (int i = 0; i < span; ++i) y[(size_t) i] = juce::jlimit (-0.3f, 1.3f, (quick[(size_t) std::min (i, N - 1)] - base) / startOff);
                double best = 1.0e30;
                EnvShape e, trial;
                trial.attack = 0.5f;  trial.sustain = 0.0f;  trial.release = 50.0f;
                for (int di = 0; di < 48; ++di)
                    for (float c : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                    {
                        trial.decay = 3.0f * std::pow (1000.0f, (float) di / 47.0f);
                        trial.curve = c;
                        double err = 0.0;
                        for (int i = 0; i < span; ++i) { const double d = trial.at (at (i)) - y[(size_t) i];  err += d * d; }
                        if (err < best) { best = err;  e = trial; }
                    }
                if (e.decay >= 8.0f)
                {
                    L.scoop = true;
                    L.scoopSemis = juce::jlimit (-4.0f, 4.0f, startOff);
                    L.scoopEnv = e;
                }
            }
        }

        // the vibrato's speed through the note: the time between its upward crossings of the slow pitch (taken over 250 ms,
        // longer than one cycle of any vibrato), early in the note against late
        std::vector<float> resR;
        {
            const int wR = std::max (wSlow, (int) std::lround (250.0 / dtMs));
            const auto centre = movingAverage (pt, wR);
            std::vector<float> res ((size_t) N);
            for (int i = 0; i < N; ++i) res[(size_t) i] = pt[(size_t) i] - centre[(size_t) i];
            resR = res;
            std::vector<float> times, rates;
            float lastUp = -1.0f, peak = 0.0f;
            const float from = 0.0f;                                        // (a stretch with no wobble has no crossing that counts)
            for (int i = 1; i < N; ++i)
            {
                peak = std::max (peak, std::abs (res[(size_t) i]));
                if (res[(size_t) i - 1] < 0.0f && res[(size_t) i] >= 0.0f)
                {
                    const float frac = res[(size_t) i - 1] / (res[(size_t) i - 1] - res[(size_t) i]);
                    const float t = (float) ((i - 1 + frac + 0.5) * dtMs);
                    if (t >= from && lastUp >= 0.0f && peak >= 0.02f)
                    {
                        const float hz = 1000.0f / (t - lastUp);
                        if (hz >= 2.0f && hz <= 12.0f) { times.push_back (0.5f * (t + lastUp));  rates.push_back (hz); }
                    }
                    if (t >= from) { lastUp = t;  peak = 0.0f; }
                }
            }
            const int m = (int) rates.size();
            if (m >= 6)
            {
                const auto medianOf = [] (std::vector<float> v) { std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());  return v[v.size() / 2]; };
                const int third = std::max (2, m / 3);
                const float early = medianOf ({ rates.begin(), rates.begin() + third }), late = medianOf ({ rates.end() - third, rates.end() });
                const float tEarly = medianOf ({ times.begin(), times.begin() + third }), tLate = medianOf ({ times.end() - third, times.end() });
                if (std::abs (std::log2 (late / early)) >= std::log2 (1.15f) && tLate - tEarly >= 200.0f)
                {
                    if (! L.vibrato)
                    {
                        double v = 0.0;
                        for (int i = 0; i < N; ++i) v += (double) res[(size_t) i] * res[(size_t) i];
                        L.vibrato = true;
                        L.vibSemis = juce::jlimit (0.0f, 2.0f, (float) std::sqrt (v / N) * 1.41421356f);
                    }
                    L.vibRamp = true;
                    L.vibHz = early;  L.vibHzTo = late;
                    L.vibRampFromMs = tEarly;  L.vibRampMs = tLate - tEarly;
                }
            }
        }

        // the vibrato's delay and growth: its depth (one cycle's RMS around the slow pitch) against its depth late in the note
        // (for a vibrato that changes speed: around the 250 ms centre, over one cycle of its slowest speed)
        const int wDepth = L.vibRamp ? std::max (3, (int) std::lround (1000.0 / std::min (L.vibHz, L.vibHzTo) / dtMs)) : wSlow;
        if (L.vibrato && N >= 4 * wDepth)
        {
            std::vector<float> r2 ((size_t) N);
            for (int i = 0; i < N; ++i) { const float r = L.vibRamp ? resR[(size_t) i] : pt[(size_t) i] - slow[(size_t) i];  r2[(size_t) i] = r * r; }
            auto depth = movingAverage (r2, wDepth);
            for (auto& d : depth) d = std::sqrt (std::max (0.0f, d)) * 1.41421356f;
            std::vector<float> late (depth.begin() + N / 2, depth.begin() + std::max (N / 2 + 1, (int) (0.95 * N)));
            std::nth_element (late.begin(), late.begin() + (long) late.size() / 2, late.end());
            const float full = late[late.size() / 2];
            if (full >= 0.03f)
            {
                int i50 = 0, i90 = 0;
                while (i50 < N / 2 && depth[(size_t) i50] < 0.5f * full) ++i50;
                i90 = i50;
                while (i90 < N / 2 && depth[(size_t) i90] < 0.9f * full) ++i90;
                const float half = 0.5f * wDepth * (float) dtMs;                 // the depth window reaches half a cycle ahead
                const float delay = std::max (0.0f, at (i50) - half), grow = at (i90) - at (i50);
                if (delay >= 120.0f) L.vibDelayMs = delay;
                if (grow >= 80.0f) L.vibFadeMs = grow;
                if (L.vibDelayMs > 0.0f || L.vibFadeMs > 0.0f) L.vibSemis = juce::jlimit (0.0f, 2.0f, full);
            }
        }
    }
}

// What applyLayer put where (-1: not placed), and what to say about it
struct Placed
{
    int sweepMod = -1, toneMod = -1, airMod = -1, vibMod = -1, vibRampMod = -1, scoopMod = -1, driftMod = -1, noise = -1;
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
            s.set (pid::noise (k, "type"), (float) (L.recordedAir ? (int) ntRecorded : L.noiseType));
            s.set (pid::noise (k, "color"), L.recordedAir ? 1.0f : L.noiseColour);
            s.set (pid::noise (k, "pitch"), L.recordedAir ? 0.0f : L.noisePitch);
            s.set (pid::noise (k, "level"), juce::jlimit (0.0f, 1.0f, L.recordedAir ? airAmount : airAmount * L.airEnv.sustain));
            s.set (pid::noise (k, "vol"), 0.0f);                              // as loud as the recording's: Volume and Low Air at 0 dB
            s.set (pid::noise (k, "low"), 0.0f);
            P.noise = k;
            juce::String air = L.recordedAir ? "Air: Noise " + juce::String (k + 1) + " plays the recording's own air"
                                             : "Air: Noise " + juce::String (k + 1) + " (" + juce::String (noiseNames()[(size_t) L.noiseType]) + ")";
            if (L.recordedAir) {}                                            // its rise and fall are in the air itself
            else if (const int m = takeMod(); m >= 0)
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
                s.set (pid::mod (m, "ldelay"), juce::jlimit (0.0f, 5000.0f, L.vibDelayMs));
                s.set (pid::mod (m, "fade"), juce::jlimit (0.0f, 5000.0f, L.vibFadeMs));
                P.vibMod = m;
                juce::String said = "Mod " + juce::String (m + 1) + ": vibrato " + juce::String (L.vibHz, 1) + " Hz";
                if (L.vibDelayMs > 0.0f) said << ", from " << juce::String (juce::roundToInt (L.vibDelayMs)) << " ms";
                if (L.vibFadeMs > 0.0f) said << ", growing over " << juce::String (juce::roundToInt (L.vibFadeMs)) << " ms";
                P.said.add (said + ".");
                // a vibrato that changes speed: an envelope that waits, then moves the LFO's rate to the late speed and stays
                if (L.vibRamp && L.vibHz > 0.0f && L.vibHzTo > 0.0f)
                    if (const int r = takeMod(); r >= 0)
                    {
                        if (route (sMod1 + r, dModRate0 + m, std::log2 (L.vibHzTo / L.vibHz) / destScale (dModRate0 + m)))
                        {
                            EnvShape e;
                            e.attack = std::max (1.0f, L.vibRampMs);  e.decay = 10.0f;  e.sustain = 1.0f;  e.release = 5000.0f;  e.curve = 0.0f;
                            detail::setEnvMod (s, r, e, mtrGate);
                            s.set (pid::mod (r, "delay"), juce::jlimit (0.0f, 5000.0f, L.vibRampFromMs));
                            P.vibRampMod = r;
                            P.said.add ("Mod " + juce::String (r + 1) + ": the vibrato " + (L.vibHzTo > L.vibHz ? "speeds up" : "slows down") + " to "
                                        + juce::String (L.vibHzTo, 1) + " Hz.");
                        }
                        else takenMods &= ~(1u << r);
                    }
            }
            else takenMods &= ~(1u << m);
        }

    // the scoop: a one-shot envelope on the pitch, from scoopSemis off down to the note
    if (L.full && L.scoop)
        if (const int m = takeMod(); m >= 0)
        {
            if (route (sMod1 + m, dPitch, L.scoopSemis / destScale (dPitch)))
            {
                detail::setEnvMod (s, m, L.scoopEnv, mtrOneShot);
                P.scoopMod = m;
                P.said.add ("Mod " + juce::String (m + 1) + ": the note slides in from " + juce::String (L.scoopSemis, 2) + " semitones.");
            }
            else takenMods &= ~(1u << m);
        }
    // the drift: an envelope that waits, then rises along the drift and stays there while the key is held
    if (L.full && L.drift)
        if (const int m = takeMod(); m >= 0)
        {
            if (route (sMod1 + m, dPitch, L.driftSemis / destScale (dPitch)))
            {
                EnvShape e;
                e.attack = std::max (1.0f, L.driftMs);  e.decay = 10.0f;  e.sustain = 1.0f;  e.release = 5000.0f;  e.curve = 0.0f;
                detail::setEnvMod (s, m, e, mtrGate);
                s.set (pid::mod (m, "delay"), juce::jlimit (0.0f, 5000.0f, L.driftFromMs));
                P.driftMod = m;
                P.said.add ("Mod " + juce::String (m + 1) + ": the pitch drifts " + juce::String (L.driftSemis, 2) + " semitones.");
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
// `air`: what a noise of the type Recorded plays (in both noises).
inline bool renderWithTable (Engine& engine, const mutate::Sound& s, const wt::Table* table, int osc, int note, double hold, double length,
                             double rate, std::vector<float>& left, std::vector<float>& right, const std::atomic<bool>* cancel = nullptr,
                             const dsp::AirSample* air = nullptr)
{
    for (int k = 0; k < numWt; ++k) engine.setUserTable (k, k == osc ? table : nullptr);
    for (int k = 0; k < numNoise; ++k) engine.setUserAir (k, air);
    const bool ok = render (engine, s, note, hold, length, rate, left, right, cancel);
    for (int k = 0; k < numWt; ++k) engine.setUserTable (k, nullptr);
    for (int k = 0; k < numNoise; ++k) engine.setUserAir (k, nullptr);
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
    const double eTone = detail::energy (sp.tone, onset, heldTo);
    double eAir = detail::energy (sp.air, onset, heldTo);                                   // (the recorded air's own, once it is made)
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
    const EnvShape wholeShape = L.amp;                                                      // the loudness's own (the tone's, mostly)
    std::vector<float> recAir;                                                              // the air as the recording's own air plays it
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
        // the recording's own air, unless what the split left is mostly the tone's leftovers, or mostly the attack (a pluck,
        // a hit: a noise kind with an envelope plays that better). It carries its own rise, so the amp envelope opens at once
        // (the tone gets its own attack in step 4) and the air is never divided by a tiny level
        L.airTonal = detail::harmonicShare (sp.air.data(), onset, heldTo, rate, hz0);
        if (L.airTonal <= maxAirTonal)
        {
            recAir = sp.air;
            detail::fixAttackAir (mid.data(), n, rate, hz0, onset, heldTo, wholeShape, recAir);
            detail::fillHarmonics (recAir, onset, heldTo, rate, hz0);
            const int attackTo = std::min (heldTo, onset + std::max ((int) std::lround (4.0 * period), (int) (0.03 * rate)));
            const double eAll = detail::energy (recAir, onset, heldTo), eFirst = detail::energy (recAir, onset, attackTo);
            if (eAll > 0.0 && eFirst <= maxAirAttackShare * eAll) { L.recordedAir = true;  L.amp.attack = std::min (L.amp.attack, 1.0f); }
        }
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
        L.noiseType = fit.type;  L.noiseColour = fit.colour;  L.noisePitch = fit.pitch;   // the nearest noise kind, kept for the record
        if (L.recordedAir)
        {
            L.recordedAir = false;
            if (auto airSample = detail::makeAir (recAir.data(), onset, heldTo, rate, L.amp, hz0); airSample != nullptr)
            {
                L.recordedAir = true;
                L.airSample = std::move (airSample);
                eAir = detail::energy (recAir, onset, heldTo);                              // without what the split missed of the attack
            }
        }
    }
    if (cancelled()) return stop();
    // 6. the pitch: vibrato, from the pitch while it is held (after its first 0.15 s), then its delay and growth, the scoop
    //    and the drift (pitchMoves)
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
    float pitchBase = 0.0f;                                                                 // semitones from hz0 the table is tuned to
    detail::pitchMoves (mid.data(), n, rate, hz0, onset, heldTo, L, pitchBase);
    if (cancelled()) return stop();
    // 7. width
    L.width = a.f[fWidth];

    // 8. the levels: the sound played without its air and without its tone, each split as the recording was
    L.ok = true;  L.full = true;
    L.osc = juce::jlimit (0, numWt - 1, osc);
    L.note = t.note;
    L.fine = (float) (100.0 * (a.f[fNote] + pitchBase - t.note));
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
            if (! renderWithTable (*engine, v, table.get(), L.osc, L.note, hold, length, rate, l, r, cancel, L.airSample.get())) return false;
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
            // A hh + B hn = eTone and A nh + B nn = eAir: what the split of each part hears of the other is taken into account.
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

// ---- a Layer in a project (the made sounds keep it after the project is opened again) -------------------------------------------
namespace detail
{
    inline juce::String envText (const EnvShape& e)
    {
        return juce::String (e.attack) + " " + juce::String (e.decay) + " " + juce::String (e.sustain) + " " + juce::String (e.release) + " " + juce::String (e.curve);
    }
    inline EnvShape envFrom (const juce::String& t)
    {
        EnvShape e;
        juce::StringArray p;
        p.addTokens (t, " ", {});
        if (p.size() == 5) { e.attack = p[0].getFloatValue();  e.decay = p[1].getFloatValue();  e.sustain = p[2].getFloatValue();  e.release = p[3].getFloatValue();  e.curve = p[4].getFloatValue(); }
        return e;
    }
}

// Every field but the air's samples (the caller saves those: they are usually in a noise already).
inline void writeLayer (juce::XmlElement& x, const Layer& L)
{
    x.setAttribute ("full", L.full ? 1 : 0);  x.setAttribute ("osc", L.osc);  x.setAttribute ("note", L.note);
    x.setAttribute ("fine", (double) L.fine);  x.setAttribute ("level", (double) L.level);
    x.setAttribute ("sweep", L.sweep ? 1 : 0);  x.setAttribute ("sweepMs", (double) L.sweepMs);  x.setAttribute ("sweepCurve", (double) L.sweepCurve);
    x.setAttribute ("amp", detail::envText (L.amp));
    x.setAttribute ("toneEnv", L.toneEnv ? 1 : 0);  x.setAttribute ("tone", detail::envText (L.tone));
    x.setAttribute ("air", L.air ? 1 : 0);  x.setAttribute ("noiseType", L.noiseType);  x.setAttribute ("noiseColour", (double) L.noiseColour);
    x.setAttribute ("noisePitch", (double) L.noisePitch);  x.setAttribute ("airAmount", (double) L.airAmount);  x.setAttribute ("airEnv", detail::envText (L.airEnv));
    x.setAttribute ("airDb", (double) L.airDb);  x.setAttribute ("recordedAir", L.recordedAir ? 1 : 0);
    x.setAttribute ("vibrato", L.vibrato ? 1 : 0);  x.setAttribute ("vibHz", (double) L.vibHz);  x.setAttribute ("vibSemis", (double) L.vibSemis);
    x.setAttribute ("vibDelayMs", (double) L.vibDelayMs);  x.setAttribute ("vibFadeMs", (double) L.vibFadeMs);
    x.setAttribute ("vibRamp", L.vibRamp ? 1 : 0);  x.setAttribute ("vibHzTo", (double) L.vibHzTo);
    x.setAttribute ("vibRampFromMs", (double) L.vibRampFromMs);  x.setAttribute ("vibRampMs", (double) L.vibRampMs);
    x.setAttribute ("scoop", L.scoop ? 1 : 0);  x.setAttribute ("scoopSemis", (double) L.scoopSemis);  x.setAttribute ("scoopEnv", detail::envText (L.scoopEnv));
    x.setAttribute ("drift", L.drift ? 1 : 0);  x.setAttribute ("driftSemis", (double) L.driftSemis);
    x.setAttribute ("driftFromMs", (double) L.driftFromMs);  x.setAttribute ("driftMs", (double) L.driftMs);
    x.setAttribute ("width", (double) L.width);  x.setAttribute ("tooLoud", L.tooLoud ? 1 : 0);
}

inline Layer readLayer (const juce::XmlElement& x)
{
    Layer L;
    const auto f = [&x] (const char* k, float d) { return (float) x.getDoubleAttribute (k, d); };
    const auto b = [&x] (const char* k) { return x.getIntAttribute (k) != 0; };
    L.ok = true;
    L.full = b ("full");  L.osc = juce::jlimit (0, numWt - 1, x.getIntAttribute ("osc"));  L.note = x.getIntAttribute ("note", -1);
    L.fine = f ("fine", 0.0f);  L.level = f ("level", 0.8f);
    L.sweep = b ("sweep");  L.sweepMs = f ("sweepMs", 0.0f);  L.sweepCurve = f ("sweepCurve", 0.0f);
    L.amp = detail::envFrom (x.getStringAttribute ("amp"));
    L.toneEnv = b ("toneEnv");  L.tone = detail::envFrom (x.getStringAttribute ("tone"));
    L.air = b ("air");  L.noiseType = juce::jlimit (0, numNoiseTypes - 1, x.getIntAttribute ("noiseType"));
    L.noiseColour = f ("noiseColour", 0.5f);  L.noisePitch = f ("noisePitch", 0.0f);  L.airAmount = f ("airAmount", 0.0f);
    L.airEnv = detail::envFrom (x.getStringAttribute ("airEnv"));  L.airDb = f ("airDb", -100.0f);  L.recordedAir = b ("recordedAir");
    L.vibrato = b ("vibrato");  L.vibHz = f ("vibHz", 0.0f);  L.vibSemis = f ("vibSemis", 0.0f);
    L.vibDelayMs = f ("vibDelayMs", 0.0f);  L.vibFadeMs = f ("vibFadeMs", 0.0f);
    L.vibRamp = b ("vibRamp");  L.vibHzTo = f ("vibHzTo", 0.0f);  L.vibRampFromMs = f ("vibRampFromMs", 0.0f);  L.vibRampMs = f ("vibRampMs", 0.0f);
    L.scoop = b ("scoop");  L.scoopSemis = f ("scoopSemis", 0.0f);  L.scoopEnv = detail::envFrom (x.getStringAttribute ("scoopEnv"));
    L.drift = b ("drift");  L.driftSemis = f ("driftSemis", 0.0f);  L.driftFromMs = f ("driftFromMs", 0.0f);  L.driftMs = f ("driftMs", 0.0f);
    L.width = f ("width", 0.0f);  L.tooLoud = b ("tooLoud");
    return L;
}

// an AirSample as an XML element's attributes and text, and back
inline void writeAir (juce::XmlElement& x, const dsp::AirSample& a)
{
    x.setAttribute ("rate", a.rate);  x.setAttribute ("loopFrom", a.loopFrom);  x.setAttribute ("loopTo", a.loopTo);
    juce::MemoryBlock m (a.data.data(), a.data.size() * sizeof (float));
    x.addTextElement (m.toBase64Encoding());
    if (a.hasLow())
    {
        x.setAttribute ("lowHz", a.lowHz);
        x.setAttribute ("low", juce::MemoryBlock (a.low.data(), a.low.size() * sizeof (float)).toBase64Encoding());
    }
}
inline std::shared_ptr<const dsp::AirSample> readAir (const juce::XmlElement& x)
{
    juce::MemoryBlock m;
    if (! m.fromBase64Encoding (x.getAllSubText().trim()) || m.getSize() < sizeof (float)) return nullptr;
    auto a = std::make_shared<dsp::AirSample>();
    a->rate = x.getDoubleAttribute ("rate", 44100.0);
    a->data.resize (m.getSize() / sizeof (float));
    std::memcpy (a->data.data(), m.getData(), a->data.size() * sizeof (float));
    const int size = (int) a->data.size();
    a->loopTo = juce::jlimit (0, size, x.getIntAttribute ("loopTo"));
    a->loopFrom = juce::jlimit (0, a->loopTo, x.getIntAttribute ("loopFrom"));
    for (auto& y : a->data) if (! std::isfinite (y)) y = 0.0f;
    if (! (a->rate > 1000.0 && a->rate < 1.0e6)) return nullptr;
    juce::MemoryBlock lm;
    if (x.hasAttribute ("low") && lm.fromBase64Encoding (x.getStringAttribute ("low")) && lm.getSize() == a->data.size() * sizeof (float))
    {
        a->low.resize (a->data.size());
        std::memcpy (a->low.data(), lm.getData(), lm.getSize());
        for (auto& y : a->low) if (! std::isfinite (y)) y = 0.0f;
        a->lowHz = x.getDoubleAttribute ("lowHz", 0.0);
    }
    return a;
}

} // namespace skweepy::star::match
