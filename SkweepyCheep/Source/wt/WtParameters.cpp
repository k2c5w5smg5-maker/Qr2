#include "WtParameters.h"
#include "../LoudnessControl.h"

using namespace juce;

namespace skweepy::wt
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
    String decibels (float v, int)       { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }
    String ratio (float v, int)          { return String (v, 1) + " : 1"; }
    String decibelsMaster (float v, int) { return String (20.0f * std::log10 (std::max (1.0e-4f, v * v * 2.0f)), 1) + " dB"; }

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
    const char* osc = "ABC";
    for (int k = 0; k < numOsc; ++k)
    {
        const String n = String ("Osc ") + osc[k] + " ";
        addB (l, pid::osc (k, "on"), n + "On", k == 0);
        addC (l, pid::osc (k, "table"), n + "Table", tableChoiceNames(), k == 0 ? 0 : k == 1 ? 2 : 6);
        addF (l, pid::osc (k, "pos"), n + "Position", unit, k == 0 ? 0.66f : 0.0f, percent);
        addF (l, pid::osc (k, "level"), n + "Level", unit, 0.7f, percent);
        addF (l, pid::osc (k, "pan"), n + "Pan", bipolarUnit, 0.0f, signedPercent);
        addI (l, pid::osc (k, "oct"), n + "Octave", -3, 3, 0);
        addF (l, pid::osc (k, "semi"), n + "Semitones", NormalisableRange<float> (-12.0f, 12.0f, 1.0f), 0.0f, semis);
        addF (l, pid::osc (k, "fine"), n + "Fine", NormalisableRange<float> (-100.0f, 100.0f), 0.0f, cents);
        addC (l, pid::osc (k, "w1"), n + "Warp 1", warpNames(), 0);
        addF (l, pid::osc (k, "w1amt"), n + "Warp 1 Amount", unit, 0.0f, percent);
        addC (l, pid::osc (k, "w2"), n + "Warp 2", warpNames(), 0);
        addF (l, pid::osc (k, "w2amt"), n + "Warp 2 Amount", unit, 0.0f, percent);
        addI (l, pid::osc (k, "uni"), n + "Unison Voices", 1, maxUnison, 1);
        addF (l, pid::osc (k, "detune"), n + "Unison Detune", unit, 0.25f, percent);
        addF (l, pid::osc (k, "blend"), n + "Unison Blend", unit, 0.75f, percent);
        addF (l, pid::osc (k, "spread"), n + "Unison Spread", unit, 0.5f, percent);
        addF (l, pid::osc (k, "phase"), n + "Start Phase", unit, 0.0f, percent);
        addF (l, pid::osc (k, "rand"), n + "Phase Random", unit, 1.0f, percent);
    }
    addB (l, "noise_on", "Noise On", false);
    addC (l, "noise_type", "Noise Type", noiseNames(), 0);
    addF (l, "noise_level", "Noise Level", unit, 0.3f, percent);
    addF (l, "noise_pan", "Noise Pan", bipolarUnit, 0.0f, signedPercent);

    addB (l, "bass_on", "Bass On", false);
    addC (l, "bass_shape", "Bass Shape", bassShapeNames(), 0);
    addI (l, "bass_oct", "Bass Octave", -3, 1, -1);
    addF (l, "bass_level", "Bass Level", unit, 0.7f, percent);
    addF (l, "bass_glide", "Bass Glide", skewed (0.0f, 1000.0f, 120.0f), 0.0f, millis);
    addF (l, "bass_drive", "Bass Drive", unit, 0.0f, percent);
    addF (l, "bass_tone", "Bass Tone", skewed (60.0f, 12000.0f, 1500.0f), 3000.0f, hertz);
    addC (l, "bass_prio", "Bass Priority", bassPriorityNames(), 0);
    addF (l, "bass_minhz", "Bass Lowest Frequency", skewed (20.0f, 120.0f, 45.0f), 40.0f, hertz);
    addF (l, "bass_att", "Bass Attack", skewed (0.5f, 500.0f, 20.0f), 3.0f, millis);
    addF (l, "bass_rel", "Bass Release", skewed (5.0f, 2000.0f, 150.0f), 80.0f, millis);

    for (int f = 0; f < numFilters; ++f)
    {
        const String n = "Filter " + String (f + 1) + " ";
        addB (l, pid::filt (f, "on"), n + "On", false);
        addC (l, pid::filt (f, "type"), n + "Type", filterNames(), f == 0 ? fLadder24 : fLow12);
        addF (l, pid::filt (f, "cut"), n + "Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 2000.0f, hertz);
        addF (l, pid::filt (f, "res"), n + "Resonance", unit, 0.2f, percent);
        addF (l, pid::filt (f, "drive"), n + "Drive", unit, 0.0f, percent);
        addF (l, pid::filt (f, "mix"), n + "Mix", unit, 1.0f, percent);
        addF (l, pid::filt (f, "key"), n + "Key Tracking", unit, 0.0f, percent);
        addB (l, pid::filt (f, "rA"), n + "Osc A", true);
        addB (l, pid::filt (f, "rB"), n + "Osc B", true);
        addB (l, pid::filt (f, "rC"), n + "Osc C", true);
        addB (l, pid::filt (f, "rN"), n + "Noise", true);
    }
    addB (l, "filt_serial", "Filters in Series", false);

    for (int i = 0; i < numEnv; ++i)
    {
        const String n = "Env " + String (i + 1) + " ";
        addF (l, pid::env (i, "del"), n + "Delay", skewed (0.0f, 4000.0f, 200.0f), 0.0f, millis);
        addF (l, pid::env (i, "att"), n + "Attack", skewed (0.5f, 8000.0f, 100.0f), 1.0f, millis);
        addF (l, pid::env (i, "hold"), n + "Hold", skewed (0.0f, 4000.0f, 200.0f), 0.0f, millis);
        addF (l, pid::env (i, "dec"), n + "Decay", skewed (1.0f, 10000.0f, 300.0f), 300.0f, millis);
        addF (l, pid::env (i, "sus"), n + "Sustain", unit, i == 0 ? 0.8f : 0.0f, percent);
        addF (l, pid::env (i, "rel"), n + "Release", skewed (1.0f, 12000.0f, 300.0f), 100.0f, millis);
    }
    for (int i = 0; i < numLfo; ++i)
    {
        const String n = "LFO " + String (i + 1) + " ";
        addC (l, pid::lfo (i, "shape"), n + "Shape", lfoShapeNames(), 0);
        addF (l, pid::lfo (i, "rate"), n + "Rate", skewed (0.02f, 40.0f, 2.0f), 2.0f, hertz);
        addC (l, pid::lfo (i, "sync"), n + "Sync", lfoSyncNames(), 0);
        addC (l, pid::lfo (i, "mode"), n + "Mode", lfoModeNames(), 1);
        addF (l, pid::lfo (i, "rise"), n + "Rise", skewed (0.0f, 4000.0f, 300.0f), 0.0f, millis);
        addF (l, pid::lfo (i, "smooth"), n + "Smooth", skewed (0.0f, 500.0f, 30.0f), 0.0f, millis);
        addF (l, pid::lfo (i, "phase"), n + "Phase", unit, 0.0f, percent);
        addB (l, pid::lfo (i, "bip"), n + "Bipolar", true);
    }
    for (int i = 0; i < numMacro; ++i) addF (l, pid::macro (i), "Macro " + String (i + 1), unit, 0.0f, percent);
    for (int s = 0; s < numSlots; ++s)
    {
        const String n = "Mod " + String (s + 1) + " ";
        addC (l, pid::slot (s, "src"), n + "Source", sourceNames(), 0);
        addC (l, pid::slot (s, "dst"), n + "Destination", destNames(), 0);
        addF (l, pid::slot (s, "amt"), n + "Amount", bipolarUnit, 0.5f, signedPercent);
        addB (l, pid::slot (s, "bip"), n + "Bipolar", false);
        addC (l, pid::slot (s, "aux"), n + "Aux Source", sourceNames(), 0);
    }

    addF (l, "master", "Master Volume", unit, 0.5f, decibelsMaster);
    addF (l, "tune", "Master Tune", NormalisableRange<float> (-24.0f, 24.0f), 0.0f, semis);
    addI (l, "bend", "Bend Range", 0, 24, 2);
    addF (l, "vel", "Velocity Sensitivity", unit, 0.6f, percent);
    addF (l, "glide", "Glide Time", skewed (0.0f, 2000.0f, 150.0f), 0.0f, millis);
    addI (l, "voices", "Voices", 1, maxVoices, 16);
    addC (l, "vmode", "Voice Mode", voiceModeNames(), 0);
    addC (l, "gmode", "Glide Mode", glideModeNames(), 0);
    addC (l, "quality", "Quality", { "Normal (1x)", "High (2x)" }, 0);
    addB (l, "delay_on", "Delay On", false);
    addF (l, "delay_time", "Delay Time", skewed (20.0f, 1500.0f, 350.0f), 350.0f, millis);
    addF (l, "delay_fb", "Delay Feedback", unit, 0.35f, percent);
    addF (l, "delay_mix", "Delay Mix", unit, 0.3f, percent);
    addF (l, "reverb", "Reverb", unit, 0.0f, percent);
    addF (l, "modwheel", "Mod Wheel", unit, 0.0f, percent);

    // ---- the effects rack ----
    addB (l, "dist_on", "Distortion On", false);
    addC (l, "dist_type", "Distortion Type", distTypeNames(), 0);
    addF (l, "dist_drive", "Distortion Drive", unit, 0.3f, percent);
    addF (l, "dist_tone", "Distortion Tone", skewed (200.0f, 20000.0f, 3000.0f), 12000.0f, hertz);
    addF (l, "dist_mix", "Distortion Mix", unit, 1.0f, percent);
    addB (l, "chorus_on", "Chorus On", false);
    addF (l, "chorus_rate", "Chorus Rate", skewed (0.05f, 5.0f, 0.8f), 0.6f, hertz);
    addF (l, "chorus_depth", "Chorus Depth", unit, 0.5f, percent);
    addF (l, "chorus_delay", "Chorus Delay", NormalisableRange<float> (2.0f, 30.0f), 10.0f, millis);
    addF (l, "chorus_mix", "Chorus Mix", unit, 0.5f, percent);
    addB (l, "phaser_on", "Phaser On", false);
    addF (l, "phaser_rate", "Phaser Rate", skewed (0.02f, 8.0f, 0.5f), 0.3f, hertz);
    addF (l, "phaser_depth", "Phaser Depth", unit, 0.7f, percent);
    addF (l, "phaser_freq", "Phaser Frequency", skewed (100.0f, 5000.0f, 800.0f), 800.0f, hertz);
    addF (l, "phaser_fb", "Phaser Feedback", unit, 0.5f, percent);
    addF (l, "phaser_mix", "Phaser Mix", unit, 0.5f, percent);
    addB (l, "flanger_on", "Flanger On", false);
    addF (l, "flanger_rate", "Flanger Rate", skewed (0.02f, 8.0f, 0.5f), 0.2f, hertz);
    addF (l, "flanger_depth", "Flanger Depth", unit, 0.6f, percent);
    addF (l, "flanger_fb", "Flanger Feedback", NormalisableRange<float> (-0.95f, 0.95f), 0.5f, signedPercent);
    addF (l, "flanger_mix", "Flanger Mix", unit, 0.5f, percent);
    addB (l, "eq_on", "EQ On", false);
    addF (l, "eq_low", "EQ Low Gain", NormalisableRange<float> (-18.0f, 18.0f), 0.0f, decibels);
    addF (l, "eq_lowf", "EQ Low Frequency", skewed (40.0f, 500.0f, 120.0f), 120.0f, hertz);
    addF (l, "eq_mid", "EQ Mid Gain", NormalisableRange<float> (-18.0f, 18.0f), 0.0f, decibels);
    addF (l, "eq_midf", "EQ Mid Frequency", skewed (150.0f, 8000.0f, 1000.0f), 1000.0f, hertz);
    addF (l, "eq_midq", "EQ Mid Width", skewed (0.3f, 4.0f, 1.0f), 1.0f, [] (float v, int) { return "Q " + String (v, 2); });
    addF (l, "eq_high", "EQ High Gain", NormalisableRange<float> (-18.0f, 18.0f), 0.0f, decibels);
    addF (l, "eq_highf", "EQ High Frequency", skewed (1500.0f, 16000.0f, 6000.0f), 6000.0f, hertz);
    addB (l, "comp_on", "Compressor On", false);
    addF (l, "comp_thresh", "Compressor Threshold", NormalisableRange<float> (-48.0f, 0.0f), -18.0f, decibels);
    addF (l, "comp_ratio", "Compressor Ratio", skewed (1.0f, 20.0f, 4.0f), 4.0f, ratio);
    addF (l, "comp_attack", "Compressor Attack", skewed (0.1f, 100.0f, 10.0f), 5.0f, millis);
    addF (l, "comp_release", "Compressor Release", skewed (10.0f, 1000.0f, 150.0f), 120.0f, millis);
    addF (l, "comp_gain", "Compressor Makeup", NormalisableRange<float> (0.0f, 24.0f), 0.0f, decibels);
    addB (l, "comp_mb", "Compressor Multiband", false);
    addC (l, "delay_sync", "Delay Sync", delaySyncNames(), 0);
    addF (l, "reverb_size", "Reverb Size", unit, 0.62f, percent);
    addF (l, "reverb_damp", "Reverb Damping", unit, 0.45f, percent);
    addF (l, "reverb_width", "Reverb Width", unit, 1.0f, percent);
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in

    // ---- wind controllers (NuRAD, EWI). New parameters go here, at the end, so every older one keeps its place ----
    addC (l, "wind", "Wind Controller", windModeNames(), 0);
    addF (l, "wind_bright", "Breath Brightness", unit, 0.5f, percent);
    return l;
}

