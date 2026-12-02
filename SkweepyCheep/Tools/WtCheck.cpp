// Runs the wavetable plug-in headlessly: every factory preset, MIDI handling, state and user presets.
//   skweepy_wt_check            the checks
//   skweepy_wt_check --png out.png [preset index]   render the editor to an image
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <iostream>

#include "wt/WtProcessor.h"

using namespace juce;
using namespace skweepy::wt;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Player
    {
        WtProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;
        explicit Player (WtProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
        void on (int note, int vel = 100)     { pending.addEvent (MidiMessage::noteOn (1, note, (uint8) vel), 0); }
        void off (int note)                   { pending.addEvent (MidiMessage::noteOff (1, note), 0); }
        void cc (int n, int v)                { pending.addEvent (MidiMessage::controllerEvent (1, n, v), 0); }
        void run (double seconds)
        {
            int remaining = roundToInt (seconds * sr);
            while (remaining > 0)
            {
                const int n = jmin (block, remaining);
                AudioBuffer<float> b (2, n);  b.clear();
                p.processBlock (b, pending);  pending.clear();
                const int start = out.getNumSamples();
                out.setSize (2, start + n, true);
                out.copyFrom (0, start, b, 0, 0, n);  out.copyFrom (1, start, b, 1, 0, n);
                remaining -= n;
            }
        }
        void clear()                          { out.setSize (2, 0); }
        float peak (double from = 0.0) const  { return out.getMagnitude (jmin (out.getNumSamples() - 1, roundToInt (from * sr)), out.getNumSamples() - roundToInt (from * sr)); }
        float rms (double seconds) const      { const int n = jmin (out.getNumSamples(), roundToInt (seconds * sr)); return out.getRMSLevel (0, out.getNumSamples() - n, n); }
        bool finite() const
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) return false;
            return true;
        }
    };

    void setParam (WtProcessor& p, const String& id, float real)
    {
        auto* prm = p.apvts.getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
    }
    float getParam (WtProcessor& p, const String& id)
    {
        auto* prm = p.apvts.getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        WtProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")" << std::endl;
        return 0;
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_wt_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // parameters
        WtProcessor p;
        int count = 0;  StringArray ids;  bool unique = true, defaultsOk = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID());
                defaultsOk = defaultsOk && r->getDefaultValue() >= 0.0f && r->getDefaultValue() <= 1.0f;
            }
        std::cout << "      " << count << " parameters, " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        check (count > 250 && unique && defaultsOk, "the parameter layout is complete, with unique ids and valid defaults");
        check (p.getFactoryPresets().size() >= 28, "at least 28 factory presets");
        check (p.getName() == "Skweepy Wavetable" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Skweepy Wavetable");
    }

    {   // out of the box
        WtProcessor p;  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (57);  t.run (0.5);
        std::cout << "      Init, A3: rms " << String (t.rms (0.2), 3) << "  peak " << String (t.peak(), 3) << std::endl;
        check (t.rms (0.2) > 0.05f && t.finite(), "Init: a note sounds with no setup");
        t.off (57);  t.run (0.6);
        check (t.rms (0.1) < 1.0e-4f, "and stops when the key is released");
    }

    {   // every factory preset: a chord and a bass note, level and cleanliness
        WtProcessor p;  Player t (p);
        int quiet = 0, loud = 0;  bool allFinite = true;
        StringArray problems;
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);
            t.clear();
            for (int n : { 48, 55, 60, 64 }) t.on (n, 100);
            t.run (1.2);
            const float pk = t.peak(), r = t.rms (0.4);
            const String name (p.getFactoryPresets()[(size_t) i].name);
            std::cout << "      " << name.paddedRight (' ', 20) << " rms " << String (r, 3) << "  peak " << String (pk, 3) << std::endl;
            if (! t.finite()) allFinite = false;
            if (! (r > 0.01f || pk > 0.2f)) { ++quiet; problems.add (name + " is too quiet"); }
            if (pk > 0.98f) { ++loud; problems.add (name + " clips"); }
            for (int n : { 48, 55, 60, 64 }) t.off (n);
            t.run (3.0);
        }
        for (auto& s : problems) std::cout << "      ^ " << s << std::endl;
        check (allFinite, "every factory preset renders finite audio");
        check (quiet == 0 && loud == 0, "every factory preset sounds at a sensible level without clipping");
    }

    {   // MIDI
        WtProcessor p;  Player t (p);
        t.on (60);  t.on (64);  t.on (67);  t.run (0.4);
        check (p.getStatus().voices == 3, "a chord sounds three voices");
        t.cc (123, 0);  t.run (1.0);
        check (p.getStatus().voices == 0, "all-notes-off (CC123) silences everything");
        t.cc (1, 100);  t.run (0.1);
        check (std::abs (p.getStatus().mod - 100.0f / 127.0f) < 0.03f, "CC1 (the mod wheel) reaches the engine");
        t.cc (1, 0);
        t.on (60);  t.run (0.2);  t.cc (64, 127);  t.off (60);  t.run (0.5);
        check (p.getStatus().voices == 1, "the sustain pedal (CC64) holds a released key");
        t.cc (64, 0);  t.run (1.0);
        check (p.getStatus().voices == 0, "and lets go when the pedal comes up");
        t.clear();  setParam (p, "bass_on", 1.0f);  setParam (p, "osc" "A_on", 0.0f);
        t.on (48);  t.on (52);  t.run (0.5);
        check (p.getStatus().bass && p.getStatus().voices == 2, "the bass oscillator sounds with the keys (one bass note, two voices)");
    }

    {   // state and user presets
        WtProcessor p;
        p.loadFactoryPreset (2);
        setParam (p, "f1_cut", 1234.0f);  setParam (p, "m05_amt", -0.4f);
        MemoryBlock state;  p.getStateInformation (state);
        WtProcessor q;  q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (getParam (q, "f1_cut") - 1234.0f) < 5.0f && std::abs (getParam (q, "m05_amt") + 0.4f) < 0.01f && q.getCurrentPresetName() == p.getCurrentPresetName(),
               "a saved project restores every setting and the preset name");

        WtProcessor r;
        const bool startsNormal = getParam (r, "quality") < 0.5f;
        setParam (r, "quality", 1.0f);  r.loadFactoryPreset (3);  r.loadFactoryPreset (5);
        check (startsNormal && getParam (r, "quality") > 0.5f, "quality starts at Normal (1x), and a High choice stays when presets change");

        p.setUserPresetFolder (temp);
        check (p.saveUserPreset ("My Test Sound").wasOk() && p.getUserPresetNames().contains ("My Test Sound"), "a user preset saves to disk and is listed");
        p.loadFactoryPreset (5);
        check (p.loadUserPreset ("My Test Sound") && std::abs (getParam (p, "f1_cut") - 1234.0f) < 5.0f, "and loads back with its settings");
        check (p.deleteUserPreset ("My Test Sound") && ! p.getUserPresetNames().contains ("My Test Sound"), "and deletes");
        p.initPatch();
        check (p.getCurrentPresetName() == "Init" && ! p.isModified(), "Init resets everything and is unmodified");
        setParam (p, "master", 0.3f);
        check (p.isModified(), "editing a parameter marks the preset modified");
        const String before = p.getCurrentPresetName();
        p.loadAdjacentPreset (1);
        check (p.getCurrentPresetName() != before, "next preset moves on");
    }

    {   // the editor
        WtProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        check (ed != nullptr && ed->getWidth() > 400 && ed->getHeight() > 300, "the editor opens at a sensible size");
    }

    temp.deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
