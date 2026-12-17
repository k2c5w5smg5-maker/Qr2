// Songbird: turning a recording into MIDI. Open (or drop) a voice memo, a hummed idea or a sung take, and Songbird writes its notes.
// It reads WAV, AIFF, FLAC, Ogg and MP3 everywhere; M4A / AAC (iPhone voice memos) through the system on a Mac, and through ffmpeg,
// when it is installed, anywhere else. The take is listened to as a whole, offline, so it can do what the live tracker cannot:
//   - find the singer's own tuning (most people sing a little sharp or flat of A = 440) and correct for it before rounding to notes,
//   - split repeated notes on their attacks, and leave out the scoops and slides between notes,
//   - snap to the key and scale set on the Play page (Chromatic leaves every note as sung), and keep its octave and transpose,
//   - optionally line the notes up to a grid at a tempo.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

#include "SongDsp.h"
#include "SongEngine.h"

namespace skweepy::song
{

struct FileNote { double start = 0.0, length = 0.0; int note = 60, velocity = 100; };

struct FileResult
{
    std::vector<FileNote> notes;
    double seconds = 0.0;
    float tuningCents = 0.0f;           // how far the singer sat from A = 440 (positive: sharp)
    juce::String source, error;
    bool ok() const                     { return error.isEmpty(); }
};

// ---- reading ----------------------------------------------------------------------------------------------------------------------
inline juce::StringArray recordingExtensions()  { return { "wav", "aif", "aiff", "flac", "ogg", "mp3", "m4a", "aac", "mp4", "caf" }; }
inline bool looksLikeRecording (const juce::String& path)
{
    return recordingExtensions().contains (juce::File (path).getFileExtension().trimCharactersAtStart (".").toLowerCase());
}

inline juce::File findFfmpeg()
{
    for (auto dir : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), juce::String (juce::File::getSeparatorString()) == "\\" ? ";" : ":", {}))
    {
        for (auto name : { "ffmpeg", "ffmpeg.exe" })
        {
            auto f = juce::File (dir).getChildFile (name);
            if (dir.isNotEmpty() && f.existsAsFile()) return f;
        }
    }
    for (auto p : { "/opt/homebrew/bin/ffmpeg", "/usr/local/bin/ffmpeg", "/usr/bin/ffmpeg", "C:\\ffmpeg\\bin\\ffmpeg.exe" })
        if (juce::File (p).existsAsFile()) return juce::File (p);
    return {};
}

// Reads a whole recording as mono. Returns an empty buffer (and the reason in error) when it cannot.
inline std::vector<float> readRecording (const juce::File& file, double& rate, juce::String& error)
{
    std::vector<float> mono;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    juce::File temp;
    if (reader == nullptr && file.existsAsFile())
    {
        // no reader in this system for the format (AAC outside a Mac, say): try ffmpeg
        auto ff = findFfmpeg();
        if (ff.existsAsFile())
        {
            temp = juce::File::createTempFile (".wav");
            juce::ChildProcess cp;
            if (cp.start (juce::StringArray { ff.getFullPathName(), "-loglevel", "error", "-y", "-i", file.getFullPathName(), "-ac", "1", temp.getFullPathName() }))
            {
                cp.waitForProcessToFinish (120000);
                reader.reset (fm.createReaderFor (temp));
            }
        }
    }
    if (reader == nullptr)
    {
        error = ! file.existsAsFile() ? "That file is not there."
              : "Songbird can't read this kind of file on this computer. Save it as WAV, AIFF, FLAC or MP3"
                + juce::String (juce::SystemStats::getOperatingSystemType() & juce::SystemStats::MacOSX ? "." : ", or install ffmpeg to open M4A files.");
        temp.deleteFile();
        return mono;
    }
    const auto len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0 * 20.0));   // up to 20 minutes
    juce::AudioBuffer<float> buf ((int) reader->numChannels, std::max (1, len));
    reader->read (&buf, 0, len, 0, true, true);
    rate = reader->sampleRate;
    mono.assign ((size_t) len, 0.0f);
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* d = buf.getReadPointer (ch);
        for (int i = 0; i < len; ++i) mono[(size_t) i] += d[i] / (float) buf.getNumChannels();
    }
    reader.reset();
    temp.deleteFile();
    if (len <= 0) error = "That recording is empty.";
    return mono;
}

