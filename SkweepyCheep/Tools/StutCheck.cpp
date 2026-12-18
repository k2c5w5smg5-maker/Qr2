// Runs Woodpecker (the stutter effect) headlessly: every factory preset, the keys, MIDI learn, the words box, state, user presets
// and the editor.
//   skweepy_stut_check                                   the checks
//   skweepy_stut_check --png out.png [preset index] [scale] [effect] [tab]   render the editor to an image (preset -1: as it opens;
//                                                                            effect: open that effect's pop-up, tab 0 main / 1 advanced)
//       SKWEEPY_SHOT_MAP=1 opens the MAP panel with two routes; =drag:x,y holds LFO A over that point of the editor (at scale 1),
//       =drop:x,y lets it go there (after the pop-up has opened, when one is asked for)
//   skweepy_stut_check --process in.wav score.txt out.wav              play a sound file through the plug-in
// A score is lines of:  bpm 140 | start <beat> | preset "Roll Up" | describe <words> | param <id> <value> | set <beat> <id> <value> |
//                       ramp <beat0> <beat1> <id> <v0> <v1> | note <beat> <length> <midi note> | tail <seconds>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "stut/StutProcessor.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "WindSourcesCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "stut/ui/StutEditor.h"

using namespace juce;
using namespace skweepy::stut;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0, bpm = 120.0;
    constexpr int block = 64, beat = 24000, bar = 96000, s16 = 6000;

    // a test sound: a kick on every beat, a noise hat between, a held bass note - and nothing repeats in it by itself
    AudioBuffer<float> testSound (int samples, bool stereoNoise = true)
    {
        AudioBuffer<float> b (2, samples);
        Random r (4711);
        for (int i = 0; i < samples; ++i)
        {
            const int inBeat = i % beat;
            const float t = (float) inBeat / (float) sr;
            const float kick = 0.6f * std::exp (-t * 14.0f) * std::sin (MathConstants<float>::twoPi * (45.0f * t + 14.0f * (1.0f - std::exp (-t * 30.0f))));
            const float tHat = (float) ((i + beat / 2) % beat) / (float) sr;
            const float hatEnv = 0.25f * std::exp (-tHat * 60.0f);
            const float bass = 0.2f * std::sin (MathConstants<float>::twoPi * 110.0f * (float) i / (float) sr + 0.3f * std::sin ((float) i * 0.0007f));
            const float drift = 0.08f * std::sin ((float) i * 0.00011f) * (r.nextFloat() - 0.5f);
            b.setSample (0, i, kick + bass + hatEnv * (r.nextFloat() * 2.0f - 1.0f) + drift);
            b.setSample (1, i, kick + bass + hatEnv * ((stereoNoise ? r.nextFloat() : 0.5f) * 2.0f - 1.0f) + drift);
        }
        return b;
    }
    float rmsOf (const AudioBuffer<float>& b, int from, int to)    { return b.getRMSLevel (0, from, to - from); }
    float peakOf (const AudioBuffer<float>& b)                     { return b.getMagnitude (0, b.getNumSamples()); }
    bool finite (const AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (ch, i))) return false;
        return true;
    }
    float maxDiff (const AudioBuffer<float>& a, int aFrom, const AudioBuffer<float>& b, int bFrom, int count, int ch = 0)
    {
        float d = 0.0f;
        for (int i = 0; i < count; ++i) d = jmax (d, std::abs (a.getSample (ch, aFrom + i) - b.getSample (ch, bFrom + i)));
        return d;
    }
    float meanDiff (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from, int to)
    {
        double d = 0.0;
        for (int i = from; i < to; ++i) d += std::abs (a.getSample (0, i) - b.getSample (0, i)) + std::abs (a.getSample (1, i) - b.getSample (1, i));
        return (float) (d / (2.0 * (to - from)));
    }

    // plays a sound through the plug-in, the host running from `startBeat`; `at` is called before every block
    AudioBuffer<float> play (StutProcessor& p, const AudioBuffer<float>& in, double startBeat = 0.0, bool hostPlaying = true,
                             const std::function<void (int, MidiBuffer&)>& at = {}, int channels = 2)
    {
        p.setPlayConfigDetails (channels, channels, sr, block);
        p.prepareToPlay (sr, block);
        p.setTransportForTests (bpm, hostPlaying, startBeat);
        AudioBuffer<float> out (channels, in.getNumSamples());
        for (int ch = 0; ch < channels; ++ch) out.copyFrom (ch, 0, in, ch, 0, in.getNumSamples());
        for (int pos = 0; pos < in.getNumSamples(); pos += block)
        {
            const int n = jmin (block, in.getNumSamples() - pos);
            MidiBuffer midi;
            if (at) at (pos, midi);
            AudioBuffer<float> view (out.getArrayOfWritePointers(), channels, pos, n);
            p.processBlock (view, midi);
        }
        return out;
    }
    void setParam (StutProcessor& p, const String& id, float real)
    {
        if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (real));
        else { std::cout << "FAIL: no parameter " << id << std::endl;  ++failures; }
    }
    float getParam (StutProcessor& p, const String& id)             { return p.apvts.getRawParameterValue (id)->load(); }

    // ---- MAP on the screen: what the checks of Woodpecker's own controls use
    bool namesParam (const Component& c)                            { return c.getProperties().contains (skweepy::ui::mapParamProperty); }
    String namedParam (const Component& c)                          { return c.getProperties()[skweepy::ui::mapParamProperty].toString(); }
    // a slider, a menu or a button: the kinds of control the MAP panel knows by itself
    bool isUsual (Component& c)                                     { return dynamic_cast<Slider*> (&c) != nullptr || dynamic_cast<ComboBox*> (&c) != nullptr || dynamic_cast<Button*> (&c) != nullptr; }
    // visible, and so is everything it lies in, up to `top`
    bool showing (const Component& c, const Component& top)
    {
        for (auto* q = &c; q != nullptr && q != &top; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return true;
    }
    // the one slider that shows inside a frame (nullptr: none, or more than one)
    Slider* shownKnobIn (Component* frame)
    {
        std::vector<Slider*> in, on;
        if (frame != nullptr) mapcheck::screen::collect (*frame, in, nullptr);
        for (auto* k : in) if (showing (*k, *frame)) on.push_back (k);
        return on.size() == 1 ? on[0] : nullptr;
    }
    bool unmoved (const std::vector<float>& a, const std::vector<float>& b)
    {
        bool ok = a.size() == b.size();
        for (size_t i = 0; ok && i < a.size(); ++i) ok = std::abs (a[i] - b[i]) < 1.0e-6f;
        return ok;
    }

    int processFile (const File& inFile, const File& scoreFile, const File& outFile)
    {
        if (! scoreFile.existsAsFile()) { std::cerr << "no score file " << scoreFile.getFullPathName() << std::endl;  return 1; }
        AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (inFile));
        if (reader == nullptr) { std::cerr << "cannot read " << inFile.getFullPathName() << std::endl;  return 1; }
        const double rate = reader->sampleRate;
        StutProcessor p;
        p.initPatch();
        struct Change { double beat; RangedAudioParameter* param; float value; };
        struct Ramp { double b0, b1; RangedAudioParameter* param; float v0, v1; };
        struct Note { double beat; bool on; int note; };
        std::vector<Change> changes;  std::vector<Ramp> ramps;  std::vector<Note> notes;
        double tempo = 120.0, startBeat = 0.0, tail = 0.0;
        StringArray lines;
        scoreFile.readLines (lines);
        for (auto line : lines)
        {
            line = line.upToFirstOccurrenceOf ("#", false, false).trim();
            StringArray t;
            t.addTokens (line, " \t", "\"");
            t.removeEmptyStrings();
            if (t.isEmpty()) continue;
            const auto& cmd = t[0];
            auto param = [&p] (const String& id) -> RangedAudioParameter*
            {
                auto* prm = p.apvts.getParameter (id);
                if (prm == nullptr) std::cerr << "unknown parameter " << id << std::endl;
                return prm;
            };
            if (cmd == "bpm") tempo = t[1].getDoubleValue();
            else if (cmd == "start") startBeat = t[1].getDoubleValue();
            else if (cmd == "tail") tail = t[1].getDoubleValue();
            else if (cmd == "preset")
            {
                const auto name = line.fromFirstOccurrenceOf (" ", false, false).trim().unquoted();
                int found = -1;
                for (size_t i = 0; i < p.getFactoryPresets().size(); ++i) if (p.getFactoryPresets()[i].name == name) found = (int) i;
                if (found < 0) { std::cerr << "no factory preset called " << name << std::endl;  return 1; }
                p.loadFactoryPreset (found);
            }
            else if (cmd == "describe") std::cout << "described: " << p.describe (line.fromFirstOccurrenceOf (" ", false, false)).joinIntoString (", ") << std::endl;
            else if (cmd == "param") { if (auto* prm = param (t[1])) prm->setValueNotifyingHost (prm->convertTo0to1 (t[2].getFloatValue())); else return 1; }
            else if (cmd == "set")   { if (auto* prm = param (t[2])) changes.push_back ({ t[1].getDoubleValue(), prm, t[3].getFloatValue() }); else return 1; }
            else if (cmd == "ramp")  { if (auto* prm = param (t[3])) ramps.push_back ({ t[1].getDoubleValue(), t[2].getDoubleValue(), prm, t[4].getFloatValue(), t[5].getFloatValue() }); else return 1; }
            else if (cmd == "note")
            {
                notes.push_back ({ t[1].getDoubleValue(), true, t[3].getIntValue() });
                notes.push_back ({ t[1].getDoubleValue() + t[2].getDoubleValue(), false, t[3].getIntValue() });
            }
            else { std::cerr << "unknown score line: " << line << std::endl;  return 1; }
        }
        std::stable_sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.beat < b.beat; });
        std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.beat < b.beat; });

        const int inSamples = (int) reader->lengthInSamples, total = inSamples + (int) (tail * rate), small = 32;
        AudioBuffer<float> buf (2, total);
        buf.clear();
        reader->read (&buf, 0, inSamples, 0, true, true);
        if (reader->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, inSamples);
        p.setPlayConfigDetails (2, 2, rate, small);
        p.prepareToPlay (rate, small);
        p.setTransportForTests (tempo, true, startBeat);
        const double beatsPerSample = tempo / (60.0 * rate);
        size_t nextChange = 0, nextNote = 0;
        for (int pos = 0; pos < total; pos += small)
        {
            const int n = jmin (small, total - pos);
            const double b0 = startBeat + pos * beatsPerSample, b1 = b0 + n * beatsPerSample;
            while (nextChange < changes.size() && changes[nextChange].beat < b1)
            {
                auto& c = changes[nextChange++];
                c.param->setValueNotifyingHost (c.param->convertTo0to1 (c.value));
            }
            for (const auto& r : ramps)
                if (b0 >= r.b0 && b0 <= r.b1)
                    r.param->setValueNotifyingHost (r.param->convertTo0to1 (r.v0 + (r.v1 - r.v0) * (float) ((b0 - r.b0) / jmax (1.0e-9, r.b1 - r.b0))));
            MidiBuffer midi;
            while (nextNote < notes.size() && notes[nextNote].beat < b1)
            {
                const auto& nt = notes[nextNote++];
                const int at = jlimit (0, n - 1, (int) ((nt.beat - b0) / beatsPerSample));
                midi.addEvent (nt.on ? MidiMessage::noteOn (1, nt.note, (uint8) 100) : MidiMessage::noteOff (1, nt.note), at);
            }
            AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, pos, n);
            p.processBlock (view, midi);
        }
        outFile.deleteFile();
        WavAudioFormat wav;
        std::unique_ptr<AudioFormatWriter> writer (wav.createWriterFor (new FileOutputStream (outFile), rate, 2, 24, {}, 0));
        if (writer == nullptr) { std::cerr << "cannot write " << outFile.getFullPathName() << std::endl;  return 1; }
        writer->writeFromAudioSampleBuffer (buf, 0, total);
        std::cout << "wrote " << outFile.getFullPathName() << " (" << String (total / rate, 2) << " s, peak " << String (buf.getMagnitude (0, total), 3) << ")" << std::endl;
        return 0;
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const auto cwd = File::getCurrentWorkingDirectory();

    if (argc == 5 && String (argv[1]) == "--process")
        return processFile (cwd.getChildFile (argv[2]), cwd.getChildFile (argv[3]), cwd.getChildFile (argv[4]));

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        StutProcessor p;
        if (argc >= 4 && String (argv[3]).getIntValue() >= 0) p.loadFactoryPreset (String (argv[3]).getIntValue());
        // let it run a moment, so the picture shows a grabbed piece
        const auto in = testSound (bar);
        play (p, in);
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (ed->getWidth(), ed->getHeight());
        const bool shotMap = std::getenv ("SKWEEPY_SHOT_MAP") != nullptr;
        if (shotMap)                                                             // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            m.addModRoute (0, m.indexOf ("mix"), 0.35f);                         // Input Level onto Mix
            m.addMidiRoute (74, m.indexOf ("lp_amt"));
            m.addModRoute (1, m.indexOf ("depth"), 0.5f);                        // a wind player's Breath onto Depth
            skweepy::ui::MapButton::openAllIn (*ed);
        }
        if (auto* se = dynamic_cast<StutEditor*> (ed.get()))
        {
            se->refreshForTests();
            if (argc >= 6 && String (argv[5]).getIntValue() >= 0) se->openEffect (String (argv[5]).getIntValue(), argc >= 7 ? String (argv[6]).getIntValue() : 1);
        }
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        if (shotMap)
        {
            // SKWEEPY_SHOT_MAP=drag:x,y: LFO A held over that point of the editor (at scale 1); =drop:x,y: let go there
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            const auto at = StringArray::fromTokens (how.fromFirstOccurrenceOf (":", false, false), ",", "");
            if (auto* b = skweepy::ui::MapButton::findIn (*ed))
                if (auto* panel = b->getPanel(); panel != nullptr && at.size() == 2)
                {
                    const Point<int> where (at[0].getIntValue(), at[1].getIntValue());
                    if (how.startsWith ("drag")) panel->dragTo (p.modMap.numOwnSources(), where);
                    if (how.startsWith ("drop")) panel->dropAt (p.modMap.numOwnSources(), where);
                }
        }
        auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        const auto file = cwd.getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")" << std::endl;
        return 0;
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_stut_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();
    const auto in = testSound (bar * 4);

    {   // parameters, and how it opens
        StutProcessor p;
        int count = 0;  StringArray ids;  bool unique = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm); r != nullptr && ! skweepy::LoudnessControl::isOwnId (r->getParameterID())) { ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID()); }
        std::cout << "      " << count << " parameters (and the 7 loudness settings), " << p.getFactoryPresets().size() << " factory presets, " << StutProcessor::knownWords().size() << " words" << std::endl;
        check (count == 17 + 9 * numModules && unique, "17 main parameters and nine for each of the 24 effects (three on the tile, six more on its Advanced tab), no id twice");
        check (p.getCurrentPresetName() == "Init" && getParam (p, "on") > 0.5f && roundToInt (getParam (p, "stutter")) == 4 && roundToInt (getParam (p, "refresh")) == 3,
               "opens on Init: on, 1/16 repeats, a new piece every 1/2 bar");
        check (p.getBusCount (true) == 1 && p.getBusCount (false) == 1 && p.acceptsMidi() && ! p.producesMidi(), "an effect: one input, one output, MIDI in");
        const auto out = play (p, in);
        bool repeats = true;
        for (int c = 0; c < 4; ++c)
            for (int k = 1; k < 8; ++k) repeats = repeats && maxDiff (out, c * 2 * beat + k * s16 + 300, in, c * 2 * beat + 300, s16 - 600) < 1.0e-5f;
        check (repeats, "Init, through the plug-in: the first 1/16 of every half bar, eight times over");
    }

    {   // every factory preset
        StutProcessor p;
        StringArray names, tags;  bool unique = true;
        bool allFinite = true, bounded = true, audible = true, changes = true;
        String bad;
        const float inRms = rmsOf (in, bar, 4 * bar);
        for (size_t i = 0; i < p.getFactoryPresets().size(); ++i)
        {
            const auto& f = p.getFactoryPresets()[i];
            unique = unique && ! names.contains (f.name);  names.add (f.name);  tags.addIfNotAlreadyThere (f.tag);
            p.loadFactoryPreset ((int) i);
            const bool keys = roundToInt (getParam (p, "trigger")) != 0;
            const auto out = play (p, in, 0.0, true, [keys] (int pos, MidiBuffer& m) { if (keys && pos == 0) m.addEvent (MidiMessage::noteOn (1, 67, (uint8) 100), 0); });
            const bool fin = finite (out), limited = getParam (p, "limit_on") > 0.5f,
                       bnd = limited ? peakOf (out) < 0.97f : (peakOf (out) < 2.5f && rmsOf (out, bar, 4 * bar) < 3.0f * inRms), aud = rmsOf (out, bar, 4 * bar) > 0.05f * inRms, chg = meanDiff (out, in, bar, 4 * bar) > 0.003f;
            if (! (fin && bnd && aud && chg)) bad << "  " << f.name << (fin ? "" : ":nan") << (bnd ? "" : ":loud") << (aud ? "" : ":silent") << (chg ? "" : ":same");
            allFinite = allFinite && fin;  bounded = bounded && bnd;  audible = audible && aud;  changes = changes && chg;
            if (p.getCurrentPresetName() != f.name || p.isModified()) { bad << "  " << f.name << ":name";  unique = false; }
        }
        check (unique && names.size() >= 50, String (names.size()) + " presets in " + String (tags.size()) + " groups (" + tags.joinIntoString (", ") + "), no name twice");
        check (allFinite && bounded, "every preset: finite, and not wildly louder than what goes in" + bad);
        check (audible && changes, "every preset is heard, and changes the sound");
        p.loadFactoryPreset (0);  p.loadAdjacentPreset (-1);
        const bool init = p.getCurrentPresetName() == "Init";
        p.loadAdjacentPreset (-1);
        check (init && p.getCurrentPresetName() == p.getFactoryPresets().back().name, "the arrows step through Init and the presets, and wrap around");
    }

    {   // every effect's Advanced tab changes its sound; at their defaults they change nothing
        StringArray dull, loud;
        const auto run = [&in] (int m, const char* id, float value)
        {
            StutProcessor p;
            setParam (p, "depth", 0.0f);                                          // the effects alone, no repeats
            setParam (p, moduleParam (m, "on"), 1.0f);  setParam (p, moduleParam (m, "amt"), 0.6f);
            if (m == modCrush) setParam (p, moduleParam (m, "amt"), 0.9f);       // few bits, so dither is heard
            if (id != nullptr) setParam (p, moduleParam (m, id), value);
            return play (p, in);
        };
        for (int m = 0; m < numModules; ++m)
        {
            const auto plain = run (m, nullptr, 0.0f);
            const float def = moduleThird (m).def, other = def > 0.5f ? 0.0f : 1.0f;
            const auto moved = run (m, "y", other);
            const float d = meanDiff (plain, moved, bar, 4 * bar);
            if (d < 0.0005f) dull.add (String (moduleInfo (m).name) + " " + moduleThird (m).name + " (" + String (d, 5) + ")");
            if (! finite (moved) || peakOf (moved) > 4.0f) loud.add (String (moduleInfo (m).name) + " " + moduleThird (m).name);
        }
        check (dull.isEmpty() && loud.isEmpty(), "each effect's own Advanced control changes its sound, cleanly" + (dull.isEmpty() ? String() : ": too little from " + dull.joinIntoString (", ")) + loud.joinIntoString (", "));
        const auto plain = run (modLoPass, nullptr, 0.0f);
        const auto half = run (modLoPass, "mix", 0.5f), trimmed = run (modLoPass, "trim", -6.0f), swung = run (modLoPass, "lfo", 1.0f), built = run (modLoPass, "build", 1.0f);
        check (meanDiff (plain, half, bar, 4 * bar) > 0.002f, "an effect's mix blends it with what goes in");
        check (std::abs (rmsOf (trimmed, bar, 4 * bar) / rmsOf (plain, bar, 4 * bar) - 0.5f) < 0.05f, "an effect's trim sets its level (-6 dB: half)");
        check (meanDiff (plain, swung, bar, 4 * bar) > 0.002f && meanDiff (plain, built, bar, 4 * bar) > 0.002f, "motion and build move the amount");
        StutProcessor a, b;
        for (auto* q : { &a, &b }) { setParam (*q, "depth", 0.0f);  setParam (*q, moduleParam (modDelay, "on"), 1.0f); }
        setParam (b, moduleParam (modDelay, "y"), moduleThird (modDelay).def);
        setParam (b, moduleParam (modDelay, "mix"), 1.0f);  setParam (b, moduleParam (modDelay, "trim"), 0.0f);
        check (maxDiff (play (a, in), 0, play (b, in), 0, 4 * bar) <= 0.0f, "the Advanced tab at its defaults leaves the effect as it was");
    }

    {   // the keys, through the plug-in's MIDI input
        StutProcessor p;
        for (size_t i = 0; i < p.getFactoryPresets().size(); ++i) if (p.getFactoryPresets()[i].name == "Hold to Stutter") p.loadFactoryPreset ((int) i);
        const auto quiet = play (p, in);
        check (maxDiff (quiet, 0, in, 0, in.getNumSamples()) < 1.0e-6f, "Hold to Stutter with no key: the sound passes untouched");
        const auto held = play (p, in, 0.0, true, [] (int pos, MidiBuffer& m)
        {
            if (pos == 30016) m.addEvent (MidiMessage::noteOn (1, 60, (uint8) 100), 20);
            if (pos == 120000) m.addEvent (MidiMessage::noteOff (1, 60), 0);
        });
        check (maxDiff (held, 30036 + 2 * s16 + 300, in, 30036 + 300, s16 - 600) < 1.0e-5f, "a key pressed in the middle of a block: the stutter starts on that very sample");
        check (maxDiff (held, 121000, in, 121000, 60000) < 1.0e-6f, "key up: untouched again");
        p.keyboardState.noteOn (1, 62, 1.0f);
        const auto screen = play (p, in);
        p.keyboardState.noteOff (1, 62, 0.0f);
        check (meanDiff (screen, in, beat, bar) > 0.003f, "the keys on the screen work too");
    }

    {   // the host's position
        StutProcessor p;
        const auto out = play (p, in, 6.25);                           // started a quarter of a beat into a half-bar refresh
        const int toNext = (int) (1.75 * beat);
        check (maxDiff (out, toNext + 3 * s16 + 300, in, toNext + 300, s16 - 600) < 1.0e-5f, "started in the middle of a bar: the refreshes fall on the host's half bars");
        const auto stopped = play (p, in, 0.0, false);
        check (maxDiff (stopped, 3 * s16 + 300, in, 300, s16 - 600) < 1.0e-5f, "host stopped: it runs by itself");
        const auto mono = play (p, in, 0.0, true, {}, 1);
        check (finite (mono) && maxDiff (mono, 2 * s16 + 300, in, 300, s16 - 600) < 1.0e-5f, "on a mono track");
    }

    {   // the words box
        StutProcessor p;
        const auto got = p.describe ("Fast, dark roll with tape stop and echo please");
        check (got.contains ("fast") && got.contains ("dark") && got.contains ("roll") && got.contains ("tapestop") && got.contains ("echo") && got.size() == 5, "words: " + got.joinIntoString (", ") + " understood, the rest ignored");
        check (getParam (p, "lp_on") > 0.5f && getParam (p, "delay_on") > 0.5f && getParam (p, "roll") > 0.99f && getParam (p, "stop") > 0.4f && getParam (p, "reverb_on") < 0.5f,
               "and set: lo pass and delay on, roll up, a tape stop; nothing else switched on");
        const auto out = play (p, in);
        check (finite (out) && meanDiff (out, in, bar, 3 * bar) > 0.01f, "that setting plays");
        setParam (p, "depth", 0.37f);
        const auto none = p.describe ("xyzzy plugh 42");
        check (none.isEmpty() && std::abs (getParam (p, "depth") - 0.37f) < 1.0e-4f, "no word it knows: nothing is changed");
        const auto words = StutProcessor::knownWords();
        StringArray once;  bool dup = false;
        for (const auto& w : words) { dup = dup || once.contains (w);  once.add (w); }
        bool allWork = true;
        for (const auto& w : words) { p.initPatch();  allWork = allWork && p.describe (w).size() == 1 && p.isModified(); }
        check (words.size() >= 150 && ! dup && allWork, String (words.size()) + " words, none twice, every one does something");
    }

    {   // by chance
        StutProcessor p;
        bool sane = true, differ = false;  int last = -1;  String why;
        for (int seed = 1; seed <= 60; ++seed)
        {
            p.randomise (seed);
            const int len = roundToInt (getParam (p, "stutter")), ref = roundToInt (getParam (p, "refresh"));
            int on = 0;
            for (int m = 0; m < numModules; ++m) if (getParam (p, moduleParam (m, "on")) > 0.5f) ++on;
            const bool good = stutterBars (len) < refreshBars (ref) && on >= 1 && on <= 4 && p.getCurrentPresetName().startsWith ("Random");
            if (! good && why.isEmpty()) why << "  [" << seed << ": " << stutterName (len) << " in " << refreshName (ref) << ", " << on << " on, \"" << p.getCurrentPresetName() << "\"]";
            sane = sane && good;
            differ = differ || (last >= 0 && last != len);  last = len;
        }
        p.randomise (5);  const float a = getParam (p, "stutter");  p.randomise (6);  p.randomise (5);
        check (sane && differ && std::abs (getParam (p, "stutter") - a) < 0.001f, "random: 60 settings, each repeats, each has 1 to 4 effects on; the same number makes the same setting" + why + (differ ? "" : " [all the same length]"));
        const auto out = play (p, in);
        check (finite (out) && peakOf (out) < 2.5f, "and plays");
    }

    {   // MIDI learn
        StutProcessor p;
        p.setLearning (true);
        check (p.isLearning() && p.learnTarget().isEmpty(), "learn: waits for a control to be moved");
        setParam (p, "depth", 0.5f);
        check (p.learnTarget() == "Depth", "the control that was moved is the one it will learn");
        p.handleController (21, 64);
        check (! p.isLearning() && p.controllerFor ("depth") == 21, "the next controller that moves is tied to it");
        p.handleController (21, 127);  const float hi = getParam (p, "depth");
        p.handleController (21, 0);    const float lo = getParam (p, "depth");
        check (hi > 0.99f && lo < 0.01f, "that controller now moves the control, end to end");
        // through the audio thread: a controller message in the MIDI going in
        play (p, testSound (beat), 0.0, true, [] (int pos, MidiBuffer& m) { if (pos == 0) m.addEvent (MidiMessage::controllerEvent (1, 21, 96), 0); });
        p.runTimerForTests();
        check (std::abs (getParam (p, "depth") - 96.0f / 127.0f) < 0.01f, "a controller message arriving with the audio does the same");
        p.setLearning (true);  setParam (p, "mix", 0.4f);  p.handleController (21, 10);
        check (p.controllerFor ("mix") == 21 && p.controllerFor ("depth") == -1, "a controller holds one control: learning it again moves it over");
        p.setLearning (true);  setParam (p, "pitch", 3.0f);  p.handleController (22, 10);
        MemoryBlock state;
        p.getStateInformation (state);
        StutProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.controllerFor ("mix") == 21 && q.controllerFor ("pitch") == 22, "the learned controllers are saved with the project");
        q.loadFactoryPreset (3);
        check (q.controllerFor ("mix") == 21, "and a preset does not wipe them");
        q.forgetControllers();
        check (q.controllerFor ("mix") == -1 && q.controllerFor ("pitch") == -1, "forget: all gone");
    }

    {   // state and user presets
        StutProcessor p;
        p.setUserPresetFolder (temp);
        p.loadFactoryPreset (10);
        setParam (p, "stutter_ms", 77.0f);  setParam (p, "reverb_on", 1.0f);  setParam (p, "reverb_x", 0.81f);
        check (p.isModified(), "a changed control marks the preset as modified");
        MemoryBlock state;
        p.getStateInformation (state);
        StutProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm)) same = same && std::abs (r->getValue() - q.apvts.getParameter (r->getParameterID())->getValue()) < 1.0e-6f;
        check (same && q.getCurrentPresetName() == p.getCurrentPresetName(), "a saved project comes back the same");
        const auto a = play (p, in), b = play (q, in);
        check (maxDiff (a, 0, b, 0, in.getNumSamples()) < 1.0e-6f && maxDiff (a, 0, b, 0, in.getNumSamples(), 1) < 1.0e-6f, "and sounds the same, sample for sample");
        check (p.saveUserPreset ("Mine").wasOk() && p.getUserPresetNames().contains ("Mine") && ! p.isModified() && p.getCurrentPresetName() == "Mine", "a user preset is saved");
        p.initPatch();
        check (p.loadUserPreset ("Mine") && std::abs (getParam (p, "stutter_ms") - 77.0f) < 0.01f && std::abs (getParam (p, "reverb_x") - 0.81f) < 1.0e-4f, "and loads back");
        check (p.deleteUserPreset ("Mine") && ! p.getUserPresetNames().contains ("Mine"), "and can be deleted");
        check (p.saveUserPreset ("  ").failed(), "a preset needs a name");
    }

    {   // the editor
        StutProcessor p;
        p.setUserPresetFolder (temp);
        play (p, testSound (bar));
        std::unique_ptr<AudioProcessorEditor> owner (p.createEditor());
        auto* ed = dynamic_cast<StutEditor*> (owner.get());
        check (ed != nullptr && ed->getWidth() == StutEditor::baseWidth && ed->getHeight() == StutEditor::baseHeight, "the editor opens at 1240 x 780");
        if (ed != nullptr)
        {
            const auto shot = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);
            const auto edge = shot.getPixelAt (3, shot.getHeight() / 2), glow = shot.getPixelAt (shot.getWidth() / 2, 1);
            std::cout << "      " << ed->countControls() << " controls; the window's edge " << edge.toDisplayString (false) << ", the light at the top " << glow.toDisplayString (false) << std::endl;
            check (edge.getBrightness() < 0.12f && glow.getGreen() > glow.getRed() + 10 && glow.getGreen() > glow.getBlue() + 10, "it draws: black, with forest green light coming over the top");
            check (ed->countControls() >= 24 * 3 + 20, "all 24 effects with their switch and two knobs, and the main controls");
            ed->clickAdvanced (modReverb);
            check (ed->shownEffect() == modReverb && ed->shownEffectTab() == 1, "an effect's ADVANCED button opens its pop-up on the Advanced tab");
            ed->openEffect (modDelay, 0);
            check (ed->shownEffect() == modDelay && ed->shownEffectTab() == 0, "and its Main tab can be shown");
            ed->closeEffect();
            check (ed->shownEffect() == -1, "the pop-up closes");

            check (ed->shownStutter() == "1/16" && ed->shownRefresh() == "1/2" && ed->countRepeatsDrawn() == 8, "the picture: 1/16 against 1/2 draws eight passes");
            setParam (p, "stutter", 7.0f);  setParam (p, "refresh", 4.0f);  setParam (p, "roll", 1.0f);
            check (ed->shownStutter() == "1/8" && ed->countRepeatsDrawn() == 30, "roll up over a bar: 2 + 4 + 8 + 16 passes drawn");
            setParam (p, "stutter_sync", 0.0f);
            check (ed->shownStutter() == "120 ms", "SYNC off: the large knob is in milliseconds");
            setParam (p, "stutter_sync", 1.0f);  setParam (p, "roll", 0.0f);

            check (ed->shownStatus() == "LISTENING" || ed->shownStatus().startsWith ("REPEAT"), "the picture says what it is doing (" + ed->shownStatus() + ")");
            setParam (p, "freeze", 1.0f);   const auto frozen = ed->shownStatus();
            setParam (p, "freeze", 0.0f);   setParam (p, "depth", 0.0f);  const auto fx = ed->shownStatus();
            setParam (p, "depth", 1.0f);    setParam (p, "trigger", 1.0f);  play (p, testSound (beat));  const auto waiting = ed->shownStatus();
            setParam (p, "trigger", 0.0f);  setParam (p, "on", 0.0f);  const auto off = ed->shownStatus();
            setParam (p, "on", 1.0f);
            check (frozen == "FROZEN" && fx == "EFFECTS ONLY" && waiting == "WAITING FOR A KEY" && off == "OFF", "frozen, effects only, waiting for a key, off");

            ed->clickModule (modReverb);
            const bool onNow = getParam (p, "reverb_on") > 0.5f;
            ed->clickModule (modReverb);
            check (onNow && getParam (p, "reverb_on") < 0.5f, "an effect's button switches it on and off");

            const auto reply = ed->describe ("slow gritty reverse with vinyl");
            check (reply.startsWith ("Set from:") && getParam (p, "reverse") > 0.99f && getParam (p, "vinyl_on") > 0.5f && getParam (p, "dist_on") > 0.5f && roundToInt (getParam (p, "stutter")) == 7,
                   "the words box: \"" + reply + "\"");
            check (ed->describe ("qwertyuiop").startsWith ("No words I know"), "and says so when it knows none of them");

            ed->clickRandom();
            ed->refreshForTests();
            check (ed->shownPresetName().startsWith ("Random"), "the die makes a new setting (" + ed->shownPresetName() + ")");
            p.loadFactoryPreset (1);
            ed->refreshForTests();
            check (ed->shownPresetName() == "Roll Up", "the preset's name is shown");
            setParam (p, "mix", 0.9f);
            ed->refreshForTests();
            check (ed->shownPresetName() == "Roll Up *", "with a star once it has been changed");

            ed->clickLearn();
            const auto t1 = ed->shownLearn();
            setParam (p, "swing", 0.3f);
            const auto t2 = ed->shownLearn();
            p.handleController (30, 50);
            check (t1 == "MOVE A CONTROL" && t2 == "NOW A MIDI KNOB" && ed->shownLearn() == "LEARN" && p.controllerFor ("swing") == 30, "the LEARN button talks the player through it");
        }
    }

    {   // how much it costs
        StutProcessor p;
        setParam (p, "roll", 1.0f);  setParam (p, "pitch", 7.0f);  setParam (p, "reverse", 0.5f);  setParam (p, "stop", 0.25f);  setParam (p, "refresh", 4.0f);
        for (int m = 0; m < numModules; ++m) setParam (p, moduleParam (m, "on"), 1.0f);
        const auto longIn = testSound (bar * 10);
        const auto t0 = Time::getMillisecondCounterHiRes();
        const auto out = play (p, longIn);
        const double seconds = (Time::getMillisecondCounterHiRes() - t0) / 1000.0, audio = longIn.getNumSamples() / sr;
        std::cout << "      everything on: " << String (audio / seconds, 1) << " x real time" << std::endl;
        check (finite (out) && peakOf (out) <= 0.9661f && audio / seconds > 4.0, "everything on at once: finite, under the limiter's ceiling, and fast enough");
    }

    temp.deleteRecursively();
    {   // the loudness controls (an effect: a tone goes in)
        StutProcessor p;
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { p.loadFactoryPreset (1); }, false };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (an effect: a tone goes in; the Mix knob is the one listened to)
        mapcheck::Options o;
        o.param = "mix";
        o.synth = false;
        o.loadPreset = [] (AudioProcessor& p) { static_cast<StutProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<StutProcessor> (check, o);
    }
    {   // MAP: Woodpecker's own modulator is the level of the sound coming in
        struct Seen { float quiet = -1.0f, first = -1.0f, heardFirst = -1.0f, top = -1.0f, loud = -1.0f, knob = -1.0f;  double fall = -1.0;  bool clean = true; };
        const auto listen = [] (int blockSize)
        {
            StutProcessor p;
            auto& m = p.modMap;
            const int mix = m.indexOf ("mix");
            setParam (p, "mix", 0.2f);
            m.addModRoute (0, mix, 0.5f);
            p.setPlayConfigDetails (2, 2, sr, blockSize);
            p.prepareToPlay (sr, blockSize);
            p.setTransportForTests (bpm, true, 0.0);
            Seen seen;
            long long at = 0;
            const auto run = [&] (float level)                 // one block of a tone that starts at its peak (level 0: silence)
            {
                AudioBuffer<float> b (2, blockSize);
                for (int i = 0; i < blockSize; ++i, ++at)
                {
                    const float v = level * std::cos (MathConstants<float>::twoPi * 220.0f * (float) at / (float) sr);
                    b.setSample (0, i, v);  b.setSample (1, i, v);
                }
                MidiBuffer midi;
                p.processBlock (b, midi);
                seen.clean = seen.clean && finite (b);
            };
            for (int i = 0; i * blockSize < (int) (0.25 * sr); ++i) run (0.0f);
            seen.quiet = m.sourceValue (0);
            at = 0;
            run (0.5f);
            seen.first = m.sourceValue (0);  seen.heardFirst = m.heardValue (mix);
            for (int i = 0; i * blockSize < (int) (0.25 * sr); ++i) run (0.5f);
            const float top = m.sourceValue (0);               // where it stands when the sound stops (between two peaks of the tone it has begun to fall)
            int blocks = 0;
            while (m.sourceValue (0) > top / MathConstants<float>::euler && blocks * blockSize < (int) sr) { run (0.0f);  ++blocks; }
            seen.top = top;  seen.fall = (double) blocks * blockSize / sr;
            run (3.0f);
            seen.loud = m.sourceValue (0);
            seen.knob = getParam (p, "mix");
            return seen;
        };
        StutProcessor named;
        check (named.modMap.numOwnSources() == 5 && named.modMap.source (0).name == "Input Level" && ! named.modMap.source (0).bipolar,
               "the first MAP source of its own: Input Level (0..1)");
        const auto small = listen (64), large = listen (512);
        std::cout << "      Input Level with a tone at half scale: " << String (small.first, 3) << " in its first block (64 samples), " << String (large.first, 3)
                  << " (512); when the tone stops it stands at " << String (small.top, 3) << " and " << String (large.top, 3) << ", and is down to 1/e of that after "
                  << String (small.fall * 1000.0, 1) << " ms and " << String (large.fall * 1000.0, 1) << " ms" << std::endl;
        check (small.quiet == 0.0f && large.quiet == 0.0f && std::abs (small.first - 0.5f) < 0.001f && std::abs (large.first - 0.5f) < 0.001f,
               "Input Level is 0 in silence and is the peak of the sound as soon as it comes in");
        check (std::abs (small.heardFirst - 0.45f) < 0.001f && std::abs (large.heardFirst - 0.45f) < 0.001f && std::abs (small.knob - 0.2f) < 1.0e-6f,
               "a route from it is heard in that very block (Mix 20 % + 0.50 x 0.5 = " + String (small.heardFirst, 3) + "), and the Mix knob stays put");
        check (small.top > 0.47f && large.top > 0.47f && small.fall >= 0.15 && small.fall <= 0.15 + 65.0 / sr && large.fall >= 0.15 && large.fall <= 0.15 + 513.0 / sr,
               "it holds through the tone and falls back over 150 ms once the sound stops, the same at 64 and at 512 samples a block (to the block)");
        check (small.loud == 1.0f && large.loud == 1.0f && small.clean && large.clean, "sound over full scale reads as 1, never more");
    }
    {   // NuRAD: breath, lip, bite and bend are found with no setup and are MAP modulators (the Mix knob is the one listened to)
        windcheck::Options o;
        o.param = "mix";
        o.setup = [] (AudioProcessor& p) { auto& s = static_cast<StutProcessor&> (p);  s.loadFactoryPreset (1);  s.setTransportForTests (bpm, true, 0.0); };
        windcheck::checkWindSources<StutProcessor> (check, o);
    }
    {   // MAP and the user presets: a preset saved with routes in use does not carry them, and loading it leaves them alone
        const auto folder = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_stut_check_map_" + String (Time::getMillisecondCounter()));
        StutProcessor p;
        p.setUserPresetFolder (folder);
        auto& m = p.modMap;
        m.addModRoute (0, m.indexOf ("depth"), -0.4f);
        m.addMidiRoute (74, m.indexOf ("lp_amt"));
        MemoryBlock state;
        p.getStateInformation (state);
        p.setStateInformation (state.getData(), (int) state.getSize());
        const auto before = mapcheck::describe (m);
        setParam (p, "swing", 0.25f);
        const bool savedOk = p.saveUserPreset ("Mapped").wasOk();
        const auto text = folder.getChildFile ("Mapped.woodpecker").loadFileAsString();
        check (savedOk && text.contains ("swing") && ! text.contains ("MODMAP") && m.numRoutes() == 2, "a user preset saved while routes are in use has no routes in it");
        p.initPatch();
        check (p.loadUserPreset ("Mapped") && std::abs (getParam (p, "swing") - 0.25f) < 1.0e-4f && mapcheck::describe (m) == before,
               "and loading a user preset leaves the routes as they are (" + String (m.numRoutes()) + " routes)");
        folder.deleteRecursively();
    }
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        StutProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        mapcheck::checkMapUi (*ed, p.modMap, check);
    }
    {   // MAP on the screen, Woodpecker's own controls: the pill's place in the header, every control naming its parameter, the two
        // large knobs (one of two parameters each), the trigger row, an effect's pop-up beside the MAP card, and every parameter
        // reached by a drop
        using namespace mapcheck::screen;
        using skweepy::ui::MapButton;
        std::cout << "---- mapping, on the screen: Woodpecker's own controls" << std::endl;
        const auto say = [] (const String& t) { std::cout << "      " << t << std::endl; };
        StutProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* se = dynamic_cast<StutEditor*> (ed.get());
        auto& m = p.modMap;
        auto* pill = MapButton::findIn (*ed);
        std::vector<skweepy::ui::LoudnessButton*> louds;
        collect (*ed, louds, nullptr);
        check (se != nullptr && pill != nullptr && louds.size() == 1, "the editor has one MAP pill and one loudness pill");
        if (se != nullptr && pill != nullptr && louds.size() == 1)
        {
            Witness witness;
            for (auto* q : p.getParameters()) q->addListener (&witness);
            const auto only = [&] (const String& id)                // the one parameter that changed is this one
            {
                auto* q = p.apvts.getParameter (id);
                return q != nullptr && witness.changed.size() == 1 && witness.changed[0] == q->getParameterIndex();
            };
            const auto values = [&p] { std::vector<float> v;  for (auto* q : p.getParameters()) v.push_back (q->getValue());  return v; };
            const auto atStart = values();
            auto* host = pill->getParentComponent();
            const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };

            // ---- the pill's place: in the header, right beside the loudness pill; nothing in the header lies over anything else
            {
                const auto pillAt = pill->getBounds(), loud = louds[0]->getBounds();
                std::vector<Component*> header;
                for (auto* c : host->getChildren())
                    if (c->isVisible() && ! c->getBounds().isEmpty() && c->getBottom() <= 62) header.push_back (c);
                int over = 0;
                bool inside = true;
                for (size_t i = 0; i < header.size(); ++i)
                {
                    inside = inside && host->getLocalBounds().reduced (8).contains (header[i]->getBounds());
                    for (size_t j = i + 1; j < header.size(); ++j) over += header[i]->getBounds().intersects (header[j]->getBounds()) ? 1 : 0;
                }
                const int gap = loud.getX() - pillAt.getRight();
                say ("the MAP pill is at " + pillAt.toString() + ", the loudness pill at " + loud.toString() + "; the header has " + String ((int) header.size()) + " parts");
                check (pillAt.getWidth() == 52 && pillAt.getHeight() == 28 && pillAt.getCentreY() == loud.getCentreY() && gap >= 4 && gap <= 12,
                       "the MAP pill is 52 x 28, level with the loudness pill and right beside it (" + String (gap) + " px apart)");
                check (header.size() == 10 && over == 0 && inside,
                       "the header's ten parts (name, presets, Save, die, MAP, loudness, tempo, Learn, two meters) lie inside the window, and none lies over another");
            }

            // ---- every control names its parameter
            std::vector<Slider*> knobs;  std::vector<Button*> switches;  std::vector<ComboBox*> menus;  std::vector<Component*> frames;
            {
                std::vector<Component*> all;
                collect (*ed, all, nullptr);
                int noParam = 0;
                StringArray ids, bad;
                for (auto* c : all)
                {
                    if (! namesParam (*c)) continue;
                    const auto id = namedParam (*c);
                    if (id.isEmpty()) { ++noParam;  continue; }
                    ids.addIfNotAlreadyThere (id);
                    if (m.indexOf (id) < 0 || p.apvts.getParameter (id) == nullptr) bad.add (id);
                    if (auto* k = dynamic_cast<Slider*> (c))         knobs.push_back (k);
                    else if (auto* b = dynamic_cast<Button*> (c))    switches.push_back (b);
                    else if (auto* x = dynamic_cast<ComboBox*> (c))  menus.push_back (x);
                    else                                             frames.push_back (c);
                }
                int own = 0;
                for (int i = 0; i < m.numParams(); ++i) own += skweepy::LoudnessControl::isOwnId (m.paramId (i)) ? 0 : 1;
                say (String ((int) (knobs.size() + switches.size() + menus.size() + frames.size())) + " controls name a parameter: " + String ((int) knobs.size()) + " knobs, "
                     + String ((int) switches.size()) + " switches, " + String ((int) menus.size()) + " menus and " + String ((int) frames.size()) + " of another kind; "
                     + String (ids.size()) + " different parameters of the plug-in's " + String (own) + "; " + String (noParam) + " buttons say they are no parameter's");
                check (bad.isEmpty(), "every control that names a parameter names a real one" + (bad.isEmpty() ? String() : ": not real: " + bad.joinIntoString (" ")));
                check (knobs.size() == 228 && switches.size() == 52 && menus.size() == 24 && frames.size() == 3,
                       "they are the 228 knobs, the 52 switches, the 24 Motion Rate menus, the trigger row and the frames of the two large knobs");
                check (ids.size() == own && own == 17 + 9 * numModules, "between them they name every one of the plug-in's own " + String (own) + " parameters");
                check (noParam == 2 * numModules, "the MAIN and ADVANCED tab buttons of the 24 pop-ups say they are no parameter's (" + String (noParam) + ")");
            }

            // ---- and names it rightly: moved by itself, each control changes the parameter it names and no other
            Component* row = nullptr;  Component* stutterFrame = nullptr;  Component* refreshFrame = nullptr;
            for (auto* f : frames)
            {
                if (namedParam (*f) == "trigger") row = f;
                if (namedParam (*f) == "stutter") stutterFrame = f;
                if (namedParam (*f) == "refresh") refreshFrame = f;
            }
            std::vector<TextButton*> choices;
            if (row != nullptr) collect (*row, choices, nullptr);
            {
                int total = 0;
                StringArray wrong;
                const auto judge = [&] (Component& c)
                {
                    ++total;
                    if (! only (namedParam (c))) wrong.add (namedParam (c) + (witness.changed.empty() ? " (nothing changed)" : " (something else changed)"));
                };
                for (auto* k : knobs)
                {
                    const double was = k->getValue();
                    witness.reset();
                    k->setValue (farEnd (*k), sendNotificationSync);
                    judge (*k);
                    k->setValue (was, sendNotificationSync);
                }
                for (auto* b : switches)
                {
                    const bool was = b->getToggleState();
                    witness.reset();
                    b->setToggleState (! was, sendNotificationSync);
                    judge (*b);
                    b->setToggleState (was, sendNotificationSync);
                }
                for (auto* x : menus)
                {
                    const int was = x->getSelectedItemIndex();
                    witness.reset();
                    x->setSelectedItemIndex (was == 0 ? 1 : 0, sendNotificationSync);
                    judge (*x);
                    x->setSelectedItemIndex (was, sendNotificationSync);
                }
                check (total == 304 && wrong.isEmpty(), "moved by itself, each of the " + String (total) + " knobs, switches and menus changes the parameter it names and no other"
                                                            + (wrong.isEmpty() ? String() : ": " + wrong.joinIntoString (", ", 0, 8)));
                bool rowRight = choices.size() == 3;
                for (int i = 0; rowRight && i < 3; ++i)
                {
                    const int k = (i + 1) % 3;                      // HOLD A KEY, KEYS, then back to ALWAYS
                    witness.reset();
                    choices[(size_t) k]->onClick();
                    rowRight = only ("trigger") && roundToInt (getParam (p, "trigger")) == k && choices[(size_t) k]->getToggleState() && witness.begins == 1 && witness.ends == 1;
                }
                check (rowRight, "each of the trigger row's three choices sets Trigger, as one gesture");
                check (unmoved (atStart, values()), "and all of them are back where they were");
            }

            // ---- the two large knobs are one of two parameters each: the frame names the one that shows
            {
                const auto names = [&] (const char* a, const char* b)
                {
                    auto* ka = shownKnobIn (stutterFrame);
                    auto* kb = shownKnobIn (refreshFrame);
                    return stutterFrame != nullptr && refreshFrame != nullptr && ka != nullptr && kb != nullptr
                        && namedParam (*stutterFrame) == a && namedParam (*ka) == a && namedParam (*refreshFrame) == b && namedParam (*kb) == b;
                };
                const bool synced = names ("stutter", "refresh");
                setParam (p, "stutter_sync", 0.0f);  setParam (p, "refresh_sync", 0.0f);
                se->refreshForTests();
                const bool free = names ("stutter_ms", "refresh_ms");
                setParam (p, "stutter_sync", 1.0f);  setParam (p, "refresh_sync", 1.0f);
                se->refreshForTests();
                check (synced && free && names ("stutter", "refresh"),
                       "the frames of STUTTER and REFRESH name the knob that shows: the note lengths while SYNC is on, the millisecond knobs while it is off");
            }

            // with the MAP card closed an effect's pop-up opens in the middle of the window
            const auto dampY = [&]
            {
                std::vector<Slider*> all;
                collect (*ed, all, nullptr);
                for (auto* k : all) if (namedParam (*k) == moduleParam (modReverb, "y") && showing (*k, *ed)) return centreOf (*k).y;
                return -1;
            };
            se->openEffect (modReverb, 1);
            const int middleY = dampY();
            se->closeEffect();

            // ---- the panel open
            pill->mouseUp (click (*pill));
            auto* panel = pill->getPanel();
            check (panel != nullptr && m.isPicking() && panel->getParentComponent() == host, "the MAP panel opens");
            if (panel != nullptr && row != nullptr && choices.size() == 3 && stutterFrame != nullptr && refreshFrame != nullptr)
            {
                const int lfoA = m.numOwnSources(), lfoB = lfoA + 1;
                const auto cardAt = panel->getBounds();
                const auto clearOf = [&] (Point<int> at)            // the card is in the way: move it, as the player would
                {
                    if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                    return ! panel->getBounds().contains (at);
                };
                // the control of a parameter that is on the screen now and takes a drop at its centre (the card moved out of its way, or not)
                const auto controlOf = [&] (const String& id, bool moveCard) -> Component*
                {
                    std::vector<Component*> every;
                    collect (*host, every, panel);
                    for (auto* c : every)
                        if (isUsual (*c) && namesParam (*c) && namedParam (*c) == id && showing (*c, *host))
                        {
                            const auto at = centreOf (*c);
                            if ((moveCard ? clearOf (at) : ! panel->getBounds().contains (at)) && panel->controlAt (at) == c) return c;
                        }
                    return nullptr;
                };
                const auto unlight = [&] { if (panel->litSource() >= 0) panel->clickSource (panel->litSource()); };
                // a modulator let go at a point: the id of the parameter it now moves ("": none). The route is taken away again.
                const auto dropId = [&] (int source, Point<int> at)
                {
                    const int r = panel->dropAt (source, at);
                    if (r < 0) { unlight();  return String(); }
                    const auto id = m.paramId (m.route (r).param);
                    m.removeRoute (r);
                    return id;
                };
                say ("the panel: " + cardAt.toString() + ", " + String (panel->numChips()) + " modulators (" + m.source (0).name + ", LFO A, LFO B)");

                // ---- an effect's pop-up and the MAP card: the card stays in front, the pop-up opens clear of it
                {
                    se->clickAdvanced (modReverb);
                    const bool front = host->getChildComponent (host->getNumChildComponents() - 1) == panel && se->shownEffect() == modReverb && se->shownEffectTab() == 1;
                    const int lowY = dampY();
                    const auto before = values();
                    witness.reset();
                    int reached = 0;
                    StringArray missed;
                    const auto tryAll = [&] (std::initializer_list<const char*> ids)
                    {
                        for (const char* id : ids)
                        {
                            const auto full = moduleParam (modReverb, id);
                            auto* c = controlOf (full, false);
                            if (c != nullptr && dropId (lfoA, centreOf (*c)) == full) ++reached; else missed.add (full);
                        }
                    };
                    tryAll ({ "y", "mix", "trim", "lfo", "lforate", "build" });
                    se->openEffect (modReverb, 0);
                    tryAll ({ "on", "amt", "x" });
                    // its tab buttons take no drop and are not pressed by one
                    std::vector<TextButton*> buttons;
                    collect (*host, buttons, panel);
                    TextButton* tab = nullptr;
                    for (auto* b : buttons) if (b->getButtonText() == "ADVANCED" && b->getRadioGroupId() != 0 && showing (*b, *host)) tab = b;
                    const bool tabLeft = tab != nullptr && panel->controlAt (centreOf (*tab)) == nullptr && dropId (lfoA, centreOf (*tab)).isEmpty() && se->shownEffectTab() == 0;
                    say ("Reverb's pop-up: its Damp knob is at y = " + String (middleY) + " with the MAP card closed, and at y = " + String (lowY) + " with the card open (the card ends at y = "
                         + String (cardAt.getBottom()) + ")");
                    check (front, "with the MAP card open an effect's ADVANCED button still opens its pop-up, and the card stays in front of it");
                    check (std::abs (middleY - host->getHeight() / 2) < 60 && lowY > cardAt.getBottom() + 40,
                           "the pop-up opens in the middle of the window when the card is closed, and below the card when it is open");
                    check (reached == 9 && missed.isEmpty(), "all nine controls of the pop-up (six on ADVANCED, three on MAIN) take a drop where they stand, the card not moved ("
                                                                 + String (reached) + " of 9" + (missed.isEmpty() ? String() : ", not: " + missed.joinIntoString (" ")) + ")");
                    check (panel->getBounds() == cardAt && unmoved (before, values()) && witness.changed.empty() && witness.begins == 0 && m.numRoutes() == 0,
                           "those drops moved no parameter and opened no gesture");
                    check (tabLeft, "a tab button of the pop-up takes no drop, and the drop does not press it");
                    se->closeEffect();
                    check (se->shownEffect() == -1 && pill->isOpen() && m.isPicking(), "the pop-up closes and the MAP card stays open");
                }

                // ---- click to pick, on Woodpecker's own controls
                {
                    const int trig = m.indexOf ("trigger");
                    witness.reset();
                    choices[0]->onClick();                           // ALWAYS, the choice that is lit already: the click changes nothing
                    panel->tick();
                    const bool litPick = panel->pickedParam() == trig && witness.changed.empty() && witness.begins == 1 && witness.ends == 1;
                    const String said = panel->statusText();
                    choices[2]->onClick();                           // KEYS
                    const bool went = roundToInt (getParam (p, "trigger")) == 2;
                    panel->tick();
                    const bool otherPick = went && panel->pickedParam() == trig && roundToInt (getParam (p, "trigger")) == 0 && choices[0]->getToggleState() && ! choices[2]->getToggleState();
                    say ("clicked ALWAYS in the trigger row; it says: \"" + said + "\"");
                    check (litPick && said.containsIgnoreCase ("picked"), "a click on the trigger choice that is already lit picks Trigger (a gesture opens and closes, nothing changes)");
                    check (otherPick, "a click on another choice picks it too, and the row is put back as it was");

                    struct Flip { const char* id;  const char* what; };
                    for (const auto& f : { Flip { "on", "the ON button" }, Flip { "freeze", "FREEZE" }, Flip { "stutter_sync", "STUTTER's SYNC button" }, Flip { "reverb_on", "an effect's switch (Reverb)" } })
                    {
                        auto* b = dynamic_cast<Button*> (controlOf (f.id, true));
                        const float before = getParam (p, f.id);
                        bool flipped = false, picked = false, back = false;
                        if (b != nullptr)
                        {
                            const bool was = b->getToggleState();
                            b->setToggleState (! was, sendNotificationSync);         // what a click does
                            flipped = std::abs (getParam (p, f.id) - before) > 0.5f;
                            panel->tick();
                            se->refreshForTests();
                            picked = panel->pickedParam() == m.indexOf (f.id);
                            back = std::abs (getParam (p, f.id) - before) < 1.0e-6f && b->getToggleState() == was;
                        }
                        check (flipped && picked && back, String ("a click on ") + f.what + " picks its parameter, and the switch is put back");
                    }
                    check (namedParam (*stutterFrame) == "stutter" && shownKnobIn (stutterFrame) != nullptr && namedParam (*shownKnobIn (stutterFrame)) == "stutter",
                           "after SYNC was picked the STUTTER knob is still the note length");

                    // a real press on the STUTTER knob: mouse down, a drag, mouse up
                    auto* knob = shownKnobIn (stutterFrame);
                    const int stut = m.indexOf ("stutter");
                    clearOf (centreOf (*knob));
                    const float before = m.param (stut)->getValue();
                    const double shownBefore = knob->getValue();
                    const auto from = knob->getLocalBounds().getCentre().toFloat(), to = from.translated (0.0f, -60.0f);
                    witness.reset();
                    knob->mouseDown (mouse (*knob, from, from, false));
                    knob->mouseDrag (mouse (*knob, to, from, true));
                    const bool turned = std::abs (m.param (stut)->getValue() - before) > 0.05f && witness.begins == 1 && witness.ends == 0;
                    panel->tick();
                    const bool held = panel->pickedParam() == stut && m.isHeld (stut) && std::abs (m.param (stut)->getValue() - before) > 0.05f;
                    knob->mouseUp (mouse (*knob, to, from, true));
                    panel->tick();
                    check (turned && held && std::abs (m.param (stut)->getValue() - before) < 1.0e-6f && std::abs (knob->getValue() - shownBefore) < 1.0e-9 && witness.begins == witness.ends,
                           "the STUTTER knob pressed and dragged with the mouse: it turns, it is picked while it is held, and it is back once it is let go");
                    check (unmoved (atStart, values()) && m.numRoutes() == 0, "picking left every parameter where it was, and made no route");
                }

                // ---- a modulator dropped on Woodpecker's own controls
                {
                    struct Spot { String what;  Component* expect;  Point<int> at;  String id; };
                    const auto pointIn = [&] (Component& c, int x, int y) { return host->getLocalPoint (&c, Point<int> (x, y)); };
                    const auto run = [&] (const std::vector<Spot>& spots, StringArray& failed)
                    {
                        int good = 0;
                        for (const auto& s : spots)
                        {
                            const bool found = s.expect != nullptr && clearOf (s.at) && panel->controlAt (s.at) == s.expect;
                            const auto got = dropId (lfoA, s.at);
                            if (found && got == s.id) ++good; else failed.add (s.what + " (" + (! found ? "another control is found there" : got.isEmpty() ? "nothing" : got) + ")");
                        }
                        return good;
                    };
                    auto* knob = shownKnobIn (stutterFrame);
                    auto* amount = dynamic_cast<Slider*> (controlOf ("reverb_amt", true));
                    auto* amountFrame = amount != nullptr ? amount->getParentComponent() : nullptr;
                    std::vector<Spot> spots;
                    spots.push_back ({ "the trigger row", row, centreOf (*row), "trigger" });
                    spots.push_back ({ "the left end of the trigger row", row, pointIn (*row, 20, row->getHeight() / 2), "trigger" });
                    spots.push_back ({ "the STUTTER knob", knob, centreOf (*stutterFrame), "stutter" });
                    spots.push_back ({ "the word STUTTER over it", stutterFrame, pointIn (*stutterFrame, stutterFrame->getWidth() / 2, 12), "stutter" });
                    spots.push_back ({ "the value under it", stutterFrame, pointIn (*stutterFrame, stutterFrame->getWidth() / 2, stutterFrame->getHeight() - 38), "stutter" });
                    spots.push_back ({ "STUTTER's SYNC button", controlOf ("stutter_sync", true), {}, "stutter_sync" });
                    spots.push_back ({ "the word REFRESH", refreshFrame, pointIn (*refreshFrame, refreshFrame->getWidth() / 2, 12), "refresh" });
                    spots.push_back ({ "the ON button", controlOf ("on", true), {}, "on" });
                    spots.push_back ({ "FREEZE", controlOf ("freeze", true), {}, "freeze" });
                    spots.push_back ({ "the Depth knob", controlOf ("depth", true), {}, "depth" });
                    spots.push_back ({ "the Pitch knob in MOVE", controlOf ("pitch", true), {}, "pitch" });
                    spots.push_back ({ "Reverb's switch", controlOf ("reverb_on", true), {}, "reverb_on" });
                    spots.push_back ({ "Reverb's amount knob", amount, {}, "reverb_amt" });
                    if (amountFrame != nullptr) spots.push_back ({ "the word under that knob", amount, pointIn (*amountFrame, amountFrame->getWidth() / 2, amountFrame->getHeight() - 4), "reverb_amt" });
                    for (auto& s : spots) if (s.at == Point<int>() && s.expect != nullptr) s.at = centreOf (*s.expect);
                    const auto before = values();
                    witness.reset();
                    StringArray failed;
                    const int good = run (spots, failed);
                    const bool still = unmoved (before, values()) && witness.changed.empty() && witness.begins == 0;
                    check (good == (int) spots.size(), "a modulator dropped on the trigger row, the two large knobs (the knob, its name, its value, its SYNC button), the buttons, "
                                                           "the knobs and an effect's tile makes a route to that parameter (" + String (good) + " of " + String ((int) spots.size()) + ")"
                                                           + (failed.isEmpty() ? String() : ": not " + failed.joinIntoString (", ")));
                    check (still, "those drops moved no parameter and opened no gesture: every control says which parameter it is");

                    setParam (p, "stutter_sync", 0.0f);  setParam (p, "refresh_sync", 0.0f);
                    se->refreshForTests();
                    std::vector<Spot> freeSpots;
                    freeSpots.push_back ({ "the STUTTER knob", shownKnobIn (stutterFrame), centreOf (*stutterFrame), "stutter_ms" });
                    freeSpots.push_back ({ "the word STUTTER", stutterFrame, pointIn (*stutterFrame, stutterFrame->getWidth() / 2, 12), "stutter_ms" });
                    freeSpots.push_back ({ "the REFRESH knob", shownKnobIn (refreshFrame), centreOf (*refreshFrame), "refresh_ms" });
                    freeSpots.push_back ({ "the value under REFRESH", refreshFrame, pointIn (*refreshFrame, refreshFrame->getWidth() / 2, refreshFrame->getHeight() - 38), "refresh_ms" });
                    StringArray freeFailed;
                    const int freeGood = run (freeSpots, freeFailed);
                    setParam (p, "stutter_sync", 1.0f);  setParam (p, "refresh_sync", 1.0f);
                    se->refreshForTests();
                    check (freeGood == 4, "with SYNC off a drop on STUTTER or REFRESH (the knob, its name, its value) goes to the millisecond knob that shows (" + String (freeGood) + " of 4)"
                                              + (freeFailed.isEmpty() ? String() : ": not " + freeFailed.joinIntoString (", ")));

                    // what is no parameter's control takes no drop, and a drop does not press it
                    std::vector<Component*> every;
                    collect (*host, every, panel);
                    std::vector<Spot> others;
                    bool anAdvanced = false;
                    for (auto* c : every)
                    {
                        if (! showing (*c, *host)) continue;
                        auto* tb = dynamic_cast<TextButton*> (c);
                        const auto text = tb != nullptr ? tb->getButtonText() : String();
                        if (tb != nullptr && (text == "SAVE" || text == "LEARN" || text == "GO")) others.push_back ({ text, c, centreOf (*c), {} });
                        if (tb != nullptr && dynamic_cast<skweepy::bass::ui::Stepper*> (c->getParentComponent()) != nullptr) others.push_back ({ "the preset's name", c, centreOf (*c), {} });
                        if (tb != nullptr && text == "ADVANCED" && ! anAdvanced) { anAdvanced = true;  others.push_back ({ "an ADVANCED button", c, centreOf (*c), {} }); }
                        if (auto* sb = dynamic_cast<skweepy::bass::ui::SignButton*> (c))
                            others.push_back ({ sb->sign == skweepy::bass::ui::SignButton::die ? "the die" : "a preset arrow", c, centreOf (*c), {} });
                        if (dynamic_cast<MidiKeyboardComponent*> (c) != nullptr) others.push_back ({ "the keys", c, centreOf (*c), {} });
                        if (dynamic_cast<TextEditor*> (c) != nullptr) others.push_back ({ "the words box", c, centreOf (*c), {} });
                    }
                    others.push_back ({ "the picture", nullptr, { 290, 160 }, {} });
                    others.push_back ({ "the plug-in's name", nullptr, { 120, 30 }, {} });
                    const auto name = se->shownPresetName();
                    const auto beforeOthers = values();
                    int refused = 0;
                    StringArray took;
                    for (const auto& o : others)
                    {
                        clearOf (o.at);
                        const int r = panel->dropAt (lfoA, o.at);
                        const bool ok = r < 0 && panel->statusText() == "Could not tell which control that is. Click it instead." && panel->litSource() == lfoA && m.numRoutes() == 0;
                        if (r >= 0) m.removeRoute (r);
                        unlight();
                        if (ok) ++refused; else took.add (o.what);
                    }
                    se->refreshForTests();
                    check (others.size() == 12 && refused == (int) others.size(), "the picture, the keys, the words box, the preset bar, Save, the die, Learn, GO, an ADVANCED button and the plug-in's name take no drop: "
                                                                                   "the panel says to click instead (" + String (refused) + " of " + String ((int) others.size()) + ")"
                                                                                   + (took.isEmpty() ? String() : ": not " + took.joinIntoString (", ")));
                    check (se->shownEffect() == -1 && ! p.isLearning() && se->shownPresetName() == name && unmoved (beforeOthers, values()),
                           "and none of them was pressed by the drop: no pop-up, no MIDI learn, the same preset, every parameter where it was");
                }

                // ---- every parameter: is there a control a modulator can be dropped on? Each control on the screen takes a drop at its
                //      centre: the main screen (SYNC on, then off), each effect's pop-up on both tabs, and the loudness card
                {
                    std::vector<bool> reached ((size_t) m.numParams(), false);
                    int drops = 0, moved = 0;
                    const auto sweep = [&]
                    {
                        std::vector<Component*> every;
                        collect (*host, every, panel);
                        int made = 0;
                        for (auto* c : every)
                        {
                            auto* b = dynamic_cast<Button*> (c);
                            const bool usual = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr
                                            || (b != nullptr && b->getClickingTogglesState() && b->getRadioGroupId() == 0 && dynamic_cast<Slider*> (c->getParentComponent()) == nullptr);
                            if ((! usual && ! (namesParam (*c) && namedParam (*c).isNotEmpty())) || dynamic_cast<MapButton*> (c) != nullptr || ! showing (*c, *host)) continue;
                            const auto at = centreOf (*c);
                            if (! host->getLocalBounds().contains (at) || ! clearOf (at) || panel->controlAt (at) != c) continue;
                            const auto before = values();
                            const int r = panel->dropAt (lfoB, at);
                            if (r >= 0) { reached[(size_t) m.route (r).param] = true;  m.removeRoute (r);  ++drops;  ++made; }
                            else unlight();
                            if (! unmoved (before, values())) ++moved;
                        }
                        return made;
                    };
                    const auto count = [&] { int n = 0;  for (const bool r : reached) n += r ? 1 : 0;  return n; };
                    sweep();
                    setParam (p, "stutter_sync", 0.0f);  setParam (p, "refresh_sync", 0.0f);
                    se->refreshForTests();
                    sweep();
                    setParam (p, "stutter_sync", 1.0f);  setParam (p, "refresh_sync", 1.0f);
                    se->refreshForTests();
                    const int onMain = count();
                    for (int mod = 0; mod < numModules; ++mod)
                        for (int tab = 0; tab < 2; ++tab) { se->openEffect (mod, tab);  sweep(); }
                    se->closeEffect();
                    const int withPopups = count();
                    skweepy::ui::LoudnessButton::openAllIn (*ed);
                    const bool cardInFront = host->getChildComponent (host->getNumChildComponents() - 1) == panel;
                    sweep();
                    louds[0]->close();
                    const int all = count();
                    StringArray none;
                    for (int i = 0; i < m.numParams(); ++i) if (! reached[(size_t) i]) none.add (m.paramId (i));
                    say (String (all) + " of " + String (m.numParams()) + " parameters have a control a drop reaches: " + String (onMain) + " on the main screen, "
                         + String (withPopups - onMain) + " more in the effects' pop-ups, " + String (all - withPopups) + " more on the loudness card (" + String (drops) + " drops)");
                    say (none.isEmpty() ? String ("none is left without one") : "with none: " + none.joinIntoString (" "));
                    check (all == m.numParams() && none.isEmpty(), String (all) + " of " + String (m.numParams()) + " parameters have a control a drop reaches");
                    check (onMain == 17 + 3 * numModules && withPopups - onMain == 6 * numModules && all - withPopups == 7,
                           "the 17 main controls and each effect's three on the main screen, each effect's six more in its pop-up, and the seven loudness settings on their card");
                    check (cardInFront, "the MAP card stays in front of the loudness card too");
                    check (moved == 0 && m.numRoutes() == 0, "no drop left a parameter anywhere but where it was (" + String (moved) + " did)");
                }

                pill->mouseUp (click (*pill));
                check (! pill->isOpen() && ! m.isPicking() && m.numRoutes() == 0 && unmoved (atStart, values()),
                       "the panel closes: no route is left, and every parameter is where it started");
            }
            for (auto* q : p.getParameters()) q->removeListener (&witness);
        }
    }
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
