#include "BassParameters.h"

using namespace juce;

namespace skweepy::bass
{

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;

    NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }
    const NormalisableRange<float> unit (0.0f, 1.0f), bipolarUnit (-1.0f, 1.0f);

    String percent (float v, int)        { return String (roundToInt (v * 100.0f)) + " %"; }
    String signedPercent (float v, int)  { const int p = roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + String (p) + " %"; }
    String millis (float v, int)         { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (v, v < 10.0f ? 1 : 0) + " ms"; }
    String hertz (float v, int)          { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (v, v < 100.0f ? 1 : 0) + " Hz"; }
    String semis (float v, int)          { return String (v, 1) + " st"; }
    String cents (float v, int)          { return String (roundToInt (v)) + " ct"; }
    String times (float v, int)          { return String (v, 2) + " x"; }
    String octaves (float v, int)        { return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " oct"; }
    String plain (float v, int)          { return String (v, 2); }
    String decibelsMaster (float v, int) { return String (20.0f * std::log10 (std::max (1.0e-4f, v)), 1) + " dB"; }

    void addF (Layout& l, const String& id, const String& name, NormalisableRange<float> r, float def, String (*fmt) (float, int))
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    }
    void addI (Layout& l, const String& id, const String& name, int lo, int hi, int def)
    {
        l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def));
    }
    void addB (Layout& l, const String& id, const String& name, bool def)
    {
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    }
    void addC (Layout& l, const String& id, const String& name, const std::vector<std::string>& choices, int def)
    {
        StringArray a;
        for (auto& c : choices) a.add (c);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, a, def));
    }
}

