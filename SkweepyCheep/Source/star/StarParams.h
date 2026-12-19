// Magpipes: everything the engine is told, as plain numbers. The processor fills one of these from its parameters each block.
#pragma once

#include "StarTypes.h"

#include <array>

namespace skweepy::star
{

struct OscParams                     // a wavetable oscillator
{
    bool on = true;
    int table = 0;                   // which wavetable
    int mode = omStandard;
    float pos = 0.0f;                // 0..1 through the table
    float a = 0.0f, b = 0.0f;        // the mode's two controls, 0..1
    int octave = 0, semi = 0;
    float fine = 0.0f;               // cents
    float level = 0.8f, pan = 0.0f;
    float pm1 = 0.0f, pm2 = 0.0f;    // how far each phase-mod oscillator pushes this one's phase, 0..1
    float aux = 0.0f;                // the same, from the aux bus
    int auxSrc = 0;                  // auxNames()
    bool keytrack = true;
    float phase = 0.0f;              // where a note starts in the cycle, 0..1
    bool freeRun = false;            // the phase is not reset by a note
    bool unison = true;              // the unison voices play this oscillator (off: one voice in the middle, e.g. a solid sub under a wide layer)
    bool reverse = false;            // the wave is read backwards
    bool invert = false;             // upside down: against another oscillator this cancels where it used to add
    bool interp = true;              // blend between the two frames either side of the position (off: the nearest frame, in steps)
    float filter = 0.0f;             // -1..1: its own filter. Left of the middle dulls it (low-pass), right thins it (high-pass)
    bool strong = false;             // the mode's first control reaches twice as far
};

struct PmParams                      // a phase-modulation oscillator: a sine at a ratio of the note
{
    float ratio = 1.0f;              // 0.25..16
    float fine = 0.0f;               // cents
    float level = 1.0f;
    bool fixed = false;              // a fixed frequency (ratio x 100 Hz) in place of a ratio of the note
    int shape = pmSine;              // pmShapeNames()
};

struct NoiseParams
{
    bool on = false;
    int type = ntWhite;
    float color = 0.5f, level = 0.3f;
    float key = 0.0f;                // -1..1: how far the colour follows the note (brighter up the keyboard, or the other way)
    float pitch = 0.0f;              // semitones: how fast the generator runs (0 = as it always ran)
    bool track = false;              // the pitch follows the note (no change at middle C, C3 = 60)
    float vol = 0.0f;                // dB after everything else (at -48 it is silent): the noise's (or its air's) volume
    float low = 0.0f;                // dB: a Recorded air's part under the lowest notes, up or down
};

struct InsParams
{
    int type = itOff;
    float p1 = 0.5f, p2 = 0.5f, mix = 1.0f;
    bool keytrack = true;            // an oscillator / comb insert follows the note
    int mode = 0;                    // insModeName(): added later, 0 is how the type always sounded
};

struct FilParams
{
    bool on = true;
    int type = ftSvf, mode = 0;
    float cutoff = 2000.0f;          // Hz
    float res = 0.2f, third = 0.0f, mix = 1.0f;
    float keytrack = 0.5f;
    float gain = 0.0f;               // dB after the filter
    float fm = 0.0f;                 // 0..1: how far the FM source swings the cutoff, at audio rate
    int fmSrc = 0;                   // auxNames()
};

struct EnvParams                     // the amp envelope
{
    float attack = 2.0f, hold = 0.0f, decay = 400.0f, sustain = 0.8f, release = 200.0f;   // ms
    float curve = 0.5f;              // 0 linear .. 1 very curved
    float velocity = 0.6f;           // how much the level follows how hard a note is played
    float pan = 0.0f;                // -1..1
    // added later: each default leaves an older sound as it was
    float level = 1.0f;              // 0..1: the loudness, after the envelope
    float delay = 0.0f;              // ms before the attack starts
    float peak = 1.0f;               // 0..1: where the attack ends (the decay falls from here to the sustain)
    float ashape = 0.0f;             // -1..1: the attack's curve, as an offset from Curve (which shapes the decay and release)
    float hold2 = 0.0f;              // ms: after the key is let go the envelope goes on as if it were held this long, then releases
};

struct ModParams                     // one of the eight modulators: an envelope, an exciter, an LFO or a random LFO
{
    int type = mtEnv;
    // envelope / exciter
    float delay = 0.0f, attack = 2.0f, hold = 0.0f, decay = 300.0f, sustain = 0.0f, release = 200.0f;   // ms
    float curve = 0.5f, velocity = 0.0f;
    bool loop = false;
    // LFO / random
    int shape = 0;                   // wt::lfoShapeNames()
    float rate = 2.0f;               // Hz, when free
    int sync = 0;                    // 0 = free, else a beat division (wt::syncDivNames())
    float phase = 0.0f, fadeIn = 0.0f;   // 0..1, ms
    bool retrig = true, bipolar = true, global = false;
    float jitter = 0.0f, smooth = 0.0f;   // random: how uneven its timing is, how rounded its steps
    int shape2 = 1;                  // switcher: the second wave
    float morph = 0.0f;              // switcher: 0 the first wave .. 1 the second
    int every = 0;                   // switcher: 0 blend by Morph, else swap waves every this many cycles
    // added later: each default leaves an older sound as it was
    float level = 1.0f;              // 0..1: scales what the modulator gives, of every kind
    float peak = 1.0f;               // envelope: where the attack ends
    float ashape = 0.0f;             // envelope: the attack's curve, as an offset from Curve
    float hold2 = 0.0f;              // envelope: ms it goes on after the key is let go (one shot: after the decay) before it releases
    int trig = mtrGate;              // envelope: modTrigNames(). Loop also plays when `loop` is on (the older switch)
    bool reset = true;               // envelope: a new note starts it from zero (off: from where it is)
    bool noteOff = false;            // envelope: it waits at zero and starts when the key is let go
                                     // `global` on an envelope or exciter: one envelope for all notes. Every new note starts it again;
                                     // it lets go when no key is held
    // the LFOs again (LFO, Random LFO, Switcher LFO). Delay, rise, fall and once start again where the phase and fade do (RETRIG)
    float ajitter = 0.0f;            // 0..1: how much each cycle's height wanders (a new height every cycle)
    float thresh = 0.0f;             // 0..1: values nearer zero than this give zero; the rest is stretched to keep the full swing
    float ldelay = 0.0f;             // ms it gives zero after it starts, before it rises
    float fall = 0.0f;               // ms it takes to fade out, once it has risen (0: it stays)
    bool once = false;               // it runs one cycle, then stays where that cycle ends
    bool fast = false;               // a new random value every control period, whatever the rate (noise, up to about 1/8 of the sample rate)
};

struct PerfParams                    // a performer: a drawn pattern of sixteen steps, twelve of them to choose from
{
    bool on = false;
    int rate = 2;                    // perfRateNames()
    int trig = 0;                    // perfTrigNames()
    float smooth = 0.1f, swing = 0.0f;
    int steps = perfSteps;           // how many of the sixteen are played
    int pattern = 0;                 // which of the twelve
    bool bipolar = false;
    std::array<std::array<float, perfSteps>, perfPatterns> value {};   // 0..1 per step
    std::array<std::array<float, perfSteps>, perfPatterns> slope {};   // 0 a step, 1 a ramp to the next
};

struct TrackParams                   // a tracker: a curve from one performance source to a modulation value
{
    int src = 0;                     // trackSrcNames()
    std::array<float, trackPoints> point { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
};

struct SlotParams                    // one row of the modulation matrix
{
    int src = sNone, dst = dNone;
    float amount = 0.0f;             // -1..1
    int via = sNone;                 // a second source that scales this one
};

struct FxParams
{
    int type = fxOff;
    float p1 = 0.5f, p2 = 0.5f, p3 = 0.5f, mix = 0.3f;
    // added later: each default leaves an older sound as it was
    int mode = 0;                    // fxModeName()
    float p4 = 0.5f;                 // Reverb: Decay (50 % = the length Size gives). Delay: Free Time (10 ms .. 2 s, used by the Free modes)
    float p5 = 0.0f;                 // Reverb: Early (reflections). Delay: Spread (the right side's echo is later, up to half as long again)
    float send = 1.0f;               // Reverb and Delay: how much of the sound goes into the effect (1: as it always was). Mix is then the return
};

struct PadParams                     // the pad and the animator (StarAnimator.h). The engine does not read these: the processor does
{
    float x = 0.0f, y = 0.0f;        // the pad's position, 0..1 (0, 0 is corner 1)
    bool on = false;                 // the animator moves the position (the two above are then not used)
    int shape = 0;                   // anim::shapeNames()
    float speed = 0.283f;            // laps per second, when Sync is Free (the anim_speed knob through anim::lapsPerSecond)
    int sync = 0;                    // anim::syncNames()
    int direction = 0;               // anim::directionNames()
    int mode = 0;                    // anim::modeNames()
    bool lock = false;               // loading a preset keeps the animator's settings
};

struct Params
{
    std::array<OscParams, numWt> osc;
    std::array<PmParams, numPm> pm;
    std::array<NoiseParams, numNoise> noise;
    std::array<InsParams, numIns> ins;
    FilParams filter;
    int route = rSerial;
    float feedback = 0.0f;           // 0..1 of the tapped signal back to the start of the chain
    int fbTap = 0;                   // fbTapNames()
    bool fbHighPass = false;         // the feedback loses its lows, so a bass does not swamp the loop
    std::array<int, numRouteDsts> routeMask { routeDefault (0), routeDefault (1), routeDefault (2), routeDefault (3), routeDefault (4), routeDefault (5) };   // the custom layout
    std::array<int, 2> modAudio { 0, 0 };   // sourceNames(): a modulator sent into the custom layout as sound (an envelope as a comb filter's exciter)
    EnvParams amp;
    std::array<ModParams, numMod> mod;
    std::array<PerfParams, numPerf> perf;
    int remote = 0;                  // remoteNames(): the octave of keys that picks the performers' pattern
    std::array<TrackParams, numTrack> track;
    std::array<float, numMacro> macro {};
    std::array<SlotParams, numSlots> slot;