// ---- listening ----------------------------------------------------------------------------------------------------------------------
// Uses the Play page's settings: the range (lowest and highest note), tracking, threshold, key and scale, octave, transpose, the
// velocity settings. progress (0..1) and cancel may be null.
inline FileResult transcribe (const std::vector<float>& mono, double rate, const Params& p, std::atomic<float>* progress = nullptr,
                              const std::atomic<bool>* cancel = nullptr)
{
    FileResult r;
    r.seconds = rate > 0 ? (double) mono.size() / rate : 0.0;
    if (mono.empty() || rate <= 0) { r.error = "Nothing to listen to.";  return r; }

    // 1. the pitch of every 5 ms or so, with how clear it is and how loud
    struct Fr { double t; float note, clarity, db; };
    std::vector<Fr> fr;
    dsp::Analyser an;
    an.prepare (rate);
    an.setRange (dsp::hzFromMidi (p.lowNote - 3.0f), dsp::hzFromMidi (p.highNote + 3.0f));
    an.setThreshold (0.22f - 0.12f * p.tracking);
    // the recording's own level: the threshold is taken relative to its loudest moments, so quiet phone recordings still work
    float peak = 0.0f;
    for (float x : mono) peak = std::max (peak, std::abs (x));
    const float norm = peak > 1.0e-5f ? 0.5f / peak : 1.0f;
    const double lat = an.latencySamples();
    for (size_t i = 0; i < mono.size(); ++i)
    {
        if (an.push (mono[i] * norm))
        {
            const auto& f = an.frame();
            fr.push_back ({ ((double) i - lat) / rate, f.hz > 0.0f ? f.note : 0.0f, f.clarity, f.levelDb });
        }
        if ((i & 16383) == 0)
        {
            if (progress != nullptr) progress->store (0.8f * (float) i / (float) mono.size());
            if (cancel != nullptr && cancel->load()) { r.error = "Stopped.";  return r; }
        }
    }
    if (fr.empty()) { r.error = "Too short to hear any notes.";  return r; }

    // 2. which frames are sung: loud enough (the threshold, against the take's loudest frames), clear enough, in range
    std::vector<float> dbs;
    for (auto& f : fr) dbs.push_back (f.db);
    std::vector<float> sorted = dbs;
    std::sort (sorted.begin(), sorted.end());
    const float loudest = sorted[(size_t) ((double) (sorted.size() - 1) * 0.97)];
    const float gate = std::max (loudest - 30.0f, loudest + (p.thresholdDb + 45.0f) * 0.5f - 30.0f);
    const float clarityNeeded = 0.35f + 0.35f * p.tracking;
    std::vector<char> voiced (fr.size(), 0);
    for (size_t i = 0; i < fr.size(); ++i)
        voiced[i] = fr[i].note > 0.0f && fr[i].db > gate && fr[i].clarity >= clarityNeeded
                    && fr[i].note >= p.lowNote - 1.5f && fr[i].note <= p.highNote + 1.5f;

    // 3. the singer's tuning: the average of how far each sung frame sits from the nearest note (a circular mean, weighted by level)
    double sx = 0.0, sy = 0.0;
    for (size_t i = 0; i < fr.size(); ++i)
        if (voiced[i])
        {
            const double frac = fr[i].note - std::floor (fr[i].note), w = std::pow (10.0, (fr[i].db - loudest) / 20.0);
            sx += w * std::cos (2.0 * juce::MathConstants<double>::pi * frac);  sy += w * std::sin (2.0 * juce::MathConstants<double>::pi * frac);
        }
    double off = std::atan2 (sy, sx) / (2.0 * juce::MathConstants<double>::pi);
    if (off > 0.5) off -= 1.0;
    if (off < -0.5) off += 1.0;
    r.tuningCents = (float) (off * 100.0);

    // 4. the pitch, corrected and smoothed (a median of five frames)
    std::vector<float> pc (fr.size(), 0.0f);
    for (size_t i = 0; i < fr.size(); ++i)
    {
        if (! voiced[i]) continue;
        float w[5]; int n = 0;
        for (int k = -2; k <= 2; ++k)
        {
            const auto j = (int) i + k;
            if (j >= 0 && j < (int) fr.size() && voiced[(size_t) j]) w[n++] = fr[(size_t) j].note;
        }
        std::nth_element (w, w + n / 2, w + n);
        pc[i] = w[n / 2] - (float) off;
    }

    // 5. notes: a run of sung frames, split where the pitch settles on another note for 40 ms, or where a new attack comes
    const double hopSec = fr.size() > 1 ? (fr.back().t - fr.front().t) / (double) (fr.size() - 1) : 0.005;
    const int settle = std::max (2, (int) std::lround (0.040 / hopSec)), gap = std::max (2, (int) std::lround (0.035 / hopSec));
    const float stick = 0.5f + p.stickiness / 100.0f;
    struct Seg { size_t a, b; };
    std::vector<Seg> segs;
    size_t i = 0;
    while (i < fr.size())
    {
        if (! voiced[i]) { ++i; continue; }
        const size_t a = i;
        size_t lastIn = i, next = fr.size();
        float centre = pc[i], segPeak = fr[i].db, dip = fr[i].db;
        int away = 0, quiet = 0;
        size_t firstAway = 0;
        for (size_t j = i + 1; j < fr.size(); ++j)
        {
            if (! voiced[j]) { if (++quiet > gap) { next = j;  break; }  continue; }
            quiet = 0;
            if (j - a < (size_t) settle) centre = 0.5f * (centre + pc[j]);   // the start of a note: let it find itself
            if (std::abs (pc[j] - std::round (centre)) > stick)
            {
                if (away++ == 0) firstAway = j;
                if (away >= settle) { next = firstAway;  break; }             // it has settled somewhere else: a new note
                continue;
            }
            away = 0;
            // a new attack on the same note: the level dipped 9 dB under this note's peak, then came back up 6 dB
            dip = std::min (dip, fr[j].db);
            if (segPeak - dip > 9.0f && fr[j].db - dip > 6.0f && j > a + (size_t) settle) { next = j;  break; }
            if (fr[j].db > segPeak) { segPeak = fr[j].db;  dip = segPeak; }
            lastIn = j;
        }
        segs.push_back ({ a, lastIn + 1 });
        i = std::max (next, lastIn + 1);
    }

    // 6. each note's pitch (the middle of it), level and timing; scoops under 60 ms are left out
    const auto mask = scaleInfo (std::clamp (p.scale, 0, numScales - 1)).mask;
    for (const auto& s : segs)
    {
        const double t0 = fr[s.a].t, t1 = fr[s.b - 1].t + hopSec;
        if (t1 - t0 < 0.060) continue;
        std::vector<float> ps;
        float top = -120.0f;
        const size_t len = s.b - s.a, from = s.a + len / 5, to = s.b - len / 5;
        for (size_t k = from; k < std::max (to, from + 1); ++k) if (voiced[k]) ps.push_back (pc[k]);
        for (size_t k = s.a; k < s.b; ++k) top = std::max (top, fr[k].db);
        if (ps.empty()) continue;
        std::nth_element (ps.begin(), ps.begin() + (long) ps.size() / 2, ps.end());
        int note = (int) std::lround (ps[ps.size() / 2]);
        if (p.scale != 0)                                            // into the key: the nearest scale note (the lower one on a tie)
        {
            for (int d = 0; d <= 6; ++d)
            {
                auto in = [&] (int n) { return (mask >> (((n - p.root) % 12 + 12) % 12)) & 1; };
                if (in (note - d)) { note -= d;  break; }
                if (in (note + d)) { note += d;  break; }
            }
        }
        note = std::clamp (note + 12 * p.octave + p.transpose, 0, 127);
        const float t = std::clamp ((top - (loudest - 30.0f)) / 30.0f, 0.0f, 1.0f);
        const float v = (float) p.fixedVel / 127.0f * (1.0f - p.velSens) + (0.15f + 0.85f * std::sqrt (t)) * p.velSens;
        r.notes.push_back ({ std::max (0.0, t0), t1 - std::max (0.0, t0), note, std::clamp ((int) std::lround (v * 127.0f), 1, 127) });
    }
    // scoops and fall-offs: a blip under 90 ms that runs straight into (or out of) a note a step or two away belongs to that note
    for (bool changed = true; changed;)
    {
        changed = false;
        for (size_t k = 0; k < r.notes.size(); ++k)
        {
            auto& n = r.notes[k];
            if (n.length >= 0.090) continue;
            const bool into = k + 1 < r.notes.size() && r.notes[k + 1].start - (n.start + n.length) < 0.025 && std::abs (r.notes[k + 1].note - n.note) <= 2;
            const bool outOf = k > 0 && n.start - (r.notes[k - 1].start + r.notes[k - 1].length) < 0.025 && std::abs (r.notes[k - 1].note - n.note) <= 2;
            if (into)       { auto& m = r.notes[k + 1];  m.length += m.start - n.start;  m.start = n.start;  m.velocity = std::max (m.velocity, n.velocity); }
            else if (outOf) { auto& m = r.notes[k - 1];  m.length = n.start + n.length - m.start; }
            else continue;
            r.notes.erase (r.notes.begin() + (long) k);  changed = true;  break;
        }
    }
    if (progress != nullptr) progress->store (1.0f);
    if (r.notes.empty()) r.error = "No notes heard. Try a louder take, or a lower Tracking.";
    return r;
}

