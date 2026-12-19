// Runs Magpipes headlessly: parameters, every oscillator mode, insert, filter, route and effect, breath, the performers,
// state, user presets, every factory preset, a NuRAD's stream, the loudness controls and the MAP (controllers and modulators onto any parameter,
// in the engine and on the screen), thirty presets against their stored level and brightness, and the MORE panel.
// The checks are in MagpipesCheckEngine.h (the sound) and MagpipesCheckUi.h (the editor); this file has the tool's modes.
//   skweepy_magpipes_check                        the checks
//   skweepy_magpipes_check --png out.png [preset index] [scale] [pop-up]   render the editor to an image (pop-up -1: the main screen)
//       SKWEEPY_SHOT_MAP=1 opens the MAP panel with two routes; =drag:x,y holds LFO A over that point; =drop:x,y lets it go there
//       SKWEEPY_SHOT_MORE=id,id,... shows the MORE panel as if no page had a control for those parameters (pop-up 11 is its first sheet)
//   skweepy_magpipes_check --render score.txt out.wav                       play a score through the plug-in
//       (out.f32 in place of out.wav: the samples as raw 32-bit floats, to compare two builds bit for bit)
//   skweepy_magpipes_check --levels [first] [count]                         every factory preset: a bass-house riff, its level and peak
//   skweepy_magpipes_check --z1                                             only package Z1's checks (a quick run while changing the bank)
//   skweepy_magpipes_check --f1                                             only package F1's checks (From Audio's wavetable, Tone / Hits and the preview)
//   skweepy_magpipes_check --g2                                             only package G2's checks (the preview's level and meter, FX Send in the matrix)
//   skweepy_magpipes_check --h1                                             only package H1's checks (Full's own air, pitch moves, UNDO of the table, the project)
//   skweepy_magpipes_check --g1                                             only package G1's checks (MAKE WAVETABLE's Detail, made sounds keep the table)
//   skweepy_magpipes_check --f2                                             only package F2's checks (send and return, sixteen link dots, the kept view)
//   skweepy_magpipes_check --fingerprint out.txt [first] [count]            every factory preset's riff hashed bit for bit (compare two banks)
//   skweepy_magpipes_check --preset-ref out.h                               measure the thirty reference presets and write MagpipesPresetRef.h
//   skweepy_magpipes_check --features out.h                                 measure every factory preset for "sounds from audio": StarPresetFeatures.h
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "MagpipesCheckBase.h"
#include "MagpipesCheckEngine.h"
#include "MagpipesCheckUi.h"
#include "MagpipesCheckZ1.h"
#include "MagpipesCheckF2.h"
#include "MagpipesCheckF1.h"
#include "MagpipesCheckG1.h"
#include "MagpipesCheckH1.h"
#include "MagpipesCheckG2.h"

using namespace juce;
using namespace skweepy::star;
using namespace magcheck;

