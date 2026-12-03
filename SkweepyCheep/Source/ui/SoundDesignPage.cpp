#include "SoundDesignPage.h"

#include "../Parameters.h"

using namespace juce;

namespace skweepy::ui
{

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
    const int cellBig = 64;

    const auto knob = [this] (const String& paramId, const String& name, const String& tip, int size, Rectangle<int> r)
    {
        if (auto* c = add (kit.knob (paramId, name, tip, size), r))
            knobs.push_back (c);
    };

    // ---- row 1: the LFO -----------------------------------------------------------------------------------------
    int x = 16, y = 26;
    labels.push_back ({ "LFO", { 16.0f, 4.0f, 400.0f, 18.0f }, true });
    add (kit.toggle (id::lfoOn, "On", "Switches the LFO on. It moves the filter, pitch, volume, pulse width or the Growl, as set by the amounts."),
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
    knob (id::lfoToFm,     "Growl",   "How far the LFO moves the Growl: a growl that pulses with the LFO.", big, { x, y, cellBig, bigH });

    // ---- row 1, middle: what the mod wheel does (besides vibrato) --------------------------------------------
    {
        int wx = x + cellBig + 8;
        const int cellW = 54;
        labels.push_back ({ "MOD WHEEL", { (float) wx, 4.0f, 170.0f, 18.0f }, true });
        knob (id::modToLfo,    "LFO",    "How much of the LFO waits for the mod wheel: at 100 % the LFO is silent until the wheel is up.", small, { wx, y + 4, cellW, smallH });  wx += cellW;
        knob (id::modToCutoff, "Cutoff", "How far the mod wheel moves the filter (up to four octaves either way).", small, { wx, y + 4, cellW, smallH });  wx += cellW;
        knob (id::modToFm,     "Growl",  "How much Growl the mod wheel adds.", small, { wx, y + 4, cellW, smallH });
    }

    // ---- row 1, right: tone tools ---------------------------------------------------------------------------------
    int tx = designWidth - 16 - 3 * cellBig;
    labels.push_back ({ "TONE", { (float) tx, 4.0f, 300.0f, 18.0f }, true });
    knob (id::grit,     "Grit",   "Drive and wave-folding after the filter: from warm to growling.", big, { tx, y, cellBig, bigH });   tx += cellBig;
    knob (id::fmAmount, "Growl",  "Growl: a hidden sine bends every oscillator's phase, from a little shimmer to a snarl.", big, { tx, y, cellBig, bigH }); tx += cellBig;
    knob (id::fmRatio,  "Ratio",  "The Growl's pitch, as a multiple of the note: 1 and 2 stay sweet, odd and in-between ratios turn metallic.", big, { tx, y, cellBig, bigH });

    // ---- row 2, left: Breath & MIDI ---------------------------------------------------------------------------------
    const int y2 = y + bigH + 40;
    labels.push_back ({ "BREATH & MIDI", { 16.0f, (float) y2 - 22.0f, 400.0f, 18.0f }, true });
    {
        int bx = 16;
        const int menuW = 150;
        labels.push_back ({ "Breath in",  { (float) bx, (float) y2 + 2.0f,  menuW + 0.0f, 16.0f }, false });
        add (kit.menu (id::breathSource, "Which controller is your breath. Auto listens for breath (CC2), expression (CC11), volume (CC7) or "
                                         "aftertouch and uses whichever you send."), { bx, y2 + 20, menuW, 28 });
        labels.push_back ({ "Loudness",   { (float) bx, (float) y2 + 54.0f, menuW + 0.0f, 16.0f }, false });
        add (kit.menu (id::dynamics, "What sets the loudness: Breath, key Velocity, or Auto (breath as soon as a breath controller is heard, velocity otherwise)."),
             { bx, y2 + 72, menuW, 28 });
        labels.push_back ({ "MPE",        { (float) bx, (float) y2 + 106.0f, menuW + 0.0f, 16.0f }, false });
        add (kit.menu (id::mpeMode, "MPE: per-note bend and pressure from MPE controllers. Auto switches it on when one is detected."),
             { bx, y2 + 124, menuW, 28 });
        bx += menuW + 16;

        knob (id::breathCurve,  "Curve",    "Breath response. Below 1.00 the sound opens up with gentle breath; above 1.00 it needs more air.", big, { bx, y2, cellBig, bigH });  bx += cellBig;
        knob (id::breathSmooth, "Smooth",   "Smooths the breath signal. Higher is steadier, lower follows your breath faster.", big, { bx, y2, cellBig, bigH });                 bx += cellBig;
        knob (id::mpeBendRange, "MPE Bend", "Per-note pitch bend range for MPE controllers. 48 semitones is the MPE standard.", big, { bx, y2, cellBig, bigH });             bx += cellBig + 8;

        if (kit.display != nullptr)
            if (auto d = kit.display ("breathCurve"))
            {
                displays.push_back ({ "breathCurve", add (std::move (d), { bx, y2 - 20, 230, 172 }) });
            }

        bx += 230 + 24;
        add (kit.toggle (id::poly, "Poly", "Poly: angel II and the tongue play every key you hold, for chords; angel III follows the newest note. "
                                           "A wind controller still plays one legato line. Off: one note at a time, gliding between them."),
             { bx, y2 + 20, 110, 30 });
    }

    // ---- row 2, right: the output -------------------------------------------------------------------------------
    if (kit.display != nullptr)
        if (auto d = kit.display ("scope"))
        {
            const int sw = 400, sx = designWidth - 16 - sw;
            displays.push_back ({ "scope", add (std::move (d), { sx, y2 - 20, sw, designHeight - y2 + 8 }) });
        }
}

Component* SoundDesignPage::getDisplay (const String& name) const
{
    for (const auto& d : displays)
        if (d.first == name)
            return d.second;
    return nullptr;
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