// ----------------------------------------------------------------------------------------------------------------------------
const std::atomic<float>* Binding::get (const String& id)
{
    auto* p = skweepy::map::raw (apvts, id);
    jassert (p != nullptr);
    return p;
}

Binding::Binding (AudioProcessorValueTreeState& state) : apvts (state)
{
    for (int k = 0; k < numOsc; ++k)
        osc[(size_t) k] = { get (pid::osc (k, "on")), get (pid::osc (k, "table")), get (pid::osc (k, "pos")), get (pid::osc (k, "level")), get (pid::osc (k, "pan")),
                            get (pid::osc (k, "oct")), get (pid::osc (k, "semi")), get (pid::osc (k, "fine")), get (pid::osc (k, "w1")), get (pid::osc (k, "w1amt")),
                            get (pid::osc (k, "w2")), get (pid::osc (k, "w2amt")), get (pid::osc (k, "uni")), get (pid::osc (k, "detune")), get (pid::osc (k, "blend")),
                            get (pid::osc (k, "spread")), get (pid::osc (k, "phase")), get (pid::osc (k, "rand")) };
    for (int f = 0; f < numFilters; ++f)
        filt[(size_t) f] = { get (pid::filt (f, "on")), get (pid::filt (f, "type")), get (pid::filt (f, "cut")), get (pid::filt (f, "res")), get (pid::filt (f, "drive")),
                             get (pid::filt (f, "mix")), get (pid::filt (f, "key")), get (pid::filt (f, "rA")), get (pid::filt (f, "rB")), get (pid::filt (f, "rC")), get (pid::filt (f, "rN")) };
    for (int i = 0; i < numEnv; ++i)
        env[(size_t) i] = { get (pid::env (i, "del")), get (pid::env (i, "att")), get (pid::env (i, "hold")), get (pid::env (i, "dec")), get (pid::env (i, "sus")), get (pid::env (i, "rel")) };
    for (int i = 0; i < numLfo; ++i)
        lfo[(size_t) i] = { get (pid::lfo (i, "shape")), get (pid::lfo (i, "rate")), get (pid::lfo (i, "sync")), get (pid::lfo (i, "mode")), get (pid::lfo (i, "rise")),
                            get (pid::lfo (i, "smooth")), get (pid::lfo (i, "phase")), get (pid::lfo (i, "bip")) };
    for (int s = 0; s < numSlots; ++s)
        slot[(size_t) s] = { get (pid::slot (s, "src")), get (pid::slot (s, "dst")), get (pid::slot (s, "amt")), get (pid::slot (s, "bip")), get (pid::slot (s, "aux")) };
    for (int i = 0; i < numMacro; ++i) macro[(size_t) i] = get (pid::macro (i));
    serial = get ("filt_serial");  nOn = get ("noise_on");  nType = get ("noise_type");  nLevel = get ("noise_level");  nPan = get ("noise_pan");
    bOn = get ("bass_on");  bShape = get ("bass_shape");  bOct = get ("bass_oct");  bLevel = get ("bass_level");  bGlide = get ("bass_glide");  bDrive = get ("bass_drive");
    bTone = get ("bass_tone");  bPrio = get ("bass_prio");  bMin = get ("bass_minhz");  bAtt = get ("bass_att");  bRel = get ("bass_rel");
    master = get ("master");  tune = get ("tune");  bend = get ("bend");  vel = get ("vel");  glide = get ("glide");  voices = get ("voices");  vmode = get ("vmode");
    gmode = get ("gmode");  quality = get ("quality");  dOn = get ("delay_on");  dTime = get ("delay_time");  dFb = get ("delay_fb");  dMix = get ("delay_mix");  modWheel = get ("modwheel");  reverbAmt = get ("reverb");
    rvSize = get ("reverb_size");  rvDamp = get ("reverb_damp");  rvWidth = get ("reverb_width");  dSync = get ("delay_sync");
    xDistOn = get ("dist_on");  xDistType = get ("dist_type");  xDistDrive = get ("dist_drive");  xDistTone = get ("dist_tone");  xDistMix = get ("dist_mix");
    xChOn = get ("chorus_on");  xChRate = get ("chorus_rate");  xChDepth = get ("chorus_depth");  xChDelay = get ("chorus_delay");  xChMix = get ("chorus_mix");
    xPhOn = get ("phaser_on");  xPhRate = get ("phaser_rate");  xPhDepth = get ("phaser_depth");  xPhFreq = get ("phaser_freq");  xPhFb = get ("phaser_fb");  xPhMix = get ("phaser_mix");
    xFlOn = get ("flanger_on");  xFlRate = get ("flanger_rate");  xFlDepth = get ("flanger_depth");  xFlFb = get ("flanger_fb");  xFlMix = get ("flanger_mix");
    xEqOn = get ("eq_on");  xEqLow = get ("eq_low");  xEqLowF = get ("eq_lowf");  xEqMid = get ("eq_mid");  xEqMidF = get ("eq_midf");  xEqMidQ = get ("eq_midq");
    xEqHigh = get ("eq_high");  xEqHighF = get ("eq_highf");
    xCoOn = get ("comp_on");  xCoThr = get ("comp_thresh");  xCoRatio = get ("comp_ratio");  xCoAtt = get ("comp_attack");  xCoRel = get ("comp_release");
    xCoGain = get ("comp_gain");  xCoMb = get ("comp_mb");
    wind = get ("wind");  wBright = get ("wind_bright");
}

