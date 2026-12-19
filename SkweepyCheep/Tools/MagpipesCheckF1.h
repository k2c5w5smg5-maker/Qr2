// The Magpipes check tool, package F1: From Audio's wavetable, its Tone / Hits split and its preview inside the plug-in.
// - a wavetable from a saw has frames that are that saw; one from a sine turning into a saw goes from one to the other
// - made by the processor it lands in the oscillator chosen, sounds, and comes back with the project and with a user preset
// - noise, a part too short and silence give a plain message and change nothing
// - the split: a sine with clicks gives the sine to Tone and the clicks to Hits, and the two add up to the recording
// - the preview: it is added to the output, stops at its end, at STOP, at a preset load and when the transport moves, is
//   silent when stopped, plays a file read at another rate at the host's rate, and is never saved
// - nothing allocates on the audio thread while the preview plays or right after a table comes in
// - the From Audio tab's new controls (Use, the oscillator, MAKE WAVETABLE, play and stop) do what they say
// With SKWEEPY_B8_SHOTS=<folder> it also writes f1_from_audio_1560.png (the picture in docs/screens/magpipes-from-audio.png).
#pragma once

#include <atomic>
#include <cstdlib>
#include <new>

#include "MagpipesCheckUi.h"

// ---- counting allocations made on a thread that asks for it (the check tool's own operator new: this header is in one file only)
namespace f1alloc
{
    inline thread_local bool watching = false;
    inline std::atomic<int> count { 0 };
}
#if defined (__GNUC__) && ! defined (__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wmismatched-new-delete"      // new is malloc and delete is free here: they match
#endif
void* operator new (std::size_t n)
{
    if (f1alloc::watching) f1alloc::count.fetch_add (1);
    if (void* p = std::malloc (n > 0 ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n)                     { return ::operator new (n); }
void operator delete (void* p) noexcept                  { std::free (p); }
void operator delete[] (void* p) noexcept                { std::free (p); }
void operator delete (void* p, std::size_t) noexcept     { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept   { std::free (p); }
#if defined (__GNUC__) && ! defined (__clang__)
 #pragma GCC diagnostic pop
#endif

namespace magcheck
{

namespace f1
{
    // one cycle of a saw as a2::saw builds it (harmonics under 8 kHz at `hz`), frameSize samples
    inline std::vector<double> sawCycle (float hz)
    {
        std::vector<double> c ((size_t) skweepy::wt::frameSize, 0.0);
        for (int h = 1; h * hz < 8000.0f; ++h)
            for (int i = 0; i < skweepy::wt::frameSize; ++i) c[(size_t) i] += std::sin (6.283185307179586 * h * i / skweepy::wt::frameSize) / h;
        return c;
    }
    inline std::vector<double> sineCycle()
    {
        std::vector<double> c ((size_t) skweepy::wt::frameSize);
        for (int i = 0; i < skweepy::wt::frameSize; ++i) c[(size_t) i] = std::sin (6.283185307179586 * i / skweepy::wt::frameSize);
        return c;
    }
    // how alike a frame is to a cycle: their correlation (1: the same shape) and the largest difference once the size is matched
    inline double correlation (const float* f, const std::vector<double>& c, double* worst = nullptr)
    {
        double fc = 0, ff = 0, cc = 0;
        for (int i = 0; i < skweepy::wt::frameSize; ++i) { fc += f[i] * c[(size_t) i];  ff += (double) f[i] * f[i];  cc += c[(size_t) i] * c[(size_t) i]; }
        if (worst != nullptr)
        {
            const double g = cc > 0 ? fc / cc : 0.0, peak = std::sqrt (ff / skweepy::wt::frameSize) * 1.4142;
            *worst = 0.0;
            for (int i = 0; i < skweepy::wt::frameSize; ++i) *worst = std::max (*worst, std::abs (f[i] - g * c[(size_t) i]) / std::max (1.0e-9, peak));
        }
        return ff > 0 && cc > 0 ? fc / std::sqrt (ff * cc) : 0.0;
    }
    // the processor's From Audio jobs, waited for and taken in (as the screen's tick would)
    inline bool waitTools (StarProcessor& p, double seconds = 30.0)
    {
        const auto until = Time::getMillisecondCounterHiRes() + seconds * 1000.0;
        while ((p.isMakingWavetable() || p.isPreviewPending()) && Time::getMillisecondCounterHiRes() < until) Thread::sleep (5);
        p.collectFromAudioTools();
        return ! p.isMakingWavetable() && ! p.isPreviewPending();
    }
    // blocks of silence-in through the processor (no notes), kept; `watch` counts allocations inside processBlock
    struct Run
    {
        StarProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        int allocations = 0;
        explicit Run (StarProcessor& proc, double rate = sr) : p (proc) { p.setPlayConfigDetails (0, 2, rate, block);  p.prepareToPlay (rate, block); }
        void blocks (int count, bool watch = false, MidiBuffer* first = nullptr)
        {
            AudioBuffer<float> b (2, block);
            MidiBuffer none;
            for (int k = 0; k < count; ++k)
            {
                b.clear();
                auto& midi = (k == 0 && first != nullptr) ? *first : none;
                if (watch) { f1alloc::count.store (0);  f1alloc::watching = true; }
                p.processBlock (b, midi);
                if (watch) { f1alloc::watching = false;  allocations += f1alloc::count.load(); }
                midi.clear();
                const int start = out.getNumSamples();
                out.setSize (2, start + block, true);
                out.copyFrom (0, start, b, 0, 0, block);  out.copyFrom (1, start, b, 1, 0, block);
            }
        }
        float peakFrom (int sample) const { return sample < out.getNumSamples() ? out.getMagnitude (sample, out.getNumSamples() - sample) : 0.0f; }
    };
    struct HeadAt final : AudioPlayHead
    {
        bool playing = false;
        Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (120.0);  info.setIsPlaying (playing);  info.setPpqPosition (0.0);
            return info;
        }
    };
    inline AudioBuffer<float> noise (double seconds, double rate, float level)
    {
        Random r (7);
        AudioBuffer<float> b (2, (int) (seconds * rate));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, level * (r.nextFloat() * 2.0f - 1.0f));
        return b;
    }
}

inline void fromAudioToolChecks()
{
    std::cout << "---- F1: From Audio's wavetable, the Tone / Hits split and the preview in the plug-in" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_f1_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();

    // ---- the wavetable from a saw: every frame is the saw
    const auto saw = a9::saw (110.0f, 2.0, [] (double) { return 1.0f; });
    {
        const auto t0 = Time::getMillisecondCounterHiRes();
        const auto t = match::makeTable (saw.getReadPointer (0), saw.getReadPointer (1), saw.getNumSamples(), sr, "saw");
        const double ms = Time::getMillisecondCounterHiRes() - t0;
        const auto ideal = f1::sawCycle (110.0f);
        double least = 1.0, worst = 0.0;
        for (int k = 0; k < t.frames; ++k)
        {
            double w = 0.0;
            least = std::min (least, f1::correlation (t.data.data() + (size_t) k * skweepy::wt::frameSize, ideal, &w));
            worst = std::max (worst, w);
        }
        float peak = 0.0f;  double dc = 0.0;
        for (int i = 0; i < skweepy::wt::frameSize; ++i) { peak = std::max (peak, std::abs (t.data[(size_t) i]));  dc += t.data[(size_t) i]; }
        float top = 0.0f;
        for (float x : t.data) top = std::max (top, std::abs (x));
        say ("a saw at 110 Hz, 2 s: \"" + t.message + "\" in " + String (ms, 0) + " ms; " + String (t.frames) + " frames, each against the saw: correlation at least "
             + String (least, 6) + ", largest difference " + String (worst * 100.0, 2) + " % of its size; loudest sample " + String (top, 3) + ", DC " + String (dc / skweepy::wt::frameSize, 6));
        check (t.ok && t.frames == match::maxTableFrames && t.note == 45 && least > 0.9995 && worst < 0.02 && std::abs (top - 0.95f) < 1.0e-4f && std::abs (dc / skweepy::wt::frameSize) < 1.0e-6,
               "F1: a wavetable from a saw (110 Hz) has 64 frames, each one cycle of that saw (correlation over 0.9995), with no DC and its loudest sample at 0.95");
    }
    {   // a sine that turns into a saw over two seconds: the frames go from one to the other
        const int n = (int) (2.0 * sr);
        AudioBuffer<float> morph (2, n);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr, x = t / 2.0;
            double s = 0.0;
            for (int h = 1; h * 110.0 < 8000.0; ++h) s += std::sin (6.283185307179586 * h * 110.0 * t) / h;
            morph.setSample (0, i, (float) (0.3 * ((1.0 - x) * std::sin (6.283185307179586 * 110.0 * t) + x * s)));
        }
        morph.copyFrom (1, 0, morph, 0, 0, n);
        const auto t = match::makeTable (morph.getReadPointer (0), morph.getReadPointer (1), n, sr, "morph");
        const auto sine = f1::sineCycle(), sawC = f1::sawCycle (110.0f);
        const double firstSine = t.ok ? f1::correlation (t.data.data(), sine) : 0.0, firstSaw = t.ok ? f1::correlation (t.data.data(), sawC) : 1.0;
        const auto* last = t.ok ? t.data.data() + (size_t) (t.frames - 1) * skweepy::wt::frameSize : nullptr;
        const double lastSaw = last != nullptr ? f1::correlation (last, sawC) : 0.0, lastSine = last != nullptr ? f1::correlation (last, sine) : 1.0;
        say ("a sine turning into a saw: frame 1 is like the sine " + String (firstSine, 4) + " (the saw " + String (firstSaw, 4) + "); frame " + String (t.frames)
             + " is like the saw " + String (lastSaw, 4) + " (the sine " + String (lastSine, 4) + ")");
        check (t.ok && firstSine > 0.98 && lastSaw > 0.98 && firstSine > firstSaw && lastSaw > lastSine,
               "the frames are spread over the part: from a sine turning into a saw, the first frame is the sine and the last the saw (Position moves through the recording)");
    }

    // ---- unpitched, too short, silent: a message and nothing made
    {
        const auto nz = f1::noise (1.0, sr, 0.3f);
        const auto a = match::makeTable (nz.getReadPointer (0), nz.getReadPointer (1), nz.getNumSamples(), sr, "noise");
        const auto b = match::makeTable (saw.getReadPointer (0), saw.getReadPointer (1), (int) (0.02 * sr), sr, "short");
        std::vector<float> zeros ((size_t) sr, 0.0f);
        const auto c = match::makeTable (zeros.data(), zeros.data(), (int) zeros.size(), sr, "silence");
        const auto d = match::makeTable (nullptr, nullptr, 0, sr, "nothing");
        say ("noise: \"" + a.message + "\"; 20 ms: \"" + b.message + "\"; silence: \"" + c.message + "\"; nothing: \"" + d.message + "\"");
        check (! a.ok && a.frames == 0 && a.data.empty() && a.message.contains ("pitch") && ! b.ok && b.message.contains ("short") && ! c.ok && c.message.contains ("Nothing")
                   && ! d.ok && d.message.isNotEmpty(),
               "noise gives \"no steady pitch\", 20 ms gives \"too short\", silence gives \"nothing to hear\": no wavetable, never a crash");
    }

    // ---- the processor: the table goes into the oscillator chosen, sounds, and comes back with the project and a user preset
    const auto sawFile = temp.getChildFile ("Saw Note.wav");
    const auto noiseFile = temp.getChildFile ("Hiss.wav");
    a9::writeAudio (sawFile, saw, sr);
    a9::writeAudio (noiseFile, f1::noise (1.0, sr, 0.3f), sr);
    {
        StarProcessor p;
        p.setUserPresetFolder (temp);
        const int userSlot = Tables::userIndex();
        p.makeWavetableFromAudio (sawFile, 0.0, 2.0, 0, match::partWhole, match::detailClean);   // Clean: the table alone (G1 checks Full)
        const bool busy = p.isMakingWavetable();
        const bool done = f1::waitTools (p);
        const auto* tab = p.getDisplayTable (0);
        const bool landed = done && p.wasWavetableFromAudioMade() && roundToInt (getParam (p, pid::osc (0, "table"))) == userSlot && tab != nullptr && tab->numFrames == match::maxTableFrames
                            && p.getUserWavetableName (0) == "Saw Note" && p.getWavetableFromAudioMessage().contains ("Osc 1") && p.getWavetableFromAudioRevision() == 1;
        say ("made by the processor: \"" + p.getWavetableFromAudioMessage() + "\" (" + p.getUserWavetableName (0) + ", " + String (tab != nullptr ? tab->numFrames : 0) + " frames)");
        const auto heard = a9::hear (p, 45);
        check (busy && landed && heard.finite && heard.peak > 0.01f && heard.peak < 1.0f,
               "MAKE WAVETABLE works in the background, then puts a 64-frame table into Osc 1 as its user wavetable, sets its Wavetable to the user slot, and it sounds");

        p.makeWavetableFromAudio (sawFile, 0.0, 2.0, 4, match::partTone, match::detailClean);   // Osc 5, which is off, from the tone
        f1::waitTools (p);
        const bool fifth = roundToInt (getParam (p, pid::osc (4, "table"))) == userSlot && p.getUserWavetableName (4) == "Saw Note (Tone)"
                           && p.getWavetableFromAudioMessage().contains ("is off") && p.getUserWavetableName (0) == "Saw Note";
        say ("into Osc 5 from the tone: \"" + p.getWavetableFromAudioMessage() + "\"");
        check (fifth, "the oscillator chooser is followed (Osc 5 here, from the tone part); an oscillator that is off is named in the message; Osc 1 keeps its table");

        // the project
        MemoryBlock state;
        p.getStateInformation (state);
        StarProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        const auto sameTable = [] (const Table* a, const Table* b)
        {
            if (a == nullptr || b == nullptr || a->numFrames != b->numFrames) return false;
            for (int f = 0; f < a->numFrames; ++f)
                for (int i = 0; i < skweepy::wt::mipSize (0); ++i) if (! a4::exact (a->data (f, 0)[i], b->data (f, 0)[i])) return false;
            return true;
        };
        const bool project = q.getUserWavetableName (0) == "Saw Note" && roundToInt (getParam (q, pid::osc (0, "table"))) == userSlot && sameTable (p.getDisplayTable (0), q.getDisplayTable (0))
                             && sameTable (p.getDisplayTable (4), q.getDisplayTable (4));
        // a user preset, loaded into a new instance
        const auto saved = p.saveUserPreset ("F1 Saw Table");
        StarProcessor r;
        r.setUserPresetFolder (temp);
        const bool preset = saved.wasOk() && r.loadUserPreset ("F1 Saw Table") && r.getUserWavetableName (0) == "Saw Note" && sameTable (p.getDisplayTable (0), r.getDisplayTable (0))
                            && roundToInt (getParam (r, pid::osc (0, "table"))) == userSlot;
        check (project && preset, "the table comes back exactly with the project (state save and restore) and with a user preset loaded into a new instance");

        // noise and a too-short part: a message, and the oscillator keeps what it had
        p.makeWavetableFromAudio (noiseFile, 0.0, 1.0, 0);
        f1::waitTools (p);
        const auto noiseSaid = p.getWavetableFromAudioMessage();
        const bool keptAfterNoise = ! p.wasWavetableFromAudioMade() && p.getUserWavetableName (0) == "Saw Note" && sameTable (q.getDisplayTable (0), p.getDisplayTable (0));
        p.makeWavetableFromAudio (sawFile, 1.0, 1.02, 0);
        f1::waitTools (p);
        const auto shortSaid = p.getWavetableFromAudioMessage();
        p.makeWavetableFromAudio (temp.getChildFile ("not there.wav"), 0.0, 1.0, 0);
        f1::waitTools (p);
        const auto missingSaid = p.getWavetableFromAudioMessage();
        say ("noise: \"" + noiseSaid + "\"; 20 ms: \"" + shortSaid + "\"; a missing file: \"" + missingSaid + "\"");
        check (keptAfterNoise && noiseSaid.contains ("pitch") && shortSaid.contains ("short") && missingSaid.isNotEmpty() && p.getUserWavetableName (0) == "Saw Note",
               "from noise, a part too short or a missing file the processor says why and leaves the oscillator's table as it was");
    }

    // ---- the split: a sine with clicks
    {
        const int n = (int) (2.0 * sr);
        AudioBuffer<float> mix (2, n), clicks (2, n);
        clicks.clear();
        for (int at = (int) (0.1 * sr); at < n; at += (int) (0.25 * sr))
            for (int i = 0; i < 24 && at + i < n; ++i) clicks.setSample (0, at + i, 0.9f * std::exp (-i / 4.0f) * (i % 2 == 0 ? 1.0f : -1.0f));
        for (int i = 0; i < n; ++i) mix.setSample (0, i, 0.3f * (float) std::sin (6.283185307179586 * 440.0 * i / sr) + clicks.getSample (0, i));
        mix.copyFrom (1, 0, mix, 0, 0, n);
        AudioBuffer<float> tone (2, n), hits (2, n);
        const float* in[] = { mix.getReadPointer (0), mix.getReadPointer (1) };
        float* to[] = { tone.getWritePointer (0), tone.getWritePointer (1) };
        float* hi[] = { hits.getWritePointer (0), hits.getWritePointer (1) };
        const auto t0 = Time::getMillisecondCounterHiRes();
        hpss::split (in, 2, n, sr, to, hi);
        const double ms = Time::getMillisecondCounterHiRes() - t0;
        // the sine's share: each part projected on the 440 Hz sine and cosine (over whole cycles away from the ends)
        const auto sineEnergy = [&] (const AudioBuffer<float>& b)
        {
            double s = 0, c = 0;
            const int from = (int) (0.2 * sr), to2 = n - (int) (0.2 * sr);
            for (int i = from; i < to2; ++i) { s += b.getSample (0, i) * std::sin (6.283185307179586 * 440.0 * i / sr);  c += b.getSample (0, i) * std::cos (6.283185307179586 * 440.0 * i / sr); }
            const double len = to2 - from;
            return (s * s + c * c) * 4.0 / (len * len);              // amplitude squared
        };
        // the clicks' share: the energy left near each click once the part's own 440 Hz sine is taken out
        const auto clickEnergy = [&] (const AudioBuffer<float>& b)
        {
            double s = 0, c = 0;
            const int from = (int) (0.2 * sr), to2 = n - (int) (0.2 * sr);
            for (int i = from; i < to2; ++i) { s += b.getSample (0, i) * std::sin (6.283185307179586 * 440.0 * i / sr);  c += b.getSample (0, i) * std::cos (6.283185307179586 * 440.0 * i / sr); }
            s *= 2.0 / (to2 - from);  c *= 2.0 / (to2 - from);
            double e = 0;
            for (int at = (int) (0.1 * sr); at < n; at += (int) (0.25 * sr))
                for (int i = std::max (0, at - 240); i < std::min (n, at + 480); ++i)
                {
                    const double r = b.getSample (0, i) - s * std::sin (6.283185307179586 * 440.0 * i / sr) - c * std::cos (6.283185307179586 * 440.0 * i / sr);
                    e += r * r;
                }
            return e;
        };
        const double sT = sineEnergy (tone), sH = sineEnergy (hits), cT = clickEnergy (tone), cH = clickEnergy (hits);
        double err = 0, base = 0;
        for (int i = 0; i < n; ++i) { const double d = tone.getSample (0, i) + hits.getSample (0, i) - mix.getSample (0, i);  err += d * d;  base += (double) mix.getSample (0, i) * mix.getSample (0, i); }
        say ("split in " + String (ms, 0) + " ms: the sine's energy " + String (100.0 * sT / (sT + sH), 1) + " % in Tone; the clicks' energy " + String (100.0 * cH / (cT + cH), 1)
             + " % in Hits; tone + hits against the recording: " + String (Decibels::gainToDecibels ((float) std::sqrt (err / base)), 1) + " dB");
        check (sT / (sT + sH) > 0.9 && cH / (cT + cH) > 0.8 && std::sqrt (err / base) < 1.0e-3,
               "the Tone / Hits split (median filters on a short-time spectrum): a sine with clicks puts most of the sine in Tone and most of the clicks in Hits, and Tone + Hits is the recording");

        // the clip-level call, and the lean of the matching from Hits
        match::Clip clip;
        clip.rate = sr;
        clip.left.assign (mix.getReadPointer (0), mix.getReadPointer (0) + n);
        clip.right = clip.left;
        const auto whole = match::partOf (clip, match::partWhole), hitsClip = match::partOf (clip, match::partHits);
        bool same = whole.left == clip.left, hitsMatch = hitsClip.size() == n;
        for (int i = 0; i < n && hitsMatch; i += 97) hitsMatch = std::abs (hitsClip.left[(size_t) i] - hits.getSample (0, i)) < 1.0e-6f;
        const auto fa = match::analyse (clip).f, fh = match::analyse (hitsClip).f;
        const auto plain = match::distance (fa, fh), asWhole = match::distance (fa, fh, match::leanFor (match::partWhole)), asTone = match::distance (fa, fh, match::leanFor (match::partTone));
        const auto lean = match::leanFor (match::partHits);
        check (same && hitsMatch && a4::exact (plain, asWhole) && a4::exact (plain, asTone) && lean.envelope > 1.0f && lean.noise > 1.0f && lean.pitch < 1.0f,
               "Use: Whole leaves the recording as it is and Hits gives the split's hits; matching from Whole or Tone measures exactly as before, from Hits it weighs the envelope and noise more and the pitch less");
    }
    {   // MAKE SOUNDS from the hits of a pluck: a burst of noise, then a saw that dies away
        const int n = (int) (0.8 * sr);
        AudioBuffer<float> pluck (2, n);
        Random r (3);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            double x = 0.0;
            for (int h = 1; h * 110.0 < 8000.0; ++h) x += std::sin (6.283185307179586 * h * 110.0 * t) / h;
            const double burst = t < 0.015 ? (r.nextFloat() * 2.0f - 1.0f) * 0.8 : 0.0;
            pluck.setSample (0, i, (float) (0.3 * x * std::exp (-t / 0.15) + burst));
        }
        pluck.copyFrom (1, 0, pluck, 0, 0, n);
        const auto pluckFile = temp.getChildFile ("Pluck.wav");
        a9::writeAudio (pluckFile, pluck, sr);
        StarProcessor p;
        match::Settings whole, hits;
        whole.seed = hits.seed = 5;
        hits.part = match::partHits;
        const auto t0 = Time::getMillisecondCounterHiRes();
        const auto a = match::make (pluckFile, 0.0, 0.8, p.getFactoryPresets(), whole);
        const auto b = match::make (pluckFile, 0.0, 0.8, p.getFactoryPresets(), hits);
        const auto clip = match::readClip (pluckFile, 0.0, 0.8);
        const auto fw = match::analyse (clip).f, fh = match::analyse (match::partOf (clip, match::partHits)).f;
        const auto first = [&p] (const match::Result& x) { return x.nearest.empty() ? String ("none") : String (p.getFactoryPresets()[(size_t) x.nearest[0].preset].name); };
        say ("a pluck, both in " + String ((Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) + " s: from Whole \"" + a.message + "\" nearest " + first (a) + "; from Hits \""
             + b.message + "\" nearest " + first (b) + "; noise " + String (fw[match::fNoise], 2) + " (whole) against " + String (fh[match::fNoise], 2) + " (hits)");
        check (a.ok && b.ok && b.range.length() > 0.79 && fh[match::fNoise] > fw[match::fNoise],
               "MAKE SOUNDS from Use: Hits measures the hits alone (noisier than the whole pluck) and still gives four sounds");
    }

    // ---- the preview, played by the processor
    {
        StarProcessor p;
        f1::Run run (p);
        run.blocks (4);
        const bool quietFirst = run.peakFrom (0) <= 0.0f;
        // a buffer read at 44.1 kHz from a file: played at the host's 48 kHz
        AudioBuffer<float> tone44 (2, (int) (0.5 * 44100.0));
        for (int i = 0; i < tone44.getNumSamples(); ++i) tone44.setSample (0, i, 0.25f * (float) std::sin (6.283185307179586 * 441.0 * i / 44100.0));
        tone44.copyFrom (1, 0, tone44, 0, 0, tone44.getNumSamples());
        const auto file44 = temp.getChildFile ("Tone 441.wav");
        a9::writeAudio (file44, tone44, 44100.0);
        p.previewFromAudio (file44, 0.0, 0.5);
        const bool pending = p.isPreviewPending() || p.isPreviewPlaying();
        f1::waitTools (p);
        const bool playing = p.isPreviewPlaying() && p.getPreviewMessage().isEmpty();
        const int start = run.out.getNumSamples();
        run.blocks (24, true);
        const int playedAllocations = run.allocations;
        // what came out against the 441 Hz tone at 48 kHz: the level and the pitch (rising zero crossings, placed between samples)
        int crossings = 0;
        double firstX = -1.0, lastX = -1.0;
        for (int i = start + 600; i < run.out.getNumSamples(); ++i)
            if (const float a = run.out.getSample (0, i - 1), b = run.out.getSample (0, i); a <= 0.0f && b > 0.0f)
            {
                const double x = (i - 1) + (double) (-a / (b - a));
                if (firstX < 0.0) firstX = x;
                lastX = x;
                ++crossings;
            }
        const double heardHz = crossings > 1 && lastX > firstX ? (crossings - 1) * sr / (lastX - firstX) : 0.0;
        const float level = run.out.getMagnitude (0, start + 600, run.out.getNumSamples() - start - 600);
        const double at = p.getPreviewSeconds();
        // G2: the preview is matched to the loudness target (-14 LUFS): this tone reads -12.7 LUFS, so it comes down about 1.3 dB
        const float matched = 0.25f * std::pow (10.0f, p.getPreviewMatchDb() / 20.0f);
        say ("preview of a 441 Hz tone read at 44.1 kHz: heard at " + String (heardHz, 2) + " Hz, peak " + String (level, 3) + " (the file's 0.250 matched by "
             + String (p.getPreviewMatchDb(), 2) + " dB to " + String (matched, 3) + "); " + String (at, 3) + " s played after 24 blocks; "
             + String (playedAllocations) + " allocations in those blocks");
        check (quietFirst && pending && playing && std::abs (heardHz - 441.0) < 0.5 && std::abs (level - matched) < 0.01f && std::abs (p.getPreviewMatchDb() + 1.27f) < 0.3f
                   && std::abs (at - 24.0 * block / sr) < 1.0e-6,
               "the preview is read in the background, resampled to the host's rate, matched to the loudness target and added to the plug-in's output (a 441 Hz tone from a 44.1 kHz file plays at 441 Hz at 48 kHz)");
        run.blocks ((int) (0.6 * sr / block));
        const bool endedItself = ! p.isPreviewPlaying() && run.peakFrom (run.out.getNumSamples() - 20 * block) <= 0.0f;
        // STOP: a short fade, then silence
        auto again = match::previewOf (match::readClip (file44, 0.0, 0.5), sr);
        p.playPreviewBuffer (std::move (again));
        run.blocks (10);
        p.stopPreview();
        run.blocks (1);
        const int afterStop = run.out.getNumSamples();
        run.blocks (10, true);
        const bool stopped = ! p.isPreviewPlaying() && run.peakFrom (afterStop) <= 0.0f;
        // a preset load stops it
        p.playPreviewBuffer (match::previewOf (match::readClip (file44, 0.0, 0.5), sr));
        run.blocks (4);
        p.loadFactoryPreset (3);
        run.blocks (2);
        const bool presetStops = ! p.isPreviewPlaying();
        // the host's transport starting stops it
        f1::HeadAt head;
        p.setPlayHead (&head);
        p.initPatch();
        run.blocks (2);
        p.playPreviewBuffer (match::previewOf (match::readClip (file44, 0.0, 0.5), sr));
        run.blocks (3);
        const bool stillOn = p.isPreviewPlaying();
        head.playing = true;
        run.blocks (2);
        const bool transportStops = stillOn && ! p.isPreviewPlaying();
        p.setPlayHead (nullptr);
        // never saved: the state while it plays is the state without it
        MemoryBlock without, with;
        p.getStateInformation (without);
        p.playPreviewBuffer (match::previewOf (match::readClip (file44, 0.0, 0.5), sr));
        run.blocks (2);
        p.getStateInformation (with);
        const bool notSaved = p.isPreviewPlaying() && without == with;
        p.stopPreview();
        run.blocks (2);
        say ("ended by itself: " + String (endedItself ? "yes" : "no") + "; STOP: " + String (stopped ? "silent" : "NOT silent") + ", " + String (run.allocations - playedAllocations)
             + " allocations while stopped; preset load stops it: " + String (presetStops ? "yes" : "no") + "; transport start stops it: " + String (transportStops ? "yes" : "no"));
        check (endedItself && stopped && presetStops && transportStops && notSaved,
               "the preview stops at its end, at STOP (silent after a 5 ms fade), at a preset load and when the transport starts, and it is never in the saved state");
        check (playedAllocations == 0 && run.allocations == 0,
               "nothing allocates on the audio thread while the preview plays or after it stops (counted inside processBlock)");

        // a table arriving while a note plays: the audio thread allocates nothing, and keeps playing
        f1::Run notes (p);
        MidiBuffer on;
        on.addEvent (MidiMessage::noteOn (1, 45, (uint8) 100), 0);
        notes.blocks (8, false, &on);
        p.makeWavetableFromAudio (sawFile, 0.0, 2.0, 0);
        f1::waitTools (p);
        notes.allocations = 0;
        const int from = notes.out.getNumSamples();
        notes.blocks (16, true);
        float pk = 0.0f;  bool fin = true;
        for (int c = 0; c < 2; ++c) for (int i = from; i < notes.out.getNumSamples(); ++i) { fin = fin && std::isfinite (notes.out.getSample (c, i));  pk = std::max (pk, std::abs (notes.out.getSample (c, i))); }
        check (notes.allocations == 0 && fin && pk > 0.01f && roundToInt (getParam (p, pid::osc (0, "table"))) == Tables::userIndex(),
               "a wavetable taken in while a note plays: the note goes on with it, and the audio thread allocates nothing (" + String (notes.allocations) + " allocations)");
    }

    // ---- the screen: Use, the oscillator, MAKE WAVETABLE, play and stop
    {
        StarProcessor p;
        p.setUserPresetFolder (temp);
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::SidePanel*> panels;
        if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
        if (ed == nullptr || panels.size() != 1) { check (false, "F1: the editor holds one side panel");  temp.deleteRecursively();  return; }
        auto* sp = panels[0];
        auto* fa = &sp->audio;
        const auto refresh = [&] { ed->refreshForTests();  ed->refreshForTests(); };
        ed->setSidePanel (true, StarEditor::sideFromAudio);
        refresh();
        const bool controls = b8::shownIn (fa->use, ed) && fa->use.getNumItems() == match::numParts && fa->use.getText() == "Whole" && b8::shownIn (fa->oscPick, ed)
                              && fa->oscPick.getNumItems() == numWt && fa->oscPick.getText() == "Osc 1" && b8::shownIn (fa->makeTable, ed) && ! fa->makeTable.isEnabled()
                              && b8::shownIn (fa->play, ed) && b8::shownIn (fa->stop, ed) && ! fa->stop.isEnabled();
        bool inside = true;
        for (Component* c : { (Component*) &fa->use, (Component*) &fa->oscPick, (Component*) &fa->makeTable, (Component*) &fa->play, (Component*) &fa->stop, (Component*) fa->variant[3] })
            inside = inside && fa->getLocalBounds().contains (c->getBounds());
        check (controls && inside, "FROM AUDIO shows Use (Whole, Tone, Hits), the oscillator chooser (Osc 1 to 8, Osc 1 first), MAKE WAVETABLE (off until a file is loaded), play and stop, all inside the tab");

        fa->loadFile (sawFile);
        fa->wave.setRange (0.0, 2.0);
        fa->oscPick.setSelectedId (2, sendNotificationSync);
        fa->use.setSelectedId (match::partTone + 1, sendNotificationSync);
        refresh();
        fa->makeTable.onClick();
        refresh();
        const bool working = p.isMakingWavetable() && ! fa->makeTable.isEnabled();
        const auto until = Time::getMillisecondCounterHiRes() + 30000.0;
        while (p.isMakingWavetable() && Time::getMillisecondCounterHiRes() < until) { Thread::sleep (5);  refresh(); }
        refresh();
        say ("the tab says: \"" + fa->tableSaid + "\"");
        check (working && roundToInt (getParam (p, pid::osc (1, "table"))) == Tables::userIndex() && p.getUserWavetableName (1) == "Saw Note (Tone)" && fa->tableSaid.contains ("Osc 2")
                   && fa->makeTable.isEnabled(),
               "MAKE WAVETABLE with Osc 2 and Use: Tone puts the tone's wavetable into Osc 2, and the tab says what it made");

        fa->loadFile (noiseFile);
        fa->makeTable.onClick();
        const auto until2 = Time::getMillisecondCounterHiRes() + 30000.0;
        while (p.isMakingWavetable() && Time::getMillisecondCounterHiRes() < until2) { Thread::sleep (5);  refresh(); }
        refresh();
        say ("from noise the tab says: \"" + fa->tableSaid + "\"");
        check (fa->tableSaid.contains ("pitch") && p.getUserWavetableName (1) == "Saw Note (Tone)", "MAKE WAVETABLE from noise: the tab says there is no steady pitch, and Osc 2 keeps its table");

        // play and stop, from the tab (the processor runs blocks as a host would)
        fa->loadFile (sawFile);
        fa->use.setSelectedId (match::partWhole + 1, sendNotificationSync);
        f1::Run run (p);
        fa->play.onClick();
        const auto until3 = Time::getMillisecondCounterHiRes() + 10000.0;
        while (p.isPreviewPending() && Time::getMillisecondCounterHiRes() < until3) Thread::sleep (5);
        refresh();
        run.blocks (20);
        refresh();
        const bool plays = p.isPreviewPlaying() && fa->play.getToggleState() && fa->stop.isEnabled() && run.peakFrom (0) > 0.05f;
        fa->stop.onClick();
        run.blocks (1);
        const int quietFrom = run.out.getNumSamples();
        run.blocks (8);
        refresh();
        check (plays && ! p.isPreviewPlaying() && ! fa->play.getToggleState() && ! fa->stop.isEnabled() && run.peakFrom (quietFrom) <= 0.0f,
               "the play button plays the chosen part through the plug-in (in any wrapper) and lights; stop stops it and the output is silent");

        // the picture for the guide
        if (const char* env = std::getenv ("SKWEEPY_B8_SHOTS"))
        {
            const File folder { String (env) };
            folder.createDirectory();
            StarProcessor q;
            q.loadFactoryPreset (9);
            Player t (q);
            t.on (45, 100);  t.run (4.0);  t.off (45);  t.run (2.0);
            const auto held = temp.getChildFile ("held note.wav");
            a9::writeAudio (held, t.out, sr);
            p.loadFactoryPreset (20);
            fa->loadFile (held);
            fa->wave.setRange (0.25, 2.75);
            fa->oscPick.setSelectedId (1, sendNotificationSync);
            fa->use.setSelectedId (match::partTone + 1, sendNotificationSync);
            fa->seedForTests = 11;
            fa->make.onClick();
            const auto until4 = Time::getMillisecondCounterHiRes() + 120000.0;
            while ((p.isMakingFromAudio() || p.getFromAudioRevision() == 0) && Time::getMillisecondCounterHiRes() < until4) { Thread::sleep (20);  refresh(); }
            refresh();
            fa->makeTable.onClick();
            while (p.isMakingWavetable() && Time::getMillisecondCounterHiRes() < until4) { Thread::sleep (5);  refresh(); }
            fa->variant[1]->onClick();
            fa->play.onClick();
            while (p.isPreviewPending() && Time::getMillisecondCounterHiRes() < until4) Thread::sleep (5);
            refresh();
            f1::Run shotRun (p);
            shotRun.blocks ((int) (0.9 * sr / block));
            refresh();
            const bool ok = b8::writeShot (*ed, folder, "f1_from_audio_1560.png", ed->getLocalBounds(), 1.0f)
                            && b8::writeShot (*ed, folder, "f1_from_audio_panel_2x.png", ed->getLocalArea (sp, sp->getLocalBounds()), 2.0f);
            p.stopPreview();
            say ("pictures of the FROM AUDIO tab in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
        }
        base.reset();
    }
    temp.deleteRecursively();
}

} // namespace magcheck
