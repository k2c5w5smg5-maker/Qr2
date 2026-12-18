// MAP (a MIDI controller, or a modulator, connected to any parameter), checked inside a real plug-in. Every check tool calls
// checkMap<ItsProcessor>() with its own check function and a few details about the plug-in: every parameter is known to the
// map and read through it, nothing changes while there are no routes, MIDI learn works and is heard at once, a modulator
// swings a parameter without moving its knob, the sound really changes, the plug-in's own modulators report, the routes are
// saved with the project and survive a preset, a control can be picked by touching it, and a full set of routes at tiny
// blocks stays clean. The processor needs a public  skweepy::map::ModMap modMap;  and nothing else.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "ModMap.h"

namespace mapcheck
{
using namespace juce;
using skweepy::map::ModMap;

struct Options
{
    String param;                                        // the id of a continuous parameter whose change is clearly heard ("": the first continuous one)
    bool synth = true;                                   // true: a held chord makes the sound; false: an effect, fed a test tone
    bool midi = true;                                    // the plug-in takes MIDI controllers (false: its ModMap was made with no MIDI input)
    std::function<void (AudioProcessor&)> loadPreset;    // loads some factory preset, to see the routes survive it (may be left empty)
    std::function<void (AudioProcessor&)> setup;         // gets a fresh instance ready to make sound, when it needs anything (may be left empty)
    int cc = 20;                                         // a controller the plug-in has no use of its own for; cc + 1 .. cc + 8 are used as well
    double sr = 48000.0;
    int block = 512;
};

// plays one instance block by block: a synth holds C3 + G3 (struck again every second), an effect gets a saw-ish tone with a pulse on it
struct Rig
{
    AudioProcessor& p;
    const Options& o;
    AudioBuffer<float> buf;
    MidiBuffer midi;                                     // what the next block gets besides the notes (controllers); emptied by run()
    double phase = 0.0;
    long long at = 0;
    bool finite = true;

    Rig (AudioProcessor& proc, const Options& opt, int largestBlock)
        : p (proc), o (opt), buf (jmax (2, proc.getTotalNumInputChannels(), proc.getTotalNumOutputChannels()), largestBlock)
    {
        p.setRateAndBufferSizeDetails (o.sr, largestBlock);
        p.prepareToPlay (o.sr, largestBlock);
    }

    const AudioBuffer<float>& run (int n)
    {
        buf.setSize (buf.getNumChannels(), n, false, false, true);
        buf.clear();
        if (o.synth && at % (long long) o.sr < n)
        {
            if (at > 0) { midi.addEvent (MidiMessage::noteOff (1, 48), 0);  midi.addEvent (MidiMessage::noteOff (1, 55), 0); }
            midi.addEvent (MidiMessage::noteOn (1, 48, (uint8) 100), jmin (1, n - 1));  midi.addEvent (MidiMessage::noteOn (1, 55, (uint8) 100), jmin (1, n - 1));
        }
        if (! o.synth)
            for (int i = 0; i < n; ++i)
            {
                phase += 165.0 / o.sr;  if (phase >= 1.0) phase -= 1.0;
                const double t = (double) (at + i) / o.sr;
                const float pulse = std::fmod (t, 0.5) < 0.25 ? 1.0f : 0.5f;
                const float v = (float) (0.25 * (2.0 * phase - 1.0) + 0.15 * std::sin (2.0 * MathConstants<double>::pi * 3.0 * phase)) * pulse;
                for (int ch = 0; ch < buf.getNumChannels(); ++ch) buf.setSample (ch, i, v);
            }
        p.processBlock (buf, midi);
        midi.clear();
        at += n;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i) if (! std::isfinite (buf.getSample (ch, i))) finite = false;
        return buf;
    }

    void runSeconds (double seconds, int n)   { for (int left = (int) (seconds * o.sr); left > 0; left -= n) run (jmin (n, left)); }

    AudioBuffer<float> render (double seconds, int n)
    {
        const int total = (int) (seconds * o.sr);
        AudioBuffer<float> out (2, total);
        for (int pos = 0; pos < total; pos += n)
        {
            const int len = jmin (n, total - pos);
            const auto& b = run (len);
            for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, b, ch, 0, len);
        }
        return out;
    }
};