void Binding::readFx (FxParams& f) const
{
    auto F = [this] (const std::atomic<float>* a)  { return val (a); };
    auto I = [this] (const std::atomic<float>* a)  { return (int) std::lround (val (a)); };
    auto B = [this] (const std::atomic<float>* a)  { return val (a) > 0.5f; };
    f.distOn = B (xDistOn);  f.distType = I (xDistType);  f.distDrive = F (xDistDrive);  f.distTone = F (xDistTone);  f.distMix = F (xDistMix);
    f.chorusOn = B (xChOn);  f.chorusRate = F (xChRate);  f.chorusDepth = F (xChDepth);  f.chorusDelay = F (xChDelay);  f.chorusMix = F (xChMix);
    f.phaserOn = B (xPhOn);  f.phaserRate = F (xPhRate);  f.phaserDepth = F (xPhDepth);  f.phaserFreq = F (xPhFreq);  f.phaserFb = F (xPhFb);  f.phaserMix = F (xPhMix);
    f.flangerOn = B (xFlOn);  f.flangerRate = F (xFlRate);  f.flangerDepth = F (xFlDepth);  f.flangerFb = F (xFlFb);  f.flangerMix = F (xFlMix);
    f.eqOn = B (xEqOn);  f.eqLow = F (xEqLow);  f.eqLowF = F (xEqLowF);  f.eqMid = F (xEqMid);  f.eqMidF = F (xEqMidF);  f.eqMidQ = F (xEqMidQ);  f.eqHigh = F (xEqHigh);  f.eqHighF = F (xEqHighF);
    f.compOn = B (xCoOn);  f.compThresh = F (xCoThr);  f.compRatio = F (xCoRatio);  f.compAttack = F (xCoAtt);  f.compRelease = F (xCoRel);  f.compGain = F (xCoGain);  f.compMultiband = B (xCoMb);
    f.delayOn = B (dOn);  f.delaySync = I (dSync);  f.delayTime = F (dTime);  f.delayFb = F (dFb);  f.delayMix = F (dMix);
}