namespace
{
    // ---- the score renderer ------------------------------------------------------------------------------------------------------
    // Score lines:  bpm <n> | tempo <beat> <bpm>  (a tempo change at that beat) | preset <factory name> | factory <index>
    //               param <id> <value> | length <beats> | note <startBeat> <lengthBeats> <midiNote> <velocity>
    //               cc <beat> <number> <value> | set <beat> <id> <value> | ramp <beat0> <beat1> <id> <value0> <value1>
    //               bend <beat> <-1..1> | bendramp <beat0> <beat1> <value0> <value1>   (the pitch wheel)
    // Values are real values (Hz, ms, 0..1); a choice takes its index.
    struct ScorePlayHead : AudioPlayHead
    {
        double bpm = 120.0, ppq = 0.0;
        Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);  info.setPpqPosition (ppq);  info.setIsPlaying (true);  info.setTimeSignature (TimeSignature { 4, 4 });
            return info;
        }
    };

    int renderScore (const File& scoreFile, const File& outFile)
    {
        if (! scoreFile.existsAsFile()) { std::cerr << "no score file " << scoreFile.getFullPathName() << std::endl;  return 1; }
        static constexpr double rate = 44100.0;
        StarProcessor p;
        ScorePlayHead head;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (0, 2, rate, block);
        p.prepareToPlay (rate, block);

        struct Event { double beat; MidiMessage message; };
        struct Change { double beat; RangedAudioParameter* param; float value; };
        struct Tempo { double beat, bpm, startSample; };
        std::vector<Event> events;
        std::vector<Change> changes;
        std::vector<Tempo> tempos;
        double lengthBeats = 0.0;
        auto wheel = [] (double v) { return MidiMessage::pitchWheel (1, jlimit (0, 16383, roundToInt (8192.0 + jlimit (-1.0, 1.0, v) * 8191.0))); };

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
            if (cmd == "bpm")          head.bpm = t[1].getDoubleValue();
            else if (cmd == "factory") p.loadFactoryPreset (t[1].getIntValue());
            else if (cmd == "preset")
            {
                const auto name = line.fromFirstOccurrenceOf (" ", false, false).trim().unquoted();
                int found = -1;
                for (size_t i = 0; i < p.getFactoryPresets().size(); ++i) if (String (p.getFactoryPresets()[i].name) == name) found = (int) i;
                if (found < 0) { std::cerr << "no factory preset called " << name << std::endl; return 1; }
                p.loadFactoryPreset (found);
            }
            else if (cmd == "param" || cmd == "set")
            {
                const bool timed = cmd == "set";
                auto* prm = p.apvts.getParameter (t[timed ? 2 : 1]);
                if (prm == nullptr) { std::cerr << "unknown parameter " << t[timed ? 2 : 1] << std::endl; return 1; }
                const float v = t[timed ? 3 : 2].getFloatValue();
                if (timed) changes.push_back ({ t[1].getDoubleValue(), prm, v });
                else       prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            }
            else if (cmd == "length")  lengthBeats = t[1].getDoubleValue();
            else if (cmd == "tempo")   tempos.push_back ({ t[1].getDoubleValue(), t[2].getDoubleValue(), 0.0 });
            else if (cmd == "bend")    events.push_back ({ t[1].getDoubleValue(), wheel (t[2].getDoubleValue()) });
            else if (cmd == "bendramp" || cmd == "ramp")
            {
                const bool isBend = cmd == "bendramp";
                const double b0 = t[1].getDoubleValue(), b1 = t[2].getDoubleValue();
                const double v0 = t[isBend ? 3 : 4].getDoubleValue(), v1 = t[isBend ? 4 : 5].getDoubleValue();
                auto* prm = isBend ? nullptr : p.apvts.getParameter (t[3]);
                if (! isBend && prm == nullptr) { std::cerr << "unknown parameter " << t[3] << std::endl; return 1; }
                const int steps = jmax (1, roundToInt ((b1 - b0) * 32.0));                       // a step every 1/32 of a beat
                for (int i = 0; i <= steps; ++i)
                {
                    const double x = (double) i / steps, beat = b0 + (b1 - b0) * x, v = v0 + (v1 - v0) * x;
                    if (isBend) events.push_back ({ beat, wheel (v) });
                    else        changes.push_back ({ beat, prm, (float) v });
                }
            }
            else if (cmd == "note")
            {
                const double start = t[1].getDoubleValue(), len = t[2].getDoubleValue();
                const int note = t[3].getIntValue(), vel = jlimit (1, 127, t[4].getIntValue());
                events.push_back ({ start, MidiMessage::noteOn (1, note, (uint8) vel) });
                events.push_back ({ start + len, MidiMessage::noteOff (1, note) });
                lengthBeats = jmax (lengthBeats, start + len);
            }
            else if (cmd == "cc")
                events.push_back ({ t[1].getDoubleValue(), MidiMessage::controllerEvent (1, t[2].getIntValue(), t[3].getIntValue()) });
        }
        // at the same beat a note-off comes first, so a repeated note restarts cleanly
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
        {
            if (a.beat < b.beat) return true;
            if (b.beat < a.beat) return false;
            return a.message.isNoteOff() && ! b.message.isNoteOff();
        });
        std::stable_sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.beat < b.beat; });

        // the tempo map: where each beat falls in samples, with any tempo changes
        tempos.insert (tempos.begin(), { 0.0, head.bpm, 0.0 });
        std::stable_sort (tempos.begin(), tempos.end(), [] (const Tempo& a, const Tempo& b) { return a.beat < b.beat; });
        for (size_t i = 1; i < tempos.size(); ++i)
            tempos[i].startSample = tempos[i - 1].startSample + (tempos[i].beat - tempos[i - 1].beat) * rate * 60.0 / tempos[i - 1].bpm;
        auto sampleAt = [&tempos] (double beat)
        {
            size_t i = tempos.size() - 1;
            while (i > 0 && tempos[i].beat > beat) --i;
            return tempos[i].startSample + (beat - tempos[i].beat) * rate * 60.0 / tempos[i].bpm;
        };
        auto beatAt = [&tempos] (double sample, double& bpm)
        {
            size_t i = tempos.size() - 1;
            while (i > 0 && tempos[i].startSample > sample) --i;
            bpm = tempos[i].bpm;
            return tempos[i].beat + (sample - tempos[i].startSample) * tempos[i].bpm / (rate * 60.0);
        };
        const int total = (int) sampleAt (lengthBeats + 4.0);
        AudioBuffer<float> out (2, total);
        out.clear();
        size_t next = 0, nextChange = 0;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = jmin (block, total - pos);
            MidiBuffer midi;
            while (next < events.size() && (int) sampleAt (events[next].beat) < pos + n)
            {
                midi.addEvent (events[next].message, jmax (0, (int) sampleAt (events[next].beat) - pos));
                ++next;
            }
            while (nextChange < changes.size() && sampleAt (changes[nextChange].beat) < (double) (pos + n))
            {
                auto& c = changes[nextChange++];
                c.param->setValueNotifyingHost (c.param->convertTo0to1 (c.value));
            }
            head.ppq = beatAt ((double) pos, head.bpm);
            AudioBuffer<float> buffer (2, n);
            buffer.clear();
            p.processBlock (buffer, midi);
            out.copyFrom (0, pos, buffer, 0, 0, n);
            out.copyFrom (1, pos, buffer, 1, 0, n);
        }

        outFile.deleteFile();
        if (outFile.hasFileExtension ("f32"))                  // the samples as they are (32-bit floats, left and right in turn): for comparing two builds bit for bit
        {
            FileOutputStream raw (outFile);
            if (! raw.openedOk()) return 1;
            for (int i = 0; i < total; ++i) { raw.writeFloat (out.getSample (0, i));  raw.writeFloat (out.getSample (1, i)); }
            std::cout << "rendered " << outFile.getFullPathName() << " (" << String (total / rate, 1) << " s, peak " << String (out.getMagnitude (0, total), 3) << ", raw floats)" << std::endl;
            return 0;
        }
        WavAudioFormat wav;
        auto stream = std::make_unique<FileOutputStream> (outFile);
        std::unique_ptr<AudioFormatWriter> writer (wav.createWriterFor (stream.get(), rate, 2u, 24, StringPairArray(), 0));
        if (writer == nullptr) return 1;
        stream.release();
        writer->writeFromAudioSampleBuffer (out, 0, total);
        std::cout << "rendered " << outFile.getFullPathName() << " (" << String (total / rate, 1) << " s, peak " << String (out.getMagnitude (0, total), 3) << ")" << std::endl;
        return 0;
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 2 && String (argv[1]) == "--levels")
    {
        StarProcessor p;
        const int n = (int) p.getFactoryPresets().size();
        const int first = argc >= 3 ? String (argv[2]).getIntValue() : 0, count = argc >= 4 ? String (argv[3]).getIntValue() : n;
        for (int i = first; i < jmin (n, first + count); ++i)
        {
            p.loadFactoryPreset (i);
            float pk = 0.0f;  bool fin = true;
            const float r = playRiff (p, pk, fin);
            std::cout << "P\t" << i << "\t" << p.getFactoryPresets()[(size_t) i].name << "\t" << String (r, 4) << "\t" << String (pk, 3) << "\t" << (fin ? 1 : 0) << std::endl;
        }
        return 0;
    }

    if (argc >= 3 && String (argv[1]) == "--fingerprint")                // every factory preset's riff, bit for bit: run before and after a bank change
    {
        String text;
        const int n = (int) StarProcessor().getFactoryPresets().size();
        const int first = argc >= 4 ? String (argv[3]).getIntValue() : 0, count = argc >= 5 ? String (argv[4]).getIntValue() : n;
        for (int i = first; i < jmin (n, first + count); ++i)
        {
            StarProcessor p;                                             // a fresh instance each time: nothing carries over from the last preset
            p.loadFactoryPreset (i);
            Player t (p);
            const int notes[] = { 36, 36, 39, 36, 43, 41, 36, 34 };
            for (int k = 0; k < 8; ++k) { t.on (notes[k], 110);  t.run (0.16);  t.off (notes[k]);  t.run (0.08); }
            t.on (36, 100);  t.run (0.6);  t.off (36);  t.run (0.3);
            uint64 h = 1469598103934665603ull;                           // FNV-1a over the samples' bits
            for (int c = 0; c < 2; ++c)
                for (int s = 0; s < t.out.getNumSamples(); ++s)
                {
                    uint32 bits;  const float x = t.out.getSample (c, s);  std::memcpy (&bits, &x, 4);
                    for (int b = 0; b < 4; ++b) { h ^= (bits >> (8 * b)) & 0xffu;  h *= 1099511628211ull; }
                }
            text << i << "\t" << p.getFactoryPresets()[(size_t) i].name << "\t" << String::toHexString ((int64) h) << "\t" << String (t.out.getRMSLevel (0, 0, t.out.getNumSamples()), 6) << "\n";
        }
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        return file.replaceWithText (text) ? 0 : 1;
    }

    if (argc == 3 && String (argv[1]) == "--preset-ref")
        return writePresetRef (File::getCurrentWorkingDirectory().getChildFile (argv[2]));

    if (argc == 3 && String (argv[1]) == "--features")                   // A9: write StarPresetFeatures.h
        return writePresetFeatures (File::getCurrentWorkingDirectory().getChildFile (argv[2]));

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        StarProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (const char* more = std::getenv ("SKWEEPY_SHOT_MORE"))                 // the MORE panel, for parameters named on the command line
            if (auto* se = dynamic_cast<StarEditor*> (ed.get())) se->pretendUnclaimedForTests (StringArray::fromTokens (String (more), ",", ""));
        if (argc >= 6)
            if (auto* se = dynamic_cast<StarEditor*> (ed.get())) se->showPage (String (argv[5]).getIntValue());
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                         // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            for (int i = 0; i < m.numOwnSources(); ++i)
                if (m.source (i).name == "Mod 5") m.addModRoute (i, m.indexOf (pid::fil ("cutoff")), 0.35f);
            m.addMidiRoute (74, m.indexOf (pid::osc (0, "pos")));
            Player t (p);                                                        // a held chord, so the modulators' meters have something to show
            t.on (36);  t.on (43);  t.run (0.37);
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
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")" << std::endl;
        return 0;
    }

    if (argc == 2 && String (argv[1]) == "--f1")                         // only package F1's checks
    {
        fromAudioToolChecks();
        std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    if (argc == 2 && String (argv[1]) == "--g2")                         // only package G2's checks
    {
        previewLevelSendChecks();
        std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    if (argc == 2 && String (argv[1]) == "--h1")                         // only package H1's checks
    {
        fullLimitsChecks();
        std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    if (argc == 2 && String (argv[1]) == "--g1")                         // only package G1's checks
    {
        wavetableDetailChecks();
        std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    if (argc == 2 && String (argv[1]) == "--f2")                         // only package F2's checks
    {
        sendLinksViewChecks();
        std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    if (argc == 2 && String (argv[1]) == "--z1")                         // only package Z1's checks (the presets' macros, Stereo Ring, the pitch read)
    {
        finishChecks();
        std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    // the checks, in this order: the sound, a NuRAD played into it, the editor, loudness and the MAP in the engine,
    // the MAP on the screen, then the reference presets and the MORE panel
    soundChecks (temp);
    nuradChecks();
    editorChecks();
    temp.deleteRecursively();
    loudnessAndMapChecks();
    statusChecks();                                         // A1: what the engine shows the screen
    routesAndNamesChecks();                                 // A2: whole-synth routes and names
    oscPmNoiseChecks();                                     // A3: oscillators, phase modulation, noise and pitch
    envelopeChecks();                                       // A4: the envelopes
    lfoChecks();                                            // A5: the LFOs
    insertFxChecks();                                       // A6: insert and effect modes, reverb decay, free delay time
    padChecks();                                            // A7: the pad and the animator
    varyChecks();                                           // A8: variations and character
    fromAudioChecks();                                      // A9: sounds from an audio file
    mapScreenChecks();
    presetRefChecks();
    moreChecks();
    frameChecks();                                          // B1: the new frame
    modCardChecks();                                        // B2: the modulator cards
    assignChecks();                                         // B3: arcs on the knobs, and drag to assign
    oscSectionChecks();                                     // B4: the oscillator section in full
    macroStripChecks();                                     // B5: the macro strip in full
    browserChecks();                                        // B6: the browse view and the preset list
    playViewChecks();                                       // B7: the play view: the pad, the animator, the big macros
    sidePanelChecks();                                      // B8: the side panel, its header buttons, Vary and the character knobs
    fromAudioScreenChecks();                                // B9: the side panel's From Audio tab
    headerExtrasChecks();                                   // B10: zoom, help labels, the undo list and the main menu
    finishChecks();                                         // Z1: the presets' macros and pads, Stereo Ring, the pitch From Audio reads
    sendLinksViewChecks();                                  // F2: send and return, link dots for all sixteen macros, the open view kept
    fromAudioToolChecks();                                  // F1: From Audio's wavetable, the Tone / Hits split, the preview in the plug-in
    wavetableDetailChecks();                                // G1: MAKE WAVETABLE's Detail (Full, Clean), made sounds that keep the table
    fullLimitsChecks();                                     // H1: Full's own air, how the pitch moves, UNDO of the table, the project
    previewLevelSendChecks();                               // G2: the preview's level and meter, FX Send as a matrix destination

    std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
    return failures == 0 ? 0 : 1;
}