inline double dB (double x)   { return 20.0 * std::log10 (jmax (x, 1.0e-12)); }

inline double rmsOf (const AudioBuffer<float>& a, const AudioBuffer<float>* minus = nullptr)
{
    double s = 0.0;  long long n = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const double v = (double) a.getSample (ch, i) - (minus != nullptr ? (double) minus->getSample (ch, i) : 0.0);
            s += v * v;  ++n;
        }
    return n > 0 ? std::sqrt (s / (double) n) : 0.0;
}

// how far apart two sounds are in level over time (dB, averaged over 50 ms windows): for a plug-in that is never the same twice
inline double levelTrackDistance (const AudioBuffer<float>& a, const AudioBuffer<float>& b, double sr)
{
    const int win = (int) (0.05 * sr);
    double sum = 0.0;  int count = 0;
    for (int pos = 0; pos + win <= jmin (a.getNumSamples(), b.getNumSamples()); pos += win)
    {
        const double la = dB (jmax ((double) a.getRMSLevel (0, pos, win), (double) a.getRMSLevel (1, pos, win)));
        const double lb = dB (jmax ((double) b.getRMSLevel (0, pos, win), (double) b.getRMSLevel (1, pos, win)));
        sum += std::abs (jmax (la, -90.0) - jmax (lb, -90.0));  ++count;
    }
    return count > 0 ? sum / count : 0.0;
}

// a parameter with a fine enough scale to follow a controller or an LFO smoothly
inline bool isContinuous (RangedAudioParameter* q)
{
    if (q == nullptr || q->isDiscrete() || q->isBoolean()) return false;
    const float a = q->convertFrom0to1 (0.2f), b = q->convertFrom0to1 (0.203f), c = q->convertFrom0to1 (0.8f), d = q->convertFrom0to1 (0.803f);
    return (a < b || b < a) && (c < d || d < c);
}

// a song for the plug-in to follow: the tempo and where the playback is, in beats
struct SongPosition final : AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);  info.setPpqPosition (ppq);  info.setIsPlaying (playing);  info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};

struct GestureCount final : AudioProcessorParameter::Listener
{
    int open = 0, deepest = 0, begins = 0, ends = 0;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override
    {
        if (starting) { ++begins;  deepest = jmax (deepest, ++open); }
        else          { ++ends;  --open; }
    }
};

// the routes and the map LFOs written out, to compare two instances and to print
inline StringArray describe (ModMap& m)
{
    StringArray lines;
    for (int r = 0; r < skweepy::map::maxRoutes; ++r)
    {
        const auto v = m.route (r);
        if (v.kind == skweepy::map::none) continue;
        lines.add ((v.kind == skweepy::map::midi ? skweepy::map::ccName (v.cc) : m.source (v.source).name) + " -> " + m.paramId (v.param)
                   + " x " + String (v.amount, 9));
    }
    for (int l = 0; l < skweepy::map::numLfos; ++l)
        lines.add (String (l == 0 ? "LFO A" : "LFO B") + ": " + String (m.lfoRate (l), 9) + " Hz, " + skweepy::map::lfoShapeNames()[m.lfoShape (l)]
                   + ", " + skweepy::map::lfoSyncNames()[m.lfoSync (l)]);
    return lines;
}

inline bool containsText (const MemoryBlock& data, const char* text)
{
    const size_t n = std::strlen (text);
    const auto* d = static_cast<const char*> (data.getData());
    for (size_t i = 0; i + n <= data.getSize(); ++i)
        if (std::memcmp (d + i, text, n) == 0) return true;
    return false;
}

