// Magpipes: the pad and the animator. Plain C++, no JUCE: the processor runs it on the audio thread, the screen draws with it.
//
// The pad has four corners. Each corner is a snapshot of the sixteen macro values. A macro that is linked to the pad is heard
// at the blend of its four corner values for the pad's position; a macro that is not linked is heard at its knob.
//   corner 1 at (0, 0)   weight (1 - x)(1 - y)
//   corner 2 at (1, 0)   weight x (1 - y)
//   corner 3 at (0, 1)   weight (1 - x) y
//   corner 4 at (1, 1)   weight x y
// The blend goes into the values the engine reads. The macro parameters themselves are never written.
//
// The animator moves the pad's position round one of twelve closed curves, at a free speed or a number of bars.
// Every curve is drawn in a square from -1 to 1 and then put on the pad (0 to 1), so it always stays on the pad.
#pragma once

#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace skweepy::star::anim
{

using Names = std::vector<std::string>;

inline constexpr int numCorners = 4;

// ---- the twelve curves ------------------------------------------------------------------------------------------------------------
enum Shape { shSquare = 0, shCircle, shTriangle, shLine, shS, shZigzag, shEight, shWeave, shFourPetals, shTwoRings, shSixPetals, shEightPetals, numShapes };
inline const Names& shapeNames()
{
    static const Names n { "Square", "Circle", "Triangle", "Line", "S", "Zigzag", "Figure Eight", "Weave", "Four Petals", "Two Rings", "Six Petals", "Eight Petals" };
    return n;
}

// Sync: Free uses the speed knob; the rest are a number of 4/4 bars for one lap of the curve.
inline const Names& syncNames()   { static const Names n { "Free", "1/4 Bar", "1/2 Bar", "1 Bar", "2 Bars", "4 Bars", "8 Bars", "16 Bars", "32 Bars" }; return n; }
inline constexpr int numSyncs = 9;
inline double syncBars (int sync)
{
    static const double bars[numSyncs] = { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
    return sync <= 0 || sync >= numSyncs ? 0.0 : bars[sync];
}

// Direction: round the curve, round it the other way, or forward one lap and back the next.
enum Direction { dirForward = 0, dirBackward, dirBackAndForth, numDirections };
inline const Names& directionNames()   { static const Names n { "Forward", "Backward", "Back and Forth" }; return n; }

// Mode: runs on (and keeps to the song's bars when synced and the host plays); starts again at each note; stands still.
enum Mode { modeFollow = 0, modeRetrigger, modeFreeze, numModes };
inline const Names& modeNames()   { static const Names n { "Follow", "Retrigger", "Freeze" }; return n; }

// Speed: the knob runs 0..1 from slow to fast; laps per second are 0.02 (one lap in 50 s) to 4, evenly in ratio (0.5 = 0.28 a second).
inline float lapsPerSecond (float knob)   { return 0.02f * std::pow (200.0f, std::min (1.0f, std::max (0.0f, knob))); }
inline float speedKnobFor (float laps)    { return std::log (std::max (0.02f, laps) / 0.02f) / std::log (200.0f); }

struct Point { float x = 0.0f, y = 0.0f; };

// A point on curve `shape` at t (0..1, one lap). t = 0 and t = 1 give the same point. The result is on the pad: 0..1 both ways.
inline Point curvePoint (int shape, double t)
{
    constexpr double pi = 3.14159265358979323846;
    t -= std::floor (t);
    const double a = 2.0 * pi * t;
    const double s = -std::cos (a);                             // -1 .. 1 .. -1: there and back, for the open shapes
    const auto tri = [] (double w) { return 1.0 - 2.0 * std::abs (w - 2.0 * std::floor ((w + 1.0) * 0.5)); };   // a triangle wave, period 2
    const auto rose = [a] (double r) { return std::array<double, 2> { r * std::cos (a), r * std::sin (a) }; };
    double u = 0.0, v = 0.0;
    switch (shape)
    {
        case shSquare:                                          // round the edge of the pad, from corner 1
        {
            const double e = t * 4.0;
            const int side = std::min (3, (int) e);
            const double f = 2.0 * (e - side) - 1.0;
            if (side == 0)      { u = f;   v = -1.0; }
            else if (side == 1) { u = 1.0; v = f; }
            else if (side == 2) { u = -f;  v = 1.0; }
            else                { u = -1.0; v = -f; }
            break;
        }
        case shCircle:      u = std::cos (a);  v = std::sin (a);  break;
        case shTriangle:                                        // corner 1, corner 2, the top's middle
        {
            static const double px[4] = { -1.0, 1.0, 0.0, -1.0 }, py[4] = { -1.0, -1.0, 1.0, -1.0 };
            const double e = t * 3.0;
            const int side = std::min (2, (int) e);
            const double f = e - side;
            u = px[side] + (px[side + 1] - px[side]) * f;  v = py[side] + (py[side + 1] - py[side]) * f;
            break;
        }
        case shLine:        u = s;  v = s;  break;              // corner 1 to corner 4 and back
        case shS:           u = std::sin (pi * s);  v = s;  break;
        case shZigzag:      u = s;  v = tri (2.0 * (s + 1.0));  break;
        case shEight:       u = std::sin (a);  v = std::sin (2.0 * a);  break;
        case shWeave:       u = std::sin (3.0 * a);  v = std::sin (2.0 * a);  break;
        case shFourPetals:  { const auto p = rose (std::cos (2.0 * a));  u = p[0];  v = p[1];  break; }
        case shTwoRings:                                        // a ring with a smaller ring inside it, in one line
        {
            const auto p = rose ((1.0 + 2.0 * std::cos (a)) / 3.0);
            u = (2.0 * p[0] - 23.0 / 24.0) / (25.0 / 24.0);  v = p[1];     // x runs from -1/24 to 1: centred
            break;
        }
        case shSixPetals:   { const auto p = rose (std::abs (std::cos (3.0 * a)));  u = p[0];  v = p[1];  break; }
        case shEightPetals: { const auto p = rose (std::cos (4.0 * a));  u = p[0];  v = p[1];  break; }
        default:            break;
    }
    const auto onPad = [] (double w) { return (float) std::min (1.0, std::max (0.0, 0.5 + 0.5 * w)); };
    return { onPad (u), onPad (v) };
}

// The blend of four corner values at (x, y).
inline float blend (float c1, float c2, float c3, float c4, float x, float y)
{
    return (1.0f - x) * (1.0f - y) * c1 + x * (1.0f - y) * c2 + (1.0f - x) * y * c3 + x * y * c4;
}

// What the animator is told, once per block.
struct Settings
{
    bool on = false;
    int shape = shSquare;
    float speed = 0.283f;            // laps per second, when Sync is Free
    int sync = 0;                    // syncNames()
    int direction = dirForward;
    int mode = modeFollow;
};

// Where the animator is. Audio thread only: no locks, no allocation.
class Animator
{
public:
    void reset()          { phase = 0.0; }

    // One block of `samples` samples. Returns where the pad is for this block (the block's start).
    // bpm: the tempo; ppq: the song position in beats at the block's start, or below 0 when the host is not playing.
    // firstNote / lastNote: the sample offset of the first and the last new note in the block (-1: none).
    // While the animator is off nothing moves and the next start is at the curve's start.
    Point step (const Settings& s, double sampleRate, int samples, double bpm, double ppq, int firstNote, int lastNote)
    {
        if (! s.on) { phase = 0.0;  return pointAt (s, 0.0); }
        const double laps = s.direction == dirBackAndForth ? 2.0 : 1.0;         // back and forth: forward one lap, back the next
        const double bars = syncBars (s.sync);
        const double beatsPerLap = bars * 4.0;
        const double seconds = bars > 0.0 ? beatsPerLap * 60.0 / std::max (1.0, bpm) : 1.0 / std::max (1.0e-3, (double) s.speed);
        const double perSample = 1.0 / (seconds * std::max (1.0, sampleRate));
        Point at;
        if (s.mode == modeFreeze)
            at = pointAt (s, phase);                                            // stands still
        else if (s.mode == modeRetrigger && firstNote >= 0)
        {
            at = pointAt (s, 0.0);                                              // a note starts it at the curve's start
            phase = wrap ((double) std::max (0, samples - std::max (0, lastNote)) * perSample, laps);
        }
        else if (s.mode == modeFollow && bars > 0.0 && ppq >= 0.0)
        {
            phase = wrap (ppq / beatsPerLap, laps);                             // keeps to the song's bars
            at = pointAt (s, phase);
            phase = wrap (phase + samples * perSample, laps);
        }
        else
        {
            at = pointAt (s, phase);
            phase = wrap (phase + samples * perSample, laps);
        }
        return at;
    }

    double phaseNow() const   { return phase; }      // laps done, 0..1 (back and forth: 0..2)

    // where phase p puts the pad, with the direction
    static Point pointAt (const Settings& s, double p)
    {
        double t = p - std::floor (p);
        if (s.direction == dirBackward)               t = 1.0 - t;
        else if (s.direction == dirBackAndForth)      { const double q = p - 2.0 * std::floor (p * 0.5);  t = q <= 1.0 ? q : 2.0 - q; }
        return curvePoint (s.shape, t);
    }

private:
    static double wrap (double p, double laps)   { p = std::fmod (p, laps);  return p < 0.0 ? p + laps : p; }
    double phase = 0.0;
};

} // namespace skweepy::star::anim
