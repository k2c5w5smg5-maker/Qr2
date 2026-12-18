// Runs Lyrebird (the effect rack) headlessly: every factory preset, the rack's moves (choose, move, copy, clear), random racks,
// MIDI learn, state, user presets, the editor and the MAP (controllers and modulators onto any parameter, and the MAP pill and
// panel on the screen).
//   skweepy_lyre_check                                       the checks
//   skweepy_lyre_check --png out.png [preset index] [scale] [slot]     render the editor to an image (-1: as it opens)
//       SKWEEPY_SHOT_MAP=1 opens the MAP panel with two routes; =drag:x,y holds LFO A over that point of the editor (at scale 1),
//       =drop:x,y lets it go there
//   skweepy_lyre_check --process in.wav score.txt out.wav    play a sound file through the plug-in
// A score is lines of:  bpm 120 | preset "Skipping CD" | slot <n 1-8> <type id> [mix] | knob <n> <knob name> <value> |
//                       param <id> <value> | set <beat> <id> <value> | tail <seconds>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>
#include <set>

#include "lyre/LyreProcessor.h"
#include "lyre/LyrePresets.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "WindSourcesCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "lyre/ui/LyreEditor.h"

using namespace juce;
using namespace skweepy::lyre;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0, bpm = 120.0;
    constexpr int block = 128, beat = 24000, bar = 96000;

    // a test sound: a kick on every beat, a noise hat between, a bass note and a chord on top
    AudioBuffer<float> testSound (int samples)
    {
        AudioBuffer<float> b (2, samples);
        Random r (4711);
        for (int i = 0; i < samples; ++i)
        {
            const float t = (float) (i % beat) / (float) sr, tt = (float) i / (float) sr;
            const float kick = 0.5f * std::exp (-t * 14.0f) * std::sin (MathConstants<float>::twoPi * (45.0f * t + 14.0f * (1.0f - std::exp (-t * 30.0f))));
            const float tHat = (float) ((i + beat / 2) % beat) / (float) sr;
            const float hat = 0.2f * std::exp (-tHat * 60.0f);
            const float bass = 0.15f * std::sin (MathConstants<float>::twoPi * 55.0f * tt);
            const float chordEnv = 0.6f + 0.4f * std::sin (tt * 1.3f);
            const float chordL = 0.06f * chordEnv * (std::sin (MathConstants<float>::twoPi * 220.0f * tt) + std::sin (MathConstants<float>::twoPi * 277.2f * tt) + std::sin (MathConstants<float>::twoPi * 329.6f * tt));
            const float chordR = 0.06f * chordEnv * (std::sin (MathConstants<float>::twoPi * 220.4f * tt) + std::sin (MathConstants<float>::twoPi * 277.6f * tt) + std::sin (MathConstants<float>::twoPi * 330.1f * tt));
            b.setSample (0, i, kick + bass + chordL + hat * (r.nextFloat() * 2.0f - 1.0f));
            b.setSample (1, i, kick + bass + chordR + hat * (r.nextFloat() * 2.0f - 1.0f));
        }
        return b;
    }
    float rmsOf (const AudioBuffer<float>& b, int from, int to)    { return std::sqrt (0.5f * (std::pow (b.getRMSLevel (0, from, to - from), 2.0f) + std::pow (b.getRMSLevel (1, from, to - from), 2.0f))); }
    float peakOf (const AudioBuffer<float>& b)                     { return b.getMagnitude (0, b.getNumSamples()); }
    bool finite (const AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (ch, i))) return false;
        return true;
    }
    float maxDiff (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from = 0)
    {
        float d = 0.0f;
        for (int ch = 0; ch < jmin (a.getNumChannels(), b.getNumChannels()); ++ch)
            for (int i = from; i < a.getNumSamples(); ++i) d = jmax (d, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return d;
    }
    float meanDiff (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from, int to)
    {
        double d = 0.0;
        for (int i = from; i < to; ++i) d += std::abs (a.getSample (0, i) - b.getSample (0, i)) + std::abs (a.getSample (1, i) - b.getSample (1, i));
        return (float) (d / (2.0 * (to - from)));
    }

    AudioBuffer<float> play (LyreProcessor& p, const AudioBuffer<float>& in, bool hostPlaying = true,
                             const std::function<void (int, MidiBuffer&)>& at = {}, int channels = 2)
    {
        p.setPlayConfigDetails (channels, channels, sr, block);
        p.prepareToPlay (sr, block);
        p.setTransportForTests (bpm, hostPlaying, 0.0);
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
    void setParam (LyreProcessor& p, const String& id, float real)
    {
        if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (real));
        else { std::cout << "FAIL: no parameter " << id << std::endl;  ++failures; }
    }
    float getParam (LyreProcessor& p, const String& id)             { return p.apvts.getRawParameterValue (id)->load(); }
    String shown (LyreProcessor& p, const String& id)               { auto* prm = p.apvts.getParameter (id);  return prm->getText (prm->getValue(), 40); }
    int typeAt (LyreProcessor& p, int slot)                          { return roundToInt (getParam (p, slotParam (slot, "type"))); }
    int knobIndex (int type, const String& name)
    {
        for (int k = 0; k < numKnobs; ++k) if (unitInfo (type).k[k].name != nullptr && name == unitInfo (type).k[k].name) return k;
        return -1;
    }
    int findPreset (LyreProcessor& p, const String& name)
    {
        for (size_t i = 0; i < p.getFactoryPresets().size(); ++i) if (p.getFactoryPresets()[i].name == name) return (int) i;
        return -1;
    }

    int processFile (const File& inFile, const File& scoreFile, const File& outFile)
    {
        if (! scoreFile.existsAsFile()) { std::cerr << "no score file " << scoreFile.getFullPathName() << std::endl;  return 1; }
        AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (inFile));
        if (reader == nullptr) { std::cerr << "cannot read " << inFile.getFullPathName() << std::endl;  return 1; }
        const double rate = reader->sampleRate;
        LyreProcessor p;
        p.initPatch();
        struct Change { double beat; RangedAudioParameter* param; float value; };
        std::vector<Change> changes;
        double tempo = 120.0, tail = 0.0;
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
            else if (cmd == "tail") tail = t[1].getDoubleValue();
            else if (cmd == "preset")
            {
                const int found = findPreset (p, t[1].unquoted());
                if (found < 0) { std::cerr << "no factory preset called " << t[1] << std::endl;  return 1; }
                p.loadFactoryPreset (found);
            }
            else if (cmd == "slot")
            {
                const int s = t[1].getIntValue() - 1, type = typeFromId (t[2].toRawUTF8());
                if (type < 0 || ! isPositiveAndBelow (s, numSlots)) { std::cerr << "bad slot line: " << line << std::endl;  return 1; }
                p.chooseType (s, type);
                if (t.size() > 3) setParam (p, slotParam (s, "mix"), t[3].getFloatValue());
            }
            else if (cmd == "knob")
            {
                const int s = t[1].getIntValue() - 1, k = isPositiveAndBelow (s, numSlots) ? knobIndex (typeAt (p, s), t[2].unquoted()) : -1;
                if (k < 0) { std::cerr << "no knob " << t[2] << " in slot " << t[1] << std::endl;  return 1; }
                setParam (p, knobParam (s, k), knobNorm (unitInfo (typeAt (p, s)).k[k], t[3].getFloatValue()));
            }
            else if (cmd == "param") { if (auto* prm = param (t[1])) prm->setValueNotifyingHost (prm->convertTo0to1 (t[2].getFloatValue())); else return 1; }
            else if (cmd == "set")   { if (auto* prm = param (t[2])) changes.push_back ({ t[1].getDoubleValue(), prm, t[3].getFloatValue() }); else return 1; }
            else { std::cerr << "unknown score line: " << line << std::endl;  return 1; }
        }
        std::stable_sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.beat < b.beat; });
        const int inSamples = (int) reader->lengthInSamples, total = inSamples + (int) (tail * rate), small = 64;
        AudioBuffer<float> buf (2, total);
        buf.clear();
        reader->read (&buf, 0, inSamples, 0, true, true);
        if (reader->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, inSamples);
        p.setPlayConfigDetails (2, 2, rate, small);
        p.prepareToPlay (rate, small);
        p.setTransportForTests (tempo, true, 0.0);
        const double beatsPerSample = tempo / (60.0 * rate);
        size_t next = 0;
        for (int pos = 0; pos < total; pos += small)
        {
            const int n = jmin (small, total - pos);
            const double b1 = (pos + n) * beatsPerSample;
            while (next < changes.size() && changes[next].beat < b1) { auto& c = changes[next++];  c.param->setValueNotifyingHost (c.param->convertTo0to1 (c.value)); }
            MidiBuffer midi;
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

    // the first type that uses all six knobs, and the first that leaves its sixth unused
    int typeWithKnobs (bool allSix)
    {
        for (int t = 1; t < numTypes; ++t)
        {
            int used = 0;
            for (int k = 0; k < numKnobs; ++k) used += unitInfo (t).k[k].kind != Kind::none ? 1 : 0;
            const bool sixthFree = unitInfo (t).k[0].kind != Kind::none && unitInfo (t).k[numKnobs - 1].kind == Kind::none;
            if (allSix ? used == numKnobs : sixthFree) return t;
        }
        return -1;
    }

    // MAP on Lyrebird's own screen: the pill in the header, the controls that name their parameter (each slot's name button and
    // CHANGE stand for what the slot holds), the buttons that do a job, a click that picks, the rack's moves with the panel open,
    // and a drop on every control of every slot.
    void checkLyreMapUi()
    {
        using skweepy::ui::MapButton;
        using mapcheck::screen::click;
        using mapcheck::screen::collect;
        std::cout << "---- mapping, on Lyrebird's own screen" << std::endl;
        const auto say = [] (const String& text) { std::cout << "      " << text << std::endl; };
        const String clickInstead ("Could not tell which control that is. Click it instead.");

        const int six = typeWithKnobs (true), few = typeWithKnobs (false);
        check (six > 0 && few > 0, "there is an effect that uses all six knobs (" + String (unitInfo (jmax (0, six)).name) + ") and one that leaves the sixth unused ("
                                       + String (unitInfo (jmax (0, few)).name) + ")");
        if (six <= 0 || few <= 0) return;
        LyreProcessor p;
        auto& m = p.modMap;
        p.chooseType (0, six);
        p.chooseType (2, few);
        setParam (p, slotParam (2, "mix"), 0.4f);
        std::unique_ptr<AudioProcessorEditor> owner (p.createEditor());
        auto* ed = dynamic_cast<LyreEditor*> (owner.get());
        auto* pill = ed != nullptr ? MapButton::findIn (*ed) : nullptr;
        check (pill != nullptr, "Lyrebird's editor has the MAP pill");
        if (pill == nullptr) return;
        ed->selectSlot (0);
        ed->refreshForTests();
        auto* host = pill->getParentComponent();

        {   // the pill in the header
            skweepy::ui::LoudnessButton* loud = nullptr;
            std::vector<Component*> header;
            for (auto* c : host->getChildren())
            {
                if (auto* l = dynamic_cast<skweepy::ui::LoudnessButton*> (c)) loud = l;
                if (c->isVisible() && c->getBottom() <= 56 && ! c->getBounds().isEmpty()) header.push_back (c);
            }
            int overlaps = 0, outside = 0;
            for (size_t i = 0; i < header.size(); ++i)
            {
                if (! host->getLocalBounds().contains (header[i]->getBounds())) ++outside;
                for (size_t j = i + 1; j < header.size(); ++j) overlaps += header[i]->getBounds().intersects (header[j]->getBounds()) ? 1 : 0;
            }
            const int gap = loud != nullptr ? pill->getX() - loud->getRight() : -1;
            say ("the MAP pill: " + pill->getBounds().toString() + (loud != nullptr ? "; the loudness pill: " + loud->getBounds().toString() : String()) + "; "
                 + String ((int) header.size()) + " things in the header");
            check (pill->getWidth() == 52 && pill->getHeight() == 28 && loud != nullptr && loud->getY() == pill->getY() && loud->getHeight() == pill->getHeight()
                       && gap >= 4 && gap <= 10 && loud->getWidth() >= 90,
                   "the MAP pill is 52 x 28, right beside the loudness pill (" + String (gap) + " px apart), which keeps its width");
            check ((int) header.size() >= 10 && overlaps == 0 && outside == 0, "nothing in the header overlaps anything else or leaves the window (" + String (overlaps) + " overlaps)");
        }

        pill->mouseUp (click (*pill));
        auto* panel = pill->getPanel();
        check (panel != nullptr && m.isPicking(), "the panel opens");
        if (panel == nullptr) return;

        const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };
        const auto showing = [&] (Component& c)
        {
            for (auto* q = &c; q != nullptr && q != host; q = q->getParentComponent()) if (! q->isVisible()) return false;
            return true;
        };
        const auto clearOf = [&] (Point<int> at)                // the card is in the way: move it, as the player would
        {
            if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
            return ! panel->getBounds().contains (at);
        };
        const auto values = [&] { std::vector<float> v;  for (int i = 0; i < m.numParams(); ++i) v.push_back (m.param (i)->getValue());  return v; };
        const auto unmoved = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i] - b[i]) > 1.0e-6f) return false;
            return true;
        };
        const auto tagged = [] (Component& c) { return c.getProperties().contains (skweepy::ui::mapParamProperty); };
        const auto tagOf = [] (Component& c) { return c.getProperties()[skweepy::ui::mapParamProperty].toString(); };
        const auto modRoute = [&] (int source, const String& id)
        {
            for (int r = 0; r < skweepy::map::maxRoutes; ++r)
                if (m.route (r).kind == skweepy::map::mod && m.route (r).source == source && m.route (r).param == m.indexOf (id)) return r;
            return -1;
        };
        const int inputLevel = 0, lfoA = m.numOwnSources(), lfoB = lfoA + 1;
        const auto unlight = [&] { if (panel->litSource() >= 0) panel->clickSource (panel->litSource()); };
        // lets a modulator go at a point of the screen: the parameter it is now connected to (the route is taken out again), or none
        const auto dropId = [&] (int source, Point<int> at) -> String
        {
            if (! clearOf (at)) return {};
            const int r = panel->dropAt (source, at);
            if (r < 0) return {};
            const auto id = m.paramId (m.route (r).param);
            m.removeRoute (r);
            return id;
        };
        const auto typeId = [] (int slot) { return slotParam (slot, "type"); };

        // ---- the controls that name their parameter, and the ones that say they are no parameter's
        std::vector<Component*> every;
        collect (*host, every, panel);
        std::array<Button*, numSlots> nameButton {};
        Button* change = nullptr;  Button* clear = nullptr;
        std::vector<Component*> jobs;
        StringArray jobNames;
        int named = 0, unreal = 0;
        for (auto* c : every)
        {
            auto* b = dynamic_cast<Button*> (c);
            if (b != nullptr && b->getButtonText() == "CLEAR") clear = b;
            if (! tagged (*c)) continue;
            const auto id = tagOf (*c);
            if (id.isEmpty())
            {
                jobs.push_back (c);
                jobNames.add (b == nullptr ? String ("the preset bar") : b->getButtonText().isEmpty() ? String ("the die") : b->getButtonText());
                continue;
            }
            ++named;
            if (m.indexOf (id) < 0) { ++unreal;  say ("^ a control names a parameter that is not there: " + id); }
            if (b != nullptr && b->getParentComponent() == host) change = b;
            else for (int s = 0; s < numSlots; ++s) if (b != nullptr && id == typeId (s)) nameButton[(size_t) s] = b;
        }
        bool allRows = true;
        for (auto* b : nameButton) allRows = allRows && b != nullptr;
        check (named == numSlots + 1 && unreal == 0 && allRows && change != nullptr && tagOf (*change) == typeId (0),
               String (named) + " controls name their parameter, and each names one that is there: every slot's name button its own slot's Type, and CHANGE the opened slot's");
        if (! allRows || change == nullptr || clear == nullptr) { check (false, "the slots' name buttons, CHANGE and CLEAR are found");  return; }

        {   // the buttons that do a job take no drop, and a drop does not press them
            const auto before = values();
            const auto name = ed->shownPresetName();
            int refused = 0;
            StringArray took;
            for (size_t i = 0; i < jobs.size(); ++i)
            {
                auto* c = jobs[i];
                const auto at = centreOf (*c);
                const bool ok = showing (*c) && clearOf (at) && panel->controlAt (at) == nullptr && dropId (lfoA, at).isEmpty()
                                && panel->statusText() == clickInstead && panel->litSource() == lfoA && m.numRoutes() == 0;
                unlight();
                if (ok) ++refused; else took.add (jobNames[(int) i]);
            }
            check (jobs.size() == 7 && refused == 7, "seven controls do a job and are no parameter's (" + jobNames.joinIntoString (", ") + "): a modulator let go on one connects nothing, and the panel says to click instead ("
                                                         + String (refused) + " of " + String ((int) jobs.size()) + (took.isEmpty() ? String() : ", not: " + took.joinIntoString (", ")) + ")");
            check (! PopupMenu::dismissAllActiveMenus() && ! p.isLearning() && ed->shownPresetName() == name && ed->selectedSlot() == 0 && unmoved (before, values()),
                   "and none of them was pressed by the drop: no menu, no MIDI learn, the same preset, every parameter where it was");
        }

        // ---- a modulator let go on Lyrebird's own controls
        std::array<Point<int>, numKnobs> knobAt {};                 // where the opened slot's six knobs are
        std::array<Component*, numKnobs> knobFrame {};
        {
            int found = 0;
            for (auto* c : every)
                if (auto* sl = dynamic_cast<Slider*> (c); sl != nullptr && showing (*sl) && sl->getParentComponent() != nullptr && sl->getParentComponent()->getParentComponent() == host)
                {
                    const auto id = m.paramId (panel->probe (*sl));
                    for (int k = 0; k < numKnobs; ++k)
                        if (id == knobParam (0, k)) { knobAt[(size_t) k] = centreOf (*sl);  knobFrame[(size_t) k] = sl->getParentComponent();  ++found; }
                }
            check (found == numKnobs, "the opened slot shows its six knobs (" + String (found) + " found)");
            if (found != numKnobs) return;
        }
        {
            struct Drop { String what;  Point<int> at;  String want; };
            auto* emptyRow = nameButton[5]->getParentComponent();
            auto* frame = knobFrame[1];
            const std::vector<Drop> drops {
                { "slot 1's name in the rack", centreOf (*nameButton[0]), typeId (0) },
                { "empty slot 4's \"add an effect or defect\"", centreOf (*nameButton[3]), typeId (3) },
                { "the bare row of empty slot 6, beside its button", host->getLocalPoint (emptyRow, Point<int> (emptyRow->getWidth() - 50, emptyRow->getHeight() / 2)), typeId (5) },
                { "CHANGE", centreOf (*change), typeId (0) },
                { "the name under the opened slot's second knob", host->getLocalPoint (frame, Point<int> (frame->getWidth() / 2, frame->getHeight() - 4)), knobParam (0, 1) } };
            const auto before = values();
            int good = 0;
            StringArray done;
            for (const auto& d : drops)
            {
                const auto id = dropId (inputLevel, d.at);
                unlight();
                if (id == d.want) ++good;
                done.add (d.what + " -> " + (id.isEmpty() ? String ("nothing") : m.paramName (m.indexOf (id))) + (id == d.want ? "" : " (WANTED " + d.want + ")"));
            }
            for (const auto& line : done) say ("Input Level let go on " + line);
            check (good == (int) drops.size(), "a modulator let go on a slot's name, on an empty slot, on its bare row, on CHANGE and on a knob's name is connected to that parameter ("
                                                   + String (good) + " of " + String ((int) drops.size()) + ")");
            check (! PopupMenu::dismissAllActiveMenus() && ed->selectedSlot() == 0 && m.numRoutes() == 0 && unmoved (before, values()),
                   "and nothing was pressed or moved by it: no menu, the same slot open, every parameter where it was");
        }

        {   // another slot opened: the same places now stand for that slot
            ed->selectSlot (2);
            ed->refreshForTests();
            const auto before = values();
            const auto viaChange = dropId (lfoA, centreOf (*change));
            const auto first = dropId (lfoA, knobAt[0]);
            const auto sixth = dropId (lfoA, knobAt[(size_t) numKnobs - 1]);
            const bool said = panel->statusText() == clickInstead;
            unlight();
            check (tagOf (*change) == typeId (2) && viaChange == typeId (2) && first == knobParam (2, 0),
                   "with slot 3 opened, CHANGE and the first knob stand for slot 3 (" + viaChange + ", " + first + ")");
            check (sixth.isEmpty() && said && unmoved (before, values()),
                   String (unitInfo (few).name) + " has no use for the sixth knob: it is hidden, and a modulator let go where it was connects nothing");
        }

        {   // a click with the panel open: the slot's name is picked, no menu opens, nothing changes
            const auto before = values();
            panel->tick();
            nameButton[0]->onClick();
            panel->tick();
            const bool picked = panel->pickedParam() == m.indexOf (typeId (0)), waits = m.learning() == m.indexOf (typeId (0));
            const String said = panel->statusText();
            const bool noMenu = ! PopupMenu::dismissAllActiveMenus();
            panel->tick();
            say ("clicked slot 1's name; it says: \"" + said + "\"");
            check (picked && waits && said.contains ("picked") && said.contains (m.paramName (m.indexOf (typeId (0)))),
                   "a click on a slot's name with the panel open picks what the slot holds, and the map waits for a controller");
            check (noMenu && ed->selectedSlot() == 0 && unmoved (before, values()), "no menu opens and nothing changes: the click only opens that slot on the right");
            panel->clickSource (inputLevel);
            const int r1 = modRoute (inputLevel, typeId (0));
            check (r1 >= 0 && panel->selectedRoute() == r1 && panel->pickedParam() < 0, "a click on a modulator then connects it (Input Level -> " + m.paramName (m.indexOf (typeId (0))) + ")");
            m.removeRoute (r1);

            panel->clickSource (lfoB);                              // the other way round: the modulator first, then CHANGE
            change->onClick();
            panel->tick();
            const int r2 = modRoute (lfoB, typeId (0));
            check (r2 >= 0 && panel->litSource() < 0 && ! PopupMenu::dismissAllActiveMenus() && typeAt (p, 0) == six && unmoved (before, values()),
                   "a modulator lit first, then a click on CHANGE: connected to the opened slot's Type, and still no menu");
            m.removeRoute (r2);
            panel->tick();
        }

        {   // the rack's moves with the panel open are edits, not picks
            ed->selectSlot (2);
            ed->refreshForTests();
            panel->tick();
            const float mixBefore = getParam (p, slotParam (2, "mix"));
            clear->onClick();
            panel->tick();  panel->tick();
            ed->refreshForTests();
            check (typeAt (p, 2) == tEmpty && std::abs (mixBefore - 0.4f) < 1.0e-6f && std::abs (getParam (p, slotParam (2, "mix")) - 1.0f) < 1.0e-6f,
                   "CLEAR with the panel open still empties the slot, and its mix stays at 100 % (it was 40 %: nothing is put back)");
            check (panel->pickedParam() < 0 && m.learning() < 0 && ! panel->statusText().contains ("picked") && m.numRoutes() == 0,
                   "and the panel takes none of the parameters it set for a pick");

            panel->clickSource (lfoA);                              // a modulator lit, waiting for a control
            ed->dragSlot (0, 4);
            panel->tick();  panel->tick();
            check (typeAt (p, 0) == tEmpty && typeAt (p, 4) == six && ed->selectedSlot() == 4 && panel->litSource() == lfoA && m.numRoutes() == 0,
                   "a slot dragged down the rack with a modulator lit is moved, and the modulator is not connected to any of it");
            unlight();
        }

        {   // every parameter: is there a control a modulator can be dropped on? Each control on the screen takes a drop at its centre,
            // with each of the eight slots opened in turn, and then with the loudness card open
            for (int s = 0; s < numSlots; ++s) p.chooseType (s, six);
            m.takeTouched();
            panel->tick();
            std::vector<bool> reached ((size_t) m.numParams(), false);
            int drops = 0, moved = 0;
            const auto sweep = [&]
            {
                std::vector<Component*> all;
                collect (*host, all, panel);
                for (auto* c : all)
                {
                    auto* b = dynamic_cast<Button*> (c);
                    const bool usual = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr
                                    || (b != nullptr && b->getClickingTogglesState() && b->getRadioGroupId() == 0 && dynamic_cast<Slider*> (c->getParentComponent()) == nullptr);
                    if ((! usual && ! (tagged (*c) && tagOf (*c).isNotEmpty())) || dynamic_cast<MapButton*> (c) != nullptr || ! showing (*c)) continue;
                    const auto at = centreOf (*c);
                    if (! host->getLocalBounds().contains (at) || ! clearOf (at) || panel->controlAt (at) != c) continue;
                    const auto before = values();
                    const int r = panel->dropAt (lfoB, at);
                    if (r >= 0) { reached[(size_t) m.route (r).param] = true;  m.removeRoute (r);  ++drops; }
                    else unlight();
                    if (! unmoved (before, values())) ++moved;
                }
            };
            const auto count = [&] { int n = 0;  for (const bool r : reached) n += r ? 1 : 0;  return n; };
            std::array<int, numSlots> after {};
            for (int s = 0; s < numSlots; ++s)
            {
                ed->selectSlot (s);
                ed->refreshForTests();
                sweep();
                after[(size_t) s] = count();
            }
            bool sixMore = true;
            for (int s = 1; s < numSlots; ++s) sixMore = sixMore && after[(size_t) s] - after[(size_t) (s - 1)] == numKnobs;
            const int onRack = count();
            skweepy::ui::LoudnessButton::openAllIn (*ed);
            const bool cardInFront = host->getChildComponent (host->getNumChildComponents() - 1) == panel;
            sweep();
            for (auto* c : host->getChildren()) if (auto* l = dynamic_cast<skweepy::ui::LoudnessButton*> (c)) l->close();
            const int all = count();
            int own = 0;
            for (int i = 0; i < m.numParams(); ++i) own += skweepy::LoudnessControl::isOwnId (m.paramId (i)) ? 0 : 1;
            StringArray none;
            for (int i = 0; i < m.numParams(); ++i) if (! reached[(size_t) i]) none.add (m.paramId (i));
            say (String (all) + " of " + String (m.numParams()) + " parameters have a control a drop reaches: " + String (after[0]) + " with slot 1 opened, " + String (numKnobs)
                 + " more with each other slot opened (" + String (onRack) + " of Lyrebird's own " + String (own) + "), " + String (all - onRack) + " more on the loudness card ("
                 + String (drops) + " drops)");
            say (none.isEmpty() ? String ("none is left without one (a knob an effect has no use for is hidden while that effect is in the slot)") : "with none: " + none.joinIntoString (" "));
            check (all == m.numParams() && none.isEmpty(), String (all) + " of " + String (m.numParams()) + " parameters have a control a drop reaches");
            check (after[0] == 4 + 3 * numSlots + numKnobs && sixMore && onRack == own && all - onRack == m.numParams() - own,
                   "the rack's four, every slot's Type, switch and mix, and the opened slot's six knobs (each slot opened in turn); the loudness settings on their card");
            check (cardInFront, "the MAP card stays in front of the loudness card");
            check (moved == 0 && m.numRoutes() == 0, "no drop left a parameter anywhere but where it was (" + String (moved) + " did)");
        }

        pill->mouseUp (click (*pill));
        check (! pill->isOpen() && ! m.isPicking() && m.numRoutes() == 0 && m.takeTouched() < 0, "the panel closes: no route is left, and nothing waits to be picked");
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    std::cout << std::unitbuf;                                       // nothing lost if it crashes
    SystemStats::setApplicationCrashHandler ([] (void*) { std::cout << "CRASH, stack:\n" << SystemStats::getStackBacktrace() << std::endl;  std::_Exit (3); });
    const auto cwd = File::getCurrentWorkingDirectory();
    if (argc == 5 && String (argv[1]) == "--process")
        return processFile (cwd.getChildFile (argv[2]), cwd.getChildFile (argv[3]), cwd.getChildFile (argv[4]));
    if (argc >= 3 && String (argv[1]) == "--png")
    {
        LyreProcessor p;
        if (argc >= 4 && String (argv[3]).getIntValue() >= 0) p.loadFactoryPreset (String (argv[3]).getIntValue());
        play (p, testSound (bar));                                   // let the meters move
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* le = dynamic_cast<LyreEditor*> (ed.get());
        if (le != nullptr && argc >= 6) le->selectSlot (String (argv[5]).getIntValue());
        if (le != nullptr) le->refreshForTests();
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                         // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            m.addModRoute (0, m.indexOf (knobParam (0, 0)), 0.35f);              // Input Level onto slot 1's first knob
            m.addMidiRoute (74, m.indexOf ("mix"));
            m.addModRoute (1, m.indexOf (knobParam (0, 1)), 0.5f);               // a wind player's Breath onto slot 1's second knob
            skweepy::ui::MapButton::openAllIn (*ed);
            // SKWEEPY_SHOT_MAP=drag:x,y: LFO A held over that point of the editor (at scale 1); =drop:x,y: let go there
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            const auto at = StringArray::fromTokens (how.fromFirstOccurrenceOf (":", false, false), ",", "");
            if (auto* b = skweepy::ui::MapButton::findIn (*ed))
                if (auto* panel = b->getPanel(); panel != nullptr && at.size() == 2)
                {
                    const Point<int> where (at[0].getIntValue(), at[1].getIntValue());
                    if (how.startsWith ("drag")) panel->dragTo (m.numOwnSources(), where);
                    if (how.startsWith ("drop")) panel->dropAt (m.numOwnSources(), where);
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
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_lyre_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();
    const auto in = testSound (bar * 3);

    {   // parameters, and how it opens
        LyreProcessor p;
        int count = 0;  StringArray ids;  bool unique = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm); r != nullptr && ! skweepy::LoudnessControl::isOwnId (r->getParameterID()))
            { ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID()); }
        std::cout << "      " << count << " parameters (and the loudness settings), " << countEffects() << " effects, " << countDefects() << " defects, "
                  << p.getFactoryPresets().size() << " factory presets" << std::endl;
        check (count == 4 + numSlots * (3 + numKnobs) && unique, "4 rack parameters and 9 for each of the 8 slots, no id twice");
        check (countEffects() >= 60 && countDefects() >= 30, "at least 60 effects and 30 defects");
        check (typeNames().size() == numTypes && typeNames()[0] == "Empty", "a slot's menu holds Empty and every type");
        check (p.getCurrentPresetName() == "Init" && getParam (p, "on") > 0.5f, "opens on Init, switched on");
        bool allEmpty = true;
        for (int s = 0; s < numSlots; ++s) allEmpty = allEmpty && typeAt (p, s) == tEmpty;
        check (allEmpty, "Init: all eight slots empty");
        check (p.getBusCount (true) == 1 && p.getBusCount (false) == 1 && p.acceptsMidi() && ! p.producesMidi(), "an effect: one input, one output, MIDI in (for learning)");
        const auto out = play (p, in);
        check (maxDiff (out, in) <= 0.0f, "Init: the sound goes through exactly as it came");
        check (skweepy::lyre::presets::mistakes() == 0, "the factory presets name only types and knobs that exist");
    }

    {   // the knobs say what they are, in the units of what the slot holds
        LyreProcessor p;
        p.chooseType (0, typeFromId ("lowpass"));
        const auto cutoff = shown (p, knobParam (0, 0));
        p.chooseType (0, typeFromId ("delay"));
        setParam (p, knobParam (0, 1), knobNorm (unitInfo (typeFromId ("delay")).k[1], 0.0f));
        setParam (p, knobParam (0, 0), knobNorm (unitInfo (typeFromId ("delay")).k[0], 375.0f));
        const auto time = shown (p, knobParam (0, 0));
        const auto sync = shown (p, knobParam (0, 1));
        p.chooseType (0, typeFromId ("pitch"));
        setParam (p, knobParam (0, 0), knobNorm (unitInfo (typeFromId ("pitch")).k[0], 7.0f));
        const auto semis = shown (p, knobParam (0, 0));
        check (cutoff == "2.00 kHz" && time == "375 ms" && sync == "Free" && semis.startsWith ("+7"),
               "a knob reads as what it is: " + cutoff + ", " + time + ", " + sync + ", " + semis);
        check (getParam (p, slotParam (0, "on")) > 0.5f && std::abs (getParam (p, knobParam (0, 1)) - knobNorm (unitInfo (typeFromId ("pitch")).k[1], 0.0f)) < 1.0e-4f,
               "choosing a type switches the slot on and sets that type's own knobs");
    }

    {   // every factory preset
        LyreProcessor p;
        StringArray names, tags;  bool unique = true;
        bool allFinite = true, bounded = true, audible = true, changes = true, filled = true, defectsUsed = false;
        String bad;
        const float inRms = rmsOf (in, bar, 3 * bar);
        std::set<int> typesUsed;
        for (size_t i = 0; i < p.getFactoryPresets().size(); ++i)
        {
            const auto& f = p.getFactoryPresets()[i];
            unique = unique && ! names.contains (f.name);  names.add (f.name);  tags.addIfNotAlreadyThere (f.tag);
            p.loadFactoryPreset ((int) i);
            int used = 0;
            for (int s = 0; s < numSlots; ++s) if (typeAt (p, s) != tEmpty) { ++used;  typesUsed.insert (typeAt (p, s));  defectsUsed = defectsUsed || unitInfo (typeAt (p, s)).defect; }
            const auto out = play (p, in);
            const float outRms = rmsOf (out, bar, 3 * bar);
            const bool fin = finite (out), bnd = peakOf (out) < 2.0f && outRms < 2.5f * inRms, aud = outRms > 0.08f * inRms, chg = meanDiff (out, in, bar, 3 * bar) > 0.002f;
            if (! (fin && bnd && aud && chg && used > 0))
                bad << "  " << f.name << (fin ? "" : ":nan") << (bnd ? "" : ":loud " + String (peakOf (out), 2)) << (aud ? "" : ":silent") << (chg ? "" : ":same") << (used > 0 ? "" : ":empty");
            allFinite = allFinite && fin;  bounded = bounded && bnd;  audible = audible && aud;  changes = changes && chg;  filled = filled && used > 0;
            if (p.getCurrentPresetName() != f.name || p.isModified()) { bad << "  " << f.name << ":name";  unique = false; }
        }
        check (unique && names.size() >= 80, String (names.size()) + " presets in " + String (tags.size()) + " groups (" + tags.joinIntoString (", ") + "), no name twice");
        check (allFinite && bounded && filled, "every preset: finite, and not wildly louder than what goes in" + bad);
        check (audible && changes, "every preset is heard, and changes the sound");
        check ((int) typesUsed.size() >= 70 && defectsUsed, "the presets use " + String ((int) typesUsed.size()) + " of the " + String (numTypes - 1) + " types, defects among them");
        p.loadFactoryPreset (0);  p.loadAdjacentPreset (-1);
        const bool init = p.getCurrentPresetName() == "Init";
        p.loadAdjacentPreset (-1);
        check (init && p.getCurrentPresetName() == p.getFactoryPresets().back().name, "the arrows step through Init and the presets, and wrap around");
    }

    {   // the rack's moves
        LyreProcessor p;
        const int a = typeFromId ("comp"), b = typeFromId ("hall"), c = typeFromId ("skippingcd");
        p.chooseType (0, a);  p.chooseType (1, b);  p.chooseType (2, c);
        setParam (p, slotParam (1, "mix"), 0.37f);
        const float decay = 4.2f;
        setParam (p, knobParam (1, 1), knobNorm (unitInfo (b).k[1], decay));
        p.moveSlot (1, 5);
        check (typeAt (p, 0) == a && typeAt (p, 1) == c && typeAt (p, 4) == tEmpty && typeAt (p, 5) == b, "move slot 2 to 6: the slots between close up");
        check (std::abs (getParam (p, slotParam (5, "mix")) - 0.37f) < 1.0e-4f && std::abs (knobValue (unitInfo (b).k[1], getParam (p, knobParam (5, 1))) - decay) < 0.01f,
               "and its mix and knobs go with it");
        p.moveSlot (5, 0);
        check (typeAt (p, 0) == b && typeAt (p, 1) == a && typeAt (p, 2) == c, "move it to the top: the others move down");
        p.copySlot (0, 7);
        check (typeAt (p, 7) == b && std::abs (getParam (p, slotParam (7, "mix")) - 0.37f) < 1.0e-4f, "copy: slot 8 is now the same hall");
        p.clearSlot (0);
        check (typeAt (p, 0) == tEmpty && std::abs (getParam (p, slotParam (0, "mix")) - 1.0f) < 1.0e-4f, "clear: empty again");
        // the order is heard: a distortion before a low pass is not a low pass before a distortion
        LyreProcessor q;
        q.chooseType (0, typeFromId ("distortion"));  q.chooseType (1, typeFromId ("lowpass"));
        setParam (q, knobParam (1, 0), knobNorm (unitInfo (typeFromId ("lowpass")).k[0], 500.0f));
        const auto one = play (q, in);
        q.moveSlot (1, 0);
        const auto two = play (q, in);
        check (meanDiff (one, two, bar, 3 * bar) > 0.01f, "the order of the slots is the order the sound goes through them");
        // a slot switched off, and the whole rack switched off
        setParam (q, slotParam (0, "on"), 0.0f);  setParam (q, slotParam (1, "on"), 0.0f);
        check (maxDiff (play (q, in), in) <= 0.0f, "both slots off: untouched");
        setParam (q, slotParam (0, "on"), 1.0f);  setParam (q, slotParam (1, "on"), 1.0f);  setParam (q, "on", 0.0f);
        check (maxDiff (play (q, in), in) <= 0.0f, "the rack off: untouched");
        setParam (q, "on", 1.0f);  setParam (q, "mix", 0.0f);
        check (maxDiff (play (q, in), in, 4800) < 1.0e-6f, "the rack's mix at 0: untouched");
        setParam (q, "mix", 1.0f);  setParam (q, "output", -12.0f);
        const auto quiet = play (q, in);
        setParam (q, "output", 0.0f);
        const auto loud = play (q, in);
        check (std::abs (20.0f * std::log10 (rmsOf (quiet, bar, 3 * bar) / rmsOf (loud, bar, 3 * bar)) + 12.0f) < 0.2f, "output -12 dB is 12 dB down");
        const auto mono = play (q, in, true, {}, 1);
        check (finite (mono) && rmsOf (mono, bar, 3 * bar) > 0.01f, "on a mono track");
        // changing a type while it plays: no click
        LyreProcessor r;
        r.chooseType (0, typeFromId ("utility"));
        AudioBuffer<float> tone (2, bar);
        for (int i = 0; i < bar; ++i) tone.setSample (0, i, 0.4f * std::sin (MathConstants<float>::twoPi * 220.0f * (float) i / (float) sr)), tone.setSample (1, i, tone.getSample (0, i));
        const auto switched = play (r, tone, true, [&r] (int pos, MidiBuffer&) { if (pos == bar / 2) r.chooseType (0, typeFromId ("pitch")); });
        float jump = 0.0f;
        for (int i = bar / 2 - 200; i < bar / 2 + 12000; ++i) jump = jmax (jump, std::abs (switched.getSample (0, i) - switched.getSample (0, i - 1)));
        check (jump < 0.4f * MathConstants<float>::twoPi * 220.0f / (float) sr * 3.0f, "a slot changed while it plays fades over: no click");
    }

    {   // by chance
        LyreProcessor p;
        bool sane = true, sameAgain = true;  String why;
        int defectsInWreck = 0, defectsInRandom = 0, slotsWreck = 0, slotsRandom = 0;
        for (int seed = 1; seed <= 40; ++seed)
        {
            for (int wreck = 0; wreck < 2; ++wreck)
            {
                p.randomise (seed, wreck == 1);
                int used = 0, defects = 0;
                for (int s = 0; s < numSlots; ++s) if (typeAt (p, s) != tEmpty) { ++used;  defects += unitInfo (typeAt (p, s)).defect ? 1 : 0; }
                (wreck ? defectsInWreck : defectsInRandom) += defects;  (wreck ? slotsWreck : slotsRandom) += used;
                const bool good = used >= 2 && used <= 4 && p.getCurrentPresetName().startsWith (wreck ? "Wreck" : "Random");
                if (! good && why.isEmpty()) why << "  [" << seed << ": " << used << " slots, \"" << p.getCurrentPresetName() << "\"]";
                sane = sane && good;
            }
        }
        p.randomise (7, true);  const int t0 = typeAt (p, 0);  const float k0 = getParam (p, knobParam (0, 0));
        p.randomise (8, true);  p.randomise (7, true);
        sameAgain = typeAt (p, 0) == t0 && std::abs (getParam (p, knobParam (0, 0)) - k0) < 1.0e-6f;
        check (sane && sameAgain, "random: 2 to 4 slots filled each time, named, and the same number makes the same rack" + why);
        check (defectsInWreck > slotsWreck / 2 && defectsInRandom < slotsRandom / 3,
               "WRECK is mostly defects (" + String (defectsInWreck) + " of " + String (slotsWreck) + "), the die mostly effects (" + String (defectsInRandom) + " of " + String (slotsRandom) + ")");
        bool plays = true;
        for (int seed = 100; seed < 112; ++seed)
        {
            p.randomise (seed, seed % 2 == 0);
            const auto out = play (p, in);
            plays = plays && finite (out) && peakOf (out) < 3.0f;
        }
        check (plays, "and every one of them plays, finite and in bounds");
    }

    {   // MIDI learn
        LyreProcessor p;
        p.setLearning (true);
        check (p.isLearning() && p.learnTarget().isEmpty(), "learn: waits for a control to be moved");
        setParam (p, knobParam (2, 3), 0.3f);
        check (p.learnTarget().isNotEmpty(), "the control that was moved is the one it will learn (" + p.learnTarget() + ")");
        p.handleController (21, 64);
        check (! p.isLearning() && p.controllerFor (knobParam (2, 3)) == 21, "the next controller that moves is tied to it");
        p.handleController (21, 127);  const float hi = getParam (p, knobParam (2, 3));
        p.handleController (21, 0);    const float lo = getParam (p, knobParam (2, 3));
        check (hi > 0.99f && lo < 0.01f, "that controller now moves the knob, end to end");
        play (p, testSound (beat), true, [] (int pos, MidiBuffer& m) { if (pos == 0) m.addEvent (MidiMessage::controllerEvent (1, 21, 96), 0); });
        p.runTimerForTests();
        check (std::abs (getParam (p, knobParam (2, 3)) - 96.0f / 127.0f) < 0.01f, "a controller message arriving with the audio does the same");
        MemoryBlock state;
        p.getStateInformation (state);
        LyreProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.controllerFor (knobParam (2, 3)) == 21, "the learned controllers are saved with the project");
        q.loadFactoryPreset (3);
        check (q.controllerFor (knobParam (2, 3)) == 21, "and a preset does not wipe them");
        q.forgetControllers();
        check (q.controllerFor (knobParam (2, 3)) == -1, "forget: all gone");
    }

    {   // state and user presets
        LyreProcessor p;
        p.setUserPresetFolder (temp);
        p.loadFactoryPreset (findPreset (p, "Found In A Skip"));
        setParam (p, slotParam (0, "mix"), 0.61f);  p.chooseType (6, typeFromId ("plate"));  setParam (p, "input", 3.0f);
        check (p.isModified(), "a changed control marks the preset as modified");
        MemoryBlock state;
        p.getStateInformation (state);
        LyreProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm)) same = same && std::abs (r->getValue() - q.apvts.getParameter (r->getParameterID())->getValue()) < 1.0e-6f;
        check (same && q.getCurrentPresetName() == p.getCurrentPresetName(), "a saved project comes back the same");
        const auto a = play (p, in), b = play (q, in);
        check (maxDiff (a, b) < 1.0e-6f, "and sounds the same, sample for sample (defects' chance included)");
        check (p.saveUserPreset ("Mine").wasOk() && p.getUserPresetNames().contains ("Mine") && ! p.isModified() && p.getCurrentPresetName() == "Mine", "a user preset is saved");
        p.initPatch();
        check (typeAt (p, 6) == tEmpty, "Init empties the rack");
        check (p.loadUserPreset ("Mine") && typeAt (p, 6) == typeFromId ("plate") && std::abs (getParam (p, slotParam (0, "mix")) - 0.61f) < 1.0e-4f, "and the preset loads back");
        check (p.deleteUserPreset ("Mine") && ! p.getUserPresetNames().contains ("Mine"), "and can be deleted");
        check (p.saveUserPreset ("  ").failed(), "a preset needs a name");
    }

    {   // the editor
        LyreProcessor p;
        p.setUserPresetFolder (temp);
        play (p, testSound (bar));
        std::unique_ptr<AudioProcessorEditor> owner (p.createEditor());
        auto* ed = dynamic_cast<LyreEditor*> (owner.get());
        check (ed != nullptr && ed->getWidth() == LyreEditor::baseWidth && ed->getHeight() == LyreEditor::baseHeight, "the editor opens at 1180 x 740");
        if (ed != nullptr)
        {
            const auto shot = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);
            const auto edge = shot.getPixelAt (3, shot.getHeight() / 2), glow = shot.getPixelAt (shot.getWidth() / 2, 1);
            std::cout << "      " << ed->countControls() << " controls; the window's edge " << edge.toDisplayString (false) << ", the light at the top " << glow.toDisplayString (false) << std::endl;
            check (edge.getBrightness() < 0.15f && glow.getRed() > glow.getBlue() + 8, "it draws: dark brown-black, with copper light over the top");
            check (ed->shownSlotName (0).startsWith ("+") && ed->shownTitle() == "Empty", "an empty slot offers to be filled");
            ed->pickType (2, typeFromId ("chewedtape"));
            ed->refreshForTests();
            const auto labels = ed->shownKnobLabels();
            check (typeAt (p, 2) == typeFromId ("chewedtape") && ed->selectedSlot() == 2 && ed->shownSlotName (2) == "Chewed Tape" && ed->shownTitle() == "Chewed Tape",
                   "a type picked from a slot's menu goes into it, and the slot opens");
            int named = 0;
            for (int k = 0; k < numKnobs; ++k) named += labels[k] == String (unitInfo (typeFromId ("chewedtape")).k[k].name) ? 1 : 0;
            check (named >= 4, "the opened slot's knobs carry that type's names: " + labels.joinIntoString (", "));
            const int before = ed->countControls();
            ed->pickType (2, typeFromId ("comp"));
            ed->refreshForTests();
            check (ed->shownKnobLabels()[5] == "Makeup" && ed->countControls() >= before, "another type: the knobs change their names (" + ed->shownKnobLabels().joinIntoString (", ") + ")");
            ed->pickType (5, typeFromId ("hall"));
            ed->dragSlot (5, 0);
            ed->refreshForTests();
            check (typeAt (p, 0) == typeFromId ("hall") && typeAt (p, 3) == typeFromId ("comp") && ed->selectedSlot() == 0 && ed->shownSlotName (0) == "Hall",
                   "dragging a slot's grip moves it, and it stays open");
            check (ed->countControls() >= 8 * 2 + 6 + 10, String (ed->countControls()) + " controls: every slot's switch and mix, the six knobs and the main controls");
            ed->clickRandom (true);
            ed->refreshForTests();
            check (ed->shownPresetName().startsWith ("Wreck"), "WRECK makes a broken rack (" + ed->shownPresetName() + ")");
            ed->clickRandom (false);
            ed->refreshForTests();
            check (ed->shownPresetName().startsWith ("Random"), "the die makes a new rack (" + ed->shownPresetName() + ")");
            p.loadFactoryPreset (findPreset (p, "Skipping CD"));
            ed->refreshForTests();
            check (ed->shownPresetName() == "Skipping CD", "the preset's name is shown");
            setParam (p, "mix", 0.9f);
            ed->refreshForTests();
            check (ed->shownPresetName() == "Skipping CD *", "with a star once it has been changed");
        }
    }

    {   // how much it costs: eight of the heaviest slots at once
        LyreProcessor p;
        const char* heavy[] = { "shimmer", "hall", "granular", "harmonizer", "multiband", "chewedtape", "droppedcall", "reverseverb" };
        for (int s = 0; s < numSlots; ++s) p.chooseType (s, typeFromId (heavy[s]));
        const auto longIn = testSound (bar * 8);
        const auto t0 = Time::getMillisecondCounterHiRes();
        const auto out = play (p, longIn);
        const double seconds = (Time::getMillisecondCounterHiRes() - t0) / 1000.0, audio = longIn.getNumSamples() / sr;
        std::cout << "      eight heavy slots: " << String (audio / seconds, 1) << " x real time" << std::endl;
        check (finite (out) && audio / seconds > 3.0, "eight heavy slots at once: finite, and fast enough");
    }

    temp.deleteRecursively();
    {   // the loudness controls (an effect: a tone goes in)
        LyreProcessor p;
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { p.loadFactoryPreset (1); }, false };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (an effect: a tone goes in; a low pass in slot 1, its cutoff is the one listened to)
        mapcheck::Options o;
        o.param = knobParam (0, 0);
        o.synth = false;
        o.setup = [] (AudioProcessor& p) { static_cast<LyreProcessor&> (p).chooseType (0, typeFromId ("lowpass")); };
        o.loadPreset = [] (AudioProcessor& p) { static_cast<LyreProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<LyreProcessor> (check, o);
    }
    {   // MAP: Lyrebird's own modulator is the level of the sound coming in
        struct Seen { float quiet = -1.0f, first = -1.0f, heardFirst = -1.0f, top = -1.0f, loud = -1.0f, knob = -1.0f;  double fall = -1.0;  bool clean = true; };
        const auto listen = [] (int blockSize)
        {
            LyreProcessor p;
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
        LyreProcessor named;
        check (named.modMap.numOwnSources() == 5 && named.modMap.source (0).name == "Input Level" && ! named.modMap.source (0).bipolar,
               "the first MAP source of its own: Input Level (0..1)");
        const auto small = listen (64), large = listen (512);
        std::cout << "      Input Level with a tone at half scale: " << String (small.first, 3) << " in its first block (64 samples), " << String (large.first, 3)
                  << " (512); when the tone stops it stands at " << String (small.top, 3) << " and " << String (large.top, 3) << ", and is down to 1/e of that after "
                  << String (small.fall * 1000.0, 1) << " ms and " << String (large.fall * 1000.0, 1) << " ms" << std::endl;
        check (std::abs (small.quiet) <= 0.0f && std::abs (large.quiet) <= 0.0f && std::abs (small.first - 0.5f) < 0.001f && std::abs (large.first - 0.5f) < 0.001f,
               "Input Level is 0 in silence and is the peak of the sound as soon as it comes in");
        check (std::abs (small.heardFirst - 0.45f) < 0.001f && std::abs (large.heardFirst - 0.45f) < 0.001f && std::abs (small.knob - 0.2f) < 1.0e-6f,
               "a route from it is heard in that very block (Mix 20 % + 0.50 x 0.5 = " + String (small.heardFirst, 3) + "), and the Mix knob stays put");
        check (small.top > 0.47f && large.top > 0.47f && small.fall >= 0.15 && small.fall <= 0.15 + 65.0 / sr && large.fall >= 0.15 && large.fall <= 0.15 + 513.0 / sr,
               "it holds through the tone and falls back over 150 ms once the sound stops, the same at 64 and at 512 samples a block (to the block)");
        check (std::abs (small.loud - 1.0f) <= 0.0f && std::abs (large.loud - 1.0f) <= 0.0f && small.clean && large.clean, "sound over full scale reads as 1, never more");
    }
    {   // NuRAD: breath, lip, bite and bend are found with no setup and are MAP modulators (a low pass's cutoff is the one listened to)
        windcheck::Options o;
        o.param = knobParam (0, 0);
        o.base = 0.4f;
        o.setup = [] (AudioProcessor& p) { static_cast<LyreProcessor&> (p).chooseType (0, typeFromId ("lowpass")); };
        windcheck::checkWindSources<LyreProcessor> (check, o);
    }
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one. A new rack is empty and shows no
        // knobs, so slot 1 is given an effect that uses all six: the opened slot's controls are then on the screen
        LyreProcessor p;
        p.chooseType (0, jmax (1, typeWithKnobs (true)));
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (auto* le = dynamic_cast<LyreEditor*> (ed.get())) le->refreshForTests();
        mapcheck::checkMapUi (*ed, p.modMap, check);
    }
    checkLyreMapUi();                                                // MAP on Lyrebird's own screen: slots, CHANGE, the rack's moves, every parameter
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
