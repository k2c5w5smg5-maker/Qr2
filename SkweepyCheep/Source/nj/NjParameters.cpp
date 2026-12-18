#include "NjParameters.h"
#include "../LoudnessControl.h"

using namespace juce;

namespace skweepy::nj
{

String opPrefix (int op)                 { return String (opName (op)).toLowerCase(); }
String envPrefix (int env)               { return env < numOps ? "e" + opPrefix (env) : (env == envPitch ? String ("ep") : String ("em")); }
String matrixId (int from, int to)       { return "m_" + opPrefix (from) + opPrefix (to); }
String fxKnobId (int slot, int knob)     { return "fx" + String (slot + 1) + "_" + String::charToString ((juce_wchar) ('a' + knob)); }
String keyCurveId (int op, int point)    { return opPrefix (op) + "_kc" + String (point + 1); }

namespace
{
using D = ParamDef;

StringArray names (const char* (*fn) (int), int n)  { StringArray a;  for (int i = 0; i < n; ++i) a.add (fn (i));  return a; }

EnvSettings& envOf (Settings& s, int e)  { return e < numOps ? s.op[(size_t) e].env : (e == envPitch ? s.pitchEnv : s.modEnv); }

std::vector<ParamDef> build()
{
    std::vector<ParamDef> d;
    auto real = [&d] (String id, String name, float lo, float hi, float def, String unit, std::function<void (Settings&, float)> fn, float centre = 0, float step = 0)
    {
        D p;  p.id = id;  p.name = name;  p.kind = D::real;  p.lo = lo;  p.hi = hi;  p.def = def;  p.unit = unit;  p.apply = std::move (fn);  p.centre = centre;  p.step = step;
        d.push_back (std::move (p));
    };
    auto integer = [&d] (String id, String name, int lo, int hi, int def, String unit, std::function<void (Settings&, float)> fn)
    {
        D p;  p.id = id;  p.name = name;  p.kind = D::integer;  p.lo = (float) lo;  p.hi = (float) hi;  p.def = (float) def;  p.step = 1;  p.unit = unit;  p.apply = std::move (fn);
        d.push_back (std::move (p));
    };
    auto toggle = [&d] (String id, String name, bool def, std::function<void (Settings&, float)> fn)
    {
        D p;  p.id = id;  p.name = name;  p.kind = D::toggle;  p.hi = 1;  p.def = def ? 1.0f : 0.0f;  p.step = 1;  p.apply = std::move (fn);
        d.push_back (std::move (p));
    };
    auto choice = [&d] (String id, String name, StringArray ch, int def, std::function<void (Settings&, float)> fn)
    {
        D p;  p.id = id;  p.name = name;  p.kind = D::choice;  p.choices = ch;  p.hi = (float) (ch.size() - 1);  p.def = (float) def;  p.step = 1;  p.apply = std::move (fn);
        d.push_back (std::move (p));
    };
    auto I = [] (float v) { return (int) std::lround (v); };
    StringArray waves;  for (auto* w : waveNames()) waves.add (w);

    // ---- the operators ----
    for (int k = 0; k < numOps; ++k)
    {
        const String p = opPrefix (k), n = "Op " + String (opName (k)) + " ";
        auto O = [k] (Settings& s) -> OpSettings& { return s.op[(size_t) k]; };
        toggle (p + "_on", n + "On", k == 0, [O] (Settings& s, float v) { O (s).on = v > 0.5f; });
        if (k < numFm)
        {
            choice (p + "_wave", n + "Wave", waves, 0, [O, I] (Settings& s, float v) { O (s).wave = I (v); });
            real (p + "_ratio", n + "Ratio", 0.0f, 40.0f, 1.0f, "", [O] (Settings& s, float v) { O (s).ratio = v; }, 2.0f, 0.001f);
            toggle (p + "_fixed", n + "Fixed", false, [O] (Settings& s, float v) { O (s).fixed = v > 0.5f; });
            real (p + "_hz", n + "Fixed Hz", 1.0f, 20000.0f, 440.0f, "Hz", [O] (Settings& s, float v) { O (s).fixedHz = v; }, 440.0f);
            real (p + "_cents", n + "Fine", -100.0f, 100.0f, 0.0f, "ct", [O] (Settings& s, float v) { O (s).cents = v; });
            real (p + "_offset", n + "Offset", -50.0f, 50.0f, 0.0f, "Hz", [O] (Settings& s, float v) { O (s).offsetHz = v; });
            real (p + "_vel", n + "Velocity", 0.0f, 1.0f, 0.5f, "", [O] (Settings& s, float v) { O (s).velSens = v; });
            real (p + "_ksl", n + "Key Scale Low", -1.0f, 1.0f, 0.0f, "", [O] (Settings& s, float v) { O (s).keyScaleL = v; });
            real (p + "_ksr", n + "Key Scale High", -1.0f, 1.0f, 0.0f, "", [O] (Settings& s, float v) { O (s).keyScaleR = v; });
            integer (p + "_kbreak", n + "Key Break", 0, 127, 60, "", [O] (Settings& s, float v) { O (s).keyBreak = (int) std::lround (v); });
            real (p + "_rate", n + "Rate Scale", 0.0f, 1.0f, 0.0f, "", [O] (Settings& s, float v) { O (s).rateScale = v; });
        }
        real (p + "_out", n + "Output", 0.0f, 1.0f, k == 0 ? 1.0f : 0.0f, "", [O] (Settings& s, float v) { O (s).out = v; });
        real (p + "_pan", n + "Pan", -1.0f, 1.0f, 0.0f, "", [O] (Settings& s, float v) { O (s).pan = v; });
    }
    // ---- X and Z ----
    real ("x_drive", "X Drive", 0.0f, 1.0f, 0.3f, "", [] (Settings& s, float v) { s.x.drive = v; });
    real ("x_asym", "X Asymmetry", -1.0f, 1.0f, 0.0f, "", [] (Settings& s, float v) { s.x.asym = v; });
    real ("x_noise", "X Noise", 0.0f, 1.0f, 0.0f, "", [] (Settings& s, float v) { s.x.noise = v; });
    real ("x_ncut", "X Noise Cutoff", 20.0f, 20000.0f, 6000.0f, "Hz", [] (Settings& s, float v) { s.x.noiseCut = v; }, 1000.0f);
    real ("x_nres", "X Noise Resonance", 0.0f, 1.0f, 0.2f, "", [] (Settings& s, float v) { s.x.noiseRes = v; });
    StringArray ftypes;  for (int i = 0; i < 7; ++i) ftypes.add (filterTypeName (i));
    choice ("z_type1", "Z Filter 1", ftypes, 0, [I] (Settings& s, float v) { s.z.type1 = I (v); });
    choice ("z_type2", "Z Filter 2", ftypes, 6, [I] (Settings& s, float v) { s.z.type2 = I (v); });
    real ("z_cut1", "Z Cutoff 1", 20.0f, 20000.0f, 2000.0f, "Hz", [] (Settings& s, float v) { s.z.cut1 = v; }, 1000.0f);
    real ("z_cut2", "Z Cutoff 2", 20.0f, 20000.0f, 4000.0f, "Hz", [] (Settings& s, float v) { s.z.cut2 = v; }, 1000.0f);
    real ("z_res1", "Z Resonance 1", 0.0f, 1.0f, 0.2f, "", [] (Settings& s, float v) { s.z.res1 = v; });
    real ("z_res2", "Z Resonance 2", 0.0f, 1.0f, 0.2f, "", [] (Settings& s, float v) { s.z.res2 = v; });
    choice ("z_route", "Z Routing", { "Serial", "Parallel" }, 0, [I] (Settings& s, float v) { s.z.route = I (v); });
    real ("z_key", "Z Key Tracking", 0.0f, 1.0f, 0.5f, "", [] (Settings& s, float v) { s.z.keyTrack = v; });
    real ("z_env", "Z Envelope", -8.0f, 8.0f, 0.0f, "oct", [] (Settings& s, float v) { s.z.envAmt = v; });

    // ---- the matrix: every operator into every operator, and the diagonal is feedback ----
    for (int a = 0; a < numOps; ++a)
        for (int b = 0; b < numOps; ++b)
            real (matrixId (a, b), a == b ? String ("Feedback ") + opName (a) : String (opName (a)) + " to " + opName (b), 0.0f, 1.0f, 0.0f, "",
                  [a, b] (Settings& s, float v) { s.mat[(size_t) a][(size_t) b] = v; });

    // ---- envelopes ----
    auto envName = [] (int e)  { return (e < numOps ? "Op " + String (opName (e)) : e == envPitch ? String ("Pitch") : String ("Mod")) + " Env "; };
    auto envDefault = [] (int e) { return e == envPitch ? Settings().pitchEnv : EnvSettings(); };
    auto envPoint = [&] (int e, int i)
    {
        const String p = envPrefix (e), n = envName (e);
        const EnvSettings def = envDefault (e);
        if (i > 0)
        {
            real (p + "_t" + String (i), n + "Time " + String (i), 0.0f, 20000.0f, def.time[(size_t) i], "ms", [e, i] (Settings& s, float v) { envOf (s, e).time[(size_t) i] = v; }, 300.0f);
            real (p + "_c" + String (i), n + "Curve " + String (i), -1.0f, 1.0f, 0.0f, "", [e, i] (Settings& s, float v) { envOf (s, e).curve[(size_t) i] = v; });
        }
        real (p + "_l" + String (i), n + "Level " + String (i), e == envPitch ? -1.0f : 0.0f, 1.0f, def.level[(size_t) i], "", [e, i] (Settings& s, float v) { envOf (s, e).level[(size_t) i] = v; });
    };
    for (int e = 0; e < numEnvs; ++e)
    {
        const String p = envPrefix (e), n = envName (e);
        const EnvSettings def = envDefault (e);
        integer (p + "_points", n + "Points", 2, envPoints, def.points, "", [e] (Settings& s, float v) { envOf (s, e).points = (int) std::lround (v); });
        integer (p + "_sus", n + "Sustain Point", 0, envPoints - 1, def.sustain, "", [e] (Settings& s, float v) { envOf (s, e).sustain = (int) std::lround (v); });
        integer (p + "_loop", n + "Loop Start", -1, envPoints - 1, -1, "", [e] (Settings& s, float v) { envOf (s, e).loopStart = (int) std::lround (v); });
        for (int i = 0; i < envPointsV1; ++i) envPoint (e, i);       // points 8 to 15 come at the end of the table
    }
    real ("ep_range", "Pitch Env Range", 0.0f, 48.0f, 12.0f, "st", [] (Settings& s, float v) { s.pitchEnvRange = v; });

    // ---- LFOs ----
    StringArray lw;  for (int i = 0; i < numLfoWaves; ++i) lw.add (lfoWaveName (i));
    StringArray sn;  for (int i = 0; i < 12; ++i) sn.add (syncName (i));
    for (int l = 0; l < numLfos; ++l)
    {
        const String p = "lfo" + String (l + 1), n = "LFO " + String (l + 1) + " ";
        auto L = [l] (Settings& s) -> LfoSettings& { return s.lfo[(size_t) l]; };
        choice (p + "_wave", n + "Wave", lw, 0, [L, I] (Settings& s, float v) { L (s).wave = I (v); });
        real (p + "_rate", n + "Rate", 0.01f, 40.0f, 4.0f, "Hz", [L] (Settings& s, float v) { L (s).rate = v; }, 2.0f);
        toggle (p + "_sync", n + "Sync", false, [L] (Settings& s, float v) { L (s).sync = v > 0.5f; });
        choice (p + "_div", n + "Sync Rate", sn, 5, [L, I] (Settings& s, float v) { L (s).div = I (v); });
        real (p + "_delay", n + "Delay", 0.0f, 5000.0f, 0.0f, "ms", [L] (Settings& s, float v) { L (s).delayMs = v; }, 500.0f);
        real (p + "_fade", n + "Fade In", 0.0f, 5000.0f, 0.0f, "ms", [L] (Settings& s, float v) { L (s).fadeMs = v; }, 500.0f);
        toggle (p + "_retrig", n + "Retrigger", true, [L] (Settings& s, float v) { L (s).retrig = v > 0.5f; });
    }
    // ---- the mod matrix: twelve slots ----
    const auto srcs = names (modSrcName, numModSrcs), dsts = names (modDstName, numModDsts);
    for (int m = 0; m < numModSlots; ++m)
    {
        const String p = "mod" + String (m + 1), n = "Mod " + String (m + 1) + " ";
        choice (p + "_src", n + "Source", srcs, 0, [m, I] (Settings& s, float v) { s.mod[(size_t) m].src = I (v); });
        choice (p + "_dst", n + "Destination", dsts, 0, [m, I] (Settings& s, float v) { s.mod[(size_t) m].dst = I (v); });
        real (p + "_amt", n + "Amount", -1.0f, 1.0f, 0.0f, "", [m] (Settings& s, float v) { s.mod[(size_t) m].amt = v; });
    }
    // ---- arpeggiator ----
    toggle ("arp_on", "Arp On", false, [] (Settings& s, float v) { s.arp.on = v > 0.5f; });
    toggle ("arp_latch", "Arp Latch", false, [] (Settings& s, float v) { s.arp.latch = v > 0.5f; });
    choice ("arp_mode", "Arp Mode", names (arpModeName, numArpModes), 0, [I] (Settings& s, float v) { s.arp.mode = I (v); });
    integer ("arp_oct", "Arp Octaves", 1, 4, 1, "", [] (Settings& s, float v) { s.arp.octaves = (int) std::lround (v); });
    choice ("arp_div", "Arp Rate", sn, 10, [I] (Settings& s, float v) { s.arp.div = I (v); });
    integer ("arp_steps", "Arp Steps", 1, arpSteps, 16, "", [] (Settings& s, float v) { s.arp.steps = (int) std::lround (v); });
    real ("arp_gate", "Arp Gate", 0.05f, 1.0f, 0.6f, "", [] (Settings& s, float v) { s.arp.gate = v; });
    real ("arp_swing", "Arp Swing", 0.0f, 0.75f, 0.0f, "", [] (Settings& s, float v) { s.arp.swing = v; });
    auto arpStep = [&] (int i)
    {
        const String p = "arp_s" + String (i + 1), n = "Arp Step " + String (i + 1) + " ";
        toggle (p + "_on", n + "On", true, [i] (Settings& s, float v) { s.arp.stepOn[(size_t) i] = v > 0.5f; });
        real (p + "_vel", n + "Velocity", 0.0f, 1.0f, 1.0f, "", [i] (Settings& s, float v) { s.arp.stepVel[(size_t) i] = v; });
        integer (p + "_tr", n + "Transpose", -24, 24, 0, "st", [i] (Settings& s, float v) { s.arp.stepTrans[(size_t) i] = (int) std::lround (v); });
        toggle (p + "_tie", n + "Tie", false, [i] (Settings& s, float v) { s.arp.stepTie[(size_t) i] = v > 0.5f; });
    };
    for (int i = 0; i < arpStepsV1; ++i) arpStep (i);               // steps 17 to 32 come at the end
    // ---- the easy page ----
    real ("easy_bright", "Brightness", 0.0f, 2.0f, 1.0f, "x", [] (Settings& s, float v) { s.easy.bright = v; });
    real ("easy_fb", "Feedback Amount", 0.0f, 2.0f, 1.0f, "x", [] (Settings& s, float v) { s.easy.feedback = v; });
    real ("easy_attack", "Attack Time", 0.1f, 10.0f, 1.0f, "x", [] (Settings& s, float v) { s.easy.attack = v; }, 1.0f);
    real ("easy_decay", "Decay Time", 0.1f, 10.0f, 1.0f, "x", [] (Settings& s, float v) { s.easy.decay = v; }, 1.0f);
    real ("easy_release", "Release Time", 0.1f, 10.0f, 1.0f, "x", [] (Settings& s, float v) { s.easy.release = v; }, 1.0f);
    real ("easy_detune", "Detune", 0.0f, 5.0f, 0.0f, "Hz", [] (Settings& s, float v) { s.easy.detune = v; });
    real ("easy_noise", "Noise Amount", 0.0f, 2.0f, 1.0f, "x", [] (Settings& s, float v) { s.easy.noise = v; });
    real ("easy_filter", "Filter Offset", -4.0f, 4.0f, 0.0f, "oct", [] (Settings& s, float v) { s.easy.filter = v; });
    // ---- voice and master ----
    integer ("poly", "Polyphony", 1, maxVoices, 16, "", [] (Settings& s, float v) { s.polyphony = (int) std::lround (v); });
    choice ("vmode", "Voice Mode", { "Poly", "Mono", "Legato" }, 0, [I] (Settings& s, float v) { s.voiceMode = I (v); });
    integer ("unison", "Unison Voices", 1, 8, 1, "", [] (Settings& s, float v) { s.unison = (int) std::lround (v); });
    real ("glide", "Glide", 0.0f, 2000.0f, 0.0f, "ms", [] (Settings& s, float v) { s.glideMs = v; }, 200.0f);
    real ("uni_detune", "Unison Detune", 0.0f, 100.0f, 12.0f, "ct", [] (Settings& s, float v) { s.uniDetune = v; });
    real ("uni_spread", "Unison Spread", 0.0f, 1.0f, 0.6f, "", [] (Settings& s, float v) { s.uniSpread = v; });
    real ("drift", "Analog Drift", 0.0f, 1.0f, 0.1f, "", [] (Settings& s, float v) { s.drift = v; });
    real ("bend", "Bend Range", 0.0f, 24.0f, 2.0f, "st", [] (Settings& s, float v) { s.bendRange = v; }, 0, 1.0f);
    real ("tune", "Tune", -100.0f, 100.0f, 0.0f, "ct", [] (Settings& s, float v) { s.tuneCents = v; });
    real ("velcurve", "Velocity Curve", -1.0f, 1.0f, 0.0f, "", [] (Settings& s, float v) { s.velCurve = v; });
    integer ("transpose", "Transpose", -48, 48, 0, "st", [] (Settings& s, float v) { s.transpose = (int) std::lround (v); });
    real ("volume", "Volume", -36.0f, 6.0f, -6.0f, "dB", [] (Settings& s, float v) { s.volumeDb = v; });
    // ---- effects: eight of Lyrebird's units ----
    toggle ("fx_on", "Effects On", true, [] (Settings& s, float v) { s.fxOn = v > 0.5f; });
    StringArray types;  for (int t = 0; t < lyre::numTypes; ++t) types.add (lyre::unitInfo (t).name);
    auto fxSlot = [&] (int f)
    {
        const String p = "fx" + String (f + 1), n = "Effect " + String (f + 1) + " ";
        choice (p + "_type", n + "Type", types, 0, [f, I] (Settings& s, float v) { s.fx[(size_t) f].type = I (v); });
        d.back().morphs = false;
        toggle (p + "_on", n + "On", true, [f] (Settings& s, float v) { s.fx[(size_t) f].on = v > 0.5f; });
        real (p + "_mix", n + "Mix", 0.0f, 1.0f, 1.0f, "", [f] (Settings& s, float v) { s.fx[(size_t) f].mix = v; });
        for (int k = 0; k < lyre::numKnobs; ++k)
        {
            real (fxKnobId (f, k), n + "Knob " + String::charToString ((juce_wchar) ('A' + k)), 0.0f, 1.0f, 0.5f, "", [f, k] (Settings& s, float v) { s.fx[(size_t) f].knob[(size_t) k] = v; });
            d.back().morphs = false;
        }
    };
    for (int f = 0; f < numFxV1; ++f) fxSlot (f);                   // slots 5 to 8 come at the end
    // ---- morph ----
    toggle ("morph_on", "Morph On", false, [] (Settings&, float) {});
    d.back().morphs = false;
    real ("morph_x", "Morph X", 0.0f, 1.0f, 0.0f, "", [] (Settings&, float) {});
    d.back().morphs = false;
    real ("morph_y", "Morph Y", 0.0f, 1.0f, 0.0f, "", [] (Settings&, float) {});
    d.back().morphs = false;

    // ---- added later, at the end so that everything above keeps its place (morph corners saved by older versions still line up) ----
    for (int e = 0; e < numEnvs; ++e)
    {
        for (int i = envPointsV1; i < envPoints; ++i) envPoint (e, i);
        toggle (envPrefix (e) + "_sync", envName (e) + "Tempo Sync", false, [e] (Settings& s, float v) { envOf (s, e).sync = v > 0.5f; });
    }
    for (int k = 0; k < numOps; ++k)                                 // the key-level curves
    {
        auto O = [k] (Settings& s) -> OpSettings& { return s.op[(size_t) k]; };
        for (int i = 0; i < numKeyPoints; ++i)
            real (keyCurveId (k, i), "Op " + String (opName (k)) + " Key Curve " + MidiMessage::getMidiNoteName (keyCurveKeys[(size_t) i], true, true, 3),
                  keyCurveLo, keyCurveHi, 0.0f, "dB", [O, i] (Settings& s, float v) { O (s).keyCurve[(size_t) i] = v; });
    }
    for (int i = arpStepsV1; i < arpSteps; ++i) arpStep (i);
    for (int f = numFxV1; f < numFx; ++f) fxSlot (f);
    // ---- wind controllers (NuRAD, EWI): the newest, so last. Neither is part of the morph. ----
    choice ("wind", "Wind Controller", { "Auto", "Off", "On" }, 0, [I] (Settings& s, float v) { s.wind = I (v); });
    d.back().morphs = false;
    real ("wind_bright", "Breath Brightness", 0.0f, 1.0f, 0.5f, "", [] (Settings& s, float v) { s.windBright = v; });
    d.back().morphs = false;
    return d;
}

std::map<String, int>& indexMap()
{
    static std::map<String, int> m = []
    {
        std::map<String, int> r;
        const auto& d = paramDefs();
        for (int i = 0; i < (int) d.size(); ++i) r[d[(size_t) i].id] = i;
        return r;
    }();
    return m;
}

NormalisableRange<float> rangeOf (const ParamDef& p)
{
    NormalisableRange<float> r (p.lo, p.hi, p.step);
    if (p.centre > p.lo && p.centre < p.hi) r.setSkewForCentre (p.centre);
    return r;
}
} // namespace

const std::vector<ParamDef>& paramDefs()  { static const std::vector<ParamDef> d = build();  return d; }
int paramIndex (const String& id)         { auto& m = indexMap();  auto it = m.find (id);  return it == m.end() ? -1 : it->second; }

String valueText (const ParamDef& p, float v)
{
    switch (p.kind)
    {
        case ParamDef::toggle:  return v > 0.5f ? "On" : "Off";
        case ParamDef::choice:  return p.choices[jlimit (0, p.choices.size() - 1, roundToInt (v))];
        case ParamDef::integer:
            if (p.id.endsWith ("_loop") && roundToInt (v) < 0) return "Off";
            return String (roundToInt (v)) + (p.unit.isNotEmpty() ? " " + p.unit : String());
        case ParamDef::real: break;
    }
    if (p.unit == "Hz" && v >= 1000.0f) return String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
    if (p.unit == "ms" && v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
    if (p.unit.isEmpty() && p.lo >= -1.0f && p.hi <= 1.0f) return String (roundToInt (v * 100.0f)) + " %";
    if (p.id.endsWith ("_ratio")) return String (v, v < 10.0f ? 3 : 2);
    const int places = std::abs (v) >= 100.0f ? 0 : std::abs (v) >= 10.0f ? 1 : 2;
    return String (v, places) + (p.unit.isNotEmpty() ? " " + p.unit : String());
}

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& p : paramDefs())
    {
        const auto* def = &p;
        auto text = [def] (float v, int) { return valueText (*def, v); };
        switch (p.kind)
        {
            case ParamDef::toggle:  l.add (std::make_unique<AudioParameterBool> (ParameterID { p.id, 1 }, p.name, p.def > 0.5f));  break;
            case ParamDef::choice:  l.add (std::make_unique<AudioParameterChoice> (ParameterID { p.id, 1 }, p.name, p.choices, roundToInt (p.def)));  break;
            case ParamDef::integer:
            case ParamDef::real:
                l.add (std::make_unique<AudioParameterFloat> (ParameterID { p.id, 1 }, p.name, rangeOf (p), p.def,
                                                              AudioParameterFloatAttributes().withStringFromValueFunction (text)));
                break;
        }
    }
    skweepy::LoudnessControl::addParameters (l);
    return l;
}

Values defaultValues()
{
    Values v;
    for (const auto& p : paramDefs()) v.push_back (p.def);
    return v;
}

void toSettings (const Values& v, Settings& s)
{
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size() && i < v.size(); ++i) d[i].apply (s, v[i]);
}

Binding::Binding (AudioProcessorValueTreeState& st)
{
    for (const auto& p : paramDefs())
    {
        auto* a = skweepy::map::raw (st, p.id);
        jassert (a != nullptr);
        ptr.push_back (a);
    }
}

void Binding::read (Values& v) const
{
    v.resize (ptr.size());
    for (size_t i = 0; i < ptr.size(); ++i) v[i] = ptr[i]->load();
}

} // namespace skweepy::nj