// ---- writing --------------------------------------------------------------------------------------------------------------------------
// The notes as a MIDI file at a tempo; grid in beats (0.25 = sixteenths, 0 = as played).
inline juce::MidiFile toMidiFile (const FileResult& r, double bpm, double grid, int channel)
{
    const int tpq = 960;
    juce::MidiMessageSequence seq;
    auto tempo = juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / std::max (20.0, bpm)));
    tempo.setTimeStamp (0);  seq.addEvent (tempo);
    auto name = juce::MidiMessage::textMetaEvent (3, "Songbird" + (r.source.isNotEmpty() ? juce::String (" - ") + r.source : juce::String()));
    name.setTimeStamp (0);  seq.addEvent (name);
    const double perSec = bpm / 60.0;
    double lastEnd = 0.0;
    for (const auto& n : r.notes)
    {
        double a = n.start * perSec, b = (n.start + n.length) * perSec;
        if (grid > 0.0)
        {
            a = std::round (a / grid) * grid;
            b = std::max (a + grid, std::round (b / grid) * grid);
        }
        a = std::max (a, 0.0);
        if (b - a < 0.02) b = a + 0.02;
        lastEnd = std::max (lastEnd, b);
        seq.addEvent (juce::MidiMessage::noteOn (channel, n.note, (juce::uint8) n.velocity), a * tpq);
        seq.addEvent (juce::MidiMessage::noteOff (channel, n.note), b * tpq - 1);
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);
    return mf;
}

inline bool writeMidiFile (const FileResult& r, const juce::File& out, double bpm, double grid, int channel)
{
    auto mf = toMidiFile (r, bpm, grid, channel);
    out.deleteFile();
    juce::FileOutputStream os (out);
    return os.openedOk() && mf.writeTo (os);
}

inline juce::String fileNoteName (int n)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}

} // namespace skweepy::song