Layout createLayout()
{
    Layout l;
    for (int k = 0; k < numEngines; ++k)
    {
        const String n = String (engineName (k)) + " ";
        auto id = [k] (const char* w) { return bid (k, w); };
        addB (l, id ("on"), n + "On", k == analog);
        addF (l, id ("level"), n + "Level", unit, 0.8f, percent);
        addI (l, id ("oct"), n + "Octave", -2, 2, 0);
        addI (l, id ("semi"), n + "Semitones", -12, 12, 0);
        addF (l, id ("fine"), n + "Fine", NormalisableRange<float> (-100.0f, 100.0f), 0.0f, cents);
        addF (l, id ("sweep"), n + "Wave Sweep", bipolarUnit, 0.0f, signedPercent);
        addF (l, id ("sub"), n + "Sub", unit, k == analog ? 0.65f : 0.3f, percent);

        if (k == analog)
        {
            addF (l, id ("shape"), n + "Shape", unit, 0.66f, plain);
            addC (l, id ("w2"), n + "Osc 2 Wave", analogWaveNames(), 0);
            addF (l, id ("pw"), n + "Pulse Width", NormalisableRange<float> (0.05f, 0.95f), 0.5f, percent);
            addF (l, id ("mix2"), n + "Osc 2 Level", unit, 0.5f, percent);
            addI (l, id ("semi2"), n + "Osc 2 Semitones", -24, 24, 0);
            addF (l, id ("det2"), n + "Osc 2 Detune", NormalisableRange<float> (0.0f, 50.0f), 12.0f, cents);
            addC (l, id ("subwave"), n + "Sub Wave", subWaveNames(), 0);
            addC (l, id ("suboct"), n + "Sub Octave", subOctaveNames(), 0);
            addF (l, id ("noise"), n + "Noise", unit, 0.0f, percent);
        }
        else if (k == wavetable)
        {
            addC (l, id ("table"), n + "Table", wt::Library::names(), 14);
            addF (l, id ("pos"), n + "Position", unit, 0.2f, percent);
            addF (l, id ("posenv"), n + "Position Envelope", bipolarUnit, 0.3f, signedPercent);
            addF (l, id ("posatt"), n + "Position Attack", skewed (0.5f, 3000.0f, 80.0f), 2.0f, millis);
            addF (l, id ("posdec"), n + "Position Decay", skewed (5.0f, 5000.0f, 400.0f), 350.0f, millis);
            addI (l, id ("voices"), n + "Voices", 1, 4, 1);
            addF (l, id ("detune"), n + "Detune", unit, 0.2f, percent);
        }
        else
        {
            addC (l, id ("algo"), n + "Algorithm", algorithmNames(), 0);
            addC (l, id ("cratio"), n + "Carrier Ratio", carrierNames(), 1);
            addF (l, id ("r1"), n + "Op 1 Ratio", NormalisableRange<float> (0.5f, 16.0f, 0.5f), 1.0f, times);
            addF (l, id ("r2"), n + "Op 2 Ratio", NormalisableRange<float> (0.5f, 16.0f, 0.5f), 2.0f, times);
            addF (l, id ("i1"), n + "Op 1 Depth", unit, 0.4f, percent);
            addF (l, id ("i2"), n + "Op 2 Depth", unit, 0.0f, percent);
            addF (l, id ("fb"), n + "Feedback", unit, 0.0f, percent);
            addF (l, id ("ienv"), n + "Depth Envelope", unit, 0.5f, percent);
            addF (l, id ("ia"), n + "Depth Attack", skewed (0.5f, 3000.0f, 80.0f), 1.0f, millis);
            addF (l, id ("id"), n + "Depth Decay", skewed (5.0f, 5000.0f, 400.0f), 250.0f, millis);
            addF (l, id ("is"), n + "Depth Sustain", unit, 0.3f, percent);
            addF (l, id ("ir"), n + "Depth Release", skewed (5.0f, 5000.0f, 400.0f), 200.0f, millis);
        }

        // the filter: twelve types, edited on the big square
        addC (l, id ("ftype"), n + "Filter Type", filterTypeNames(), 0);
        addF (l, id ("cut"), n + "Cutoff", skewed (20.0f, 20000.0f, 800.0f), k == fm ? 2500.0f : k == analog ? 1400.0f : 700.0f, hertz);
        addF (l, id ("res"), n + "Resonance", unit, 0.25f, percent);
        addF (l, id ("drive"), n + "Filter Drive", unit, k == analog ? 0.35f : 0.15f, percent);
        addF (l, id ("fenv"), n + "Filter Envelope", bipolarUnit, 0.35f, signedPercent);
        addF (l, id ("key"), n + "Key Tracking", unit, 0.3f, percent);
        addF (l, id ("fbreath"), n + "Breath to Filter", unit, 0.4f, percent);
        addF (l, id ("fa"), n + "Filter Attack", skewed (0.5f, 5000.0f, 100.0f), 2.0f, millis);
        addF (l, id ("fd"), n + "Filter Decay", skewed (5.0f, 8000.0f, 500.0f), 320.0f, millis);
        addF (l, id ("fs"), n + "Filter Sustain", unit, 0.25f, percent);
        addF (l, id ("fr"), n + "Filter Release", skewed (5.0f, 8000.0f, 500.0f), 200.0f, millis);
        addF (l, id ("aa"), n + "Amp Attack", skewed (0.5f, 5000.0f, 100.0f), 2.0f, millis);
        addF (l, id ("ad"), n + "Amp Decay", skewed (5.0f, 8000.0f, 500.0f), 400.0f, millis);
        addF (l, id ("as"), n + "Amp Sustain", unit, 1.0f, percent);
        addF (l, id ("ar"), n + "Amp Release", skewed (5.0f, 8000.0f, 500.0f), 140.0f, millis);

        // the effects: LFO, ring modulator, distortion, flanger
        addC (l, id ("lshape"), n + "LFO Shape", lfoShapeNames(), 0);
        addF (l, id ("lrate"), n + "LFO Rate", skewed (0.02f, 30.0f, 2.0f), 2.0f, hertz);
        addC (l, id ("lsync"), n + "LFO Sync", lfoSyncNames(), 0);
        addB (l, id ("lretrig"), n + "LFO Retrigger", true);
        addF (l, id ("lpitch"), n + "LFO to Pitch", NormalisableRange<float> (0.0f, 12.0f), 0.0f, semis);
        addF (l, id ("lcut"), n + "LFO to Cutoff", unit, 0.0f, percent);
        addF (l, id ("ltimb"), n + "LFO to Wave", unit, 0.0f, percent);
        addF (l, id ("lamp"), n + "LFO to Volume", unit, 0.0f, percent);
        addB (l, id ("ron"), n + "Ring Mod On", false);
        addC (l, id ("rmode"), n + "Ring Mod Mode", ringModeNames(), 0);
        addF (l, id ("rratio"), n + "Ring Mod Ratio", NormalisableRange<float> (0.25f, 8.0f, 0.0f, 0.5f), 2.0f, times);
        addF (l, id ("rhz"), n + "Ring Mod Frequency", skewed (20.0f, 4000.0f, 300.0f), 220.0f, hertz);
        addF (l, id ("rmix"), n + "Ring Mod Mix", unit, 0.5f, percent);
        addB (l, id ("don"), n + "Distortion On", false);
        addC (l, id ("dtype"), n + "Distortion Type", distTypeNames(), 0);
        addF (l, id ("ddrive"), n + "Distortion Drive", unit, 0.35f, percent);
        addF (l, id ("dtone"), n + "Distortion Tone", skewed (300.0f, 18000.0f, 3000.0f), 7000.0f, hertz);
        addF (l, id ("dmix"), n + "Distortion Mix", unit, 1.0f, percent);
        addB (l, id ("flon"), n + "Flanger On", false);
        addF (l, id ("flrate"), n + "Flanger Rate", skewed (0.02f, 8.0f, 0.5f), 0.25f, hertz);
        addF (l, id ("fldepth"), n + "Flanger Depth", unit, 0.6f, percent);
        addF (l, id ("flfb"), n + "Flanger Feedback", unit, 0.4f, percent);
        addF (l, id ("flmix"), n + "Flanger Mix", unit, 0.4f, percent);
    }

    // the whole instrument
    addF (l, "master", "Master", NormalisableRange<float> (0.0f, 1.5f), 0.8f, decibelsMaster);
    addI (l, "octave", "Octave", -2, 2, 0);
    addF (l, "glide", "Glide", skewed (0.0f, 2000.0f, 150.0f), 60.0f, millis);
    addC (l, "gmode", "Glide Mode", glideModeNames(), 2);
    addC (l, "dyn", "Dynamics", dynamicsNames(), 0);
    addF (l, "curve", "Breath Curve", NormalisableRange<float> (0.3f, 3.0f, 0.0f, 0.6f), 1.0f, plain);
    addC (l, "breath_src", "Breath Source", breathSourceNames(), 0);
    addF (l, "bend", "Bend Range", NormalisableRange<float> (0.0f, 24.0f, 1.0f), 2.0f, semis);
    addF (l, "modvib", "Mod Wheel Vibrato", NormalisableRange<float> (0.0f, 2.0f), 0.4f, semis);
    // the wobble (new parameters go at the end)
    addC (l, "wob_rate", "Wobble Rate", wobbleRateNames(), 4);
    addF (l, "wob_filter", "Wobble Filter", unit, 0.65f, percent);
    addF (l, "wob_morph", "Wobble Morph", unit, 0.45f, percent);
    addF (l, "wob_grit", "Wobble Grit", unit, 0.3f, percent);
    (void) octaves;
    return l;
}

