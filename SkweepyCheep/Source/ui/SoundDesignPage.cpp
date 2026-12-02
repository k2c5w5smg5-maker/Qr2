#include "SoundDesignPage.h"

#include "../Parameters.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    String letter (int op)          { return String::charToString ((juce_wchar) ('A' + op)); }
}

SoundDesignPage::SoundDesignPage (Kit k) : kit (std::move (k))
{
    setOpaque (false);
    build();
}

SoundDesignPage::~SoundDesignPage() = default;

Component* SoundDesignPage::add (std::unique_ptr<Component> c, Rectangle<int> r)
{
    if (c == nullptr)
        return nullptr;

    auto* raw = c.get();
    addAndMakeVisible (*raw);
    placed.push_back ({ raw, r });
    owned.push_back (std::move (c));
    return raw;
}

void SoundDesignPage::build()
{
    // design coordinates inside the page (designWidth x designHeight)
    const int big = 44, small = 38;
    const int bigH = kit.knobHeight (big), smallH = kit.knobHeight (small);
    const int cellBig = 64, cellSmall = 58;

    const auto knob = [this] (const String& paramId, const String& name, const String& tip, int size, Rectangle<int> r)
    {
        if (auto* c = add (kit.knob (paramId, name, tip, size), r))
            knobs.push_back (c);
    };

    // ---- row 1: the LFO -----------------------------------------------------------------------------------------
    int x = 16, y = 26;
    labels.push_back ({ "LFO", { 16.0f, 4.0f, 400.0f, 18.0f }, true });
    add (kit.toggle (id::lfoOn, "On", "Switches the LFO on. It moves the filter, pitch, volume, pulse width or FM, as set by the four amounts."),
         { x, y + 6, 64, 30 });
    add (kit.menu (id::lfoShape, "The LFO's shape: Sine and Triangle glide, the saws ramp, Square jumps, Random picks a new level each cycle."),
         { x, y + 44, 122, 28 });
    add (kit.menu (id::lfoSync, "Free: the Rate knob sets the speed in Hz. A note length locks the LFO to the host's tempo (and to the bar while it plays)."),
         { x + 128, y + 44, 104, 28 });
    add (kit.toggle (id::lfoRetrigger, "Retrig", "With Sync on Free: each new note restarts the LFO's cycle."),
         { x + 76, y + 6, 92, 30 });
    x += 246;
    knob (id::lfoRate,     "Rate",    "LFO speed in Hz, used when Sync is Free.", big, { x, y, cellBig, bigH });                 x += cellBig;
    knob (id::lfoDelay,    "Delay",   "The LFO fades in over this time after each new note, like a player's vibrato.", big, { x, y, cellBig, bigH });  x += cellBig;
    knob (id::lfoToCutoff, "Cutoff",  "How far the LFO moves the filter cutoff (up to five octaves either way): the wobble.", big, { x, y, cellBig, bigH }); x += cellBig;
    knob (id::lfoToPitch,  "Pitch",   "How far the LFO moves the pitch (up to an octave either way).", big, { x, y, cellBig, bigH });        x += cellBig;
    knob (id::lfoToAmp,    "Volume",  "Tremolo depth: the LFO dips the volume.", big, { x, y, cellBig, bigH });                         x += cellBig;
    knob (id::lfoToPw,     "Pulse W", "How far the LFO sweeps the Square wave's pulse width.", big, { x, y, cellBig, bigH });             x += cellBig;
    knob (id::lfoToFm,     "FM",      "How far the LFO moves the FM amounts (the oscillators' FM and the FM bank's modulation).", big, { x, y, cellBig, bigH });

    // ---- row 1, middle: what the mod wheel does (besides vibrato) --------------------------------------------
    {
        int wx = x + cellBig + 8;
        const int cellW = 54;
        labels.push_back ({ "MOD WHEEL", { (float) wx, 4.0f, 170.0f, 18.0f }, true });
        knob (id::modToLfo,    "LFO",    "How much of the LFO waits for the mod wheel: at 100 % the LFO is silent until the wheel is up.", small, { wx, y + 4, cellW, smallH });  wx += cellW;
        knob (id::modToCutoff, "Cutoff", "How far the mod wheel moves the filter (up to four octaves either way).", small, { wx, y + 4, cellW, smallH });  wx += cellW;
        knob (id::modToFm,     "FM",     "How much FM the mod wheel adds (both the oscillators' FM and the FM bank).", small, { wx, y + 4, cellW, smallH });
    }

    // ---- row 1, right: tone tools ---------------------------------------------------------------------------------
    int tx = designWidth - 16 - 5 * cellBig;
    labels.push_back ({ "TONE", { (float) tx, 4.0f, 300.0f, 18.0f }, true });
    knob (id::grit,     "Grit",     "Drive and wave-folding after the filter: from warm to growling.", big, { tx, y, cellBig, bigH });   tx += cellBig;
    knob (id::fmAmount, "FM",       "A sine at FM Ratio times the note bends every oscillator's phase: from a little shimmer to metal.", big, { tx, y, cellBig, bigH }); tx += cellBig;
    knob (id::fmRatio,  "Ratio",    "The frequency of that FM sine, as a multiple of the note.", big, { tx, y, cellBig, bigH });      tx += cellBig;
    knob (oscParam (1, "Spread"), "Spread II",  "Gives the left angel (oscillator 2) a detuned twin, for width.", big, { tx, y, cellBig, bigH });  tx += cellBig;
    knob (oscParam (2, "Spread"), "Spread III", "Gives the right angel (oscillator 3) a detuned twin, for width.", big, { tx, y, cellBig, bigH });

    // ---- rows 2-5: the FM operators and the matrix ----------------------------------------------------------------
    const int gridY = y + bigH + 30;
    labels.push_back ({ "FM OPERATORS", { 16.0f, (float) gridY - 22.0f, 400.0f, 18.0f }, true });
    const int matrixX = 16 + 74 + 9 * cellSmall + 24;
    labels.push_back ({ "MODULATION  (row modulates column; the diagonal is feedback)", { (float) matrixX, (float) gridY - 22.0f, 520.0f, 18.0f }, true });

    const int rowH = (designHeight - gridY - 4) / numFmOperators;
    const char* suffixes[] = { "Ratio", "Offset", "Out", "Attack", "Decay", "Sustain", "Release", "Breath", "Key" };
    const char* names[]    = { "Ratio", "Offset", "Output", "Attack", "Decay", "Sustain", "Release", "Breath", "Key" };
    const char* tips[]     = {
        "Frequency as a multiple of the note (0 = a fixed frequency: use Offset).",
        "Hz added to the frequency (with Ratio 0, the operator's own fixed frequency: a body resonance).",
        "How loud this operator is heard. Leave modulators at 0.",
        "Attack of this operator's own envelope.",
        "Decay of this operator's own envelope.",
        "Sustain level of this operator's own envelope.",
        "Release of this operator's own envelope.",
        "How far breath (or velocity) scales this operator: on a modulator, blowing harder brightens the tone.",
        "Level change per octave above middle C (negative keeps high notes mellow)." };

    for (int op = 0; op < numFmOperators; ++op)
    {
        const int ry = gridY + op * rowH;
        labels.push_back ({ letter (op) + (op < 2 ? "   (angel II)" : "   (angel III)"), { 16.0f, (float) ry + 8.0f, 74.0f, 34.0f }, false });

        int cx = 16 + 74;
        for (int k = 0; k < 9; ++k, cx += cellSmall)
            knob (opParam (op, suffixes[k]), names[k], "Operator " + letter (op) + ": " + tips[k], small, { cx, ry, cellSmall, smallH });

        int mx = matrixX;
        for (int to = 0; to < numFmOperators; ++to, mx += cellSmall)
            knob (fmMatrixParam (op, to), op == to ? "Feedback" : letter (op) + " > " + letter (to),
                  op == to ? "Operator " + letter (op) + " modulates itself: from a sine toward a sawtooth, then noise."
                           : "How strongly operator " + letter (op) + " modulates operator " + letter (to) + ".",
                  small, { mx, ry, cellSmall, smallH });
    }

    // ---- the angels' FM switches, with a short how-to -------------------------------------------------------------
    const int hx = matrixX + 4 * cellSmall + 24;
    add (kit.toggle (oscParam (1, "Fm"), "Angel II FM", "Oscillator 2 plays operators A and B instead of its wave."), { hx, gridY + 4, 150, 30 });
    add (kit.toggle (oscParam (2, "Fm"), "Angel III FM", "Oscillator 3 plays operators C and D instead of its wave."), { hx, gridY + 40, 150, 30 });
    add (kit.toggle (id::poly, "Poly", "Poly: angel II and the tongue (the sampler) play every key you hold, for chords; angel III follows the newest note. "
                                       "A wind controller still plays one legato line. Off: one note at a time, gliding between them."), { hx + 170, gridY + 4, 110, 30 });
    // ---- grains: the sampler's granular mode ------------------------------------------------------------------
    const int gy = gridY + 84;
    labels.push_back ({ "GRAINS  (the tongue's sampler)", { (float) hx, (float) gy - 6.0f, 320.0f, 18.0f }, true });
    add (kit.toggle (id::grainOn, "Grains", "The sampler plays a cloud of short grains from the recording instead of playing it straight."),
         { hx, gy + 14, 110, 30 });
    const int gcell = 62;
    int gx = hx;
    knob (id::grainSize,    "Size",    "Grain length.", small, { gx, gy + 50, gcell, smallH });                                         gx += gcell;
    knob (id::grainDensity, "Density", "New grains per second.", small, { gx, gy + 50, gcell, smallH });                                gx += gcell;
    knob (id::grainSpray,   "Spray",   "How far each grain may start from the read position (a share of the marked region).", small, { gx, gy + 50, gcell, smallH });  gx += gcell;
    knob (id::grainPitch,   "Pitch",   "A random pitch spread for each grain, in semitones either way.", small, { gx, gy + 50, gcell, smallH }); gx += gcell;
    knob (id::grainScan,    "Scan",    "How fast the read position travels through the marked region: 1 is the recording's own speed, 0 freezes it, negative runs backwards.", small, { gx, gy + 50, gcell, smallH });
}

void SoundDesignPage::paint (Graphics& g)
{
    const float sx = (float) getWidth() / (float) designWidth, sy = (float) getHeight() / (float) designHeight;
    kit.background (g, getLocalBounds().toFloat());

    for (const auto& l : labels)
        kit.label (g, l.text, Rectangle<float> (l.r.getX() * sx, l.r.getY() * sy, l.r.getWidth() * sx, l.r.getHeight() * sy), l.heading);
}

void SoundDesignPage::resized()
{
    const float sx = (float) getWidth() / (float) designWidth, sy = (float) getHeight() / (float) designHeight;

    for (const auto& p : placed)
        p.c->setBounds (Rectangle<float> ((float) p.r.getX() * sx, (float) p.r.getY() * sy,
                                          (float) p.r.getWidth() * sx, (float) p.r.getHeight() * sy).toNearestInt());
}

} // namespace skweepy::ui
