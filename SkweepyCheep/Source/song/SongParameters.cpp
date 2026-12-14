#include "SongParameters.h"
#include "../LoudnessControl.h"

using namespace juce;

namespace skweepy::song
{

const StringArray& modeNames()     { static const StringArray n { "Pitch", "Triggers", "Pitch + Triggers" }; return n; }
const StringArray& sourceNames()   { static const StringArray n { "Loudness", "Brightness", "Vowel", "Pitch", "Noise" }; return n; }
const StringArray& voicingNames()  { static const StringArray n { "Voice on Top", "Root Position", "Voice-Led", "Open" }; return n; }
const StringArray& speedNames()    { static const StringArray n { "Fast", "Normal", "Careful" }; return n; }
const StringArray& soundNames()    { static const StringArray n { "Off", "Sine", "Soft Saw", "Square", "Pluck", "Pad", "Bass" }; return n; }
const StringArray& padNames()      { static const StringArray n { "Kick", "Snare", "Hat", "Open Hat", "Clap", "Low Tom", "High Tom", "Rim" }; return n; }
String ccParam (int slot, const char* what)    { return "cc" + String (slot + 1) + "_" + what; }
String padParam (int pad, const char* what)    { return "pad" + String (pad + 1) + "_" + what; }
String midiNoteName (int note)                 { return String (noteName (note)) + String (note / 12 - 2); }

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;
    using Fmt = std::function<String (float, int)>;
    const NormalisableRange<float> unit (0.0f, 1.0f);
    NormalisableRange<float> skewed (float lo, float hi, float mid)   { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (mid); return r; }
    NormalisableRange<float> steps (float lo, float hi)               { return NormalisableRange<float> (lo, hi, 1.0f); }

    String percent (float v, int)   { return String (roundToInt (v * 100.0f)) + " %"; }
    String millis (float v, int)    { return String (roundToInt (v)) + " ms"; }
    String decibels (float v, int)  { return v <= -59.5f ? String ("Off") : (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; }
    String cents (float v, int)     { return String (roundToInt (v)) + " cents"; }
    String plain (float v, int)     { return String (roundToInt (v)); }
    String octaves (float v, int)   { const int n = roundToInt (v); return n == 0 ? String ("0") : (n > 0 ? "+" : "") + String (n) + " oct"; }
    String semis (float v, int)     { const int n = roundToInt (v); return n == 0 ? String ("0") : (n > 0 ? "+" : "") + String (n) + " st"; }
    String noteText (float v, int)  { return midiNoteName (roundToInt (v)); }
    String channel (float v, int)   { return "Ch " + String (roundToInt (v)); }
    String ccText (float v, int)    { return "CC " + String (roundToInt (v)); }
    String curveText (float v, int) { return std::abs (v) < 0.01f ? String ("Straight") : (v > 0.0f ? "Rise early " : "Rise late ") + String (roundToInt (std::abs (v) * 100.0f)) + " %"; }
    String bendText (float v, int)  { return "+-" + String (roundToInt (v)) + " st"; }
    String strict (float v, int)    { return v < 0.34f ? "Loose " + String (roundToInt (v * 100.0f)) + " %" : v > 0.66f ? "Strict " + String (roundToInt (v * 100.0f)) + " %" : String (roundToInt (v * 100.0f)) + " %"; }

    void addF (Layout& l, const String& id, const String& name, NormalisableRange<float> r, float def, Fmt fmt)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fmt))));
    }
    void addB (Layout& l, const String& id, const String& name, bool def)   { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); }
    void addC (Layout& l, const String& id, const String& name, const StringArray& choices, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    }
}

