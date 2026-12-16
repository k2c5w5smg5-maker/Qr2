// Lyrebird: the catalogue. Every effect and every defect a slot can hold, its six knobs (name, range, default, how it is shown)
// and one line on what it does. The engine (LyreSlot.h) and the editor both read this table; the enum below is in its order.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace skweepy::lyre
{

enum class Kind : unsigned char { none, lin, expo, pct, db, choice };

struct KnobSpec
{
    const char* name = "";  Kind kind = Kind::none;  float lo = 0.0f, hi = 1.0f, def = 0.0f;  const char* unit = "";  const char* choices = "";
};

struct UnitInfo
{
    const char* id;  const char* name;  const char* group;  bool defect;  const char* what;  KnobSpec k[6];
};

constexpr int numKnobs = 6;

#define KL(n, lo, hi, d, u) KnobSpec { n, Kind::lin, lo, hi, d, u, "" }
#define KE(n, lo, hi, d, u) KnobSpec { n, Kind::expo, lo, hi, d, u, "" }
#define KP(n, d)            KnobSpec { n, Kind::pct, 0.0f, 1.0f, d, "%", "" }
#define KB(n, d)            KnobSpec { n, Kind::pct, -1.0f, 1.0f, d, "%", "" }
#define KW(n, hi, d)        KnobSpec { n, Kind::pct, 0.0f, hi, d, "%", "" }
#define KD(n, lo, hi, d)    KnobSpec { n, Kind::db, lo, hi, d, "dB", "" }
#define KC(n, c, d)         KnobSpec { n, Kind::choice, 0.0f, 1.0f, d, "", c }
#define K0                  KnobSpec {}

#define LFOSYNC   "Free|4 bars|2 bars|1 bar|1/2|1/4|1/8|1/16|1/32|1/4T|1/8T|1/16T|1/8D"
#define DLYSYNC   "Free|1/64|1/32|1/16T|1/16|1/8T|1/16D|1/8|1/4T|1/8D|1/4|1/2|1 bar"

enum Type : int
{
    tEmpty = 0,
    // filter & EQ
    tEq, tLowPass, tHighPass, tBandPass, tNotch, tComb, tFormant, tAutoWah, tWah, tTilt, tExciter, tBassEnhancer,
    // dynamics
    tCompressor, tLimiter, tGate, tExpander, tTransient, tDeEsser, tMultiband, tPump,
    // drive
    tSaturation, tOverdrive, tDistortion, tFuzz, tWavefolder, tBitcrusher, tDownsampler, tRingMod, tRectifier, tTape,
    // modulation
    tChorus, tEnsemble, tFlanger, tPhaser, tTremolo, tVibrato, tAutoPan, tRotary, tFreqShifter,
    // delay
    tStereoDelay, tPingPong, tTapeDelay, tMultiTap, tReverseDelay, tSlapback, tDubDelay,
    // reverb
    tRoom, tHall, tPlate, tSpring, tShimmer, tGatedVerb, tReverseVerb,
    // pitch
    tPitchShift, tOctaver, tHarmonizer, tDoubler,
    // stereo & utility, texture
    tWidener, tMidSide, tHaas, tUtility, tGranular,
    // ---- defects ----
    // tape & vinyl
    dChewedTape, dWarpedVinyl, dScratchedRecord, dWornVhs, dAnsweringMachine, dBrownout,
    // digital
    dSkippingCd, dDataCorruption, dBufferUnderrun, dLowBitrate, dBadStream, dBluetooth, dClockJitter, dCircuitBent,
    // electrical
    dDyingBattery, dBadCable, dGroundLoop, dFriedCapacitor, dFailingTube, dOverheatedAmp, dScratchyPot, dCrosstalk,
    // speakers & mics
    dBlownSpeaker, dBustedMic, dTinySpeaker, dFeedbackHowl, dCrashingSpring, dWaterDamage,
    // radio & phone
    dDroppedCall, dBrokenRadio, dWalkieTalkie,
    numTypes
};

inline const UnitInfo& unitInfo (int t)
{
    static const UnitInfo table[numTypes] = {
        { "empty", "Empty", "", false, "An empty slot: the sound passes straight through.", { K0, K0, K0, K0, K0, K0 } },

        // ---- filter & EQ ----
        { "eq", "EQ", "Filter & EQ", false, "A low shelf, a sweepable middle band and a high shelf.",
          { KD ("Low", -15, 15, 0), KE ("Low Freq", 30, 500, 100, "Hz"), KD ("Mid", -15, 15, 0), KE ("Mid Freq", 200, 8000, 1000, "Hz"), KE ("Mid Q", 0.3f, 8, 0.9f, ""), KD ("High", -15, 15, 0) } },
        { "lowpass", "Low Pass", "Filter & EQ", false, "Takes the top off. Resonance adds a peak at the corner; the LFO sweeps it.",
          { KE ("Cutoff", 20, 20000, 2000, "Hz"), KP ("Resonance", 0.2f), KC ("Slope", "12 dB|24 dB", 1), KP ("Drive", 0), KE ("LFO Rate", 0.05f, 20, 1, "Hz"), KP ("LFO Depth", 0) } },
        { "highpass", "High Pass", "Filter & EQ", false, "Takes the bottom off. Resonance adds a peak at the corner; the LFO sweeps it.",
          { KE ("Cutoff", 20, 20000, 200, "Hz"), KP ("Resonance", 0.2f), KC ("Slope", "12 dB|24 dB", 1), KP ("Drive", 0), KE ("LFO Rate", 0.05f, 20, 1, "Hz"), KP ("LFO Depth", 0) } },
        { "bandpass", "Band Pass", "Filter & EQ", false, "Keeps one band and takes away everything above and below it.",
          { KE ("Cutoff", 20, 20000, 1000, "Hz"), KP ("Resonance", 0.4f), KC ("Slope", "12 dB|24 dB", 0), KP ("Drive", 0), KE ("LFO Rate", 0.05f, 20, 1, "Hz"), KP ("LFO Depth", 0) } },
        { "notch", "Notch", "Filter & EQ", false, "Cuts a narrow hole in the sound. Sweep it with the LFO for a phaser-like move.",
          { KE ("Cutoff", 20, 20000, 1000, "Hz"), KP ("Resonance", 0.4f), KC ("Slope", "12 dB|24 dB", 0), KP ("Drive", 0), KE ("LFO Rate", 0.05f, 20, 1, "Hz"), KP ("LFO Depth", 0) } },
        { "comb", "Comb Filter", "Filter & EQ", false, "A very short echo tuned to a note: metallic, hollow, ringing.",
          { KE ("Freq", 20, 5000, 220, "Hz"), KB ("Feedback", 0.6f), KP ("Damp", 0.3f), KC ("Type", "Feedback|Feedforward", 0), KE ("LFO Rate", 0.05f, 10, 0.2f, "Hz"), KP ("LFO Depth", 0) } },
        { "formant", "Formant", "Filter & EQ", false, "Makes the sound speak vowels. VOWEL goes A, E, I, O, U from left to right.",
          { KP ("Vowel", 0), KB ("Shift", 0), KP ("Resonance", 0.5f), KE ("LFO Rate", 0.05f, 10, 0.5f, "Hz"), KP ("LFO Depth", 0), KP ("Drive", 0) } },
        { "autowah", "Auto-Wah", "Filter & EQ", false, "A filter that opens the harder you play.",
          { KP ("Sensitivity", 0.5f), KE ("Low", 100, 2000, 300, "Hz"), KE ("High", 500, 8000, 2500, "Hz"), KP ("Resonance", 0.6f), KE ("Attack", 1, 100, 8, "ms"), KE ("Release", 20, 1000, 150, "ms") } },
        { "wah", "Wah", "Filter & EQ", false, "A wah pedal rocked by an LFO.",
          { KE ("Rate", 0.05f, 10, 1, "Hz"), KC ("Sync", LFOSYNC, 0), KE ("Low", 100, 2000, 350, "Hz"), KE ("High", 500, 8000, 2200, "Hz"), KP ("Resonance", 0.7f), KC ("Shape", "Sine|Triangle|Square|Saw|Random", 0) } },
        { "tilt", "Tilt EQ", "Filter & EQ", false, "One knob from dark to bright, turning about the centre; plus air and bass.",
          { KD ("Tilt", -12, 12, 0), KE ("Center", 200, 5000, 1000, "Hz"), KD ("Air", 0, 12, 0), KD ("Bass", 0, 12, 0), K0, K0 } },
        { "exciter", "Exciter", "Filter & EQ", false, "Makes new harmonics above a frequency: brighter without just turning the treble up.",
          { KP ("Amount", 0.4f), KE ("Freq", 1000, 12000, 4000, "Hz"), KP ("Drive", 0.5f), KC ("Mode", "Tube|Tape|Hard", 0), K0, K0 } },
        { "bassenh", "Bass Enhancer", "Filter & EQ", false, "Fatter bass: harmonics you hear on small speakers and a sub an octave down.",
          { KP ("Amount", 0.5f), KE ("Freq", 40, 250, 100, "Hz"), KP ("Harmonics", 0.5f), KP ("Sub", 0.3f), K0, K0 } },

        // ---- dynamics ----
        { "comp", "Compressor", "Dynamics", false, "Evens the level out: turns down what goes over the threshold.",
          { KD ("Threshold", -60, 0, -18), KE ("Ratio", 1, 20, 4, ":1"), KE ("Attack", 0.1f, 100, 10, "ms"), KE ("Release", 10, 2000, 150, "ms"), KD ("Knee", 0, 24, 6), KD ("Makeup", 0, 24, 0) } },
        { "limiter", "Limiter", "Dynamics", false, "Nothing gets past the ceiling. DRIVE pushes the sound into it.",
          { KD ("Ceiling", -24, 0, -1), KE ("Release", 1, 1000, 60, "ms"), KD ("Drive", 0, 24, 0), K0, K0, K0 } },
        { "gate", "Gate", "Dynamics", false, "Closes when the sound falls below the threshold.",
          { KD ("Threshold", -80, 0, -40), KE ("Attack", 0.1f, 50, 1, "ms"), KL ("Hold", 0, 500, 20, "ms"), KE ("Release", 5, 2000, 100, "ms"), KD ("Range", -80, 0, -80), K0 } },
        { "expander", "Expander", "Dynamics", false, "A gentle gate: below the threshold the quiet parts get quieter.",
          { KD ("Threshold", -80, 0, -35), KE ("Ratio", 1, 8, 2, ":1"), KE ("Attack", 0.1f, 50, 2, "ms"), KE ("Release", 5, 2000, 150, "ms"), K0, K0 } },
        { "transient", "Transient Shaper", "Dynamics", false, "More or less punch at the start of each hit, more or less ring after it.",
          { KB ("Attack", 0), KB ("Sustain", 0), KE ("Speed", 1, 50, 10, "ms"), KD ("Output", -12, 12, 0), K0, K0 } },
        { "deess", "De-Esser", "Dynamics", false, "Holds harsh S sounds down when they jump out. LISTEN plays only what it takes away.",
          { KE ("Freq", 2000, 12000, 6000, "Hz"), KD ("Threshold", -50, 0, -25), KD ("Range", -24, 0, -12), KC ("Listen", "Off|On", 0), K0, K0 } },
        { "multiband", "Multiband", "Dynamics", false, "Three bands, each squashed from above and lifted from below: dense and loud.",
          { KP ("Depth", 0.5f), KD ("Low", -12, 12, 0), KD ("Mid", -12, 12, 0), KD ("High", -12, 12, 0), KE ("Low X", 60, 600, 150, "Hz"), KE ("High X", 1000, 10000, 2500, "Hz") } },
        { "pump", "Pump", "Dynamics", false, "Ducks the level on the beat, as if a kick were pushing it down.",
          { KC ("Rate", "1 bar|1/2|1/4|1/8|1/16", 2), KP ("Depth", 0.7f), KP ("Curve", 0.5f), KP ("Release", 0.6f), KP ("Offset", 0), K0 } },

        // ---- drive ----
        { "sat", "Saturation", "Drive", false, "Warm, round overdrive. BIAS makes it lopsided for even, tube-like harmonics.",
          { KD ("Drive", 0, 36, 12), KB ("Bias", 0), KB ("Tone", 0), KC ("Character", "Tube|Transistor|Diode", 0), KD ("Output", -24, 12, 0), K0 } },
        { "overdrive", "Overdrive", "Drive", false, "A pedal overdrive: a push in the middle, then soft clipping.",
          { KD ("Drive", 0, 40, 18), KB ("Tone", 0), KD ("Level", -24, 12, 0), KP ("Mid Push", 0.5f), K0, K0 } },
        { "distortion", "Distortion", "Drive", false, "Hard distortion, four ways of clipping.",
          { KD ("Drive", 0, 48, 24), KB ("Tone", 0), KD ("Level", -24, 12, 0), KC ("Clip", "Hard|Soft|Asymmetric|Crunch", 0), KE ("Low Cut", 20, 1000, 80, "Hz"), K0 } },
        { "fuzz", "Fuzz", "Drive", false, "A fuzz box: square and spitting, with a gate and an octave-up mode.",
          { KP ("Fuzz", 0.7f), KD ("Gate", -80, -20, -60), KB ("Tone", 0), KP ("Octave", 0), KD ("Level", -24, 12, 0), K0 } },
        { "folder", "Wavefolder", "Drive", false, "Folds the wave back on itself: bright, metallic, synth-like.",
          { KP ("Fold", 0.4f), KB ("Bias", 0), KC ("Shape", "Sine|Triangle", 0), KD ("Level", -24, 12, 0), K0, K0 } },
        { "crush", "Bitcrusher", "Drive", false, "Fewer bits: 16 down to 1.",
          { KL ("Bits", 1, 16, 8, "bits"), KP ("Dither", 0), KD ("Input", -12, 12, 0), KP ("Smooth", 0), K0, K0 } },
        { "downsample", "Downsampler", "Drive", false, "A lower sample rate: aliasing, old samplers, video games.",
          { KE ("Rate", 100, 44100, 8000, "Hz"), KP ("Smooth", 0), KP ("Jitter", 0), KC ("Filter", "Off|On", 0), K0, K0 } },
        { "ringmod", "Ring Mod", "Drive", false, "Multiplies the sound by a tone: bells, robots, clangs.",
          { KE ("Freq", 1, 5000, 300, "Hz"), KC ("Shape", "Sine|Square|Triangle", 0), KE ("LFO Rate", 0.05f, 10, 0.5f, "Hz"), KP ("LFO Depth", 0), KP ("Stereo", 0), K0 } },
        { "rectify", "Rectifier", "Drive", false, "Flips the bottom half of the wave up: an octave up, buzzy and hollow.",
          { KP ("Amount", 1), KC ("Mode", "Half|Full", 1), KB ("Tone", 0), KD ("Level", -24, 12, 0), K0, K0 } },
        { "tape", "Tape", "Drive", false, "A tape machine: soft saturation, a head bump, a rolled-off top, wow, flutter and hiss.",
          { KD ("Drive", 0, 24, 6), KP ("Wow", 0.2f), KP ("Flutter", 0.2f), KP ("Hiss", 0.05f), KE ("Top", 2000, 20000, 12000, "Hz"), KD ("Head Bump", 0, 9, 3) } },

        // ---- modulation ----
        { "chorus", "Chorus", "Modulation", false, "Doubles the sound with slowly moving copies.",
          { KE ("Rate", 0.05f, 8, 0.6f, "Hz"), KP ("Depth", 0.5f), KC ("Voices", "1|2|3|4", 1), KE ("Delay", 2, 40, 12, "ms"), KB ("Feedback", 0), KP ("Width", 0.8f) } },
        { "ensemble", "Ensemble", "Modulation", false, "Three choruses at once, like an old string machine.",
          { KE ("Rate", 0.1f, 4, 0.6f, "Hz"), KP ("Depth", 0.5f), KP ("Shimmer", 0.3f), KP ("Width", 1), K0, K0 } },
        { "flanger", "Flanger", "Modulation", false, "A jet sweep. FEEDBACK makes it sharper.",
          { KE ("Rate", 0.02f, 10, 0.3f, "Hz"), KC ("Sync", LFOSYNC, 0), KP ("Depth", 0.7f), KB ("Feedback", 0.5f), KE ("Delay", 0.2f, 10, 2, "ms"), KP ("Stereo", 0.5f) } },
        { "phaser", "Phaser", "Modulation", false, "Moving notches. More stages, more notches.",
          { KE ("Rate", 0.02f, 10, 0.4f, "Hz"), KC ("Sync", LFOSYNC, 0), KP ("Depth", 0.7f), KC ("Stages", "2|4|6|8|12", 2), KB ("Feedback", 0.3f), KE ("Center", 100, 5000, 800, "Hz") } },
        { "tremolo", "Tremolo", "Modulation", false, "Wobbles the level.",
          { KE ("Rate", 0.1f, 20, 5, "Hz"), KC ("Sync", LFOSYNC, 0), KP ("Depth", 0.6f), KC ("Shape", "Sine|Triangle|Square|Saw|Random", 0), KP ("Stereo", 0), K0 } },
        { "vibrato", "Vibrato", "Modulation", false, "Wobbles the pitch.",
          { KE ("Rate", 0.1f, 15, 5, "Hz"), KC ("Sync", LFOSYNC, 0), KE ("Depth", 1, 100, 20, "ct"), KC ("Shape", "Sine|Triangle|Square|Saw|Random", 0), KP ("Stereo", 0), K0 } },
        { "autopan", "Auto-Pan", "Modulation", false, "Moves the sound from side to side.",
          { KE ("Rate", 0.05f, 15, 1, "Hz"), KC ("Sync", LFOSYNC, 0), KP ("Depth", 0.8f), KC ("Shape", "Sine|Triangle|Square|Saw|Random", 0), K0, K0 } },
        { "rotary", "Rotary", "Modulation", false, "A spinning-horn organ speaker: slow, fast, and the speed-up between.",
          { KC ("Speed", "Slow|Fast|Stop", 0), KE ("Accel", 0.2f, 5, 1.2f, "s"), KP ("Horn/Drum", 0.5f), KP ("Drive", 0.2f), KP ("Spread", 0.8f), KP ("Mic Distance", 0.5f) } },
        { "freqshift", "Frequency Shifter", "Modulation", false, "Moves every frequency up or down by the same number of hertz: inharmonic, barber-pole.",
          { KL ("Shift", -1000, 1000, 50, "Hz"), KL ("Fine", -20, 20, 0, "Hz"), KB ("Feedback", 0), KP ("Stereo", 0), KE ("LFO Rate", 0.05f, 10, 0.3f, "Hz"), KP ("LFO Depth", 0) } },

        // ---- delay ----
        { "delay", "Stereo Delay", "Delay", false, "Two echoes, one per side, each with its own time.",
          { KE ("Time L", 1, 2000, 375, "ms"), KC ("Sync L", DLYSYNC, 9), KE ("Time R", 1, 2000, 500, "ms"), KC ("Sync R", DLYSYNC, 10), KP ("Feedback", 0.35f), KB ("Tone", 0) } },
        { "pingpong", "Ping-Pong", "Delay", false, "Echoes that bounce from left to right.",
          { KE ("Time", 1, 2000, 375, "ms"), KC ("Sync", DLYSYNC, 9), KP ("Feedback", 0.45f), KB ("Tone", 0), KP ("Width", 1), KE ("Low Cut", 20, 1000, 100, "Hz") } },
        { "tapedelay", "Tape Delay", "Delay", false, "An echo machine: each repeat darker, dirtier and a little wobbly.",
          { KE ("Time", 1, 2000, 350, "ms"), KC ("Sync", DLYSYNC, 0), KP ("Feedback", 0.45f), KP ("Wow", 0.3f), KP ("Saturation", 0.4f), KP ("Age", 0.4f) } },
        { "multitap", "Multi-Tap", "Delay", false, "Several echoes at once in a rhythm, spread across the stereo field.",
          { KE ("Time", 1, 2000, 250, "ms"), KC ("Sync", DLYSYNC, 7), KC ("Taps", "2|3|4|6|8", 2), KC ("Pattern", "Even|Swing|Faster|Slower|Random", 0), KP ("Feedback", 0.2f), KP ("Spread", 0.8f) } },
        { "revdelay", "Reverse Delay", "Delay", false, "Echoes that play backwards.",
          { KE ("Time", 20, 2000, 500, "ms"), KC ("Sync", DLYSYNC, 0), KP ("Feedback", 0.3f), KB ("Tone", 0), KP ("Width", 0.5f), K0 } },
        { "slapback", "Slapback", "Delay", false, "One short, quick echo: rockabilly vocals, old records.",
          { KE ("Time", 20, 250, 90, "ms"), KP ("Feedback", 0.1f), KB ("Tone", -0.2f), KP ("Width", 0.3f), KP ("Drive", 0.1f), K0 } },
        { "dubdelay", "Dub Delay", "Delay", false, "A dub echo: a band-pass filter in the loop that moves, and grit that builds.",
          { KE ("Time", 1, 2000, 375, "ms"), KC ("Sync", DLYSYNC, 9), KP ("Feedback", 0.65f), KE ("Filter", 200, 5000, 1200, "Hz"), KP ("Sweep", 0.3f), KP ("Drive", 0.3f) } },

        // ---- reverb ----
        { "room", "Room", "Reverb", false, "A small to medium room.",
          { KP ("Size", 0.35f), KE ("Decay", 0.2f, 20, 0.8f, "s"), KE ("Damp", 1000, 20000, 7000, "Hz"), KL ("Pre-delay", 0, 200, 5, "ms"), KP ("Width", 1), KP ("Mod", 0.2f) } },
        { "hall", "Hall", "Reverb", false, "A concert hall: big, smooth and long.",
          { KP ("Size", 0.75f), KE ("Decay", 0.2f, 20, 2.8f, "s"), KE ("Damp", 1000, 20000, 6000, "Hz"), KL ("Pre-delay", 0, 200, 25, "ms"), KP ("Width", 1), KP ("Mod", 0.4f) } },
        { "plate", "Plate", "Reverb", false, "A metal plate: bright, dense, at once, the classic vocal and snare sound.",
          { KP ("Size", 0.5f), KE ("Decay", 0.2f, 20, 1.8f, "s"), KE ("Damp", 1000, 20000, 11000, "Hz"), KL ("Pre-delay", 0, 200, 10, "ms"), KP ("Width", 1), KP ("Mod", 0.3f) } },
        { "spring", "Spring", "Reverb", false, "A guitar-amp spring tank: a boing on every hit, and a dripping tail.",
          { KE ("Decay", 0.3f, 8, 2, "s"), KP ("Tension", 0.5f), KP ("Boing", 0.6f), KB ("Tone", 0), KC ("Springs", "1|2|3", 1), KP ("Drip", 0.4f) } },
        { "shimmer", "Shimmer", "Reverb", false, "A huge reverb whose tail keeps rising an octave: angelic.",
          { KP ("Size", 0.7f), KE ("Decay", 0.5f, 30, 5, "s"), KP ("Shimmer", 0.5f), KC ("Pitch", "+12|+7|+19|+24|-12", 0), KE ("Damp", 1000, 20000, 9000, "Hz"), KP ("Mod", 0.4f) } },
        { "gatedverb", "Gated Reverb", "Reverb", false, "A big reverb cut off short: the 80s drum sound.",
          { KP ("Size", 0.6f), KE ("Gate", 20, 1000, 250, "ms"), KD ("Threshold", -60, 0, -30), KE ("Damp", 1000, 20000, 9000, "Hz"), KL ("Pre-delay", 0, 200, 0, "ms"), KP ("Width", 1) } },
        { "reverseverb", "Reverse Reverb", "Reverb", false, "A reverb tail played backwards: it swells up into each sound.",
          { KE ("Length", 100, 3000, 800, "ms"), KP ("Size", 0.6f), KE ("Decay", 0.2f, 20, 2, "s"), KE ("Damp", 1000, 20000, 8000, "Hz"), KP ("Width", 1), K0 } },

        // ---- pitch ----
        { "pitch", "Pitch Shift", "Pitch", false, "Moves the pitch up or down without changing the speed.",
          { KL ("Semitones", -24, 24, 0, "st"), KL ("Fine", -100, 100, 0, "ct"), KE ("Window", 10, 120, 40, "ms"), KP ("Feedback", 0), KL ("Delay", 0, 500, 0, "ms"), KP ("Stereo", 0) } },
        { "octaver", "Octaver", "Pitch", false, "Adds one and two octaves below, and one above, the way an analog octave pedal does.",
          { KP ("Sub 1", 0.6f), KP ("Sub 2", 0.3f), KP ("Up", 0.2f), KE ("Tracking", 60, 1000, 400, "Hz"), KB ("Tone", 0), K0 } },
        { "harmonizer", "Harmonizer", "Pitch", false, "Two more voices at set intervals: instant harmony.",
          { KL ("Voice 1", -24, 24, 4, "st"), KL ("Voice 2", -24, 24, 7, "st"), KP ("Level 1", 0.7f), KP ("Level 2", 0.7f), KP ("Spread", 0.7f), KL ("Delay", 0, 200, 15, "ms") } },
        { "doubler", "Doubler", "Pitch", false, "A second take, slightly out of tune and late, one either side.",
          { KL ("Detune", 0, 50, 10, "ct"), KL ("Delay", 0, 60, 15, "ms"), KP ("Width", 1), KC ("Voices", "2|4", 0), K0, K0 } },

        // ---- stereo & utility ----
        { "widener", "Widener", "Stereo & Utility", false, "Wider (or narrower) stereo, with the bass kept in the middle.",
          { KW ("Width", 2, 1.5f), KE ("Bass Mono", 20, 500, 120, "Hz"), KL ("Haas", 0, 30, 0, "ms"), KD ("Side Air", 0, 9, 0), K0, K0 } },
        { "midside", "Mid/Side", "Stereo & Utility", false, "The middle and the sides, each turned up or down and shaped on its own.",
          { KD ("Mid", -18, 12, 0), KD ("Side", -18, 12, 0), KE ("Side Low Cut", 20, 1000, 20, "Hz"), KD ("Side High", -12, 12, 0), KD ("Mid Low", -12, 12, 0), K0 } },
        { "haas", "Haas", "Stereo & Utility", false, "Delays one side a few milliseconds: a mono sound becomes wide.",
          { KL ("Delay", 0, 40, 12, "ms"), KC ("Side", "Left|Right", 1), KE ("Low Cut", 20, 1000, 20, "Hz"), K0, K0, K0 } },
        { "utility", "Utility", "Stereo & Utility", false, "Gain, pan, width, phase flip, mono, swap and a DC cut.",
          { KD ("Gain", -36, 24, 0), KB ("Pan", 0), KW ("Width", 2, 1), KC ("Phase", "Normal|Flip L|Flip R|Flip Both", 0), KC ("Channels", "Stereo|Mono|Swap|Left|Right", 0), KC ("DC Cut", "Off|On", 0) } },
        { "granular", "Granular", "Texture", false, "Cuts the sound into tiny grains and scatters them: clouds, freezes, shimmering pads.",
          { KE ("Grain", 10, 500, 80, "ms"), KP ("Density", 0.5f), KL ("Pitch", -24, 24, 0, "st"), KP ("Spray", 0.3f), KC ("Freeze", "Off|On", 0), KP ("Reverse", 0) } },

        // ============================== defects ==============================
        // ---- tape & vinyl ----
        { "chewedtape", "Chewed Tape", "Tape & Vinyl", true, "A cassette the player tried to eat: stretched, crinkled, wobbling and dropping out.",
          { KP ("Chew", 0.5f), KP ("Wow", 0.4f), KP ("Flutter", 0.3f), KP ("Dropouts", 0.3f), KP ("Crinkle", 0.3f), KE ("Top", 1500, 16000, 7000, "Hz") } },
        { "warpedvinyl", "Warped Vinyl", "Tape & Vinyl", true, "A record left in the sun: the pitch rolls once a turn, with dust, crackle and rumble.",
          { KP ("Warp", 0.4f), KC ("Speed", "33|45|78", 0), KP ("Dust", 0.4f), KP ("Crackle", 0.3f), KP ("Rumble", 0.2f), KP ("Wear", 0.3f) } },
        { "scratched", "Scratched Record", "Tape & Vinyl", true, "A scratch across the grooves: a click every turn, and with STUCK, a locked groove.",
          { KP ("Scratch", 0.6f), KC ("Speed", "33|45|78", 0), KP ("Stuck", 0), KP ("Noise", 0.2f), KB ("Tone", 0), KP ("Wear", 0.2f) } },
        { "vhs", "Worn VHS", "Tape & Vinyl", true, "A tape rented a hundred times: dull, squashed, hissing, losing tracking.",
          { KP ("Wear", 0.5f), KP ("Tracking", 0.3f), KP ("Hiss", 0.3f), KP ("Head Buzz", 0.2f), KP ("Wow", 0.2f), KP ("Squash", 0.4f) } },
        { "answering", "Answering Machine", "Tape & Vinyl", true, "A message on a micro-cassette: narrow, squashed, a little fast or slow.",
          { KP ("Wear", 0.5f), KL ("Speed", -10, 10, -3, "%"), KP ("Hiss", 0.3f), KP ("Squash", 0.6f), KP ("Wow", 0.3f), KE ("Band", 1500, 6000, 3200, "Hz") } },
        { "brownout", "Brownout", "Tape & Vinyl", true, "The power sags: the motor slows the sound down, then it spins back up.",
          { KP ("Brownouts", 0.4f), KP ("Depth", 0.6f), KE ("Fall", 0.05f, 3, 0.6f, "s"), KE ("Recovery", 0.05f, 3, 0.5f, "s"), KP ("Hum", 0.2f), KP ("Dim", 0.3f) } },

        // ---- digital ----
        { "skippingcd", "Skipping CD", "Digital", true, "A scratched CD: it sticks, repeats a little piece, jumps on.",
          { KP ("Skips", 0.4f), KE ("Length", 10, 500, 80, "ms"), KP ("Stick", 0.4f), KP ("Errors", 0.3f), KP ("Jumps", 0.2f), KP ("Digital", 0.2f) } },
        { "corrupt", "Data Corruption", "Digital", true, "A damaged file: flipped bits, blocks swapped, reversed, zeroed or turned to noise.",
          { KP ("Corruption", 0.4f), KP ("Bit Flips", 0.3f), KE ("Block", 2, 200, 30, "ms"), KP ("Repeats", 0.4f), KP ("Noise", 0.3f), KP ("Reverse", 0.2f) } },
        { "underrun", "Buffer Underrun", "Digital", true, "A computer that cannot keep up: the last buffer buzzes round, clicks, crackles.",
          { KP ("Underruns", 0.4f), KC ("Buffer", "64|128|256|512|1024|2048", 2), KP ("Repeat", 0.5f), KP ("Clicks", 0.4f), KP ("Spikes", 0.3f), K0 } },
        { "lowbitrate", "Low Bitrate", "Digital", true, "An MP3 squeezed too hard: no top, swirling holes in the sound, a smeared stereo.",
          { KE ("Bitrate", 8, 320, 48, "kbps"), KP ("Swirl", 0.5f), KP ("Stereo", 0.5f), KP ("Warble", 0.3f), K0, K0 } },
        { "badstream", "Bad Stream", "Digital", true, "Streaming on bad Wi-Fi: it stalls to buffer, drops in quality, chirps back in.",
          { KP ("Buffering", 0.3f), KE ("Stall", 0.1f, 3, 0.6f, "s"), KP ("Quality Drops", 0.4f), KP ("Chirps", 0.3f), K0, K0 } },
        { "bluetooth", "Glitchy Bluetooth", "Digital", true, "Headphones too far from the phone: packets lost, metallic patches, a GSM buzz.",
          { KP ("Distance", 0.5f), KP ("Interference", 0.3f), KP ("Buzz", 0.2f), KP ("Codec", 0.4f), KP ("Chirps", 0.3f), K0 } },
        { "jitter", "Clock Jitter", "Digital", true, "Two machines that disagree on the time: a smeared, gritty sound that slips now and then.",
          { KP ("Jitter", 0.4f), KP ("Slips", 0.2f), KP ("Drift", 0.2f), KE ("Speed", 1, 500, 50, "Hz"), K0, K0 } },
        { "circuitbent", "Circuit Bent", "Digital", true, "A toy with its wires crossed: the pitch and the sample rate jump, bits go missing.",
          { KP ("Bend", 0.5f), KP ("Chaos", 0.4f), KE ("Rate", 0.2f, 20, 3, "Hz"), KP ("Alias", 0.4f), KP ("Octaves", 0.3f), KP ("Bits", 0.2f) } },

        // ---- electrical ----
        { "battery", "Dying Battery", "Electrical", true, "A pedal on a flat battery: starved, sagging, sputtering out between notes.",
          { KP ("Charge", 0.4f), KP ("Sag", 0.5f), KP ("Sputter", 0.4f), KB ("Tone", 0), KD ("Level", -12, 12, 0), K0 } },
        { "badcable", "Bad Cable", "Electrical", true, "A loose jack: crackles, cut-outs, hum, and now and then one side gone.",
          { KP ("Looseness", 0.4f), KP ("Crackle", 0.5f), KP ("Cut-outs", 0.3f), KP ("Hum", 0.2f), KP ("One Side", 0.2f), K0 } },
        { "groundloop", "Ground Loop", "Electrical", true, "Mains hum and buzz leaking in.",
          { KP ("Hum", 0.4f), KC ("Mains", "50 Hz|60 Hz", 1), KP ("Buzz", 0.3f), KP ("Harmonics", 0.5f), KP ("Follow", 0.3f), KP ("Wobble", 0.2f) } },
        { "capacitor", "Fried Capacitor", "Electrical", true, "A failing power supply: a high whine, motorboating, crackle, the bass leaking away.",
          { KP ("Whine", 0.3f), KP ("Motorboat", 0.4f), KE ("Boat Rate", 0.5f, 12, 3, "Hz"), KP ("Crackle", 0.3f), KP ("Leak", 0.3f), K0 } },
        { "tube", "Failing Tube", "Electrical", true, "A valve on its way out: it rings when knocked, crackles, fades and fuzzes.",
          { KP ("Fail", 0.4f), KP ("Ring", 0.4f), KE ("Ring Tone", 800, 8000, 3000, "Hz"), KP ("Crackle", 0.3f), KP ("Fade", 0.3f), KP ("Drive", 0.4f) } },
        { "overheat", "Overheated Amp", "Electrical", true, "An amp that runs too hot: it sags, squashes, distorts more and more, then cuts out to cool.",
          { KP ("Heat", 0.5f), KP ("Sag", 0.5f), KP ("Protection", 0.5f), KD ("Drive", 0, 30, 10), K0, K0 } },
        { "scratchypot", "Scratchy Pot", "Electrical", true, "A dirty knob: crackles and jumps as it turns by itself.",
          { KP ("Scratch", 0.5f), KP ("Wander", 0.4f), KE ("Rate", 0.1f, 10, 1, "Hz"), KC ("Pot", "Volume|Tone|Pan", 0), K0, K0 } },
        { "crosstalk", "Crosstalk", "Electrical", true, "Signals bleeding between wires, and a faint far-off radio voice.",
          { KP ("Bleed", 0.3f), KL ("Delay", 0, 50, 5, "ms"), KP ("Ghost Radio", 0.3f), KE ("Ghost Tone", 300, 3000, 1000, "Hz"), KP ("Hum", 0.1f), K0 } },

        // ---- speakers & mics ----
        { "blown", "Blown Speaker", "Speakers & Mics", true, "A torn cone: farting, rattling bass and holes in the middle.",
          { KP ("Damage", 0.5f), KP ("Rattle", 0.4f), KE ("Size", 60, 400, 150, "Hz"), KB ("Tone", 0), KP ("Holes", 0.3f), K0 } },
        { "bustedmic", "Busted Mic", "Speakers & Mics", true, "A dropped microphone: boomy up close, handling thumps, popping, cutting out.",
          { KP ("Damage", 0.4f), KP ("Handling", 0.3f), KP ("Pops", 0.3f), KP ("Proximity", 0.4f), KP ("Cut-outs", 0.1f), K0 } },
        { "tinyspeaker", "Tiny Speaker", "Speakers & Mics", true, "A phone or laptop speaker: no bass, a honky peak, rattle when it is loud.",
          { KE ("Size", 200, 1500, 600, "Hz"), KP ("Rattle", 0.3f), KP ("Volume", 0.5f), KP ("Resonance", 0.5f), K0, K0 } },
        { "howl", "Feedback Howl", "Speakers & Mics", true, "A microphone too near its speaker: a howl that builds and rings.",
          { KP ("Gain", 0.6f), KE ("Freq", 100, 8000, 1200, "Hz"), KP ("Ring", 0.6f), KE ("Room", 1, 100, 15, "ms"), KP ("Wander", 0.2f), K0 } },
        { "springcrash", "Crashing Spring", "Speakers & Mics", true, "A kicked spring-reverb amp: loud hits set off a crashing boing.",
          { KP ("Kick", 0.5f), KD ("Threshold", -40, 0, -18), KE ("Decay", 0.3f, 6, 1.8f, "s"), KB ("Tone", 0), K0, K0 } },
        { "water", "Water Damage", "Speakers & Mics", true, "A speaker full of water: muffled, gurgling, bubbling.",
          { KP ("Depth", 0.5f), KP ("Bubbles", 0.4f), KP ("Gurgle", 0.3f), KP ("Murk", 0.5f), K0, K0 } },

        // ---- radio & phone ----
        { "droppedcall", "Dropped Call", "Radio & Phone", true, "A bad phone line: narrow, crunchy, robotic, words lost to packet loss.",
          { KP ("Signal", 0.5f), KP ("Packet Loss", 0.3f), KP ("Robot", 0.3f), KC ("Line", "Landline|Mobile|VoIP", 1), KP ("Noise", 0.2f), KP ("Squash", 0.5f) } },
        { "brokenradio", "Broken Radio", "Radio & Phone", true, "A radio off its station: static, whistles, fading, the voice shifted and smeared.",
          { KB ("Tuning", 0.1f), KP ("Static", 0.4f), KP ("Whistle", 0.3f), KP ("Fading", 0.3f), KC ("Band", "AM|FM|Shortwave", 0), KP ("Drift", 0.3f) } },
        { "walkie", "Walkie-Talkie", "Radio & Phone", true, "A two-way radio: narrow and clipped, with a burst of squelch after every phrase.",
          { KP ("Squelch", 0.6f), KP ("Static", 0.3f), KP ("Clip", 0.5f), KE ("Band", 1500, 4000, 2600, "Hz"), KP ("Beep", 0), K0 } },
    };
    return table[(size_t) std::clamp (t, 0, numTypes - 1)];
}

#undef KL
#undef KE
#undef KP
#undef KB
#undef KW
#undef KD
#undef KC
#undef K0

// ---- knob values: the parameter is 0..1, the engine and the display want the real value -----------------------------------------
inline int choiceCount (const KnobSpec& s)
{
    if (s.kind != Kind::choice) return 0;
    int n = 1;
    for (const char* c = s.choices; *c != 0; ++c) if (*c == '|') ++n;
    return n;
}
inline std::string choiceName (const KnobSpec& s, int index)
{
    int i = 0;  std::string cur;
    for (const char* c = s.choices;; ++c)
    {
        if (*c == '|' || *c == 0) { if (i == index) return cur;  if (*c == 0) break;  cur.clear();  ++i; }
        else cur += *c;
    }
    return cur;
}
inline float knobValue (const KnobSpec& s, float n)
{
    n = std::clamp (n, 0.0f, 1.0f);
    if (s.kind == Kind::expo)   return s.lo * std::pow (s.hi / s.lo, n);
    if (s.kind == Kind::choice) return (float) (int) std::lround (n * (float) std::max (0, choiceCount (s) - 1));
    if (s.kind == Kind::none)   return 0.0f;
    return s.lo + n * (s.hi - s.lo);
}
inline float knobNorm (const KnobSpec& s, float v)
{
    if (s.kind == Kind::expo)   return std::clamp (std::log (std::max (v, s.lo) / s.lo) / std::log (s.hi / s.lo), 0.0f, 1.0f);
    if (s.kind == Kind::choice) { const int c = choiceCount (s);  return c > 1 ? std::clamp (v / (float) (c - 1), 0.0f, 1.0f) : 0.0f; }
    if (s.kind == Kind::none)   return 0.0f;
    return s.hi > s.lo ? std::clamp ((v - s.lo) / (s.hi - s.lo), 0.0f, 1.0f) : 0.0f;
}
inline std::string knobText (const KnobSpec& s, float n)
{
    const float v = knobValue (s, n);
    char b[48];
    const std::string unit = s.unit;
    if (s.kind == Kind::none)   return "";
    if (s.kind == Kind::choice) return choiceName (s, (int) v);
    if (s.kind == Kind::pct)    { std::snprintf (b, sizeof b, "%d %%", (int) std::lround (v * 100.0f));  return b; }
    if (s.kind == Kind::db)     { std::snprintf (b, sizeof b, "%+.1f dB", v);  return b; }
    if (unit == "Hz")
    {
        if (std::abs (v) >= 1000.0f) std::snprintf (b, sizeof b, "%.2f kHz", v / 1000.0f);
        else if (std::abs (v) >= 100.0f) std::snprintf (b, sizeof b, "%d Hz", (int) std::lround (v));
        else std::snprintf (b, sizeof b, "%.2g Hz", v);
        if (std::abs (v) < 100.0f && std::abs (v) >= 10.0f) std::snprintf (b, sizeof b, "%.1f Hz", v);
        return b;
    }
    if (unit == "ms")
    {
        if (v >= 1000.0f) std::snprintf (b, sizeof b, "%.2f s", v / 1000.0f);
        else if (v >= 10.0f) std::snprintf (b, sizeof b, "%d ms", (int) std::lround (v));
        else std::snprintf (b, sizeof b, "%.1f ms", v);
        return b;
    }
    if (unit == "s")    { std::snprintf (b, sizeof b, v < 10.0f ? "%.2f s" : "%.1f s", v);  return b; }
    if (unit == "st")   { std::snprintf (b, sizeof b, "%+d st", (int) std::lround (v));  return b; }
    if (unit == "ct" || unit == "bits" || unit == "kbps")   { std::snprintf (b, sizeof b, "%d %s", (int) std::lround (v), s.unit);  return b; }
    if (unit == ":1")   { std::snprintf (b, sizeof b, "%.1f:1", v);  return b; }
    if (unit == "%")    { std::snprintf (b, sizeof b, "%+.1f %%", v);  return b; }
    std::snprintf (b, sizeof b, std::abs (v) < 10.0f ? "%.2f%s%s" : "%.0f%s%s", v, unit.empty() ? "" : " ", s.unit);
    return b;
}

// tempo divisions
inline double lfoSyncBeats (int i)         // LFOSYNC, index 0 is Free
{
    static const double b[13] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25, 0.125, 2.0 / 3, 1.0 / 3, 1.0 / 6, 0.75 };
    return b[std::clamp (i, 0, 12)];
}
inline double delaySyncBeats (int i)       // DLYSYNC, index 0 is Free
{
    static const double b[13] = { 0, 1.0 / 16, 1.0 / 8, 1.0 / 6, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1, 2, 4 };
    return b[std::clamp (i, 0, 12)];
}

// the groups, in the order the menu shows them
inline const char* const* groupNames (int& count)
{
    static const char* const g[] = { "Filter & EQ", "Dynamics", "Drive", "Modulation", "Delay", "Reverb", "Pitch", "Stereo & Utility", "Texture",
                                     "Tape & Vinyl", "Digital", "Electrical", "Speakers & Mics", "Radio & Phone" };
    count = (int) (sizeof g / sizeof g[0]);
    return g;
}
inline int countEffects()   { int n = 0; for (int t = 1; t < numTypes; ++t) if (! unitInfo (t).defect) ++n; return n; }
inline int countDefects()   { int n = 0; for (int t = 1; t < numTypes; ++t) if (unitInfo (t).defect) ++n; return n; }
inline int typeFromId (const char* id)
{
    for (int t = 0; t < numTypes; ++t) if (std::strcmp (unitInfo (t).id, id) == 0) return t;
    return -1;
}

} // namespace skweepy::lyre
