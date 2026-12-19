#include "StarParameters.h"
#include "../LoudnessControl.h"

#include "StarAnimator.h"
#include "StarTables.h"

using namespace juce;

namespace skweepy::star
{

namespace
{
    using Range = NormalisableRange<float>;
    Range skewed (float lo, float hi, float centre)   { Range r (lo, hi);  r.setSkewForCentre (centre);  return r; }
    const Range unit (0.0f, 1.0f), bipolarUnit (-1.0f, 1.0f);

    String percent (float v, int)        { return String (roundToInt (v * 100.0f)) + " %"; }
    String signedPercent (float v, int)  { const int p = roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + String (p) + " %"; }
    String millis (float v, int)         { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (v, v < 10.0f ? 1 : 0) + " ms"; }
    String hertz (float v, int)          { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (v, v < 100.0f ? 1 : 0) + " Hz"; }
    String rateHz (float v, int)         { return String (v, v < 10.0f ? 2 : 1) + " Hz"; }
    String semis (float v, int)          { return String (v, 1) + " st"; }
    String cents (float v, int)          { return String (roundToInt (v)) + " ct"; }
    String decibels (float v, int)       { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }
    String ratio (float v, int)          { return String (v, 2) + " x"; }
    String animSpeed (float v, int)      { const float l = anim::lapsPerSecond (v);  return l < 1.0f ? String (1.0f / l, l < 0.1f ? 0 : 1) + " s a lap" : String (l, 2) + " laps/s"; }

    StringArray list (const StrList& s)  { StringArray a;  for (auto& x : s) a.add (x);  return a; }

    struct Builder
    {
        std::vector<ParamDef> v;
        using Set = std::function<void (Params&, float)>;
        void f (const String& id, const String& name, Range r, float def, String (*text) (float, int), Set set)
        {
            v.push_back ({ id, name, ParamDef::real, r, def, {}, text, std::move (set) });
        }
        void i (const String& id, const String& name, int lo, int hi, int def, Set set)
        {
            v.push_back ({ id, name, ParamDef::whole, Range ((float) lo, (float) hi, 1.0f), (float) def, {}, nullptr, std::move (set) });
        }
        void b (const String& id, const String& name, bool def, Set set)
        {
            v.push_back ({ id, name, ParamDef::toggle, unit, def ? 1.0f : 0.0f, {}, nullptr, std::move (set) });
        }
        void c (const String& id, const String& name, const StringArray& choices, int def, Set set)
        {
            v.push_back ({ id, name, ParamDef::choice, Range (0.0f, (float) (choices.size() - 1), 1.0f), (float) def, choices, nullptr, std::move (set) });
        }
    };
    int whole (float x)   { return (int) std::lround (x); }
    bool yes (float x)    { return x > 0.5f; }