    // voices
    int voiceMode = 0;               // 0 poly, 1 mono, 2 legato
    int voices = 8;
    float glide = 0.0f;              // ms
    bool glideAlways = false;
    int unison = 1;
    float uniDetune = 0.2f, uniSpread = 0.6f, uniBlend = 0.7f;   // 0..1: up to 50 cents; how far apart left to right; the outer voices' level
    int harmony = 0;                 // harmonyNames()
    float uniPos = 0.0f;             // 0..1: the unison voices read the table at different places
    float uniPhase = 1.0f;           // 0..1: how far apart their cycles start (0 = together: a hard, phasey attack)
    bool uniWide = false;            // detune reaches an octave, not half a semitone
    float bendRange = 2.0f;          // semitones
    float pitch = 0.0f;              // semitones, the whole synth
    float pitchFine = 0.0f;          // cents, the whole synth
    bool glideOn = true;             // off: no glide, whatever the glide time
    float auxLevel = 1.0f;           // 0..1: the aux bus's push into every oscillator, on top of each one's own aux depth

    // a wind controller
    int wind = 0;                    // windNames(): auto notices breath arriving
    float breathLevel = 1.0f;        // how much the breath is the loudness (0 none, 1 all of it)
    float breathSmooth = 12.0f;      // ms
    float breathBright = 0.5f;       // while a wind controller plays: how far the breath opens the filter (0 none, 1 four octaves).
                                     // Only for a sound with no matrix row from Breath to the cutoff: one that has such a row keeps its own amount
    float lipVibrato = 35.0f;        // while a wind controller plays: cents of vibrato at full lip

    std::array<FxParams, numFx> fx;
    int fxRoute = 0;                 // fxRouteNames()
    float master = 0.0f;             // dB
    double bpm = 120.0;
    PadParams pad;                   // added later: read by the processor only
};

} // namespace skweepy::star