template <typename Proc, typename Check>
void checkMap (Check&& check, Options o = {})
{
    namespace map = skweepy::map;
    std::cout << "---- mapping" << std::endl;
    const auto make = [&o] { auto p = std::make_unique<Proc>();  if (o.setup) o.setup (*p);  return p; };
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto saved = [] (AudioProcessor& p) { MemoryBlock b;  p.getStateInformation (b);  return b; };
    const auto setNorm = [] (ModMap& m, int i, float v) { m.param (i)->setValueNotifyingHost (v); };
    // the parameter's own value and the value as heard, both on the 0..1 scale of the parameter
    const auto own = [] (ModMap& m, int i) { return m.param (i)->convertTo0to1 (m.state().getRawParameterValue (m.paramId (i))->load()); };
    const auto heard = [] (ModMap& m, int i) { return m.param (i)->convertTo0to1 (m.heardValue (i)); };
    const float tol = 0.004f;                             // a continuous parameter may still snap to its own steps

    // the parameters the checks use: the audible one, and the other continuous ones (the loudness settings are left alone)
    int target = -1;
    String targetId;
    std::vector<int> cont;
    {
        auto p = make();
        ModMap& m = p->modMap;
        for (int i = 0; i < m.numParams(); ++i)
            if (isContinuous (m.param (i)) && ! m.paramId (i).startsWith ("lufs_")) cont.push_back (i);
        target = o.param.isNotEmpty() ? m.indexOf (o.param) : (cont.empty() ? -1 : cont[0]);
        check (target >= 0 && isContinuous (m.param (target)),
               "the parameter the mapping is tried on is a continuous one (" + (target >= 0 ? m.paramId (target) + ", \"" + m.paramName (target) + "\"" : "none: " + o.param)
                   + "; " + String ((int) cont.size()) + " continuous parameters in all)");
        if (target < 0) return;
        targetId = m.paramId (target);
        cont.erase (std::remove (cont.begin(), cont.end(), target), cont.end());
        if (cont.empty()) cont.push_back (target);
    }
    const int second = cont[0], third = cont[cont.size() > 1 ? 1 : 0];

    {   // 1. every parameter is known to the map, and a Binding gets the map's address for it
        auto p = make();
        ModMap& m = p->modMap;
        AudioProcessor& ap = *p;
        int ranged = 0, known = 0, mapped = 0, notOwn = 0;
        StringArray missing;
        for (auto* q : ap.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
            {
                ++ranged;
                const int i = m.indexOf (r->paramID);
                auto* viaMap = map::raw (m.state(), r->paramID);
                if (i >= 0 && m.param (i) == r) ++known; else missing.add (r->paramID);
                if (viaMap != nullptr && viaMap == m.value (r->paramID)) ++mapped;
                if (viaMap != nullptr && viaMap != m.state().getRawParameterValue (r->paramID)) ++notOwn;
            }
        say (String (ranged) + " parameters, " + String (m.numParams()) + " known to the map; " + String (m.numSources()) + " modulators ("
             + String (m.numOwnSources()) + " of the plug-in's own, and LFO A and LFO B)" + (missing.isEmpty() ? String() : "; not known: " + missing.joinIntoString (" ")));
        check (ranged > 0 && known == ranged && m.numParams() == ranged && ModMap::of (m.state()) == &m, "every parameter of the plug-in can be mapped (" + String (known) + " of " + String (ranged) + ")");
        check (mapped == ranged && notOwn == ranged, "and is read through the map: skweepy::map::raw gives the address of the value as heard, not the parameter's own ("
                                                         + String (mapped) + " of " + String (ranged) + ")");
        check (m.takesMidi() == o.midi, o.midi ? "the map listens to MIDI controllers" : "the map takes no MIDI (the plug-in has no MIDI input)");
    }

    {   // 2. with no routes nothing is different: what is heard is the parameter, and the saved project is what it was
        auto p = make();
        ModMap& m = p->modMap;
        Rig rig (*p, o, o.block);
        rig.run (o.block);
        int same = 0;
        for (int i = 0; i < m.numParams(); ++i)
        {
            const float a = m.heardValue (i), b = m.state().getRawParameterValue (m.paramId (i))->load();
            if (! (a < b || b < a)) ++same;
        }
        check (m.numRoutes() == 0 && same == m.numParams(), "with no routes, every value heard is the parameter's own (" + String (same) + " of " + String (m.numParams()) + ")");

        const auto before = saved (*p);
        const int r = m.addModRoute (m.numOwnSources(), target, 0.5f);
        const auto with = saved (*p);
        m.removeRoute (r);
        const auto after = saved (*p);
        say ("saved project: " + String ((int) before.getSize()) + " bytes with no routes, " + String ((int) with.getSize()) + " with one, "
             + String ((int) after.getSize()) + " after removing it");
        check (! containsText (before, "MODMAP") && containsText (with, "MODMAP"), "a project with no routes is saved with no MODMAP in it; one route puts it there");
        check (r >= 0 && before == after && before.getSize() > 0, "and after removing the route the saved project is byte for byte what it was");
    }

    {   // 3. MIDI learn
        auto p = make();
        ModMap& m = p->modMap;
        Rig rig (*p, o, o.block);
        setNorm (m, target, 0.25f);
        rig.run (o.block);
        const float start = own (m, target);
        if (! o.midi)
        {
            m.startLearn (target);
            rig.midi.addEvent (MidiMessage::controllerEvent (1, o.cc, 100), 0);
            rig.run (o.block);
            check (m.learning() < 0 && m.takeLearnt() < 0 && m.numRoutes() == 0 && std::abs (heard (m, target) - start) < 1.0e-6f,
                   "no MIDI input: learn does not start and a controller changes nothing");
        }
        else
        {
            m.startLearn (target);
            const bool waiting = m.learning() == target;
            rig.midi.addEvent (MidiMessage::allNotesOff (1), 0);                   // CC 123: hosts send it on stop; it is not a controller to learn
            rig.run (o.block);
            check (waiting && m.learning() == target && m.takeLearnt() < 0 && m.numRoutes() == 0, "learn waits for a controller, and all-notes-off (CC 123) is not taken for one");

            rig.midi.addEvent (MidiMessage::controllerEvent (1, o.cc, 100), 0);
            rig.run (o.block);
            const int learnt = m.takeLearnt();
            const float h1 = heard (m, target), o1 = own (m, target);
            int route = -1;
            for (int r = 0; r < map::maxRoutes; ++r) if (m.route (r).kind == map::midi && m.route (r).param == target && m.route (r).cc == o.cc) route = r;
            say ("CC " + String (o.cc) + " = 100: heard " + String (h1, 4) + " (wanted " + String (100.0f / 127.0f, 4) + "), the parameter itself still " + String (o1, 4));
            check (learnt == o.cc && m.takeLearnt() < 0 && m.learning() < 0 && route >= 0 && m.numRoutes() == 1, "MIDI learn: the next controller is mapped to the parameter (" + map::ccName (learnt) + ")");
            check (std::abs (h1 - 100.0f / 127.0f) < tol && std::abs (o1 - start) < 1.0e-6f, "the controller is heard at once, before the parameter itself has moved");
            m.serviceMidi();
            const float o2 = own (m, target);
            check (std::abs (o2 - 100.0f / 127.0f) < tol, "and then the parameter itself moves there (" + String (o2, 4) + "): the knob turns and the host sees it");

            rig.midi.addEvent (MidiMessage::controllerEvent (1, o.cc, 20), 0);
            rig.run (o.block);
            const float h3 = heard (m, target);
            m.serviceMidi();
            rig.run (o.block);
            const float o3 = own (m, target), h3b = heard (m, target);
            check (std::abs (h3 - 20.0f / 127.0f) < tol && std::abs (o3 - 20.0f / 127.0f) < tol && std::abs (h3b - o3) < 1.0e-6f,
                   "a second controller value moves it again (heard " + String (h3, 4) + ", then the parameter " + String (o3, 4) + ")");

            m.setAmount (route, -1.0f);
            rig.midi.addEvent (MidiMessage::controllerEvent (1, o.cc, 20), 0);
            rig.run (o.block);
            const float h4 = heard (m, target);
            m.serviceMidi();
            const float o4 = own (m, target);
            check (std::abs (h4 - (1.0f - 20.0f / 127.0f)) < tol && std::abs (o4 - (1.0f - 20.0f / 127.0f)) < tol,
                   "a negative amount runs the controller backwards (CC value 20 gives " + String (h4, 4) + ", wanted " + String (1.0f - 20.0f / 127.0f, 4) + ")");

            setNorm (m, second, 0.1f);
            m.startLearn (second);
            rig.midi.addEvent (MidiMessage::channelPressureChange (1, 90), 0);
            rig.run (o.block);
            const int learnt2 = m.takeLearnt();
            const float h5 = heard (m, second);
            check (learnt2 == map::pressureCc && std::abs (h5 - 90.0f / 127.0f) < tol,
                   "channel pressure can be learnt too (" + map::ccName (learnt2) + " onto " + m.paramId (second) + ", heard " + String (h5, 4) + ", wanted " + String (90.0f / 127.0f, 4) + ")");
            check (rig.finite, "and the sound stays finite through all of it");
        }
    }

    {   // 4. a modulator: map LFO A swings the parameter both ways, and its knob stays where it is
        auto p = make();
        ModMap& m = p->modMap;
        Rig rig (*p, o, o.block);
        setNorm (m, target, 0.5f);
        m.setLfo (0, 2.0f, 0, 0);
        rig.run (o.block);
        const float knob = m.state().getRawParameterValue (m.paramId (target))->load(), base = own (m, target);
        const int r = m.addModRoute (m.numOwnSources(), target, 0.3f);
        float lo = 1.0f, hi = 0.0f;  bool knobStill = true;
        for (int b = 0; b * o.block < (int) o.sr; ++b)
        {
            rig.run (o.block);
            lo = jmin (lo, heard (m, target));  hi = jmax (hi, heard (m, target));
            const float k = m.state().getRawParameterValue (m.paramId (target))->load();
            if (k < knob || knob < k) knobStill = false;
        }
        say ("LFO A (2 Hz sine) x 0.30 onto " + m.paramId (target) + " at " + String (base, 3) + ": heard from " + String (lo, 3) + " to " + String (hi, 3)
             + " (wanted " + String (base - 0.3f, 3) + " to " + String (base + 0.3f, 3) + ")");
        check (r >= 0 && std::abs (lo - (base - 0.3f)) < 0.03f && std::abs (hi - (base + 0.3f)) < 0.03f, "a modulator route swings the value heard both sides of the parameter, by the amount");
        check (knobStill, "while the parameter itself never moves");
        m.removeRoute (r);
        rig.run (o.block);
        check (m.numRoutes() == 0 && std::abs (heard (m, target) - base) < 1.0e-6f, "and removing the route puts the value heard back (" + String (heard (m, target), 4) + ")");
    }

    {   // the two map LFOs themselves: every shape, and in time with the song
        SongPosition song;
        auto p = make();
        ModMap& m = p->modMap;
        Rig rig (*p, o, o.block);
        const int a = m.numOwnSources();
        const auto names = map::lfoShapeNames();
        bool shapes = true, inside = true;  int draws = 0;
        String seen;
        for (int shape = 0; shape < names.size(); ++shape)
        {
            const bool random = names[shape] == "Random";
            m.setLfo (0, 4.0f, shape, 0);
            rig.run (o.block);
            float lo = 9.0f, hi = -9.0f, last = m.sourceValue (a);  int changes = 0;
            for (int b = 0; b * o.block < (int) (3.0 * o.sr); ++b)
            {
                rig.run (o.block);
                const float v = m.sourceValue (a);
                lo = jmin (lo, v);  hi = jmax (hi, v);
                if (v < last || last < v) ++changes;
                last = v;
            }
            if (lo < -1.0001f || hi > 1.0001f) inside = false;
            if (random) { draws = changes;  if (changes < 8 || ! (lo < 0.0f && hi > 0.0f)) shapes = false; }
            else if (lo > -0.8f || hi < 0.8f) shapes = false;
            seen += (shape > 0 ? ", " : "") + names[shape] + " " + String (lo, 2) + ".." + String (hi, 2);
        }
        say ("LFO A at 4 Hz for 3 s: " + seen + " (Random drew " + String (draws) + " new values)");
        check (shapes && inside, "each shape of a map LFO swings between -1 and +1, and Random draws a new value every cycle");

        static_cast<AudioProcessor&> (*p).setPlayHead (&song);
        m.setLfo (0, 4.0f, 2, 5);                                                // Saw Up, one cycle every 1/4 note
        song.ppq = 0.25;  rig.run (o.block);
        const float quarter = m.sourceValue (a);
        song.ppq = 2.75;  rig.run (o.block);
        const float threeQuarters = m.sourceValue (a);
        m.setLfo (0, 4.0f, 2, 3);                                                // one cycle every bar
        song.ppq = 7.0;  rig.run (o.block);
        const float bar = m.sourceValue (a);
        static_cast<AudioProcessor&> (*p).setPlayHead (nullptr);
        check (std::abs (quarter + 0.5f) < 1.0e-4f && std::abs (threeQuarters - 0.5f) < 1.0e-4f && std::abs (bar - 0.5f) < 1.0e-4f,
               "synced, a map LFO follows the song position (a rising saw: " + String (quarter, 3) + " a quarter of the way through a beat, " + String (threeQuarters, 3)
                   + " at three quarters, " + String (bar, 3) + " at beat 4 of a bar)");
    }

    {   // 5. it is heard: the same two seconds with and without a route
        const auto play = [&] (bool routed)
        {
            auto p = make();
            ModMap& m = p->modMap;
            Rig rig (*p, o, o.block);
            setNorm (m, target, 0.5f);
            m.setLfo (0, 2.0f, 0, 0);
            if (routed) m.addModRoute (m.numOwnSources(), target, 0.45f);
            return rig.render (2.0, o.block);
        };
        const auto plain = play (false), again = play (false), routed = play (true);
        const double level = rmsOf (plain);
        const double twice = dB (rmsOf (again, &plain)) - dB (level), moved = dB (rmsOf (routed, &plain)) - dB (level);
        const double trackTwice = levelTrackDistance (again, plain, o.sr), trackMoved = levelTrackDistance (routed, plain, o.sr);
        say (String (o.synth ? "a held chord" : "a test tone through it") + ": level " + String (dB (level), 1) + " dB; played twice with no route the two differ by "
             + String (twice, 1) + " dB of that; with LFO A on " + targetId + " by " + String (moved, 1) + " dB");
        say ("level over time: " + String (trackTwice, 2) + " dB apart with no route, " + String (trackMoved, 2) + " dB with it");
        check (dB (level) > -70.0, "the plug-in makes sound to hear the mapping in (" + String (dB (level), 1) + " dB)");
        check ((moved > -50.0 && moved > twice + 12.0) || trackMoved > 3.0 * trackTwice + 0.5,
               "a route onto " + targetId + " is heard: the sound differs from the same notes with no route");
    }

    {   // 6. the plug-in's own modulators report what they are doing
        auto p = make();
        ModMap& m = p->modMap;
        const int n = m.numOwnSources();
        if (n == 0) say ("the plug-in has no modulators of its own: LFO A and LFO B are the sources");
        else
        {
            Rig rig (*p, o, o.block);
            setNorm (m, target, 0.5f);
            std::vector<float> lo ((size_t) n, 1.0e9f), hi ((size_t) n, -1.0e9f);
            bool finite = true, told = true;
            for (int first = 0; first < n; first += map::maxRoutes)         // a modulator may only run while something is mapped from it: amount 0 changes nothing
            {
                const int last = jmin (n, first + map::maxRoutes);
                for (int s = first; s < last; ++s) m.addModRoute (s, target, 0.0f);
                for (int b = 0; b * o.block < (int) o.sr; ++b)
                {
                    rig.run (o.block);
                    for (int s = first; s < last; ++s)
                    {
                        const float v = m.sourceValue (s);
                        if (! std::isfinite (v)) finite = false;
                        lo[(size_t) s] = jmin (lo[(size_t) s], v);  hi[(size_t) s] = jmax (hi[(size_t) s], v);
                        if (((m.ownSourcesRouted() >> s) & 1u) == 0) told = false;
                    }
                }
                m.clear();
            }
            int moving = 0, best = 0;  bool inRange = true;
            for (int s = 0; s < n; ++s)
            {
                const bool bi = m.source (s).bipolar, alive = jmax (std::abs (lo[(size_t) s]), std::abs (hi[(size_t) s])) > 1.0e-3f;
                if (alive) ++moving;
                if (lo[(size_t) s] < (bi ? -1.001f : -0.001f) || hi[(size_t) s] > 1.001f) inRange = false;
                if (jmax (std::abs (lo[(size_t) s]), std::abs (hi[(size_t) s])) > jmax (std::abs (lo[(size_t) best]), std::abs (hi[(size_t) best]))) best = s;
                say (m.source (s).name.paddedRight (' ', 18) + (bi ? " -1..+1   " : "  0..1    ") + String (lo[(size_t) s], 3).paddedLeft (' ', 7) + " to "
                     + String (hi[(size_t) s], 3).paddedLeft (' ', 7) + (alive ? "" : "   (at rest)"));
            }
            check (moving > 0 && finite, String (o.synth ? "while a note is held" : "while sound goes through") + " the plug-in's own modulators report (" + String (moving) + " of "
                                             + String (n) + " moved)");
            check (inRange, "each stays inside the range it is listed with (0..1, or -1..+1)");
            check (told, "and the map tells the engine which of them have a route (ownSourcesRouted)");

            m.addModRoute (best, target, 0.5f);
            float most = 0.0f;
            for (int b = 0; b * o.block < (int) o.sr; ++b) { rig.run (o.block);  most = jmax (most, std::abs (heard (m, target) - own (m, target))); }
            check (most > 0.01f && rig.finite, "one of them (" + m.source (best).name + ") x 0.50 onto " + m.paramId (target) + " moves the value heard (by up to " + String (most, 3) + ")");
        }
    }

    {   // 7. saved with the project, kept through a preset, cleared by a project that has none
        auto a = make();
        ModMap& ma = a->modMap;
        ma.addMidiRoute (o.cc + 1, target, 0.75f);
        ma.addModRoute (ma.numOwnSources() + 1, second, -0.35f);
        if (ma.numOwnSources() > 0) ma.addModRoute (ma.numOwnSources() - 1, third, 0.6f);
        ma.setLfo (0, 3.5f, 2, 0);
        ma.setLfo (1, 0.7f, 4, 5);
        const auto want = describe (ma);
        const auto state = saved (*a);

        auto b = make();
        ModMap& mb = b->modMap;
        b->setStateInformation (state.getData(), (int) state.getSize());
        const auto got = describe (mb);
        for (auto& line : got) say (line);
        check (want.size() == ma.numRoutes() + map::numLfos && ma.numRoutes() >= 2 && got == want,
               "a saved project brings back every route and both map LFOs exactly, in a fresh instance (" + String (mb.numRoutes()) + " routes)");
        auto again = make();
        const auto resaved = saved (*b);
        again->setStateInformation (resaved.getData(), (int) resaved.getSize());
        check (! mb.state().state.getChildWithName (ModMap::treeType()).isValid() && describe (again->modMap) == want,
               "the routes are kept by the map, not left behind in the parameter state (a preset saved later does not carry them); saved again, they are all still there");

        if (o.loadPreset)
        {
            o.loadPreset (*b);
            Rig rig (*b, o, o.block);
            rig.run (o.block);
            check (describe (mb) == want, "loading a factory preset leaves the routes as they are");
        }
        else say ("(no preset loader given: routes through a preset load not checked)");

        auto c = make();
        const auto empty = saved (*c);
        b->setStateInformation (empty.getData(), (int) empty.getSize());
        check (mb.numRoutes() == 0 && mb.isEmpty(), "loading a project with no routes clears them, and the map LFOs go back to how they start");
    }

    {   // 8. picking a control by touching it
        auto p = make();
        ModMap& m = p->modMap;
        auto* q = m.param (target);
        GestureCount gestures;
        q->addListener (&gestures);
        setNorm (m, target, 0.3f);
        m.setPicking (true);
        q->beginChangeGesture();
        const int touched = m.takeTouched(), touchedAgain = m.takeTouched();
        q->setValueNotifyingHost (0.8f);
        m.restore (target);                                                  // the player still holds the control
        const float back = own (m, target);
        q->endChangeGesture();
        check (m.isPicking() && touched == target && touchedAgain < 0, "pick by touch: with the panel open, taking hold of a control names its parameter, once");
        check (std::abs (back - 0.3f) < tol, "and the value the touch changed is put back (" + String (back, 4) + ", was 0.3000)");
        q->setValueNotifyingHost (0.6f);
        m.restore (target);                                                  // and after it was let go
        check (std::abs (own (m, target) - 0.3f) < tol && gestures.open == 0 && gestures.begins == gestures.ends && gestures.deepest == 1,
               "putting it back never opens a second gesture on a control that is still held (" + String (gestures.begins) + " begun, " + String (gestures.ends)
                   + " ended, never more than " + String (gestures.deepest) + " open)");
        m.setPicking (false);
        q->beginChangeGesture();  q->endChangeGesture();
        check (! m.isPicking() && m.takeTouched() < 0, "with picking off a touch is not reported");
        q->removeListener (&gestures);

        // finding a control's parameter by moving it: the player's change is taken, a mapped controller's is not
        m.setPicking (true);
        m.beginProbe();
        setNorm (m, second, own (m, second) < 0.5f ? 0.9f : 0.1f);
        const int probed = m.endProbe();
        bool controllerLeftAlone = true;
        if (o.midi)
        {
            Rig rig (*p, o, o.block);
            m.addMidiRoute (o.cc, target, 1.0f);
            m.beginProbe();
            rig.midi.addEvent (MidiMessage::controllerEvent (1, o.cc, 110), 0);
            rig.run (o.block);
            m.serviceMidi();
            controllerLeftAlone = m.endProbe() < 0 && std::abs (own (m, target) - 110.0f / 127.0f) < tol;
        }
        m.setPicking (false);
        check (probed == second && controllerLeftAlone, "moving a control tells the panel which parameter it drives; a mapped controller moving its parameter is not mistaken for that");
    }

    {   // 9. every route in use, at 32-sample blocks
        auto p = make();
        ModMap& m = p->modMap;
        const int small = 32, numP = m.numParams(), numS = m.numSources();
        Rig rig (*p, o, small);
        m.setLfo (0, 7.0f, 5, 0);
        m.setLfo (1, 13.0f, 4, 0);
        const float amounts[] = { 1.0f, -1.0f, 0.6f, -0.6f };
        int midiRoutes = 0;
        if (o.midi)
            for (int k = 0; k < 8 && k < numP; ++k)
                if (m.addMidiRoute (o.cc + 1 + k, (k * numP / 8 + 1) % numP, amounts[k % 4]) >= 0) ++midiRoutes;
        for (int k = 0; k < numS * numP && m.numRoutes() < map::maxRoutes; ++k)       // modulators spread over every kind of parameter
            m.addModRoute (k % numS, (int) (((long long) k * numP) / map::maxRoutes + k / map::maxRoutes) % numP, amounts[k % 4]);
        const int routes = m.numRoutes();
        int spare = -1;                                                               // a pair that has no route yet: there is no room for it
        for (int i = 0; i < numP && spare < 0; ++i)
        {
            bool used = false;
            for (int r = 0; r < map::maxRoutes; ++r) if (m.route (r).kind == map::mod && m.route (r).source == 0 && m.route (r).param == i) used = true;
            if (! used) spare = i;
        }
        const bool full = spare >= 0 && m.addModRoute (0, spare, 0.5f) < 0;

        int outside = 0, notFinite = 0, blocks = 0;
        float worst = 0.0f;
        for (int b = 0; b * small < (int) o.sr; ++b, ++blocks)
        {
            if (o.midi) rig.midi.addEvent (MidiMessage::controllerEvent (1, o.cc + 1 + b % 8, (b * 37) % 128), b % small);
            rig.run (small);
            if (b % 50 == 49) m.serviceMidi();
            for (int r = 0; r < map::maxRoutes; ++r)
            {
                const auto v = m.route (r);
                if (v.kind == map::none) continue;
                const auto& range = m.param (v.param)->getNormalisableRange();
                const float lo = jmin (range.start, range.end), hi = jmax (range.start, range.end), h = m.heardValue (v.param), eps = 1.0e-4f * (hi - lo);
                if (! std::isfinite (h)) ++notFinite;
                else if (h < lo - eps || h > hi + eps) { ++outside;  worst = jmax (worst, jmax (lo - h, h - hi)); }
            }
        }
        say (String (routes) + " routes (" + String (midiRoutes) + " controllers, " + String (routes - midiRoutes) + " modulators), " + String (blocks) + " blocks of "
             + String (small) + " samples: " + String (notFinite) + " values not finite, " + String (outside) + " outside their parameter's range"
             + (outside > 0 ? " (by up to " + String (worst, 4) + ")" : String()));
        check (routes == map::maxRoutes && full, "all " + String (map::maxRoutes) + " routes can be in use at once, and there is no room for one more");
        check (rig.finite && notFinite == 0, "with every route working at 32-sample blocks the sound and the values stay finite");
        check (outside == 0, "and every value heard stays inside its parameter's range");
    }
}

} // namespace mapcheck