    std::vector<ParamDef> build()
    {
        Builder B;
        for (int k = 0; k < numWt; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Osc " + String (k + 1) + " ";
            B.b (pid::osc (k, "on"), n + "On", k == 0, [z] (Params& p, float x) { p.osc[z].on = yes (x); });
            B.c (pid::osc (k, "table"), n + "Wavetable", list (Tables::choiceNames()), 0, [z] (Params& p, float x) { p.osc[z].table = whole (x); });
            B.c (pid::osc (k, "mode"), n + "Mode", list (oscModeNames()), 0, [z] (Params& p, float x) { p.osc[z].mode = whole (x); });
            B.f (pid::osc (k, "pos"), n + "Position", unit, k == 0 ? 0.66f : 0.0f, percent, [z] (Params& p, float x) { p.osc[z].pos = x; });
            B.f (pid::osc (k, "a"), n + "Mode Control 1", unit, 0.0f, percent, [z] (Params& p, float x) { p.osc[z].a = x; });
            B.f (pid::osc (k, "b"), n + "Mode Control 2", unit, 0.0f, percent, [z] (Params& p, float x) { p.osc[z].b = x; });
            B.i (pid::osc (k, "oct"), n + "Octave", -4, 4, 0, [z] (Params& p, float x) { p.osc[z].octave = whole (x); });
            B.i (pid::osc (k, "semi"), n + "Semitones", -12, 12, 0, [z] (Params& p, float x) { p.osc[z].semi = whole (x); });
            B.f (pid::osc (k, "fine"), n + "Fine", Range (-100.0f, 100.0f), 0.0f, cents, [z] (Params& p, float x) { p.osc[z].fine = x; });
            B.f (pid::osc (k, "level"), n + "Level", unit, 0.8f, percent, [z] (Params& p, float x) { p.osc[z].level = x; });
            B.f (pid::osc (k, "pan"), n + "Pan", bipolarUnit, 0.0f, signedPercent, [z] (Params& p, float x) { p.osc[z].pan = x; });
            B.f (pid::osc (k, "pm1"), n + "PM 1 Depth", unit, 0.0f, percent, [z] (Params& p, float x) { p.osc[z].pm1 = x; });
            B.f (pid::osc (k, "pm2"), n + "PM 2 Depth", unit, 0.0f, percent, [z] (Params& p, float x) { p.osc[z].pm2 = x; });
            B.f (pid::osc (k, "aux"), n + "Aux Depth", unit, 0.0f, percent, [z] (Params& p, float x) { p.osc[z].aux = x; });
            B.c (pid::osc (k, "auxsrc"), n + "Aux Source", list (auxNames()), k == 0 ? 1 : 0, [z] (Params& p, float x) { p.osc[z].auxSrc = whole (x); });
            B.b (pid::osc (k, "key"), n + "Follows Keys", true, [z] (Params& p, float x) { p.osc[z].keytrack = yes (x); });
            B.f (pid::osc (k, "phase"), n + "Start Phase", unit, 0.0f, percent, [z] (Params& p, float x) { p.osc[z].phase = x; });
            B.b (pid::osc (k, "free"), n + "Free Running", false, [z] (Params& p, float x) { p.osc[z].freeRun = yes (x); });
            B.b (pid::osc (k, "uni"), n + "Unison", true, [z] (Params& p, float x) { p.osc[z].unison = yes (x); });
            B.b (pid::osc (k, "rev"), n + "Backwards", false, [z] (Params& p, float x) { p.osc[z].reverse = yes (x); });
            B.b (pid::osc (k, "inv"), n + "Upside Down", false, [z] (Params& p, float x) { p.osc[z].invert = yes (x); });
        }
        for (int k = 0; k < numPm; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "PM " + String (k + 1) + " ";
            B.f (pid::pm (k, "ratio"), n + "Ratio", Range (0.25f, 16.0f, 0.01f, 0.5f), k == 0 ? 1.0f : 2.0f, ratio, [z] (Params& p, float x) { p.pm[z].ratio = x; });
            B.f (pid::pm (k, "fine"), n + "Fine", Range (-100.0f, 100.0f), 0.0f, cents, [z] (Params& p, float x) { p.pm[z].fine = x; });
            B.f (pid::pm (k, "level"), n + "Level", unit, 1.0f, percent, [z] (Params& p, float x) { p.pm[z].level = x; });
            B.b (pid::pm (k, "fixed"), n + "Fixed Pitch", false, [z] (Params& p, float x) { p.pm[z].fixed = yes (x); });
        }
        for (int k = 0; k < numNoise; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Noise " + String (k + 1) + " ";
            B.b (pid::noise (k, "on"), n + "On", false, [z] (Params& p, float x) { p.noise[z].on = yes (x); });
            B.c (pid::noise (k, "type"), n + "Type", list (noiseNames()), k == 0 ? 0 : 5, [z] (Params& p, float x) { p.noise[z].type = whole (x); });
            B.f (pid::noise (k, "color"), n + "Colour", unit, 0.5f, percent, [z] (Params& p, float x) { p.noise[z].color = x; });
            B.f (pid::noise (k, "level"), n + "Level", unit, 0.3f, percent, [z] (Params& p, float x) { p.noise[z].level = x; });
            B.f (pid::noise (k, "key"), n + "Colour Follows Keys", bipolarUnit, 0.0f, signedPercent, [z] (Params& p, float x) { p.noise[z].key = x; });
        }
        for (int k = 0; k < numIns; ++k)
        {
            const size_t z = (size_t) k;
            const String n = String ("Insert ") + (char) ('A' + k) + " ";
            B.c (pid::ins (k, "type"), n + "Type", list (insNames()), 0, [z] (Params& p, float x) { p.ins[z].type = whole (x); });
            B.f (pid::ins (k, "p1"), n + "Control 1", unit, 0.5f, percent, [z] (Params& p, float x) { p.ins[z].p1 = x; });
            B.f (pid::ins (k, "p2"), n + "Control 2", unit, 0.5f, percent, [z] (Params& p, float x) { p.ins[z].p2 = x; });
            B.f (pid::ins (k, "mix"), n + "Mix", unit, 1.0f, percent, [z] (Params& p, float x) { p.ins[z].mix = x; });
            B.b (pid::ins (k, "key"), n + "Follows Keys", true, [z] (Params& p, float x) { p.ins[z].keytrack = yes (x); });
        }
        B.b (pid::fil ("on"), "Filter On", true, [] (Params& p, float x) { p.filter.on = yes (x); });
        B.c (pid::fil ("type"), "Filter Type", list (filNames()), ftSvf, [] (Params& p, float x) { p.filter.type = whole (x); });
        B.i (pid::fil ("mode"), "Filter Mode", 0, numFilModes - 1, 0, [] (Params& p, float x) { p.filter.mode = whole (x); });
        B.f (pid::fil ("cutoff"), "Filter Cutoff", skewed (20.0f, 20000.0f, 900.0f), 8000.0f, hertz, [] (Params& p, float x) { p.filter.cutoff = x; });
        B.f (pid::fil ("res"), "Filter Resonance", unit, 0.15f, percent, [] (Params& p, float x) { p.filter.res = x; });
        B.f (pid::fil ("third"), "Filter Third Control", unit, 0.0f, percent, [] (Params& p, float x) { p.filter.third = x; });
        B.f (pid::fil ("mix"), "Filter Mix", unit, 1.0f, percent, [] (Params& p, float x) { p.filter.mix = x; });
        B.f (pid::fil ("key"), "Filter Follows Keys", unit, 0.3f, percent, [] (Params& p, float x) { p.filter.keytrack = x; });
        B.f (pid::fil ("gain"), "Filter Gain", Range (-12.0f, 12.0f), 0.0f, decibels, [] (Params& p, float x) { p.filter.gain = x; });
        B.f (pid::fil ("fm"), "Filter FM", unit, 0.0f, percent, [] (Params& p, float x) { p.filter.fm = x; });
        B.c (pid::fil ("fmsrc"), "Filter FM Source", list (auxNames()), 1, [] (Params& p, float x) { p.filter.fmSrc = whole (x); });
        B.c ("route", "Routing", list (routeNames()), 0, [] (Params& p, float x) { p.route = whole (x); });
        B.f ("feedback", "Feedback", unit, 0.0f, percent, [] (Params& p, float x) { p.feedback = x; });
        B.c ("fbtap", "Feedback From", list (fbTapNames()), 0, [] (Params& p, float x) { p.fbTap = whole (x); });
        B.b ("fbhp", "Feedback Low Cut", false, [] (Params& p, float x) { p.fbHighPass = yes (x); });
        for (int k = 0; k < numRouteDsts; ++k)                                     // the custom layout: one bit per output that feeds this input
        {
            const size_t z = (size_t) k;
            B.i (pid::routeIn (k), "Custom Routing: Into " + String (routeDstNames()[z]), 0, (1 << numRouteSrcs) - 1, routeDefault (k), [z] (Params& p, float x) { p.routeMask[z] = whole (x); });
        }
        for (int k = 0; k < 2; ++k)
        {
            const size_t z = (size_t) k;
            B.c (pid::modAudio (k), "Mod Audio " + String (k + 1) + " Source", list (sourceNames()), 0, [z] (Params& p, float x) { p.modAudio[z] = whole (x); });
        }

        B.f (pid::amp ("attack"), "Amp Attack", skewed (0.0f, 10000.0f, 250.0f), 2.0f, millis, [] (Params& p, float x) { p.amp.attack = x; });
        B.f (pid::amp ("hold"), "Amp Hold", skewed (0.0f, 2000.0f, 150.0f), 0.0f, millis, [] (Params& p, float x) { p.amp.hold = x; });
        B.f (pid::amp ("decay"), "Amp Decay", skewed (1.0f, 15000.0f, 500.0f), 400.0f, millis, [] (Params& p, float x) { p.amp.decay = x; });
        B.f (pid::amp ("sustain"), "Amp Sustain", unit, 0.8f, percent, [] (Params& p, float x) { p.amp.sustain = x; });
        B.f (pid::amp ("release"), "Amp Release", skewed (1.0f, 15000.0f, 500.0f), 200.0f, millis, [] (Params& p, float x) { p.amp.release = x; });
        B.f (pid::amp ("curve"), "Amp Curve", unit, 0.5f, percent, [] (Params& p, float x) { p.amp.curve = x; });
        B.f (pid::amp ("vel"), "Amp Velocity", unit, 0.6f, percent, [] (Params& p, float x) { p.amp.velocity = x; });
        B.f (pid::amp ("pan"), "Amp Pan", bipolarUnit, 0.0f, signedPercent, [] (Params& p, float x) { p.amp.pan = x; });

        for (int k = 0; k < numMod; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Mod " + String (k + 1) + " ";
            B.c (pid::mod (k, "type"), n + "Type", list (modTypeNames()), k < 4 ? mtEnv : mtLfo, [z] (Params& p, float x) { p.mod[z].type = whole (x); });
            B.f (pid::mod (k, "delay"), n + "Delay", skewed (0.0f, 5000.0f, 300.0f), 0.0f, millis, [z] (Params& p, float x) { p.mod[z].delay = x; });
            B.f (pid::mod (k, "attack"), n + "Attack", skewed (0.0f, 10000.0f, 250.0f), 2.0f, millis, [z] (Params& p, float x) { p.mod[z].attack = x; });
            B.f (pid::mod (k, "hold"), n + "Hold", skewed (0.0f, 2000.0f, 150.0f), 0.0f, millis, [z] (Params& p, float x) { p.mod[z].hold = x; });
            B.f (pid::mod (k, "decay"), n + "Decay", skewed (1.0f, 15000.0f, 500.0f), 300.0f, millis, [z] (Params& p, float x) { p.mod[z].decay = x; });
            B.f (pid::mod (k, "sustain"), n + "Sustain", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].sustain = x; });
            B.f (pid::mod (k, "release"), n + "Release", skewed (1.0f, 15000.0f, 500.0f), 200.0f, millis, [z] (Params& p, float x) { p.mod[z].release = x; });
            B.f (pid::mod (k, "curve"), n + "Curve", unit, 0.5f, percent, [z] (Params& p, float x) { p.mod[z].curve = x; });
            B.f (pid::mod (k, "vel"), n + "Velocity", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].velocity = x; });
            B.b (pid::mod (k, "loop"), n + "Loop", false, [z] (Params& p, float x) { p.mod[z].loop = yes (x); });
            B.c (pid::mod (k, "shape"), n + "Shape", list (wt::lfoShapeNames()), 0, [z] (Params& p, float x) { p.mod[z].shape = whole (x); });
            B.f (pid::mod (k, "rate"), n + "Rate", skewed (0.01f, 40.0f, 2.0f), 2.0f, rateHz, [z] (Params& p, float x) { p.mod[z].rate = x; });
            B.c (pid::mod (k, "sync"), n + "Sync", list (wt::lfoSyncNames()), 0, [z] (Params& p, float x) { p.mod[z].sync = whole (x); });
            B.f (pid::mod (k, "phase"), n + "Phase", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].phase = x; });
            B.f (pid::mod (k, "fade"), n + "Fade In", skewed (0.0f, 5000.0f, 500.0f), 0.0f, millis, [z] (Params& p, float x) { p.mod[z].fadeIn = x; });
            B.b (pid::mod (k, "retrig"), n + "Retrigger", true, [z] (Params& p, float x) { p.mod[z].retrig = yes (x); });
            B.b (pid::mod (k, "bipolar"), n + "Bipolar", true, [z] (Params& p, float x) { p.mod[z].bipolar = yes (x); });
            B.b (pid::mod (k, "global"), n + "Shared By All Notes", false, [z] (Params& p, float x) { p.mod[z].global = yes (x); });
            B.f (pid::mod (k, "jitter"), n + "Jitter", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].jitter = x; });
            B.f (pid::mod (k, "smooth"), n + "Smooth", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].smooth = x; });
            B.c (pid::mod (k, "shape2"), n + "Second Shape", list (wt::lfoShapeNames()), 1, [z] (Params& p, float x) { p.mod[z].shape2 = whole (x); });
            B.f (pid::mod (k, "morph"), n + "Morph", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].morph = x; });
            B.i (pid::mod (k, "every"), n + "Switch Every", 0, 16, 0, [z] (Params& p, float x) { p.mod[z].every = whole (x); });
        }
        for (int k = 0; k < numPerf; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Performer " + String (k + 1) + " ";
            B.b (pid::perf (k, "on"), n + "On", false, [z] (Params& p, float x) { p.perf[z].on = yes (x); });
            B.c (pid::perf (k, "rate"), n + "Step Length", list (perfRateNames()), 2, [z] (Params& p, float x) { p.perf[z].rate = whole (x); });
            B.c (pid::perf (k, "trig"), n + "Starts With", list (perfTrigNames()), 0, [z] (Params& p, float x) { p.perf[z].trig = whole (x); });
            B.f (pid::perf (k, "smooth"), n + "Smooth", unit, 0.1f, percent, [z] (Params& p, float x) { p.perf[z].smooth = x; });
            B.f (pid::perf (k, "swing"), n + "Swing", unit, 0.0f, percent, [z] (Params& p, float x) { p.perf[z].swing = x; });
            B.i (pid::perf (k, "steps"), n + "Steps", 1, perfSteps, perfSteps, [z] (Params& p, float x) { p.perf[z].steps = whole (x); });
            B.i (pid::perf (k, "pattern"), n + "Pattern", 1, perfPatterns, 1, [z] (Params& p, float x) { p.perf[z].pattern = whole (x) - 1; });
            B.b (pid::perf (k, "bipolar"), n + "Bipolar", false, [z] (Params& p, float x) { p.perf[z].bipolar = yes (x); });
        }
        B.c ("remote", "Pattern Keys", list (remoteNames()), 0, [] (Params& p, float x) { p.remote = whole (x); });
        for (int k = 0; k < numTrack; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Tracker " + String (k + 1) + " ";
            B.c (pid::track (k, "src"), n + "Input", list (trackSrcNames()), k, [z] (Params& p, float x) { p.track[z].src = whole (x); });
            for (int j = 0; j < trackPoints; ++j)
            {
                const size_t q = (size_t) j;
                B.f (pid::track (k, ("p" + String (j + 1)).toRawUTF8()), n + "Point " + String (j + 1), unit, (float) j / (float) (trackPoints - 1), percent,
                     [z, q] (Params& p, float x) { p.track[z].point[q] = x; });
            }
        }
        for (int k = 0; k < numMacro; ++k)
        {
            const size_t z = (size_t) k;
            B.f (pid::macro (k), "Macro " + String (k + 1), unit, 0.0f, percent, [z] (Params& p, float x) { p.macro[z] = x; });
        }
        for (int k = 0; k < numSlots; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Matrix " + String (k + 1) + " ";
            B.c (pid::slot (k, "src"), n + "Source", list (sourceNames()), 0, [z] (Params& p, float x) { p.slot[z].src = whole (x); });
            B.c (pid::slot (k, "dst"), n + "Destination", list (destNames()), 0, [z] (Params& p, float x) { p.slot[z].dst = whole (x); });
            B.f (pid::slot (k, "amt"), n + "Amount", bipolarUnit, 0.0f, signedPercent, [z] (Params& p, float x) { p.slot[z].amount = x; });
            B.c (pid::slot (k, "via"), n + "Scaled By", list (sourceNames()), 0, [z] (Params& p, float x) { p.slot[z].via = whole (x); });
        }

        B.c ("vmode", "Voice Mode", StringArray { "Poly", "Mono", "Legato" }, 0, [] (Params& p, float x) { p.voiceMode = whole (x); });
        B.i ("voices", "Voices", 1, maxVoices, 8, [] (Params& p, float x) { p.voices = whole (x); });
        B.f ("glide", "Glide", skewed (0.0f, 2000.0f, 200.0f), 0.0f, millis, [] (Params& p, float x) { p.glide = x; });
        B.b ("glidealways", "Glide Always", false, [] (Params& p, float x) { p.glideAlways = yes (x); });
        B.i ("unison", "Unison Voices", 1, maxUnison, 1, [] (Params& p, float x) { p.unison = whole (x); });
        B.f ("unidetune", "Unison Detune", unit, 0.2f, percent, [] (Params& p, float x) { p.uniDetune = x; });
        B.f ("unispread", "Unison Spread", unit, 0.6f, percent, [] (Params& p, float x) { p.uniSpread = x; });
        B.f ("uniblend", "Unison Blend", unit, 0.7f, percent, [] (Params& p, float x) { p.uniBlend = x; });
        B.c ("harmony", "Unison Chord", list (harmonyNames()), 0, [] (Params& p, float x) { p.harmony = whole (x); });
        B.f ("unipos", "Unison Position Spread", unit, 0.0f, percent, [] (Params& p, float x) { p.uniPos = x; });
        B.f ("uniphase", "Unison Phase Spread", unit, 1.0f, percent, [] (Params& p, float x) { p.uniPhase = x; });
        B.b ("uniwide", "Unison Wide Detune", false, [] (Params& p, float x) { p.uniWide = yes (x); });
        B.i ("bendrange", "Bend Range", 0, 24, 2, [] (Params& p, float x) { p.bendRange = (float) whole (x); });
        B.f ("pitch", "Pitch", Range (-24.0f, 24.0f, 1.0f), 0.0f, semis, [] (Params& p, float x) { p.pitch = x; });
        B.c ("wind", "Wind Controller", list (windNames()), 0, [] (Params& p, float x) { p.wind = whole (x); });
        B.f ("breathlevel", "Breath To Loudness", unit, 1.0f, percent, [] (Params& p, float x) { p.breathLevel = x; });
        B.f ("breathsmooth", "Breath Smoothing", skewed (1.0f, 100.0f, 15.0f), 12.0f, millis, [] (Params& p, float x) { p.breathSmooth = x; });

        for (int k = 0; k < numFx; ++k)
        {
            const size_t z = (size_t) k;
            const String n = String ("FX ") + (char) ('X' + k) + " ";
            B.c (pid::fx (k, "type"), n + "Type", list (fxNames()), 0, [z] (Params& p, float x) { p.fx[z].type = whole (x); });
            B.f (pid::fx (k, "p1"), n + "Control 1", unit, 0.5f, percent, [z] (Params& p, float x) { p.fx[z].p1 = x; });
            B.f (pid::fx (k, "p2"), n + "Control 2", unit, 0.5f, percent, [z] (Params& p, float x) { p.fx[z].p2 = x; });
            B.f (pid::fx (k, "p3"), n + "Control 3", unit, 0.5f, percent, [z] (Params& p, float x) { p.fx[z].p3 = x; });
            B.f (pid::fx (k, "mix"), n + "Mix", unit, 0.3f, percent, [z] (Params& p, float x) { p.fx[z].mix = x; });
        }
        B.c ("fxroute", "FX Order", list (fxRouteNames()), 0, [] (Params& p, float x) { p.fxRoute = whole (x); });
        B.f ("master", "Master", Range (-24.0f, 12.0f), 0.0f, decibels, [] (Params& p, float x) { p.master = x; });
        // added later: they come after everything older. Both act only while a wind controller is playing.
        // Breath To Brightness is for sounds with no matrix row from Breath to the cutoff. A sound that has one keeps its own amount.
        B.f ("breathbright", "Breath To Brightness", unit, 0.5f, percent, [] (Params& p, float x) { p.breathBright = x; });
        B.f ("lipvib", "Lip Vibrato", Range (0.0f, 100.0f), 35.0f, cents, [] (Params& p, float x) { p.lipVibrato = x; });
        // added later again (oscillators, phase modulation, noise and pitch). Each default leaves an older sound as it was.
        for (int k = 0; k < numWt; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Osc " + String (k + 1) + " ";
            B.b (pid::osc (k, "interp"), n + "Blend Frames", true, [z] (Params& p, float x) { p.osc[z].interp = yes (x); });
            B.f (pid::osc (k, "filter"), n + "Filter", bipolarUnit, 0.0f, signedPercent, [z] (Params& p, float x) { p.osc[z].filter = x; });
            B.b (pid::osc (k, "strong"), n + "Strong", false, [z] (Params& p, float x) { p.osc[z].strong = yes (x); });
        }
        for (int k = 0; k < numPm; ++k)
        {
            const size_t z = (size_t) k;
            B.c (pid::pm (k, "shape"), "PM " + String (k + 1) + " Shape", list (pmShapeNames()), pmSine, [z] (Params& p, float x) { p.pm[z].shape = whole (x); });
        }
        B.f ("aux_level", "Aux Level", unit, 1.0f, percent, [] (Params& p, float x) { p.auxLevel = x; });
        for (int k = 0; k < numNoise; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Noise " + String (k + 1) + " ";
            B.f (pid::noise (k, "pitch"), n + "Pitch", Range (-24.0f, 24.0f), 0.0f, semis, [z] (Params& p, float x) { p.noise[z].pitch = x; });
            B.b (pid::noise (k, "track"), n + "Pitch Follows Keys", false, [z] (Params& p, float x) { p.noise[z].track = yes (x); });
        }
        B.f ("pitchfine", "Pitch Fine", Range (-100.0f, 100.0f), 0.0f, cents, [] (Params& p, float x) { p.pitchFine = x; });
        B.b ("glideon", "Glide On", true, [] (Params& p, float x) { p.glideOn = yes (x); });
        // added later again (the envelopes). Each default leaves an older sound as it was.
        B.f (pid::amp ("level"), "Amp Level", unit, 1.0f, percent, [] (Params& p, float x) { p.amp.level = x; });
        B.f (pid::amp ("delay"), "Amp Delay", skewed (0.0f, 5000.0f, 300.0f), 0.0f, millis, [] (Params& p, float x) { p.amp.delay = x; });
        B.f (pid::amp ("peak"), "Amp Peak", unit, 1.0f, percent, [] (Params& p, float x) { p.amp.peak = x; });
        B.f (pid::amp ("ashape"), "Amp Attack Shape", bipolarUnit, 0.0f, signedPercent, [] (Params& p, float x) { p.amp.ashape = x; });
        B.f (pid::amp ("hold2"), "Amp Hold After Release", skewed (0.0f, 2000.0f, 150.0f), 0.0f, millis, [] (Params& p, float x) { p.amp.hold2 = x; });
        for (int k = 0; k < numMod; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Mod " + String (k + 1) + " ";
            B.f (pid::mod (k, "peak"), n + "Peak", unit, 1.0f, percent, [z] (Params& p, float x) { p.mod[z].peak = x; });
            B.f (pid::mod (k, "ashape"), n + "Attack Shape", bipolarUnit, 0.0f, signedPercent, [z] (Params& p, float x) { p.mod[z].ashape = x; });
            B.f (pid::mod (k, "hold2"), n + "Hold After Release", skewed (0.0f, 2000.0f, 150.0f), 0.0f, millis, [z] (Params& p, float x) { p.mod[z].hold2 = x; });
            B.f (pid::mod (k, "level"), n + "Level", unit, 1.0f, percent, [z] (Params& p, float x) { p.mod[z].level = x; });
            B.c (pid::mod (k, "trig"), n + "Trigger", list (modTrigNames()), mtrGate, [z] (Params& p, float x) { p.mod[z].trig = whole (x); });
            B.b (pid::mod (k, "reset"), n + "Reset", true, [z] (Params& p, float x) { p.mod[z].reset = yes (x); });
            B.b (pid::mod (k, "noteoff"), n + "Starts At Note Off", false, [z] (Params& p, float x) { p.mod[z].noteOff = yes (x); });
        }
        // added later again (the LFOs). Each default leaves an older sound as it was.
        for (int k = 0; k < numMod; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Mod " + String (k + 1) + " ";
            B.f (pid::mod (k, "ajitter"), n + "Amp Jitter", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].ajitter = x; });
            B.f (pid::mod (k, "thresh"), n + "Threshold", unit, 0.0f, percent, [z] (Params& p, float x) { p.mod[z].thresh = x; });
            B.f (pid::mod (k, "ldelay"), n + "LFO Delay", skewed (0.0f, 5000.0f, 300.0f), 0.0f, millis, [z] (Params& p, float x) { p.mod[z].ldelay = x; });
            B.f (pid::mod (k, "fall"), n + "Fall", skewed (0.0f, 10000.0f, 500.0f), 0.0f, millis, [z] (Params& p, float x) { p.mod[z].fall = x; });
            B.b (pid::mod (k, "once"), n + "Once", false, [z] (Params& p, float x) { p.mod[z].once = yes (x); });
            B.b (pid::mod (k, "fast"), n + "Fast", false, [z] (Params& p, float x) { p.mod[z].fast = yes (x); });
        }
        // added later again (insert and effect modes, two more effect controls). Each default leaves an older sound as it was.
        for (int k = 0; k < numIns; ++k)
        {
            const size_t z = (size_t) k;
            B.i (pid::ins (k, "mode"), String ("Insert ") + (char) ('A' + k) + " Mode", 0, numInsModes - 1, 0, [z] (Params& p, float x) { p.ins[z].mode = whole (x); });
        }
        for (int k = 0; k < numFx; ++k)
        {
            const size_t z = (size_t) k;
            const String n = String ("FX ") + (char) ('X' + k) + " ";
            B.i (pid::fx (k, "mode"), n + "Mode", 0, numFxModes - 1, 0, [z] (Params& p, float x) { p.fx[z].mode = whole (x); });
            B.f (pid::fx (k, "p4"), n + "Control 4", unit, 0.5f, percent, [z] (Params& p, float x) { p.fx[z].p4 = x; });
            B.f (pid::fx (k, "p5"), n + "Control 5", unit, 0.0f, percent, [z] (Params& p, float x) { p.fx[z].p5 = x; });
        }
        // added later again (the pad and the animator, StarAnimator.h). With the animator off and no macro linked to the pad nothing changes.
        B.f ("xy_x", "Pad X", unit, 0.0f, percent, [] (Params& p, float x) { p.pad.x = x; });
        B.f ("xy_y", "Pad Y", unit, 0.0f, percent, [] (Params& p, float x) { p.pad.y = x; });
        B.b ("anim_on", "Animator On", false, [] (Params& p, float x) { p.pad.on = yes (x); });
        B.c ("anim_shape", "Animator Shape", list (anim::shapeNames()), anim::shSquare, [] (Params& p, float x) { p.pad.shape = whole (x); });
        B.f ("anim_speed", "Animator Speed", unit, 0.5f, animSpeed, [] (Params& p, float x) { p.pad.speed = anim::lapsPerSecond (x); });
        B.c ("anim_sync", "Animator Sync", list (anim::syncNames()), 0, [] (Params& p, float x) { p.pad.sync = whole (x); });
        B.c ("anim_dir", "Animator Direction", list (anim::directionNames()), anim::dirForward, [] (Params& p, float x) { p.pad.direction = whole (x); });
        B.c ("anim_mode", "Animator Mode", list (anim::modeNames()), anim::modeFollow, [] (Params& p, float x) { p.pad.mode = whole (x); });
        B.b ("anim_lock", "Animator Lock", false, [] (Params& p, float x) { p.pad.lock = yes (x); });
        // added later again (a send into each effect: how much goes into a reverb or a delay; Mix is then the return). 100 % leaves
        // every older sound as it was; the other types do not use it.
        for (int k = 0; k < numFx; ++k)
        {
            const size_t z = (size_t) k;
            B.f (pid::fx (k, "send"), String ("FX ") + (char) ('X' + k) + " Send", unit, 1.0f, percent, [z] (Params& p, float x) { p.fx[z].send = x; });
        }
        // added later again (each noise's volume, and a Recorded air's part under the lowest notes). 0 dB leaves every older
        // sound as it was.
        for (int k = 0; k < numNoise; ++k)
        {
            const size_t z = (size_t) k;
            const String n = "Noise " + String (k + 1) + " ";
            B.f (pid::noise (k, "vol"), n + "Volume", Range (-48.0f, 12.0f, 0.1f), 0.0f, decibels, [z] (Params& p, float x) { p.noise[z].vol = x; });
            B.f (pid::noise (k, "low"), n + "Low Air", Range (-24.0f, 12.0f, 0.1f), 0.0f, decibels, [z] (Params& p, float x) { p.noise[z].low = x; });
        }
        return std::move (B.v);
    }
}

