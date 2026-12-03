// Kiwibird: the factory presets. Each one is a list of parameter values, written here with names (tables, warps,
// filters, sources, destinations) that are turned into parameter values when the preset is loaded.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "WtParameters.h"

namespace skweepy::wt
{

struct WtPreset
{
    std::string name;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> real value (menus: item index)
};

namespace presets
{
    class PB
    {
    public:
        explicit PB (const char* n)    { p.name = n; }
        WtPreset done()                { return p; }

        PB& g (const juce::String& id, float v)  { p.values.push_back ({ id, v }); return *this; }
        PB& gc (const juce::String& id, const std::vector<std::string>& list, const char* name)
        {
            for (size_t i = 0; i < list.size(); ++i) if (list[i] == name) return g (id, (float) i);
            jassertfalse;  return *this;
        }
        PB& osc (int k, const char* table, float pos, float level = 0.7f)
        {
            g (pid::osc (k, "on"), 1.0f);  gc (pid::osc (k, "table"), Library::names(), table);  g (pid::osc (k, "pos"), pos);  return g (pid::osc (k, "level"), level);
        }
        PB& o (int k, const char* key, float v)  { return g (pid::osc (k, key), v); }
        PB& uni (int k, int voices, float detune, float spread = 0.6f, float blend = 0.75f)
        {
            o (k, "uni", (float) voices);  o (k, "detune", detune);  o (k, "spread", spread);  return o (k, "blend", blend);
        }
        PB& warp (int k, int w, const char* name, float amt)
        {
            gc (pid::osc (k, w == 0 ? "w1" : "w2"), warpNames(), name);  return g (pid::osc (k, w == 0 ? "w1amt" : "w2amt"), amt);
        }
        PB& filt (int f, const char* type, float cut, float res = 0.2f, float drive = 0.0f)
        {
            g (pid::filt (f, "on"), 1.0f);  gc (pid::filt (f, "type"), filterNames(), type);  g (pid::filt (f, "cut"), cut);  g (pid::filt (f, "res"), res);  return g (pid::filt (f, "drive"), drive);
        }
        PB& env (int i, float att, float dec, float sus, float rel)
        {
            g (pid::env (i, "att"), att);  g (pid::env (i, "dec"), dec);  g (pid::env (i, "sus"), sus);  return g (pid::env (i, "rel"), rel);
        }
        PB& lfo (int i, const char* shape, float rate, const char* sync = "Free (Hz)", const char* mode = "Free", float rise = 0.0f)
        {
            gc (pid::lfo (i, "shape"), lfoShapeNames(), shape);  g (pid::lfo (i, "rate"), rate);  gc (pid::lfo (i, "sync"), lfoSyncNames(), sync);
            gc (pid::lfo (i, "mode"), lfoModeNames(), mode);  return g (pid::lfo (i, "rise"), rise);
        }
        PB& mod (const char* src, const char* dst, float amt, bool bip = false, const char* aux = "None")
        {
            const int s = slots++;
            gc (pid::slot (s, "src"), sourceNames(), src);  gc (pid::slot (s, "dst"), destNames(), dst);  g (pid::slot (s, "amt"), amt);
            g (pid::slot (s, "bip"), bip ? 1.0f : 0.0f);  return gc (pid::slot (s, "aux"), sourceNames(), aux);
        }
        PB& bass (const char* shape, float level, int oct = -1, float drive = 0.0f, float tone = 3000.0f)
        {
            g ("bass_on", 1.0f);  gc ("bass_shape", bassShapeNames(), shape);  g ("bass_level", level);  g ("bass_oct", (float) oct);  g ("bass_drive", drive);  return g ("bass_tone", tone);
        }
        PB& mono (float glideMs = 50.0f)   { gc ("vmode", voiceModeNames(), "Legato");  g ("glide", glideMs);  return gc ("gmode", glideModeNames(), "Legato only"); }
        PB& fx (float reverb, bool delay = false, float delayMix = 0.25f)
        {
            g ("reverb", reverb);  if (delay) { g ("delay_on", 1.0f);  g ("delay_mix", delayMix); }  return *this;
        }
    private:
        WtPreset p;
        int slots = 0;
    };