Binding::A Binding::get (const String& id)
{
    auto* a = apvts.getRawParameterValue (id);
    return a;                                     // nullptr for a parameter that synth doesn't have
}

Binding::Binding (AudioProcessorValueTreeState& s) : apvts (s)
{
    for (int k = 0; k < numEngines; ++k)
    {
        auto& x = e[(size_t) k];
        auto g = [&] (const char* w) { return get (bid (k, w)); };
        x.on = g ("on"); x.level = g ("level"); x.oct = g ("oct"); x.semi = g ("semi"); x.fine = g ("fine"); x.sweep = g ("sweep"); x.sub = g ("sub");
        x.ftype = g ("ftype"); x.cut = g ("cut"); x.res = g ("res"); x.drive = g ("drive"); x.fenv = g ("fenv"); x.key = g ("key"); x.fbreath = g ("fbreath");
        x.fa = g ("fa"); x.fd = g ("fd"); x.fs = g ("fs"); x.fr = g ("fr"); x.aa = g ("aa"); x.ad = g ("ad"); x.as = g ("as"); x.ar = g ("ar");
        x.lshape = g ("lshape"); x.lrate = g ("lrate"); x.lsync = g ("lsync"); x.lretrig = g ("lretrig");
        x.lpitch = g ("lpitch"); x.lcut = g ("lcut"); x.ltimb = g ("ltimb"); x.lamp = g ("lamp");
        x.ron = g ("ron"); x.rmode = g ("rmode"); x.rratio = g ("rratio"); x.rhz = g ("rhz"); x.rmix = g ("rmix");
        x.don = g ("don"); x.dtype = g ("dtype"); x.ddrive = g ("ddrive"); x.dtone = g ("dtone"); x.dmix = g ("dmix");
        x.flon = g ("flon"); x.flrate = g ("flrate"); x.fldepth = g ("fldepth"); x.flfb = g ("flfb"); x.flmix = g ("flmix");
        x.shape = g ("shape"); x.w2 = g ("w2"); x.pw = g ("pw"); x.mix2 = g ("mix2"); x.semi2 = g ("semi2"); x.det2 = g ("det2");
        x.subwave = g ("subwave"); x.suboct = g ("suboct"); x.noise = g ("noise");
        x.table = g ("table"); x.pos = g ("pos"); x.posenv = g ("posenv"); x.posatt = g ("posatt"); x.posdec = g ("posdec"); x.voices = g ("voices"); x.detune = g ("detune");
        x.algo = g ("algo"); x.cratio = g ("cratio"); x.r1 = g ("r1"); x.r2 = g ("r2"); x.i1 = g ("i1"); x.i2 = g ("i2"); x.fb = g ("fb");
        x.ienv = g ("ienv"); x.ia = g ("ia"); x.id = g ("id"); x.is = g ("is"); x.ir = g ("ir");
    }
    master = get ("master"); octave = get ("octave"); glide = get ("glide"); gmode = get ("gmode"); dyn = get ("dyn"); curve = get ("curve");
    breathSrc = get ("breath_src"); bendRng = get ("bend"); modvib = get ("modvib");
    wobRate = get ("wob_rate"); wobFilter = get ("wob_filter"); wobMorph = get ("wob_morph"); wobGrit = get ("wob_grit");
}