const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> d = build();
    return d;
}

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& d : paramDefs())
    {
        const ParameterID id { d.id, 1 };
        switch (d.kind)
        {
            case ParamDef::whole:   l.add (std::make_unique<AudioParameterInt> (id, d.name, (int) d.range.start, (int) d.range.end, (int) d.def)); break;
            case ParamDef::toggle:  l.add (std::make_unique<AudioParameterBool> (id, d.name, d.def > 0.5f)); break;
            case ParamDef::choice:  l.add (std::make_unique<AudioParameterChoice> (id, d.name, d.choices, (int) d.def)); break;
            case ParamDef::real:
            default:                l.add (std::make_unique<AudioParameterFloat> (id, d.name, d.range, d.def, AudioParameterFloatAttributes().withStringFromValueFunction (d.text))); break;
        }
    }
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    return l;
}

Binding::Binding (AudioProcessorValueTreeState& state)
{
    for (const auto& d : paramDefs())
    {
        auto* a = skweepy::map::raw (state, d.id);
        jassert (a != nullptr);
        values.push_back (a);
    }
}

void Binding::read (Params& p) const
{
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size(); ++i) defs[i].set (p, values[i]->load (std::memory_order_relaxed));
}

// ---- the patterns every performer starts with -----------------------------------------------------------------------------------------
// 1 pump (a kick's duck, four to the bar)  2 off-beat  3 sixteenths  4 rise  5 fall  6 three-three-two  7 a fixed scatter  8 triangle
// 9 half-bar pump  10 dotted  11 swing gate  12 held
float defaultPerfValue (int pattern, int step)
{
    static const float scatter[perfSteps] = { 1.0f, 0.2f, 0.6f, 0.0f, 0.8f, 0.35f, 0.1f, 0.9f, 0.5f, 0.0f, 0.7f, 0.25f, 1.0f, 0.45f, 0.15f, 0.65f };
    const int q = step & 3;
    switch (pattern)
    {
        case 0:  return q == 0 ? 0.0f : q == 1 ? 0.55f : q == 2 ? 0.9f : 1.0f;
        case 1:  return q >= 2 ? 1.0f : 0.0f;
        case 2:  return (step & 1) == 0 ? 1.0f : 0.0f;
        case 3:  return (float) step / (float) (perfSteps - 1);
        case 4:  return 1.0f - (float) step / (float) (perfSteps - 1);
        case 5:  return (step == 0 || step == 3 || step == 6 || step == 8 || step == 11 || step == 14) ? 1.0f : 0.15f;
        case 6:  return scatter[step];
        case 7:  return step < 8 ? (float) step / 8.0f : (float) (16 - step) / 8.0f;
        case 8:  return (step & 7) == 0 ? 0.0f : std::min (1.0f, (float) (step & 7) / 4.0f);
        case 9:  return (step % 3) == 0 ? 1.0f : 0.0f;
        case 10: return (q == 0 || q == 3) ? 1.0f : 0.0f;
        default: return 1.0f;
    }
}
float defaultPerfSlope (int pattern, int)
{
    return pattern == 0 || pattern == 3 || pattern == 4 || pattern == 7 || pattern == 8 ? 1.0f : 0.0f;
}

} // namespace skweepy::star