void Binding::read (Params& p) const
{
    auto F = [this] (const std::atomic<float>* a)  { return val (a); };
    auto I = [this] (const std::atomic<float>* a)  { return (int) std::lround (val (a)); };
    auto B = [this] (const std::atomic<float>* a)  { return val (a) > 0.5f; };
    for (int k = 0; k < numOsc; ++k)
    {
        const auto& s = osc[(size_t) k];  auto& o = p.osc[k];
        o.on = B (s.on);  o.table = I (s.table);  o.pos = F (s.pos);  o.level = F (s.level);  o.pan = F (s.pan);  o.octave = I (s.oct);  o.semi = F (s.semi);  o.fine = F (s.fine);
        o.warp[0] = I (s.w1);  o.warpAmt[0] = F (s.w1a);  o.warp[1] = I (s.w2);  o.warpAmt[1] = F (s.w2a);
        o.unison = I (s.uni);  o.detune = F (s.detune);  o.blend = F (s.blend);  o.spread = F (s.spread);  o.phase = F (s.phase);  o.rand = F (s.rand);
    }
    p.noise.on = B (nOn);  p.noise.type = I (nType);  p.noise.level = F (nLevel);  p.noise.pan = F (nPan);
    auto& b = p.bass;
    b.on = B (bOn);  b.shape = I (bShape);  b.octave = I (bOct);  b.level = F (bLevel);  b.glide = F (bGlide);  b.drive = F (bDrive);  b.tone = F (bTone);
    b.priority = I (bPrio);  b.minHz = F (bMin);  b.attack = F (bAtt);  b.release = F (bRel);
    for (int f = 0; f < numFilters; ++f)
    {
        const auto& s = filt[(size_t) f];  auto& o = p.filt[f];
        o.on = B (s.on);  o.type = I (s.type);  o.cutoff = F (s.cut);  o.res = F (s.res);  o.drive = F (s.drive);  o.mix = F (s.mix);  o.key = F (s.key);
        o.route[0] = B (s.rA);  o.route[1] = B (s.rB);  o.route[2] = B (s.rC);  o.route[3] = B (s.rN);
    }
    p.serial = B (serial);
    for (int i = 0; i < numEnv; ++i)
    {
        const auto& s = env[(size_t) i];  auto& o = p.env[i];
        o.delay = F (s.del);  o.attack = F (s.att);  o.hold = F (s.hold);  o.decay = F (s.dec);  o.sustain = F (s.sus);  o.release = F (s.rel);
    }
    for (int i = 0; i < numLfo; ++i)
    {
        const auto& s = lfo[(size_t) i];  auto& o = p.lfo[i];
        o.shape = I (s.shape);  o.rate = F (s.rate);  o.sync = I (s.sync);  o.mode = I (s.mode);  o.rise = F (s.rise);  o.smooth = F (s.smooth);  o.phase = F (s.phase);  o.bipolar = B (s.bip);
    }
    for (int i = 0; i < numMacro; ++i) p.macro[i] = F (macro[(size_t) i]);
    for (int s = 0; s < numSlots; ++s)
    {
        const auto& a = slot[(size_t) s];  auto& o = p.slot[s];
        o.src = I (a.src);  o.dst = I (a.dst);  o.amount = F (a.amt);  o.bipolar = B (a.bip);  o.aux = I (a.aux);
    }
    p.master = F (master);  p.tune = F (tune);  p.bendRange = (float) I (bend);  p.velocity = F (vel);  p.glideMs = F (glide);
    p.voices = I (voices);  p.voiceMode = I (vmode);  p.glideMode = I (gmode);  p.oversample = I (quality) == 0 ? 1 : 2;
    p.delayOn = B (dOn);  p.delayTime = F (dTime);  p.delayFeedback = F (dFb);  p.delayMix = F (dMix);
    p.breathBright = F (wBright);
}

} // namespace skweepy::wt