void Binding::read (Params& p) const
{
    auto v = [this] (A a, float fallback = 0.0f) { return a != nullptr ? val (a) : fallback; };
    auto i = [&] (A a, int fallback = 0) { return a != nullptr ? (int) std::lround (val (a)) : fallback; };
    for (int k = 0; k < numEngines; ++k)
    {
        const auto& x = e[(size_t) k];
        auto& q = p.engine[(size_t) k];
        q.on = v (x.on) > 0.5f;  q.level = v (x.level);  q.octave = (float) i (x.oct);  q.semis = (float) i (x.semi);  q.cents = v (x.fine);
        q.waveSweep = v (x.sweep);  q.sub = v (x.sub);
        q.filter = { i (x.ftype), v (x.cut, 800.0f), v (x.res), v (x.drive), v (x.fenv), v (x.key), v (x.fbreath), v (x.fa), v (x.fd), v (x.fs), v (x.fr) };
        q.amp = { v (x.aa), v (x.ad), v (x.as), v (x.ar) };
        q.lfo.shape = i (x.lshape);  q.lfo.rate = v (x.lrate, 2.0f);  q.lfo.syncBeats = lfoSyncBeats (i (x.lsync));  q.lfo.retrigger = v (x.lretrig) > 0.5f;
        q.lfo.toPitch = v (x.lpitch);  q.lfo.toCutoff = v (x.lcut);  q.lfo.toTimbre = v (x.ltimb);  q.lfo.toAmp = v (x.lamp);
        q.ring = { v (x.ron) > 0.5f, i (x.rmode) == 1, v (x.rratio, 2.0f), v (x.rhz, 220.0f), v (x.rmix) };
        q.dist = { v (x.don) > 0.5f, i (x.dtype), v (x.ddrive), v (x.dtone, 7000.0f), v (x.dmix, 1.0f) };
        q.flanger = { v (x.flon) > 0.5f, v (x.flrate, 0.25f), v (x.fldepth), v (x.flfb), v (x.flmix) };
        q.shape = v (x.shape, 0.66f);  q.wave2 = i (x.w2);  q.pulseWidth = v (x.pw, 0.5f);  q.mix2 = v (x.mix2);  q.semis2 = (float) i (x.semi2);  q.detune2 = v (x.det2);
        q.subSquare = i (x.subwave) == 1;  q.subOctave = i (x.suboct) + 1;  q.noise = v (x.noise);
        q.table = i (x.table);  q.position = v (x.pos);  q.posEnv = v (x.posenv);  q.posAtt = v (x.posatt, 2.0f);  q.posDec = v (x.posdec, 300.0f);
        q.voices = i (x.voices, 1);  q.detune = v (x.detune);
        q.algorithm = i (x.algo);  q.carrierRatio = carrierRatio (i (x.cratio, 1));  q.ratio1 = v (x.r1, 1.0f);  q.ratio2 = v (x.r2, 2.0f);
        q.index1 = v (x.i1);  q.index2 = v (x.i2);  q.feedback = v (x.fb);
        q.indexEnv = v (x.ienv);  q.idxAtt = v (x.ia, 1.0f);  q.idxDec = v (x.id, 250.0f);  q.idxSus = v (x.is);  q.idxRel = v (x.ir, 200.0f);
    }
    p.master = val (master);  p.octave = (int) std::lround (val (octave));  p.glideMs = val (glide);
    p.glideMode = (GlideMode) (int) std::lround (val (gmode));  p.dynamics = (Dynamics) (int) std::lround (val (dyn));
    p.breathCurve = val (curve);  p.modToVibrato = val (modvib);
    p.wobCyclesPerBeat = wobbleCyclesPerBeat ((int) std::lround (val (wobRate)));
    p.wobFilter = val (wobFilter);  p.wobMorph = val (wobMorph);  p.wobGrit = val (wobGrit);
}

} // namespace skweepy::bass
