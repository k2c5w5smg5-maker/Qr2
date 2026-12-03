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
        return v;
    }
}

} // namespace skweepy::wt