Layout createLayout()
{
    Layout l;
    const Params d;
    StringArray roots, scales, chords;
    for (int i = 0; i < 12; ++i) roots.add (noteName (i));
    for (int i = 0; i < numScales; ++i) scales.add (scaleInfo (i).name);
    for (int i = 0; i < numChords; ++i) chords.add (chordInfo (i).name);

    addC (l, "mode", "Mode", modeNames(), d.mode);
    addF (l, "input_db", "Input Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), d.inputDb, decibels);
    addF (l, "threshold_db", "Threshold", NormalisableRange<float> (-80.0f, -10.0f, 0.5f), d.thresholdDb, decibels);
    addF (l, "low_note", "Lowest Note", steps (24.0f, 96.0f), d.lowNote, noteText);
    addF (l, "high_note", "Highest Note", steps (36.0f, 108.0f), d.highNote, noteText);
    addF (l, "tracking", "Tracking", unit, d.tracking, strict);
    addC (l, "root", "Key", roots, d.root);
    addC (l, "scale", "Scale", scales, d.scale);
    addF (l, "stickiness", "Stickiness", NormalisableRange<float> (0.0f, 100.0f, 1.0f), d.stickiness, cents);
    addF (l, "octave", "Octave", steps (-3.0f, 3.0f), (float) d.octave, octaves);
    addF (l, "transpose", "Transpose", steps (-12.0f, 12.0f), (float) d.transpose, semis);
    addF (l, "note_on_ms", "Note Speed", skewed (2.0f, 80.0f, 15.0f), d.noteOnMs, millis);
    addF (l, "release_ms", "Release", skewed (10.0f, 400.0f, 60.0f), d.releaseMs, millis);
    addB (l, "legato", "Legato", d.legato);
    addB (l, "accents", "Retrigger on Accents", d.accents);
    addF (l, "vel_sens", "Velocity Follows Loudness", unit, d.velSens, percent);
    addF (l, "fixed_vel", "Velocity", steps (1.0f, 127.0f), (float) d.fixedVel, plain);
    addC (l, "chord", "Chords", chords, d.chord);
    addC (l, "voicing", "Voicing", voicingNames(), d.voicing);
    addF (l, "chord_octave", "Chord Octave", steps (-2.0f, 1.0f), (float) d.chordOctave, octaves);
    addB (l, "chord_bass", "Bass Note", d.chordBass);
    addB (l, "bend_on", "Pitch Bend", d.bendOn);
    addF (l, "bend_range", "Bend Range", steps (1.0f, 24.0f), (float) d.bendRange, bendText);
    addF (l, "bend_amount", "Bend Amount", unit, d.bendAmount, percent);
    addF (l, "bend_smooth", "Bend Smoothing", skewed (1.0f, 120.0f, 15.0f), d.bendSmoothMs, millis);
    for (int i = 0; i < numCc; ++i)
    {
        const auto& c = d.cc[(size_t) i];
        const String n = "Controller " + String (i + 1);
        addB (l, ccParam (i, "on"), n, c.on);
        addC (l, ccParam (i, "src"), n + " Source", sourceNames(), c.source);
        addF (l, ccParam (i, "num"), n + " Number", steps (0.0f, 119.0f), (float) c.cc, ccText);
        addF (l, ccParam (i, "lo"), n + " Low", unit, c.lo, percent);
        addF (l, ccParam (i, "hi"), n + " High", unit, c.hi, percent);
        addF (l, ccParam (i, "smooth"), n + " Smoothing", skewed (1.0f, 500.0f, 40.0f), c.smoothMs, millis);
        addF (l, ccParam (i, "curve"), n + " Curve", NormalisableRange<float> (-1.0f, 1.0f), c.curve, curveText);
    }
    for (int i = 0; i < numPads; ++i)
    {
        addB (l, padParam (i, "on"), "Pad " + String (i + 1), d.padOn[(size_t) i]);
        addF (l, padParam (i, "note"), "Pad " + String (i + 1) + " Note", steps (0.0f, 127.0f), (float) d.padNote[(size_t) i], noteText);
    }
    addF (l, "trig_sens", "Trigger Sensitivity", unit, d.trigSens, percent);
    addC (l, "trig_speed", "Trigger Speed", speedNames(), d.trigSpeed);
    addF (l, "note_ch", "Note Channel", steps (1.0f, 16.0f), (float) d.noteChannel, channel);
    addF (l, "trig_ch", "Trigger Channel", steps (1.0f, 16.0f), (float) d.trigChannel, channel);
    addC (l, "sound", "Sound", soundNames(), d.sound);
    addF (l, "sound_db", "Sound Level", NormalisableRange<float> (-60.0f, 6.0f, 0.1f), d.soundDb, decibels);
    addB (l, "drums", "Drum Sounds", d.drums);
    addF (l, "drums_db", "Drum Level", NormalisableRange<float> (-60.0f, 6.0f, 0.1f), d.drumsDb, decibels);
    addF (l, "dry_db", "Dry Voice", NormalisableRange<float> (-60.0f, 6.0f, 0.1f), d.dryDb, decibels);
    addB (l, "follow", "Sound Follows Loudness", d.follow);
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    return l;
}

Binding::Binding (AudioProcessorValueTreeState& s)
{
    auto g = [&s] (const String& id) { auto* a = s.getRawParameterValue (id); jassert (a != nullptr); return a; };
    mode = g ("mode"); inputDb = g ("input_db"); thresholdDb = g ("threshold_db"); lowNote = g ("low_note"); highNote = g ("high_note");
    tracking = g ("tracking"); root = g ("root"); scale = g ("scale"); stickiness = g ("stickiness"); octave = g ("octave"); transpose = g ("transpose");
    noteOnMs = g ("note_on_ms"); releaseMs = g ("release_ms"); legato = g ("legato"); accents = g ("accents"); velSens = g ("vel_sens"); fixedVel = g ("fixed_vel");
    chord = g ("chord"); voicing = g ("voicing"); chordOctave = g ("chord_octave"); chordBass = g ("chord_bass");
    bendOn = g ("bend_on"); bendRange = g ("bend_range"); bendAmount = g ("bend_amount"); bendSmooth = g ("bend_smooth");
    trigSens = g ("trig_sens"); trigSpeed = g ("trig_speed"); noteCh = g ("note_ch"); trigCh = g ("trig_ch");
    sound = g ("sound"); soundDb = g ("sound_db"); drums = g ("drums"); drumsDb = g ("drums_db"); dryDb = g ("dry_db"); follow = g ("follow");
    for (int i = 0; i < numCc; ++i)
    {
        const auto k = (size_t) i;
        ccOn[k] = g (ccParam (i, "on")); ccSrc[k] = g (ccParam (i, "src")); ccNum[k] = g (ccParam (i, "num")); ccLo[k] = g (ccParam (i, "lo"));
        ccHi[k] = g (ccParam (i, "hi")); ccSmooth[k] = g (ccParam (i, "smooth")); ccCurve[k] = g (ccParam (i, "curve"));
    }
    for (int i = 0; i < numPads; ++i) { padOn[(size_t) i] = g (padParam (i, "on"));  padNote[(size_t) i] = g (padParam (i, "note")); }
}

void Binding::read (Params& p) const
{
    auto i = [] (A a) { return roundToInt (a->load()); };
    auto b = [] (A a) { return a->load() > 0.5f; };
    p.mode = i (mode);  p.inputDb = inputDb->load();  p.thresholdDb = thresholdDb->load();
    p.lowNote = lowNote->load();  p.highNote = jmax (p.lowNote + 5.0f, highNote->load());
    p.tracking = tracking->load();  p.root = i (root);  p.scale = i (scale);  p.stickiness = stickiness->load();
    p.octave = i (octave);  p.transpose = i (transpose);  p.noteOnMs = noteOnMs->load();  p.releaseMs = releaseMs->load();
    p.legato = b (legato);  p.accents = b (accents);  p.velSens = velSens->load();  p.fixedVel = i (fixedVel);
    p.chord = i (chord);  p.voicing = i (voicing);  p.chordOctave = i (chordOctave);  p.chordBass = b (chordBass);
    p.bendOn = b (bendOn);  p.bendRange = i (bendRange);  p.bendAmount = bendAmount->load();  p.bendSmoothMs = bendSmooth->load();
    p.trigSens = trigSens->load();  p.trigSpeed = i (trigSpeed);  p.noteChannel = jlimit (1, 16, i (noteCh));  p.trigChannel = jlimit (1, 16, i (trigCh));
    p.sound = i (sound);  p.soundDb = soundDb->load();  p.drums = b (drums);  p.drumsDb = drumsDb->load();  p.dryDb = dryDb->load();  p.follow = b (follow);
    for (int k = 0; k < numCc; ++k)
    {
        auto& c = p.cc[(size_t) k];
        const auto s = (size_t) k;
        c.on = b (ccOn[s]);  c.source = i (ccSrc[s]);  c.cc = i (ccNum[s]);  c.lo = ccLo[s]->load();  c.hi = ccHi[s]->load();
        c.smoothMs = ccSmooth[s]->load();  c.curve = ccCurve[s]->load();
    }
    for (int k = 0; k < numPads; ++k) { p.padOn[(size_t) k] = b (padOn[(size_t) k]);  p.padNote[(size_t) k] = i (padNote[(size_t) k]); }
}

} // namespace skweepy::song