    inline std::vector<WtPreset> factory()
    {
        std::vector<WtPreset> v;
        // ---- bass (the extra mono bass oscillator sits under most of these) ----------------------------------------------------
        v.push_back (PB ("Reese Wobble").osc (0, "Basic Shapes", 0.66f, 0.7f).uni (0, 5, 0.35f).osc (1, "Basic Shapes", 0.66f, 0.55f).o (1, "oct", -1).uni (1, 3, 0.3f)
            .filt (0, "Low-pass 24", 380.0f, 0.3f, 0.2f).lfo (0, "Sine", 2.0f, "1/8").mod ("LFO 1", "Filter 1 Cutoff", 0.55f).bass ("Sine", 0.6f).env (0, 2, 300, 0.9f, 120).mono (40).done());
        v.push_back (PB ("Growl Bass").osc (0, "Bass Growl", 0.3f, 0.8f).uni (0, 3, 0.2f).filt (0, "Vowel", 700.0f, 0.5f, 0.2f).lfo (0, "Sine", 2.0f, "1/4 T").lfo (1, "Triangle", 2.0f, "1/8")
            .mod ("LFO 1", "Osc A Position", 0.7f).mod ("LFO 2", "Filter 1 Cutoff", 0.4f).bass ("Saw", 0.4f, -1, 0.3f).env (0, 1, 300, 1.0f, 100).mono (30).done());
        v.push_back (PB ("Sub Pressure").osc (0, "Basic Shapes", 0.0f, 0.7f).o (0, "oct", -1).bass ("Sine", 0.75f, -1).env (0, 3, 200, 1.0f, 140).mono (30).done());
        v.push_back (PB ("Acid Square").osc (0, "Basic Shapes", 1.0f, 0.8f).filt (0, "Ladder LP 24", 250.0f, 0.75f, 0.3f).env (1, 1, 180, 0.0f, 100).mod ("Env 2", "Filter 1 Cutoff", 0.6f)
            .env (0, 1, 300, 0.8f, 60).mono (60).done());
        v.push_back (PB ("Digital Grind").osc (0, "Digital FM", 0.2f, 0.7f).warp (0, 0, "Fold", 0.5f).filt (0, "Low-pass 12", 1800.0f, 0.3f).env (1, 1, 250, 0.2f, 100).mod ("Env 2", "Osc A Position", 0.5f)
            .bass ("Square", 0.5f).env (0, 1, 400, 0.7f, 100).mono (40).done());
        v.push_back (PB ("Fold Bass").osc (0, "Wavefold", 0.3f, 0.75f).lfo (0, "Triangle", 2.0f, "1/4").mod ("LFO 1", "Osc A Position", 0.4f).mod ("Macro 1", "Osc A Position", 0.3f)
            .bass ("Sine", 0.6f).env (0, 1, 300, 1.0f, 100).mono (30).done());
        v.push_back (PB ("Rubber Bass").osc (0, "Resonant Sweep", 0.1f, 0.8f).env (1, 1, 220, 0.0f, 100).mod ("Env 2", "Osc A Position", 0.6f).filt (0, "Low-pass 12", 1500.0f, 0.25f)
            .bass ("Sine", 0.5f).env (0, 1, 500, 0.4f, 80).mono (25).done());
        // ---- leads -------------------------------------------------------------------------------------------------------------------
        v.push_back (PB ("Sync Lead").osc (0, "Hard Sync", 0.3f, 0.7f).uni (0, 3, 0.2f).mod ("Mod Wheel", "Osc A Position", 0.6f).lfo (0, "Sine", 5.0f, "Free (Hz)", "Retrigger", 300.0f)
            .mod ("LFO 1", "Osc A Fine", 0.04f).filt (0, "Low-pass 12", 7000.0f).env (0, 3, 300, 0.9f, 120).mono (60).fx (0.15f, true, 0.2f).done());
        v.push_back (PB ("Super Saw").osc (0, "Basic Shapes", 0.66f, 0.6f).uni (0, 9, 0.45f, 0.8f).osc (1, "Basic Shapes", 0.66f, 0.3f).o (1, "oct", 1).uni (1, 5, 0.3f, 0.8f)
            .filt (0, "Low-pass 12", 9000.0f, 0.15f).env (0, 3, 300, 0.9f, 250).fx (0.2f, true, 0.2f).done());
        v.push_back (PB ("Pulse Lead").osc (0, "Pulse Width", 0.1f, 0.7f).uni (0, 3, 0.15f).lfo (0, "Sine", 0.7f).mod ("LFO 1", "Osc A Position", 0.4f).filt (0, "Low-pass 12", 5000.0f, 0.2f)
            .env (0, 4, 300, 0.85f, 150).mono (40).fx (0.15f, true, 0.2f).done());
        v.push_back (PB ("Vocal Lead").osc (0, "Vowels", 0.0f, 0.7f).uni (0, 2, 0.1f).lfo (0, "Triangle", 0.35f).lfo (1, "Sine", 5.5f, "Free (Hz)", "Retrigger", 600.0f)
            .mod ("LFO 1", "Osc A Position", 0.35f).mod ("LFO 2", "Osc A Fine", 0.05f).env (0, 40, 300, 0.9f, 200).mono (50).fx (0.25f).done());
        v.push_back (PB ("Fold Screamer").osc (0, "Wavefold", 0.5f, 0.7f).uni (0, 2, 0.1f).env (1, 1, 300, 0.4f, 100).mod ("Env 2", "Osc A Position", 0.4f).filt (0, "Low-pass 24", 4000.0f, 0.35f, 0.5f)
            .env (0, 2, 300, 0.9f, 150).mono (40).done());
        v.push_back (PB ("Digital Pluck Lead").osc (0, "Digital FM", 0.0f, 0.7f).uni (0, 4, 0.2f).env (1, 1, 120, 0.0f, 100).mod ("Env 2", "Osc A Position", 0.6f).env (0, 1, 450, 0.1f, 250).fx (0.15f, true, 0.3f).done());
        // ---- pads --------------------------------------------------------------------------------------------------------------------
        v.push_back (PB ("Glass Pad").osc (0, "Glass", 0.3f, 0.6f).uni (0, 5, 0.2f).osc (1, "Choir", 0.6f, 0.35f).o (1, "oct", 1).uni (1, 5, 0.2f).lfo (0, "Sine", 0.12f).mod ("LFO 1", "Osc A Position", 0.5f)
            .filt (0, "Low-pass 12", 7000.0f).env (0, 900, 1000, 0.9f, 1600).fx (0.5f).done());
        v.push_back (PB ("Choir Pad").osc (0, "Choir", 0.0f, 0.7f).uni (0, 5, 0.2f).lfo (0, "Sine", 0.2f).mod ("LFO 1", "Osc A Position", 0.8f).filt (0, "Low-pass 12", 3500.0f)
            .env (0, 700, 1000, 0.9f, 1400).fx (0.5f).done());
        v.push_back (PB ("Evolving").osc (0, "Random Phase", 0.0f, 0.6f).uni (0, 3, 0.2f).osc (1, "Spectral Tilt", 0.5f, 0.35f).o (1, "oct", 1).lfo (0, "Smooth Random", 0.3f).lfo (1, "Random", 0.4f)
            .mod ("LFO 1", "Osc A Position", 0.9f).mod ("LFO 2", "Osc B Position", 0.6f).env (0, 1200, 1000, 0.9f, 2000).fx (0.45f).done());
        v.push_back (PB ("Warm Strings").osc (0, "Basic Shapes", 0.66f, 0.5f).uni (0, 7, 0.3f, 0.8f).osc (1, "Basic Shapes", 0.66f, 0.45f).uni (1, 7, 0.45f, 0.9f).filt (0, "Low-pass 12", 2000.0f, 0.15f)
            .mod ("Mod Wheel", "Filter 1 Cutoff", 0.3f).env (0, 400, 800, 0.9f, 900).fx (0.35f).done());
        v.push_back (PB ("Dark Drone").osc (0, "Bass Growl", 0.5f, 0.6f).o (0, "oct", -1).uni (0, 5, 0.3f).bass ("Reese", 0.45f).lfo (0, "Sine", 0.08f).mod ("LFO 1", "Filter 1 Cutoff", 0.4f)
            .filt (0, "Low-pass 24", 600.0f, 0.3f).env (0, 2500, 1000, 1.0f, 3000).fx (0.6f).done());
        // ---- keys and plucks ---------------------------------------------------------------------------------------------------------
        v.push_back (PB ("Drawbar Organ").osc (0, "Drawbar Organ", 0.2f, 0.7f).mod ("Macro 1", "Osc A Position", 0.8f).lfo (0, "Sine", 6.0f).mod ("LFO 1", "Master Volume", 0.1f).env (0, 2, 200, 1.0f, 80).fx (0.15f).done());
        v.push_back (PB ("FM Bell").osc (0, "Digital FM", 0.6f, 0.6f).osc (1, "Glass", 0.3f, 0.35f).o (1, "oct", 1).env (1, 1, 800, 0.0f, 400).mod ("Env 2", "Osc A Position", -0.5f)
            .env (0, 1, 2500, 0.0f, 1500).fx (0.35f).done());
        v.push_back (PB ("Pluck Sweep").osc (0, "Resonant Sweep", 0.05f, 0.7f).uni (0, 2, 0.1f).env (1, 1, 280, 0.0f, 100).mod ("Env 2", "Osc A Position", 0.7f).env (0, 1, 700, 0.0f, 250).fx (0.15f, true, 0.3f).done());
        v.push_back (PB ("Digital Keys").osc (0, "Harmonic Sweep", 0.3f, 0.6f).osc (1, "Basic Shapes", 0.0f, 0.3f).o (1, "oct", 1).env (1, 1, 400, 0.15f, 200).mod ("Env 2", "Osc A Position", 0.4f)
            .env (0, 1, 900, 0.3f, 300).fx (0.2f).done());
        v.push_back (PB ("Glass Marimba").osc (0, "Stairs", 0.6f, 0.7f).env (1, 1, 200, 0.0f, 100).mod ("Env 2", "Osc A Position", -0.5f).env (0, 1, 500, 0.0f, 200).fx (0.25f).done());
        // ---- textures and effects ----------------------------------------------------------------------------------------------------
        v.push_back (PB ("Wobble Texture").osc (0, "Odd to Even", 0.5f, 0.7f).uni (0, 5, 0.3f).lfo (0, "Sine", 2.0f, "1/8").lfo (1, "Triangle", 2.0f, "1/16 T").mod ("LFO 1", "Osc A Position", 0.8f)
            .filt (0, "Low-pass 12", 1500.0f, 0.4f).mod ("LFO 2", "Filter 1 Cutoff", 0.4f).g ("noise_on", 1.0f).g ("noise_level", 0.08f).env (0, 5, 300, 0.9f, 200).fx (0.25f).done());
        v.push_back (PB ("Sweeper").osc (0, "Random Phase", 0.4f, 0.6f).uni (0, 3, 0.3f).g ("noise_on", 1.0f).g ("noise_level", 0.25f).filt (0, "Band-pass 12", 800.0f, 0.6f)
            .lfo (0, "Saw Up", 1.0f, "1 bar").mod ("LFO 1", "Filter 1 Cutoff", 0.8f).env (0, 800, 500, 1.0f, 900).fx (0.4f).done());
        v.push_back (PB ("Rhythmic Gate").osc (0, "Basic Shapes", 0.66f, 0.7f).uni (0, 5, 0.3f).lfo (0, "Square", 2.0f, "1/16").mod ("LFO 1", "Osc A Level", -0.45f).filt (0, "Low-pass 12", 4000.0f).fx (0.15f).done());
        v.push_back (PB ("Organ and Bass").osc (0, "Drawbar Organ", 0.5f, 0.6f).uni (0, 2, 0.1f).bass ("Sine", 0.6f).g ("bass_prio", 1.0f).env (0, 2, 200, 1.0f, 100).fx (0.2f).done());
        v.push_back (PB ("Rave Stab").osc (0, "Basic Shapes", 0.66f, 0.7f).uni (0, 7, 0.6f, 0.9f).osc (1, "Odd to Even", 0.5f, 0.4f).o (1, "oct", 1).filt (0, "Low-pass 24", 600.0f, 0.3f)
            .env (1, 1, 250, 0.0f, 100).mod ("Env 2", "Filter 1 Cutoff", 0.6f).env (0, 1, 250, 0.0f, 120).fx (0.2f, true, 0.3f).done());

        // ---- EDM: a festival set, drums included (every sound here is the wavetable engine) ----------------------------------------
        v.push_back (PB ("Festival Supersaw").osc (0, "Basic Shapes", 0.66f, 0.6f).uni (0, 9, 0.5f, 0.9f, 0.7f).osc (1, "Basic Shapes", 0.66f, 0.35f).o (1, "oct", 1).uni (1, 7, 0.4f, 1.0f)
            .osc (2, "Basic Shapes", 0.66f, 0.3f).o (2, "oct", -1).uni (2, 3, 0.2f, 0.4f).filt (0, "Low-pass 24", 9000.0f, 0.15f).mod ("Mod Wheel", "Filter 1 Cutoff", -0.4f)
            .env (0, 3, 400, 0.85f, 320).fx (0.25f, true, 0.18f).done());
        v.push_back (PB ("Big Room Pluck").osc (0, "Basic Shapes", 0.66f, 0.7f).uni (0, 7, 0.35f, 0.8f).osc (1, "Basic Shapes", 0.9f, 0.3f).o (1, "oct", 1)
            .filt (0, "Ladder LP 24", 450.0f, 0.35f, 0.2f).env (1, 0.5f, 170, 0.0f, 120).mod ("Env 2", "Filter 1 Cutoff", 0.75f).env (0, 0.5f, 320, 0.0f, 200)
            .fx (0.2f, true, 0.3f).done());
        v.push_back (PB ("Hoover Lead").osc (0, "Pulse Width", 0.25f, 0.7f).uni (0, 7, 0.55f, 0.9f, 0.6f).warp (0, 0, "PWM", 0.35f).lfo (0, "Sine", 0.4f).mod ("LFO 1", "Osc A Warp 1", 0.3f)
            .osc (1, "Basic Shapes", 0.66f, 0.35f).o (1, "oct", -1).uni (1, 3, 0.3f).filt (0, "Low-pass 12", 6500.0f, 0.2f, 0.3f)
            .env (0, 4, 300, 0.9f, 250).mono (70).fx (0.2f, true, 0.2f).done());
        v.push_back (PB ("Pumping Chords").osc (0, "Harmonic Sweep", 0.35f, 0.6f).uni (0, 5, 0.3f, 0.8f).osc (1, "Basic Shapes", 0.66f, 0.4f).uni (1, 7, 0.35f, 0.9f)
            .filt (0, "Low-pass 24", 3200.0f, 0.2f).lfo (0, "Saw Down", 2.0f, "1/4").mod ("LFO 1", "Master Volume", -0.85f).mod ("Macro 1", "Filter 1 Cutoff", 0.5f)
            .env (0, 8, 500, 0.9f, 300).fx (0.25f).done());
        v.push_back (PB ("Drop Growl").osc (0, "Bass Growl", 0.25f, 0.6f).uni (0, 3, 0.15f, 0.5f).warp (0, 0, "Fold", 0.25f).lfo (0, "Sine", 2.0f, "1/8", "Retrigger")
            .mod ("LFO 1", "Osc A Position", 0.55f).mod ("LFO 1", "Filter 1 Cutoff", 0.35f).filt (0, "Vowel", 900.0f, 0.45f, 0.35f)
            .bass ("Sine", 0.55f, -1).env (0, 1, 300, 1.0f, 90).mono (25).done());
        v.push_back (PB ("Sub Drop").osc (0, "Basic Shapes", 0.0f, 0.2f).bass ("Sine + Octave", 0.85f, -1, 0.15f, 900.0f).env (0, 2, 300, 1.0f, 120).mono (35).done());
        v.push_back (PB ("Wavetable Kick").osc (0, "Basic Shapes", 0.0f, 0.95f).warp (0, 0, "Bend +", 0.15f).env (1, 0.3f, 45, 0.0f, 30).mod ("Env 2", "Pitch (all)", 1.0f)
            .env (0, 0.2f, 330, 0.0f, 60).g ("vel", 0.3f).done());
        v.push_back (PB ("Wavetable Clap").osc (0, "Basic Shapes", 0.0f, 0.35f).env (1, 0.3f, 30, 0.0f, 30).mod ("Env 2", "Pitch (all)", 0.6f)
            .g ("noise_on", 1.0f).g ("noise_level", 0.9f).filt (0, "Band-pass 12", 1900.0f, 0.25f).g (pid::filt (0, "rA"), 0.0f)
            .env (0, 0.3f, 190, 0.0f, 150).g ("vel", 0.5f).fx (0.18f).done());
        v.push_back (PB ("Wavetable Hat").osc (0, "Basic Shapes", 0.0f, 0.0f).o (0, "on", 0.0f).g ("noise_on", 1.0f).g ("noise_level", 1.0f).filt (0, "High-pass 12", 8000.0f, 0.15f)
            .env (0, 0.2f, 55, 0.0f, 40).g ("vel", 0.7f).done());
        v.push_back (PB ("Noise Riser").osc (0, "Basic Shapes", 0.66f, 0.25f).uni (0, 7, 0.6f, 1.0f).g ("noise_on", 1.0f).g ("noise_level", 0.7f)
            .filt (0, "Band-pass 12", 500.0f, 0.5f).mod ("Macro 1", "Filter 1 Cutoff", 0.8f).mod ("Macro 1", "Pitch (all)", 0.5f).env (0, 50, 500, 1.0f, 400).fx (0.35f).done());

        // ---- Dubstep: growls, screeches, metal and a heavy half-time kit -------------------------------------------------------------
        // Play the basses around F3: the bass oscillator adds the octave below, which keeps the low end between 75 and 200 Hz.
        v.push_back (PB ("Yoi Bass").osc (0, "Vowels", 0.5f, 0.75f).uni (0, 3, 0.12f, 0.4f).warp (0, 0, "Asym +", 0.3f)
            .lfo (0, "Saw Down", 2.0f, "1/4", "Retrigger").mod ("LFO 1", "Osc A Position", 0.5f).mod ("LFO 1", "Filter 1 Cutoff", 0.3f)
            .filt (0, "Vowel", 800.0f, 0.55f, 0.55f).bass ("Sine", 0.5f, -1).env (0, 1, 300, 1.0f, 70).mono (30).done());
        v.push_back (PB ("Robot Talk").osc (0, "Bass Growl", 0.4f, 0.7f).warp (0, 0, "FM (self)", 0.35f).warp (0, 1, "Fold", 0.2f).uni (0, 2, 0.08f, 0.3f)
            .lfo (0, "Triangle", 2.0f, "1/8", "Retrigger").lfo (1, "Sine", 2.0f, "1/4 T", "Retrigger")
            .mod ("LFO 1", "Osc A Position", 0.45f).mod ("LFO 2", "Osc A Warp 1", 0.3f).mod ("LFO 1", "Filter 1 Cutoff", 0.28f)
            .filt (0, "Band-pass 24", 900.0f, 0.5f, 0.6f).g (pid::filt (0, "mix"), 0.8f).bass ("Sine", 0.5f, -1).env (0, 1, 300, 1.0f, 70).mono (25).done());
        v.push_back (PB ("Tearout Wobble").osc (0, "Basic Shapes", 0.66f, 0.6f).uni (0, 5, 0.3f, 0.5f).osc (1, "Basic Shapes", 1.0f, 0.4f).o (1, "oct", -1).warp (1, 0, "PWM", 0.3f)
            .lfo (0, "Sine", 2.0f, "1/8 T", "Retrigger").mod ("LFO 1", "Filter 1 Cutoff", 0.4f).mod ("LFO 1", "Osc B Warp 1", 0.25f)
            .filt (0, "Ladder LP 24", 500.0f, 0.55f, 0.7f).bass ("Sine", 0.5f, -1).env (0, 1, 300, 1.0f, 80).mono (30).done());
        v.push_back (PB ("Metal Grinder").osc (2, "Basic Shapes", 0.0f, 0.001f).o (2, "semi", 6).o (2, "fine", 35)       // osc C only drives the FM: a tritone and a bit, so the partials are inharmonic
            .osc (0, "Digital FM", 0.3f, 0.7f).warp (0, 0, "FM (prev osc)", 0.6f).warp (0, 1, "Quantize", 0.35f).uni (0, 2, 0.1f, 0.4f)
            .lfo (0, "Saw Up", 2.0f, "1/8", "Retrigger").mod ("LFO 1", "Osc A Position", 0.4f).mod ("LFO 1", "Filter 1 Cutoff", 0.2f).mod ("Macro 1", "Osc A Warp 1", 0.4f)
            .filt (0, "Comb -", 220.0f, 0.75f, 0.8f).g (pid::filt (0, "key"), 1.0f).g (pid::filt (0, "mix"), 0.7f)
            .filt (1, "Low-pass 12", 6000.0f, 0.3f, 0.6f).g ("filt_serial", 1.0f).bass ("Square", 0.4f, -1, 0.4f, 1200.0f).env (0, 1, 300, 1.0f, 60).mono (20).done());
        v.push_back (PB ("Machine Gun").osc (0, "Wavefold", 0.45f, 0.75f).warp (0, 0, "Fold", 0.4f).uni (0, 2, 0.08f, 0.3f)
            .lfo (0, "Square", 2.0f, "1/16", "Retrigger").g (pid::lfo (0, "bip"), 0.0f).g (pid::lfo (0, "phase"), 0.5f).mod ("LFO 1", "Master Volume", -1.0f)
            .lfo (1, "Saw Down", 2.0f, "1/4", "Retrigger").mod ("LFO 2", "Osc A Position", 0.3f)
            .filt (0, "Low-pass 24", 2400.0f, 0.3f, 0.7f).bass ("Sine", 0.45f, -1).env (0, 1, 300, 1.0f, 40).mono (15).done());
        v.push_back (PB ("Screech").osc (0, "Hard Sync", 0.2f, 0.7f).warp (0, 0, "Sync", 0.3f).uni (0, 2, 0.12f, 0.6f)
            .env (1, 60, 400, 0.6f, 150).mod ("Env 2", "Osc A Warp 1", 0.6f).mod ("Env 2", "Osc A Position", 0.6f)
            .lfo (0, "Sine", 6.5f, "Free (Hz)", "Retrigger", 250.0f).mod ("LFO 1", "Osc A Fine", 0.25f)
            .filt (0, "Band-pass 12", 2300.0f, 0.55f, 0.6f).g (pid::filt (0, "key"), 0.5f).g (pid::filt (0, "mix"), 0.8f).mod ("Env 2", "Filter 1 Cutoff", 0.15f)
            .filt (1, "Low-pass 12", 7000.0f, 0.1f).g ("filt_serial", 1.0f).g ("bend", 12.0f).env (0, 4, 300, 0.9f, 120).mono (70).fx (0.2f, true, 0.15f).done());
        v.push_back (PB ("Iron Lead").osc (0, "Basic Shapes", 0.66f, 0.6f).uni (0, 7, 0.4f, 0.9f).osc (1, "Glass", 0.5f, 0.45f).warp (1, 0, "RM (prev osc)", 0.6f).o (1, "oct", 1).uni (1, 3, 0.2f, 0.7f)
            .osc (2, "Hard Sync", 0.35f, 0.3f).warp (2, 0, "Sync", 0.3f).env (1, 1, 250, 0.2f, 150).mod ("Env 2", "Osc C Warp 1", 0.4f)
            .filt (0, "Comb +", 440.0f, 0.5f, 0.6f).g (pid::filt (0, "key"), 1.0f).g (pid::filt (0, "mix"), 0.45f)
            .filt (1, "Low-pass 12", 9000.0f, 0.2f, 0.4f).g ("filt_serial", 1.0f).env (0, 2, 300, 0.9f, 180).mono (40).fx (0.2f, true, 0.15f).done());
        v.push_back (PB ("Metal Stab").osc (0, "Basic Shapes", 0.66f, 0.5f).uni (0, 7, 0.5f, 0.9f).osc (1, "Digital FM", 0.5f, 0.33f).o (1, "oct", 1).uni (1, 3, 0.25f, 0.8f)
            .env (1, 0.5f, 140, 0.0f, 100).mod ("Env 2", "Osc B Position", 0.4f).mod ("Env 2", "Filter 2 Cutoff", 0.4f)
            .filt (0, "Comb -", 660.0f, 0.6f, 0.5f).g (pid::filt (0, "key"), 1.0f).g (pid::filt (0, "mix"), 0.5f)
            .filt (1, "Low-pass 24", 2500.0f, 0.25f, 0.5f).g ("filt_serial", 1.0f).env (0, 1, 260, 0.3f, 160).fx (0.15f).done());
        v.push_back (PB ("Dubstep Kick").osc (0, "Basic Shapes", 0.0f, 0.7f).warp (0, 0, "Bend +", 0.2f)
            .env (1, 0.3f, 14, 0.0f, 20).mod ("Env 2", "Pitch (all)", 1.0f).env (2, 0.3f, 90, 0.0f, 60).mod ("Env 3", "Pitch (all)", 0.45f)
            .g ("noise_on", 1.0f).g ("noise_level", 0.0f).env (3, 0.3f, 12, 0.0f, 10).mod ("Env 4", "Noise Level", 0.9f)
            .filt (0, "Ladder LP 24", 7000.0f, 0.05f, 0.5f).env (0, 0.2f, 300, 0.0f, 80).g (pid::env (0, "hold"), 50.0f).g ("vel", 0.2f).done());
        v.push_back (PB ("Dubstep Snare").osc (0, "Basic Shapes", 0.0f, 0.0f).osc (1, "Basic Shapes", 0.33f, 0.0f).o (1, "semi", 7)
            .env (1, 0.3f, 25, 0.0f, 30).mod ("Env 2", "Pitch (all)", 0.4f).env (2, 0.3f, 130, 0.0f, 90).mod ("Env 3", "Osc A Level", 0.75f).mod ("Env 3", "Osc B Level", 0.25f)
            .g ("noise_on", 1.0f).g ("noise_level", 0.9f).filt (0, "Band-pass 12", 2600.0f, 0.05f, 0.5f).g (pid::filt (0, "rA"), 0.0f).g (pid::filt (0, "rB"), 0.0f)
            .env (0, 0.2f, 230, 0.0f, 180).g (pid::env (0, "hold"), 25.0f).g ("vel", 0.4f).fx (0.14f).done());
        v.push_back (PB ("Metal Hat").osc (0, "Digital FM", 0.8f, 0.35f).o (0, "oct", 2).warp (0, 0, "FM (self)", 0.8f).osc (1, "Glass", 0.9f, 0.3f).o (1, "oct", 2).o (1, "semi", 5).warp (1, 0, "RM (prev osc)", 0.9f)
            .g ("noise_on", 1.0f).g ("noise_level", 0.55f).filt (0, "High-pass 24", 5200.0f, 0.2f, 0.3f).env (0, 0.2f, 60, 0.0f, 45).g ("vel", 0.7f).done());
        v.push_back (PB ("Drop Impact").osc (0, "Basic Shapes", 0.0f, 0.9f).env (1, 0.5f, 700, 0.0f, 400).mod ("Env 2", "Pitch (all)", 0.5f)
            .g ("noise_on", 1.0f).g ("noise_level", 0.6f).filt (0, "Low-pass 24", 300.0f, 0.2f, 0.4f).g (pid::filt (0, "rA"), 0.0f).mod ("Env 2", "Filter 1 Cutoff", 0.7f)
            .env (0, 0.5f, 1800, 0.0f, 1200).fx (0.4f).done());
        // ---- Electro house: built for the Kiwibird + Skweepy Cheep demo. Play the bass around A3: its bass oscillator adds the octave below ----
        v.push_back (PB ("Kiwi Arp").osc (0, "Basic Shapes", 0.66f, 0.55f).uni (0, 3, 0.18f, 0.7f).osc (1, "Glass", 0.4f, 0.35f).o (1, "oct", 1)
            .filt (0, "Ladder LP 24", 900.0f, 0.4f, 0.25f).env (1, 0.5f, 140, 0.0f, 100).mod ("Env 2", "Filter 1 Cutoff", 0.6f).mod ("Macro 1", "Filter 1 Cutoff", 0.5f)
            .env (0, 0.5f, 260, 0.15f, 160).fx (0.18f, true, 0.28f).done());
        v.push_back (PB ("Rolling Bass").osc (0, "Basic Shapes", 0.66f, 0.3f).uni (0, 3, 0.12f, 0.3f).warp (0, 0, "Asym +", 0.2f)
            .filt (0, "Low-pass 24", 700.0f, 0.3f, 0.2f).env (1, 0.5f, 110, 0.0f, 60).mod ("Env 2", "Filter 1 Cutoff", 0.45f)
            .bass ("Sine", 0.4f, -1, 0.1f).env (0, 0.5f, 180, 0.0f, 50).g (pid::env (0, "hold"), 40.0f).done());
        v.push_back (PB ("Sky Chords").osc (0, "Basic Shapes", 0.66f, 0.45f).uni (0, 7, 0.32f, 1.0f, 0.7f).osc (1, "Harmonic Sweep", 0.55f, 0.35f).uni (1, 5, 0.25f, 1.0f)
            .filt (0, "Low-pass 12", 5000.0f, 0.15f).lfo (0, "Saw Down", 2.0f, "1/4").mod ("LFO 1", "Master Volume", -0.8f).mod ("Macro 1", "Filter 1 Cutoff", 0.5f)
            .env (0, 6, 400, 0.85f, 260).fx (0.28f).done());
        v.push_back (PB ("Laser Zap").osc (0, "Digital FM", 0.6f, 0.9f).warp (0, 0, "FM (self)", 0.5f).env (1, 0.3f, 220, 0.0f, 120).mod ("Env 2", "Pitch (all)", 1.0f)
            .filt (0, "Band-pass 12", 2400.0f, 0.3f).g (pid::filt (0, "mix"), 0.6f).env (0, 0.3f, 700, 0.0f, 300).fx (0.3f, true, 0.3f).done());
        v.push_back (PB ("Vocal Chop").osc (0, "Vowels", 0.3f, 0.75f).uni (0, 3, 0.1f, 0.5f).lfo (0, "Saw Down", 4.0f, "1/16", "Retrigger").mod ("LFO 1", "Osc A Position", 0.25f)
            .filt (0, "Vowel", 1100.0f, 0.4f, 0.15f).env (1, 0.5f, 120, 0.0f, 80).mod ("Env 2", "Pitch (all)", 0.03f).mod ("Macro 1", "Filter 1 Cutoff", 0.4f)
            .env (0, 1, 160, 0.3f, 90).fx (0.25f, true, 0.2f).done());
        // ---- the effects rack at work ------------------------------------------------------------------------------------------------
        v.push_back (PB ("OTT Growl").osc (0, "Bass Growl", 0.35f, 0.55f).uni (0, 3, 0.15f, 0.5f).warp (0, 0, "Fold", 0.3f).lfo (0, "Sine", 2.0f, "1/8", "Retrigger")
            .mod ("LFO 1", "Osc A Position", 0.45f).filt (0, "Low-pass 24", 2500.0f, 0.3f, 0.3f).mod ("LFO 1", "Filter 1 Cutoff", 0.3f).bass ("Sine", 0.45f, -1)
            .env (0, 1, 300, 1.0f, 80).mono (25).g ("dist_on", 1).g ("dist_type", 0).g ("dist_drive", 0.45f).g ("dist_tone", 9000.0f)
            .g ("comp_on", 1).g ("comp_mb", 1).g ("comp_thresh", -24.0f).g ("comp_ratio", 6.0f).g ("comp_gain", 4.0f).done());
        v.push_back (PB ("Phased Pad").osc (0, "Harmonic Sweep", 0.4f, 0.5f).uni (0, 5, 0.25f, 0.9f).osc (1, "Glass", 0.3f, 0.3f).o (1, "oct", 1)
            .filt (0, "Low-pass 12", 4500.0f, 0.15f).env (0, 700, 1000, 0.9f, 1500).g ("phaser_on", 1).g ("phaser_rate", 0.15f).g ("phaser_depth", 0.8f)
            .g ("phaser_fb", 0.6f).g ("phaser_mix", 0.6f).g ("chorus_on", 1).g ("chorus_mix", 0.35f).fx (0.4f).done());
        v.push_back (PB ("Chorus Keys").osc (0, "Drawbar Organ", 0.3f, 0.55f).osc (1, "Basic Shapes", 0.33f, 0.3f).filt (0, "Low-pass 12", 3500.0f, 0.1f)
            .env (0, 2, 1200, 0.4f, 400).g ("chorus_on", 1).g ("chorus_rate", 0.8f).g ("chorus_depth", 0.6f).g ("chorus_mix", 0.6f)
            .g ("eq_on", 1).g ("eq_low", -3.0f).g ("eq_lowf", 200.0f).g ("eq_high", 3.0f).fx (0.25f, true, 0.15f).g ("delay_sync", 7).done());
        v.push_back (PB ("Crushed Lead").osc (0, "Digital FM", 0.5f, 0.55f).uni (0, 3, 0.15f, 0.6f).warp (0, 0, "FM (self)", 0.25f).filt (0, "Low-pass 12", 6000.0f, 0.2f)
            .env (0, 2, 300, 0.9f, 150).mono (40).g ("dist_on", 1).g ("dist_type", 5).g ("dist_drive", 0.7f).g ("dist_mix", 0.6f)
            .g ("flanger_on", 1).g ("flanger_rate", 0.12f).g ("flanger_fb", 0.6f).g ("flanger_mix", 0.4f).fx (0.15f, true, 0.2f).g ("delay_sync", 6).done());
        // ---- modern house (added last, so the numbers of the older presets stay the same) ----------------------------------
        v.push_back (PB ("Modern Kick").osc (0, "Basic Shapes", 0.0f, 0.9f).warp (0, 0, "Bend +", 0.1f)
            .env (1, 0.3f, 38, 0.0f, 25).mod ("Env 2", "Pitch (all)", 0.9f).env (0, 0.2f, 260, 0.0f, 60).g ("vel", 0.2f).done());
        v.push_back (PB ("Modern Clap").g (pid::osc (0, "on"), 0.0f).g ("noise_on", 1.0f).g ("noise_level", 1.0f).g ("noise_pan", 0.0f)
            .filt (0, "Band-pass 12", 1400.0f, 0.35f, 0.4f).env (1, 0.2f, 60, 0.0f, 40).mod ("Env 2", "Filter 1 Cutoff", 0.35f)
            .env (0, 0.2f, 180, 0.0f, 90).g ("vel", 0.3f).done());
        v.push_back (PB ("Modern Hat").g (pid::osc (0, "on"), 0.0f).g ("noise_on", 1.0f).g ("noise_level", 1.0f)
            .filt (0, "High-pass 12", 9000.0f, 0.2f).env (0, 0.1f, 45, 0.0f, 30).g ("vel", 0.3f).done());
        v.push_back (PB ("Modern Bass").osc (0, "Basic Shapes", 0.66f, 0.55f).uni (0, 2, 0.08f, 0.2f).warp (0, 0, "Asym +", 0.15f)
            .filt (0, "Low-pass 24", 500.0f, 0.35f, 0.25f).env (1, 0.4f, 130, 0.0f, 70).mod ("Env 2", "Filter 1 Cutoff", 0.5f)
            .bass ("Sine", 0.5f, -1, 0.1f).env (0, 0.4f, 320, 0.2f, 90).g ("glide", 0.0f).done());
        v.push_back (PB ("Glass Pluck").osc (0, "Glass", 0.5f, 0.6f).osc (1, "Basic Shapes", 0.0f, 0.25f).o (1, "oct", 1)
            .filt (0, "Low-pass 12", 4000.0f, 0.2f).env (1, 0.3f, 250, 0.0f, 120).mod ("Env 2", "Filter 1 Cutoff", 0.55f)
            .env (0, 0.5f, 380, 0.0f, 200).fx (0.3f, true, 0.2f).g (pid::env (0, "hold"), 0.0f).done());
        v.push_back (PB ("Silk Chords").osc (0, "Basic Shapes", 0.66f, 0.4f).uni (0, 5, 0.22f, 0.9f, 0.7f).osc (1, "Harmonic Sweep", 0.5f, 0.3f).uni (1, 3, 0.18f, 0.8f)
            .filt (0, "Low-pass 12", 3800.0f, 0.12f).env (0, 0.6f, 500, 0.6f, 380).g ("chorus_on", 1).g ("chorus_mix", 0.45f).g ("chorus_depth", 0.5f)
            .fx (0.3f).g ("delay_sync", 6).done());
        // ---- party electro: hard, loud and silly. Play the bass around F3 ----------------------------------------------------
        v.push_back (PB ("Party Lead").osc (0, "Pulse Width", 0.5f, 0.6f).uni (0, 3, 0.14f, 0.5f).warp (0, 0, "Sync", 0.18f).osc (1, "Basic Shapes", 0.66f, 0.4f).o (1, "oct", 1).uni (1, 3, 0.2f, 0.8f)
            .filt (0, "Low-pass 12", 5200.0f, 0.3f, 0.3f).env (1, 0.3f, 160, 0.3f, 100).mod ("Env 2", "Filter 1 Cutoff", 0.3f).mod ("Macro 1", "Filter 1 Cutoff", -0.7f)
            .env (0, 0.5f, 200, 0.85f, 70).gc ("vmode", voiceModeNames(), "Mono").g ("glide", 45.0f).gc ("gmode", glideModeNames(), "Always")
            .g ("dist_on", 1).g ("dist_type", 1).g ("dist_drive", 0.5f).g ("dist_tone", 9000.0f).fx (0.12f, true, 0.16f).g ("delay_sync", 7).done());
        v.push_back (PB ("Dirty Electro Bass").osc (0, "Basic Shapes", 0.66f, 0.5f).uni (0, 3, 0.16f, 0.3f).warp (0, 0, "Asym +", 0.3f).osc (1, "Pulse Width", 0.3f, 0.3f)
            .filt (0, "Ladder LP 24", 900.0f, 0.4f, 0.5f).env (1, 0.3f, 150, 0.15f, 60).mod ("Env 2", "Filter 1 Cutoff", 0.55f)
            .bass ("Sine", 0.5f, -1, 0.2f).env (0, 0.4f, 200, 0.7f, 50)
            .g ("dist_on", 1).g ("dist_type", 0).g ("dist_drive", 0.6f).g ("dist_tone", 6000.0f)
            .g ("comp_on", 1).g ("comp_mb", 1).g ("comp_thresh", -22.0f).g ("comp_ratio", 5.0f).g ("comp_gain", 3.0f).done());
        v.push_back (PB ("Party Stab").osc (0, "Basic Shapes", 0.66f, 0.45f).uni (0, 7, 0.4f, 1.0f, 0.65f).osc (1, "Basic Shapes", 0.66f, 0.35f).o (1, "oct", 1).uni (1, 7, 0.35f, 1.0f)
            .osc (2, "Pulse Width", 0.5f, 0.2f).o (2, "oct", -1).filt (0, "Low-pass 12", 7000.0f, 0.15f, 0.2f).env (1, 0.3f, 220, 0.2f, 120).mod ("Env 2", "Filter 1 Cutoff", 0.3f)
            .env (0, 0.5f, 260, 0.5f, 140).g ("dist_on", 1).g ("dist_type", 2).g ("dist_drive", 0.3f).g ("dist_mix", 0.5f).fx (0.25f).done());
        v.push_back (PB ("Stomp Kick").osc (0, "Basic Shapes", 0.0f, 0.8f).warp (0, 0, "Bend +", 0.25f)
            .env (1, 0.3f, 12, 0.0f, 20).mod ("Env 2", "Pitch (all)", 1.0f).env (2, 0.3f, 70, 0.0f, 50).mod ("Env 3", "Pitch (all)", 0.4f)
            .g ("noise_on", 1.0f).g ("noise_level", 0.0f).env (3, 0.3f, 8, 0.0f, 10).mod ("Env 4", "Noise Level", 0.8f)
            .filt (0, "Ladder LP 24", 9000.0f, 0.05f, 0.6f).env (0, 0.2f, 240, 0.0f, 60).g (pid::env (0, "hold"), 40.0f).g ("vel", 0.2f)
            .g ("dist_on", 1).g ("dist_type", 2).g ("dist_drive", 0.45f).g ("dist_tone", 8000.0f).done());
        v.push_back (PB ("Party Clap").osc (0, "Basic Shapes", 0.33f, 0.0f).env (2, 0.3f, 60, 0.0f, 40).mod ("Env 3", "Osc A Level", 0.3f).env (1, 0.3f, 30, 0.0f, 30).mod ("Env 2", "Pitch (all)", 0.3f)
            .g ("noise_on", 1.0f).g ("noise_level", 1.0f).filt (0, "Band-pass 12", 1700.0f, 0.3f, 0.5f).g (pid::filt (0, "rA"), 0.0f)
            .env (0, 0.2f, 170, 0.0f, 120).g (pid::env (0, "hold"), 15.0f).g ("vel", 0.5f).g ("dist_on", 1).g ("dist_type", 1).g ("dist_drive", 0.35f).fx (0.16f).done());
        v.push_back (PB ("Open Hat").g (pid::osc (0, "on"), 0.0f).g ("noise_on", 1.0f).g ("noise_level", 1.0f)
            .filt (0, "High-pass 24", 7000.0f, 0.25f).env (0, 0.5f, 260, 0.0f, 120).g ("vel", 0.4f).done());
        v.push_back (PB ("Hey Stab").osc (0, "Vowels", 0.15f, 0.7f).uni (0, 5, 0.3f, 0.9f).osc (1, "Choir", 0.4f, 0.4f).uni (1, 3, 0.25f, 0.8f)
            .filt (0, "Vowel", 1300.0f, 0.5f, 0.3f).env (1, 0.3f, 180, 0.0f, 100).mod ("Env 2", "Osc A Position", 0.5f).mod ("Env 2", "Filter 1 Cutoff", 0.35f).mod ("Env 2", "Pitch (all)", -0.04f)
            .env (0, 3, 260, 0.0f, 120).g (pid::env (0, "hold"), 60.0f).g ("dist_on", 1).g ("dist_type", 0).g ("dist_drive", 0.4f).fx (0.3f, true, 0.2f).g ("delay_sync", 8).done());
        v.push_back (PB ("Party Siren").osc (0, "Basic Shapes", 1.0f, 0.5f).uni (0, 3, 0.1f, 0.6f).lfo (0, "Triangle", 2.0f, "1/2").mod ("LFO 1", "Pitch (all)", 0.12f)
            .filt (0, "Band-pass 12", 2200.0f, 0.3f).env (0, 20, 300, 1.0f, 200).mono (30).fx (0.3f, true, 0.25f).g ("delay_sync", 7).done());
        // ---- the celestial set: fifty sounds for slow, wide, late-night tracks. No drums here. Play the basses around F3 to A3 ----
        // basses
        v.push_back (PB ("Velvet Sub").osc (0, "Basic Shapes", 0.1f, 0.3f).filt (0, "Low-pass 12", 900.0f, 0.1f).bass ("Sine + Octave", 0.7f, -1, 0.12f, 1200.0f)
            .env (0, 3, 300, 1.0f, 160).mono (45).done());
        v.push_back (PB ("Halo Wobble").osc (0, "Basic Shapes", 0.66f, 0.55f).uni (0, 5, 0.3f, 0.6f).osc (1, "Pulse Width", 0.3f, 0.3f).filt (0, "Low-pass 24", 420.0f, 0.3f, 0.2f)
            .lfo (0, "Sine", 2.0f, "1/4 T").mod ("LFO 1", "Filter 1 Cutoff", 0.5f).bass ("Sine", 0.55f).env (0, 2, 300, 0.95f, 140).mono (40)
            .g ("chorus_on", 1).g ("chorus_mix", 0.3f).done());
        v.push_back (PB ("Liquid Growl").osc (0, "Bass Growl", 0.3f, 0.6f).uni (0, 3, 0.15f, 0.5f).lfo (0, "Sine", 2.0f, "1/8", "Retrigger").mod ("LFO 1", "Osc A Position", 0.5f)
            .filt (0, "Vowel", 800.0f, 0.4f, 0.25f).mod ("LFO 1", "Filter 1 Cutoff", 0.25f).bass ("Sine", 0.5f).env (0, 1, 300, 1.0f, 90).mono (25)
            .g ("comp_on", 1).g ("comp_mb", 1).g ("comp_thresh", -22.0f).g ("comp_ratio", 4.0f).g ("comp_gain", 3.0f).done());
        v.push_back (PB ("Purr Bass").osc (0, "Resonant Sweep", 0.2f, 0.65f).lfo (0, "Triangle", 2.0f, "1/16").mod ("LFO 1", "Osc A Position", 0.3f).mod ("Macro 1", "Osc A Position", 0.4f)
            .filt (0, "Low-pass 12", 1400.0f, 0.2f, 0.15f).bass ("Triangle", 0.55f).env (0, 2, 300, 0.9f, 120).mono (35).done());
        v.push_back (PB ("Neuro Silk").osc (0, "Wavefold", 0.35f, 0.6f).uni (0, 3, 0.12f, 0.4f).lfo (0, "Sine", 2.0f, "1/8").mod ("LFO 1", "Osc A Position", 0.35f)
            .filt (0, "Band-pass 12", 900.0f, 0.3f).g (pid::filt (0, "mix"), 0.7f).mod ("LFO 1", "Filter 1 Cutoff", 0.4f).bass ("Sine", 0.6f).env (0, 1, 300, 1.0f, 100).mono (30)
            .g ("phaser_on", 1).g ("phaser_rate", 0.2f).g ("phaser_mix", 0.4f).done());
        v.push_back (PB ("Glide 808").osc (0, "Basic Shapes", 0.0f, 0.25f).env (1, 0.5f, 60, 0.0f, 40).mod ("Env 2", "Pitch (all)", 0.25f)
            .bass ("Sine", 0.8f, -1, 0.3f, 1500.0f).env (0, 0.5f, 1400, 0.3f, 300).mono (70).g ("dist_on", 1).g ("dist_type", 1).g ("dist_drive", 0.3f).done());
        v.push_back (PB ("Formant Yawn").osc (0, "Vowels", 0.1f, 0.65f).uni (0, 3, 0.12f, 0.5f).env (1, 40, 350, 0.2f, 150).mod ("Env 2", "Osc A Position", 0.7f)
            .filt (0, "Vowel", 700.0f, 0.45f, 0.2f).mod ("Env 2", "Filter 1 Cutoff", 0.35f).bass ("Sine", 0.5f).env (0, 2, 400, 0.9f, 120).mono (30)
            .g ("dist_on", 1).g ("dist_type", 0).g ("dist_drive", 0.35f).done());
        v.push_back (PB ("Stair Stepper").osc (0, "Stairs", 0.4f, 0.6f).warp (0, 0, "Quantize", 0.3f).lfo (0, "Saw Down", 2.0f, "1/8", "Retrigger").mod ("LFO 1", "Filter 1 Cutoff", 0.5f)
            .filt (0, "Ladder LP 24", 500.0f, 0.4f, 0.3f).bass ("Square", 0.4f).env (0, 1, 300, 0.9f, 90).mono (20).done());
        v.push_back (PB ("Sync Snarl").osc (0, "Hard Sync", 0.3f, 0.6f).warp (0, 0, "Sync", 0.3f).lfo (0, "Triangle", 2.0f, "1/4").mod ("LFO 1", "Osc A Warp 1", 0.4f).mod ("LFO 1", "Osc A Position", 0.3f)
            .filt (0, "Low-pass 12", 2600.0f, 0.25f, 0.3f).bass ("Sine", 0.55f).env (0, 1, 300, 1.0f, 90).mono (25).g ("dist_on", 1).g ("dist_type", 3).g ("dist_drive", 0.4f).done());
        v.push_back (PB ("Deep Pulse").osc (0, "Pulse Width", 0.2f, 0.6f).warp (0, 0, "PWM", 0.3f).lfo (0, "Sine", 0.5f).mod ("LFO 1", "Osc A Warp 1", 0.3f)
            .filt (0, "Low-pass 24", 650.0f, 0.25f, 0.15f).env (1, 1, 200, 0.2f, 100).mod ("Env 2", "Filter 1 Cutoff", 0.35f).bass ("Sine", 0.6f).env (0, 1, 300, 0.9f, 110).mono (30).done());
        // leads
        v.push_back (PB ("Starlight Lead").osc (0, "Basic Shapes", 0.66f, 0.5f).uni (0, 3, 0.16f, 0.6f).osc (1, "Glass", 0.4f, 0.3f).o (1, "oct", 1)
            .filt (0, "Low-pass 12", 5500.0f, 0.2f).env (0, 3, 300, 0.85f, 220).mono (60).fx (0.3f, true, 0.25f).g ("delay_sync", 7).done());
        v.push_back (PB ("Silk Whistle").osc (0, "Basic Shapes", 0.05f, 0.7f).g ("noise_on", 1).g ("noise_level", 0.06f).lfo (0, "Sine", 5.5f, "Free (Hz)", "Retrigger", 350.0f)
            .mod ("LFO 1", "Pitch (all)", 0.006f).filt (0, "Low-pass 12", 4500.0f, 0.1f).env (0, 25, 300, 0.9f, 250).mono (70).fx (0.38f, true, 0.2f).g ("delay_sync", 8).done());
        v.push_back (PB ("Siren Angel").osc (0, "Choir", 0.3f, 0.65f).uni (0, 3, 0.15f, 0.7f).lfo (0, "Sine", 5.0f, "Free (Hz)", "Retrigger", 400.0f).mod ("LFO 1", "Pitch (all)", 0.005f)
            .filt (0, "Low-pass 12", 5000.0f, 0.15f).env (0, 30, 400, 0.9f, 350).mono (90).g ("chorus_on", 1).g ("chorus_mix", 0.4f).fx (0.4f).done());
        v.push_back (PB ("Neon Sync").osc (0, "Hard Sync", 0.2f, 0.6f).env (1, 1, 350, 0.2f, 200).mod ("Env 2", "Osc A Position", 0.6f).warp (0, 0, "Sync", 0.15f)
            .filt (0, "Low-pass 12", 6500.0f, 0.2f, 0.2f).env (0, 2, 300, 0.85f, 160).mono (40).fx (0.2f, true, 0.22f).g ("delay_sync", 5).done());
        v.push_back (PB ("Crystal Saw").osc (0, "Basic Shapes", 0.66f, 0.45f).uni (0, 5, 0.28f, 0.9f).osc (1, "Glass", 0.6f, 0.3f).o (1, "oct", 1).uni (1, 3, 0.15f, 0.8f)
            .filt (0, "High-pass 12", 250.0f, 0.1f).env (0, 3, 300, 0.85f, 240).fx (0.3f, true, 0.2f).g ("delay_sync", 7).done());
        v.push_back (PB ("Talk Lead").osc (0, "Vowels", 0.2f, 0.7f).uni (0, 3, 0.1f, 0.5f).lfo (0, "Triangle", 2.0f, "1/8", "Retrigger").mod ("LFO 1", "Osc A Position", 0.35f)
            .filt (0, "Vowel", 1200.0f, 0.35f, 0.15f).env (0, 3, 300, 0.9f, 160).mono (50).fx (0.22f, true, 0.18f).g ("delay_sync", 5).done());
        v.push_back (PB ("Fold Flute").osc (0, "Wavefold", 0.08f, 0.65f).g ("noise_on", 1).g ("noise_level", 0.1f).g ("noise_type", 1).lfo (0, "Sine", 5.0f, "Free (Hz)", "Retrigger", 500.0f)
            .mod ("LFO 1", "Pitch (all)", 0.004f).filt (0, "Low-pass 12", 3500.0f, 0.15f).env (1, 30, 200, 0.4f, 150).mod ("Env 2", "Osc A Position", 0.12f)
            .env (0, 35, 300, 0.9f, 220).mono (40).fx (0.35f).done());
        v.push_back (PB ("Odd Lead").osc (0, "Odd to Even", 0.2f, 0.65f).uni (0, 3, 0.14f, 0.6f).env (1, 2, 400, 0.3f, 200).mod ("Env 2", "Osc A Position", 0.5f)
            .filt (0, "Low-pass 12", 6000.0f, 0.15f).env (0, 2, 300, 0.85f, 180).mono (45).g ("flanger_on", 1).g ("flanger_rate", 0.15f).g ("flanger_mix", 0.3f).fx (0.2f, true, 0.2f).g ("delay_sync", 5).done());
        v.push_back (PB ("Laser Harp").osc (0, "Digital FM", 0.4f, 0.65f).env (1, 0.5f, 90, 0.0f, 60).mod ("Env 2", "Pitch (all)", 0.08f).env (2, 0.5f, 300, 0.0f, 200).mod ("Env 3", "Osc A Position", 0.4f)
            .filt (0, "Low-pass 12", 7000.0f, 0.15f).env (0, 0.5f, 500, 0.15f, 300).fx (0.3f, true, 0.3f).g ("delay_sync", 7).done());
        v.push_back (PB ("Square Glide").osc (0, "Basic Shapes", 1.0f, 0.65f).osc (1, "Basic Shapes", 1.0f, 0.3f).o (1, "oct", -1).o (1, "fine", 8)
            .filt (0, "Ladder LP 24", 2200.0f, 0.3f, 0.2f).env (1, 2, 300, 0.4f, 150).mod ("Env 2", "Filter 1 Cutoff", 0.3f).env (0, 2, 300, 0.9f, 140)
            .gc ("vmode", voiceModeNames(), "Mono").g ("glide", 80.0f).gc ("gmode", glideModeNames(), "Always").fx (0.18f, true, 0.2f).g ("delay_sync", 8).done());
        // pads
        v.push_back (PB ("Heaven Pad").osc (0, "Choir", 0.35f, 0.5f).uni (0, 5, 0.25f, 1.0f).osc (1, "Glass", 0.3f, 0.3f).o (1, "oct", 1).uni (1, 3, 0.2f, 0.9f)
            .filt (0, "Low-pass 12", 4200.0f, 0.1f).env (0, 900, 1200, 0.9f, 2200).g ("chorus_on", 1).g ("chorus_mix", 0.45f).fx (0.55f).g ("reverb_size", 0.85f).done());
        v.push_back (PB ("Aurora").osc (0, "Harmonic Sweep", 0.3f, 0.55f).uni (0, 5, 0.22f, 0.9f).lfo (0, "Sine", 0.08f).mod ("LFO 1", "Osc A Position", 0.4f)
            .filt (0, "Low-pass 12", 3800.0f, 0.12f).env (0, 1200, 1500, 0.9f, 2500).g ("phaser_on", 1).g ("phaser_rate", 0.1f).g ("phaser_mix", 0.5f).fx (0.5f).done());
        v.push_back (PB ("Angel Breath").osc (0, "Choir", 0.6f, 0.45f).uni (0, 3, 0.2f, 0.9f).g ("noise_on", 1).g ("noise_level", 0.18f).g ("noise_type", 1)
            .filt (0, "Band-pass 12", 1800.0f, 0.2f).g (pid::filt (0, "mix"), 0.6f).lfo (0, "Smooth Random", 0.3f).mod ("LFO 1", "Filter 1 Cutoff", 0.25f)
            .env (0, 1500, 1500, 0.85f, 2800).fx (0.6f).g ("reverb_size", 0.9f).done());
        v.push_back (PB ("Velvet Strings").osc (0, "Basic Shapes", 0.66f, 0.45f).uni (0, 7, 0.3f, 1.0f).osc (1, "Basic Shapes", 0.66f, 0.3f).o (1, "oct", 1).uni (1, 5, 0.25f, 0.9f)
            .filt (0, "Low-pass 12", 3000.0f, 0.1f).env (1, 600, 1500, 0.6f, 800).mod ("Env 2", "Filter 1 Cutoff", 0.2f).env (0, 500, 1000, 0.9f, 1400)
            .g ("chorus_on", 1).g ("chorus_mix", 0.4f).fx (0.4f).done());
        v.push_back (PB ("Glass Cathedral").osc (0, "Glass", 0.4f, 0.5f).uni (0, 5, 0.2f, 1.0f).osc (1, "Glass", 0.7f, 0.25f).o (1, "oct", 1).lfo (0, "Smooth Random", 0.4f)
            .mod ("LFO 1", "Osc A Position", 0.3f).mod ("LFO 1", "Osc B Position", -0.3f).filt (0, "Low-pass 12", 6000.0f, 0.1f).env (0, 700, 1500, 0.85f, 3000)
            .fx (0.65f, true, 0.2f).g ("delay_sync", 8).g ("reverb_size", 0.95f).done());
        v.push_back (PB ("Night Drone").osc (0, "Random Phase", 0.4f, 0.5f).o (0, "oct", -1).uni (0, 3, 0.2f, 0.9f).osc (1, "Resonant Sweep", 0.2f, 0.35f).lfo (0, "Sine", 0.05f)
            .mod ("LFO 1", "Osc B Position", 0.5f).mod ("LFO 1", "Osc A Position", 0.3f).filt (0, "Low-pass 24", 1600.0f, 0.2f).env (0, 2000, 2000, 1.0f, 3500).fx (0.5f).done());
        v.push_back (PB ("Vox Cloud").osc (0, "Vowels", 0.3f, 0.5f).uni (0, 5, 0.25f, 1.0f).lfo (0, "Triangle", 0.12f).mod ("LFO 1", "Osc A Position", 0.5f)
            .osc (1, "Choir", 0.5f, 0.3f).o (1, "oct", 1).uni (1, 3, 0.2f, 0.9f).filt (0, "Low-pass 12", 4500.0f, 0.1f).env (0, 1000, 1500, 0.9f, 2400)
            .g ("chorus_on", 1).g ("chorus_mix", 0.35f).fx (0.55f).done());
        v.push_back (PB ("Organ Halo").osc (0, "Drawbar Organ", 0.4f, 0.5f).uni (0, 3, 0.1f, 0.8f).osc (1, "Drawbar Organ", 0.8f, 0.25f).o (1, "oct", 1)
            .filt (0, "Low-pass 12", 3600.0f, 0.1f).env (0, 250, 800, 0.9f, 1200).g ("chorus_on", 1).g ("chorus_rate", 0.9f).g ("chorus_depth", 0.6f).g ("chorus_mix", 0.5f).fx (0.5f).done());
        v.push_back (PB ("Tilt Swell").osc (0, "Spectral Tilt", 0.1f, 0.55f).uni (0, 5, 0.25f, 0.9f).env (1, 2500, 2000, 0.7f, 1500).mod ("Env 2", "Osc A Position", 0.7f)
            .filt (0, "Low-pass 12", 2500.0f, 0.1f).mod ("Env 2", "Filter 1 Cutoff", 0.3f).env (0, 1200, 1500, 0.9f, 2000).fx (0.45f).done());
        v.push_back (PB ("Comb Mist").osc (0, "Basic Shapes", 0.66f, 0.35f).uni (0, 5, 0.3f, 1.0f).g ("noise_on", 1).g ("noise_level", 0.25f).g ("noise_type", 1)
            .filt (0, "Comb +", 600.0f, 0.6f).g (pid::filt (0, "mix"), 0.6f).lfo (0, "Sine", 0.1f).mod ("LFO 1", "Filter 1 Cutoff", 0.15f)
            .filt (1, "High-pass 12", 120.0f, 0.1f).g ("filt_serial", 1).env (0, 1400, 1500, 0.85f, 2600).fx (0.55f).done());
        v.push_back (PB ("Silver Lining").osc (0, "Odd to Even", 0.5f, 0.45f).uni (0, 7, 0.28f, 1.0f).osc (1, "Glass", 0.2f, 0.25f).o (1, "oct", 2).lfo (0, "Sine", 0.15f)
            .mod ("LFO 1", "Osc A Position", 0.4f).filt (0, "High-pass 12", 300.0f, 0.1f).env (0, 800, 1200, 0.9f, 2400).g ("chorus_on", 1).g ("chorus_mix", 0.4f).fx (0.5f).done());
        v.push_back (PB ("Warm Blanket").osc (0, "Basic Shapes", 0.3f, 0.55f).uni (0, 5, 0.2f, 0.8f).osc (1, "Basic Shapes", 0.0f, 0.3f).o (1, "oct", -1)
            .filt (0, "Low-pass 24", 1400.0f, 0.15f).env (1, 1500, 2000, 0.6f, 1500).mod ("Env 2", "Filter 1 Cutoff", 0.25f).env (0, 900, 1500, 0.95f, 2000).fx (0.4f).done());
        v.push_back (PB ("Pulse Tide").osc (0, "Pulse Width", 0.3f, 0.5f).uni (0, 5, 0.22f, 1.0f).warp (0, 0, "PWM", 0.3f).lfo (0, "Triangle", 0.2f).mod ("LFO 1", "Osc A Warp 1", 0.4f)
            .lfo (1, "Sine", 2.0f, "1/2").mod ("LFO 2", "Filter 1 Cutoff", 0.3f).filt (0, "Low-pass 12", 2200.0f, 0.2f).env (0, 700, 1200, 0.9f, 1800).fx (0.45f).done());
        v.push_back (PB ("Breathing Pad").osc (0, "Harmonic Sweep", 0.5f, 0.5f).uni (0, 5, 0.25f, 0.9f).osc (1, "Choir", 0.2f, 0.3f).uni (1, 3, 0.2f, 0.9f)
            .lfo (0, "Sine", 2.0f, "1 bar").mod ("LFO 1", "Master Volume", -0.45f).mod ("LFO 1", "Filter 1 Cutoff", 0.3f).filt (0, "Low-pass 12", 3000.0f, 0.12f)
            .env (0, 600, 1200, 0.9f, 1800).fx (0.5f).done());
        v.push_back (PB ("Digital Dawn").osc (0, "Digital FM", 0.15f, 0.45f).uni (0, 5, 0.2f, 1.0f).lfo (0, "Smooth Random", 0.25f).mod ("LFO 1", "Osc A Position", 0.3f)
            .osc (1, "Basic Shapes", 0.0f, 0.3f).filt (0, "Low-pass 12", 3200.0f, 0.1f).env (0, 1000, 1500, 0.9f, 2600)
            .g ("phaser_on", 1).g ("phaser_rate", 0.08f).g ("phaser_mix", 0.35f).fx (0.55f, true, 0.2f).g ("delay_sync", 8).done());
        v.push_back (PB ("Starfield").osc (0, "Glass", 0.8f, 0.4f).o (0, "oct", 1).uni (0, 7, 0.35f, 1.0f).lfo (0, "Random", 2.0f, "1/16").mod ("LFO 1", "Osc A Pan", 0.8f).mod ("LFO 1", "Osc A Position", 0.2f)
            .osc (1, "Choir", 0.4f, 0.3f).uni (1, 3, 0.2f, 0.9f).filt (0, "High-pass 12", 400.0f, 0.1f).env (0, 900, 1500, 0.85f, 3000).fx (0.65f, true, 0.3f).g ("delay_sync", 7).g ("reverb_size", 0.9f).done());
        // plucks, bells, keys, a gamelan and a sitar
        v.push_back (PB ("Moon Bell").osc (0, "Digital FM", 0.5f, 0.6f).warp (0, 0, "FM (self)", 0.3f).osc (1, "Basic Shapes", 0.0f, 0.3f).o (1, "oct", 2)
            .env (1, 0.5f, 900, 0.0f, 600).mod ("Env 2", "Osc A Warp 1", 0.3f).env (0, 0.5f, 2600, 0.0f, 1800).fx (0.5f, true, 0.2f).g ("delay_sync", 8).done());
        v.push_back (PB ("Star Pluck").osc (0, "Glass", 0.45f, 0.65f).osc (1, "Basic Shapes", 0.66f, 0.2f).filt (0, "Low-pass 12", 3000.0f, 0.2f)
            .env (1, 0.5f, 200, 0.0f, 120).mod ("Env 2", "Filter 1 Cutoff", 0.5f).env (0, 0.5f, 420, 0.0f, 260).fx (0.32f, true, 0.3f).g ("delay_sync", 7).done());
        v.push_back (PB ("Silk Keys").osc (0, "Harmonic Sweep", 0.12f, 0.6f).osc (1, "Basic Shapes", 0.0f, 0.35f).o (1, "oct", 1).env (1, 0.5f, 500, 0.0f, 300).mod ("Env 2", "Osc A Position", 0.25f)
            .lfo (0, "Sine", 4.5f).mod ("LFO 1", "Osc A Pan", 0.35f).filt (0, "Low-pass 12", 3500.0f, 0.1f).env (0, 1, 1800, 0.25f, 500)
            .g ("chorus_on", 1).g ("chorus_mix", 0.35f).fx (0.3f).done());
        v.push_back (PB ("Kalimba Sky").osc (0, "Basic Shapes", 0.0f, 0.6f).osc (1, "Glass", 0.7f, 0.4f).o (1, "oct", 2).env (1, 0.5f, 120, 0.0f, 80).mod ("Env 2", "Osc B Level", 0.5f)
            .env (0, 0.5f, 700, 0.0f, 500).fx (0.4f, true, 0.25f).g ("delay_sync", 5).done());
        v.push_back (PB ("Harp Glint").osc (0, "Spectral Tilt", 0.6f, 0.6f).filt (0, "Low-pass 12", 1800.0f, 0.15f).g (pid::filt (0, "key"), 0.6f).env (1, 0.5f, 300, 0.0f, 200)
            .mod ("Env 2", "Filter 1 Cutoff", 0.55f).env (0, 0.5f, 1500, 0.0f, 900).fx (0.4f, true, 0.25f).g ("delay_sync", 2).done());
        v.push_back (PB ("Music Box").osc (0, "Basic Shapes", 0.15f, 0.6f).o (0, "oct", 1).osc (1, "Glass", 0.9f, 0.25f).o (1, "oct", 2).o (1, "fine", 12)
            .env (0, 0.5f, 900, 0.0f, 700).fx (0.45f).done());
        v.push_back (PB ("Digi Mallet").osc (0, "Digital FM", 0.7f, 0.65f).env (1, 0.5f, 140, 0.0f, 100).mod ("Env 2", "Osc A Position", -0.5f).filt (0, "Low-pass 12", 5000.0f, 0.1f)
            .env (0, 0.5f, 500, 0.0f, 350).fx (0.3f, true, 0.2f).g ("delay_sync", 5).done());
        v.push_back (PB ("Vibra Glass").osc (0, "Glass", 0.25f, 0.6f).osc (1, "Basic Shapes", 0.0f, 0.3f).lfo (0, "Sine", 5.0f).mod ("LFO 1", "Master Volume", -0.3f)
            .env (0, 0.5f, 3000, 0.0f, 1800).fx (0.45f).done());
        v.push_back (PB ("Pizz Pop").osc (0, "Basic Shapes", 0.66f, 0.6f).uni (0, 3, 0.15f, 0.6f).filt (0, "Low-pass 24", 600.0f, 0.2f).env (1, 0.5f, 90, 0.0f, 60)
            .mod ("Env 2", "Filter 1 Cutoff", 0.65f).env (0, 0.5f, 200, 0.0f, 120).fx (0.3f).done());
        v.push_back (PB ("Comb Pluck").osc (0, "Basic Shapes", 0.66f, 0.5f).g ("noise_on", 1).g ("noise_level", 0.0f).env (1, 0.3f, 25, 0.0f, 20).mod ("Env 2", "Noise Level", 0.8f)
            .filt (0, "Comb +", 440.0f, 0.75f).g (pid::filt (0, "key"), 1.0f).env (0, 0.5f, 900, 0.0f, 600).fx (0.35f, true, 0.2f).g ("delay_sync", 7).done());
        v.push_back (PB ("Gamelan").osc (0, "Digital FM", 0.85f, 0.5f).warp (0, 0, "FM (self)", 0.45f).osc (1, "Glass", 0.9f, 0.4f).o (1, "semi", 7).o (1, "fine", 35).warp (1, 0, "RM (prev osc)", 0.6f)
            .osc (2, "Basic Shapes", 0.0f, 0.3f).o (2, "oct", 1).o (2, "fine", -20).env (1, 0.5f, 250, 0.0f, 150).mod ("Env 2", "Osc A Warp 1", 0.4f)
            .env (0, 0.5f, 1700, 0.0f, 1300).fx (0.4f).g ("reverb_size", 0.8f).done());
        v.push_back (PB ("Sitar").osc (0, "Spectral Tilt", 0.8f, 1.0f).warp (0, 0, "Asym +", 0.35f).osc (1, "Hard Sync", 0.5f, 0.4f).o (1, "oct", 1).env (1, 0.5f, 110, 0.0f, 80)
            .mod ("Env 2", "Pitch (all)", -0.012f).env (2, 0.5f, 700, 0.1f, 400).mod ("Env 3", "Osc A Position", 0.2f).mod ("Env 3", "Filter 1 Resonance", 0.2f)
            .filt (0, "Comb +", 440.0f, 0.82f).g (pid::filt (0, "key"), 1.0f).g (pid::filt (0, "mix"), 0.55f).filt (1, "High-pass 12", 120.0f, 0.1f)
            .g ("filt_serial", 1).env (0, 0.5f, 2200, 0.0f, 900).g ("phaser_on", 1).g ("phaser_rate", 0.25f).g ("phaser_mix", 0.2f).g ("master", 0.8f).fx (0.3f).done());
        v.push_back (PB ("Melodica").osc (0, "Pulse Width", 0.55f, 0.5f).osc (1, "Basic Shapes", 0.66f, 0.3f).o (1, "fine", 7).osc (2, "Pulse Width", 0.7f, 0.2f).o (2, "oct", 1).o (2, "fine", -6)
            .g ("noise_on", 1).g ("noise_level", 0.05f).g ("noise_type", 1).lfo (0, "Sine", 5.2f, "Free (Hz)", "Retrigger", 600.0f).mod ("LFO 1", "Pitch (all)", 0.003f)
            .mod ("LFO 1", "Master Volume", -0.08f).filt (0, "Low-pass 12", 3200.0f, 0.15f).env (1, 40, 300, 0.5f, 150).mod ("Env 2", "Filter 1 Cutoff", 0.15f)
            .env (0, 28, 200, 0.9f, 110).fx (0.25f).done());
        // stabs, voices and effects
        v.push_back (PB ("Choir Stab").osc (0, "Choir", 0.4f, 0.6f).uni (0, 5, 0.25f, 1.0f).osc (1, "Basic Shapes", 0.66f, 0.3f).uni (1, 3, 0.2f, 0.8f).filt (0, "Low-pass 12", 5000.0f, 0.1f)
            .env (0, 2, 320, 0.0f, 260).fx (0.45f).done());
        v.push_back (PB ("Ooh Chop").osc (0, "Vowels", 0.05f, 0.65f).uni (0, 3, 0.15f, 0.7f).lfo (0, "Saw Down", 2.0f, "1/8").mod ("LFO 1", "Master Volume", -0.9f)
            .filt (0, "Low-pass 12", 3500.0f, 0.15f).env (0, 5, 300, 0.9f, 200).fx (0.35f, true, 0.2f).g ("delay_sync", 7).done());
        v.push_back (PB ("Rave Angel").osc (0, "Basic Shapes", 0.66f, 0.45f).uni (0, 7, 0.4f, 1.0f).osc (1, "Choir", 0.6f, 0.35f).o (1, "oct", 1).uni (1, 3, 0.2f, 0.9f)
            .filt (0, "Low-pass 12", 7000.0f, 0.12f).env (0, 1, 280, 0.3f, 180).g ("dist_on", 1).g ("dist_type", 1).g ("dist_drive", 0.3f).fx (0.3f).done());
        v.push_back (PB ("Reverse Swell").osc (0, "Basic Shapes", 0.66f, 0.45f).uni (0, 7, 0.35f, 1.0f).osc (1, "Glass", 0.5f, 0.3f).o (1, "oct", 1).env (1, 1800, 100, 1.0f, 200)
            .mod ("Env 2", "Filter 1 Cutoff", 0.6f).filt (0, "Low-pass 12", 500.0f, 0.2f).env (0, 1800, 100, 1.0f, 120).fx (0.4f).done());
        v.push_back (PB ("Sparkle Arp").osc (0, "Glass", 0.85f, 0.6f).o (0, "oct", 2).mod ("Random", "Osc A Pan", 0.9f).mod ("Random", "Osc A Position", 0.15f)
            .env (0, 0.5f, 160, 0.0f, 120).fx (0.5f, true, 0.4f).g ("delay_sync", 4).done());
        v.push_back (PB ("Sky Riser").osc (0, "Basic Shapes", 0.66f, 0.3f).uni (0, 7, 0.5f, 1.0f).osc (1, "Choir", 0.5f, 0.3f).g ("noise_on", 1).g ("noise_level", 0.5f)
            .filt (0, "Band-pass 12", 400.0f, 0.4f).mod ("Macro 1", "Filter 1 Cutoff", 0.85f).mod ("Macro 1", "Pitch (all)", 0.5f).env (0, 60, 500, 1.0f, 400).fx (0.4f).done());
        v.push_back (PB ("Downlifter").g (pid::osc (0, "on"), 0.0f).g ("noise_on", 1).g ("noise_level", 0.9f).filt (0, "Low-pass 24", 200.0f, 0.35f)
            .env (1, 1, 3500, 0.0f, 2000).mod ("Env 2", "Filter 1 Cutoff", 0.85f).env (0, 1, 3800, 0.0f, 2000).fx (0.5f).done());
        v.push_back (PB ("Glitch Bits").osc (0, "Stairs", 0.5f, 0.6f).lfo (0, "Random", 2.0f, "1/16").mod ("LFO 1", "Osc A Position", 0.5f).mod ("LFO 1", "Pitch (all)", 0.25f)
            .filt (0, "Band-pass 12", 2000.0f, 0.3f).g (pid::filt (0, "mix"), 0.5f).env (0, 1, 300, 0.9f, 60).g ("dist_on", 1).g ("dist_type", 5).g ("dist_drive", 0.5f).g ("dist_mix", 0.6f)
            .fx (0.2f, true, 0.25f).g ("delay_sync", 2).done());
        v.push_back (PB ("Wub Stab").osc (0, "Bass Growl", 0.2f, 0.65f).uni (0, 3, 0.15f, 0.6f).o (0, "oct", 1).env (1, 1, 180, 0.0f, 120).mod ("Env 2", "Osc A Position", 0.6f)
            .filt (0, "Low-pass 12", 4000.0f, 0.2f, 0.2f).env (0, 1, 260, 0.0f, 150).fx (0.25f, true, 0.2f).g ("delay_sync", 7).done());
        v.push_back (PB ("Shimmer Hit").osc (0, "Glass", 0.9f, 0.5f).uni (0, 7, 0.4f, 1.0f).o (0, "oct", 1).osc (1, "Random Phase", 0.5f, 0.3f).g ("noise_on", 1).g ("noise_level", 0.3f)
            .filt (0, "High-pass 12", 600.0f, 0.1f).env (0, 1, 2500, 0.0f, 2500).fx (0.7f, true, 0.3f).g ("delay_sync", 8).g ("reverb_size", 0.95f).done());

        // ---- the glitch hop set: half-time sounds for slow, detailed bass music -----------------------------------------------------
        // bass: a mono sine that flips into a gritty square (a unipolar square LFO on the table position, rounded so it doesn't click),
        // with the filter drive following the flip so only the square gets dirty, and a very soft quarter-note wobble on top
        v.push_back (PB ("Sine Grit Flip").osc (0, "Basic Shapes", 0.0f, 0.75f).filt (0, "Low-pass 24", 1900.0f, 0.2f, 0.15f)
            .lfo (0, "Square", 2.0f, "1/8", "Retrigger").g (pid::lfo (0, "bip"), 0.0f).g (pid::lfo (0, "smooth"), 12.0f)
            .mod ("LFO 1", "Osc A Position", 1.0f).mod ("LFO 1", "Filter 1 Drive", 0.85f).mod ("LFO 1", "Osc A Level", -0.2f)
            .lfo (1, "Sine", 2.0f, "1/4").mod ("LFO 2", "Filter 1 Cutoff", 0.08f).mod ("LFO 2", "Master Volume", -0.05f)
            .mod ("Macro 1", "Filter 1 Cutoff", 0.4f).env (0, 2, 300, 1.0f, 90).mono (35).g ("bend", 12)
            .g ("dist_on", 1).gc ("dist_type", distTypeNames(), "Tube").g ("dist_drive", 0.5f).g ("dist_tone", 5000.0f).g ("dist_mix", 0.55f).done());
        // bass: a sine body with a square layer that swells in and out on a dotted eighth, through a little diode grit, gently wobbling
        v.push_back (PB ("Square Shadow").osc (0, "Basic Shapes", 0.0f, 0.7f).osc (1, "Basic Shapes", 1.0f, 0.0f).o (1, "fine", 4)
            .lfo (0, "Triangle", 2.0f, "1/8 .", "Retrigger").g (pid::lfo (0, "bip"), 0.0f).mod ("LFO 1", "Osc B Level", 0.65f)
            .filt (0, "Low-pass 12", 1500.0f, 0.25f, 0.55f).lfo (1, "Sine", 2.0f, "1/2").mod ("LFO 2", "Filter 1 Cutoff", 0.07f)
            .g ("dist_on", 1).gc ("dist_type", distTypeNames(), "Diode").g ("dist_drive", 0.6f).g ("dist_tone", 4500.0f).g ("dist_mix", 0.65f)
            .mod ("Macro 1", "Osc B Level", 0.4f).env (0, 3, 300, 1.0f, 100).mono (45).g ("bend", 12).done());
        // leads
        v.push_back (PB ("Hollow Whistle").osc (0, "Harmonic Sweep", 0.12f, 0.6f).osc (1, "Basic Shapes", 0.0f, 0.3f).o (1, "oct", 1).g ("noise_on", 1).g ("noise_level", 0.05f).g ("noise_type", 1)
            .lfo (0, "Sine", 5.6f, "Free (Hz)", "Retrigger", 450.0f).mod ("LFO 1", "Pitch (all)", 0.005f).env (1, 1, 180, 0.0f, 100).mod ("Env 2", "Pitch (all)", 0.02f)
            .filt (0, "Low-pass 12", 5200.0f, 0.15f).env (0, 8, 300, 0.85f, 220).mono (70).g ("flanger_on", 1).g ("flanger_rate", 0.1f).g ("flanger_mix", 0.2f)
            .fx (0.28f, true, 0.22f).g ("delay_sync", 7).done());
        v.push_back (PB ("Ribbon Sync").osc (0, "Hard Sync", 0.15f, 0.6f).uni (0, 2, 0.08f, 0.5f).env (1, 1, 350, 0.2f, 150).mod ("Env 2", "Osc A Position", 0.45f)
            .osc (1, "Odd to Even", 0.3f, 0.25f).o (1, "oct", -1).filt (0, "Low-pass 24", 4200.0f, 0.3f, 0.15f).lfo (0, "Triangle", 2.0f, "1/4 T").mod ("LFO 1", "Filter 1 Cutoff", 0.12f)
            .env (0, 2, 300, 0.85f, 180).mono (55).g ("phaser_on", 1).g ("phaser_rate", 0.2f).g ("phaser_mix", 0.35f).fx (0.22f, true, 0.2f).g ("delay_sync", 5).done());
        // pads
        v.push_back (PB ("Fog Choir").osc (0, "Vowels", 0.3f, 0.5f).uni (0, 5, 0.2f, 1.0f).lfo (0, "Smooth Random", 0.15f).mod ("LFO 1", "Osc A Position", 0.35f)
            .osc (1, "Harmonic Sweep", 0.2f, 0.25f).o (1, "oct", 1).uni (1, 3, 0.15f, 0.9f).filt (0, "Low-pass 12", 3000.0f, 0.1f)
            .env (0, 1400, 1500, 0.9f, 2600).g ("chorus_on", 1).g ("chorus_mix", 0.5f).fx (0.55f).g ("reverb_size", 0.9f).done());
        v.push_back (PB ("Tidal Pad").osc (0, "Spectral Tilt", 0.25f, 0.5f).uni (0, 7, 0.3f, 1.0f).lfo (0, "Sine", 2.0f, "2 bars").mod ("LFO 1", "Filter 1 Cutoff", 0.25f)
            .filt (0, "Low-pass 24", 1800.0f, 0.25f).osc (1, "Glass", 0.4f, 0.2f).o (1, "oct", 1).env (0, 900, 1200, 0.9f, 2000)
            .g ("phaser_on", 1).g ("phaser_rate", 0.07f).g ("phaser_mix", 0.45f).fx (0.45f).done());
        v.push_back (PB ("Moss Strings").osc (0, "Odd to Even", 0.8f, 0.45f).uni (0, 7, 0.35f, 1.0f).osc (1, "Basic Shapes", 0.3f, 0.3f).o (1, "oct", -1).uni (1, 3, 0.2f, 0.7f)
            .filt (0, "Low-pass 12", 2400.0f, 0.12f).lfo (0, "Triangle", 0.2f).mod ("LFO 1", "Osc A Fine", 0.03f).env (0, 600, 1000, 0.9f, 1600)
            .g ("chorus_on", 1).g ("chorus_mix", 0.35f).fx (0.4f).done());
        // bell, plucks and chirps
        v.push_back (PB ("Rain Bell").osc (0, "Glass", 0.55f, 0.55f).osc (1, "Digital FM", 0.3f, 0.3f).o (1, "oct", 1).env (1, 1, 600, 0.0f, 300).mod ("Env 2", "Osc B Position", 0.5f)
            .env (0, 1, 1800, 0.0f, 1400).fx (0.4f, true, 0.3f).g ("delay_sync", 7).done());
        v.push_back (PB ("Hex Pluck").osc (0, "Stairs", 0.25f, 0.65f).env (1, 1, 160, 0.0f, 80).mod ("Env 2", "Osc A Position", 0.5f).filt (0, "Low-pass 12", 4500.0f, 0.25f)
            .env (0, 1, 380, 0.0f, 160).fx (0.25f, true, 0.3f).g ("delay_sync", 4).done());
        v.push_back (PB ("Water Drop").osc (0, "Resonant Sweep", 0.35f, 0.6f).env (1, 0.5f, 70, 0.0f, 50).mod ("Env 2", "Pitch (all)", 0.5f).env (2, 1, 200, 0.0f, 100)
            .mod ("Env 3", "Osc A Position", -0.3f).env (0, 0.5f, 260, 0.0f, 140).fx (0.35f, true, 0.35f).g ("delay_sync", 6).done());
        v.push_back (PB ("Bit Scatter").osc (0, "Digital FM", 0.5f, 0.6f).lfo (0, "Random", 2.0f, "1/32").mod ("LFO 1", "Pitch (all)", 0.5f).mod ("LFO 1", "Osc A Position", 0.4f)
            .mod ("Random", "Osc A Pan", 0.8f).filt (0, "High-pass 12", 900.0f, 0.2f).env (0, 1, 200, 0.6f, 80)
            .g ("dist_on", 1).gc ("dist_type", distTypeNames(), "Downsample").g ("dist_drive", 0.45f).g ("dist_mix", 0.5f).fx (0.2f, true, 0.3f).g ("delay_sync", 3).done());
        // effects
        v.push_back (PB ("Vapor Riser").osc (0, "Spectral Tilt", 0.5f, 0.3f).uni (0, 7, 0.45f, 1.0f).g ("noise_on", 1).g ("noise_level", 0.45f).g ("noise_type", 1)
            .filt (0, "Band-pass 12", 350.0f, 0.45f).mod ("Macro 1", "Filter 1 Cutoff", 0.85f).mod ("Macro 1", "Pitch (all)", 0.5f).lfo (0, "Sine", 2.0f, "1/16")
            .mod ("LFO 1", "Master Volume", -0.3f).mod ("Macro 1", "LFO 1 Rate", 0.6f).env (0, 80, 500, 1.0f, 500).g ("phaser_on", 1).g ("phaser_mix", 0.4f).fx (0.45f).done());
        v.push_back (PB ("Inhale Swell").osc (0, "Vowels", 0.1f, 0.4f).uni (0, 5, 0.3f, 1.0f).osc (1, "Glass", 0.6f, 0.3f).o (1, "oct", 1).env (1, 2000, 100, 1.0f, 150)
            .mod ("Env 2", "Filter 1 Cutoff", 0.7f).mod ("Env 2", "Osc A Position", 0.5f).filt (0, "Low-pass 12", 400.0f, 0.25f).env (0, 2000, 100, 1.0f, 100).fx (0.4f).done());
        v.push_back (PB ("Exhale Drop").g (pid::osc (0, "on"), 0.0f).g ("noise_on", 1).g ("noise_level", 1.0f).filt (0, "Low-pass 12", 300.0f, 0.4f)
            .env (1, 1, 3000, 0.0f, 1500).mod ("Env 2", "Filter 1 Cutoff", 0.8f).env (0, 1, 3200, 0.0f, 1800).g ("flanger_on", 1).g ("flanger_mix", 0.4f).fx (0.5f).done());
        v.push_back (PB ("Prism Hit").osc (0, "Glass", 0.7f, 0.45f).uni (0, 7, 0.35f, 1.0f).o (0, "oct", 1).osc (1, "Harmonic Sweep", 0.8f, 0.3f).g ("noise_on", 1).g ("noise_level", 0.2f)
            .filt (0, "High-pass 12", 500.0f, 0.1f).env (0, 1, 2200, 0.0f, 2400).g ("chorus_on", 1).g ("chorus_mix", 0.4f).fx (0.65f, true, 0.3f).g ("delay_sync", 7).g ("reverb_size", 0.9f).done());
        return v;
    }
}

} // namespace skweepy::wt
