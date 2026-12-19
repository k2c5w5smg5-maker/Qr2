// Magpipes: modulation drawn on the knobs, and connected by dragging. Every knob of the synth is an ArcKnob: round the dial, a
// coloured arc for each modulator that moves it, in the modulator's colour, from where the knob stands to where the modulator
// takes it at full swing. A small dot rides the arcs: where the newest note's value is now.
//
//   drag a modulator's tab onto a knob     the knob gets an arc, 25 % of its travel to start with
//   drag on an arc (the ring round a dial) sets how far it reaches, down through zero to the other side
//   right-click an arc                     remove it, turn it round, type an exact amount, scale it by a second source, ...
//   click a tab's handle                   "arms" that source: its arcs are bright and the others dim, and a click on a
//                                          knob connects it there. Click the handle again (or STOP) to put it down.
//
// Two engines lie behind the one gesture (StarAssign.h says which): a knob with a matrix destination gets a per-voice route, a row
// of the 32-row matrix, drawn as a solid arc; every other knob that turns smoothly gets a whole-synth route in the MAP, drawn as a
// dashed arc. Menus and switches take no route. Faders (ArcFader) show the same as thin bars at their side.
#pragma once

#include <array>
#include <cmath>

#include "StarUiBase.h"
#include "../StarAssign.h"

namespace skweepy::star::gui
{

// ---- the sources ----------------------------------------------------------------------------------------------------------------------
// A source is numbered as the matrix numbers it (Source in StarTypes.h: 1 Amp Env, 2..9 Mod 1 to 8, ...). The MAP's own two LFOs,
// which only whole-synth routes can use, come after them: numSources is LFO A, numSources + 1 is LFO B.
inline constexpr int numArcSources = numSources + skweepy::map::numLfos;

// what a source is called: a modulator by its kind ("LFO 5", "Env 3"), the others as the matrix names them
inline String sourceName (StarProcessor& p, int s)
{
    if (s >= sMod1 && s < sMod1 + numMod)
        return shortModType (jlimit (0, numModTypes - 1, whole (p.apvts, pid::mod (s - sMod1, "type")))) + " " + String (s - sMod1 + 1);
    if (s > sNone && s < numSources) return String (sourceNames()[(size_t) s]);
    if (s >= numSources && s - 1 < p.modMap.numSources()) return p.modMap.source (s - 1).name;
    return {};
}

// the colour of its kind, as the tabs show it
inline Colour sourceColour (StarProcessor& p, int s)
{
    if (s == sAmpEnv) return hue::envelope();
    if (s >= sMod1 && s < sMod1 + numMod) return hue::ofModType (whole (p.apvts, pid::mod (s - sMod1, "type")));
    if (s >= sPerf1 && s < sPerf1 + numPerf) return hue::performer();
    if (s >= sTrack1 && s < sTrack1 + numTrack) return hue::tracker();
    if (s >= sMacro1 && s < sMacro1 + numMacro) return hue::macro();
    if (s == sRandom1 || s == sRandom2) return hue::random();
    if (s > sNone && s < numSources) return hue::keys();
    return hue::plain();
}

// the drag that carries a source: its description names the source
inline String dragTextFor (int source)                     { return "magpipes-source:" + String (source); }
inline int sourceOfDrag (const var& description)
{
    const auto t = description.toString();
    return t.startsWith ("magpipes-source:") ? t.fromFirstOccurrenceOf (":", false, false).getIntValue() : 0;
}

// our handle: a small ring with a dot, the thing a source is dragged by
inline void drawHandle (Graphics& g, Rectangle<float> r, Colour c, bool lit)
{
    const float d = jmin (r.getWidth(), r.getHeight());
    const auto box = Rectangle<float> (d, d).withCentre (r.getCentre());
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (box.expanded (1.0f));
    if (lit)
    {
        g.setColour (c.withAlpha (0.35f));
        g.fillEllipse (box.expanded (2.5f));
        g.setColour (c);
        g.fillEllipse (box);
    }
    g.setColour (lit ? Colours::black.withAlpha (0.8f) : c);
    g.drawEllipse (box.reduced (d * 0.12f), jmax (1.0f, d * 0.11f));
    g.fillEllipse (Rectangle<float> (d * 0.30f, d * 0.30f).withCentre (box.getCentre()));
    // four short marks on the ring, like a sight: our own drawing
    for (int i = 0; i < 4; ++i)
    {
        const float a = MathConstants<float>::halfPi * (float) i, r0 = d * 0.36f, r1 = d * 0.5f;
        const auto cc = box.getCentre();
        g.drawLine (cc.x + r0 * std::sin (a), cc.y - r0 * std::cos (a), cc.x + r1 * std::sin (a), cc.y - r1 * std::cos (a), jmax (1.0f, d * 0.09f));
    }
}

// ---- the routes on a knob -------------------------------------------------------------------------------------------------------------
struct Arc
{
    int source = sNone;                // as above
    bool perVoice = true;              // a row of the matrix; false: a route of the MAP
    int index = -1;                    // the row (0..31) or the route (0..31)
    int dest = dNone;                  // the row's destination
    int param = -1;                    // the route's parameter (the MAP's number for it)
    float amount = 0.0f;               // the row's amount (-1..1, times destScale), or the route's (a share of the knob's travel)
    int via = sNone;                   // the row's "scaled by" source
    bool operator== (const Arc& o) const
    {
        return source == o.source && perVoice == o.perVoice && index == o.index && dest == o.dest && param == o.param && via == o.via && ! (amount < o.amount || o.amount < amount);
    }
};

// Every route there is, read once a frame (the editor's tick): the 32 matrix rows and the MAP's 32 routes. A knob asks for the
// ones that reach it. Message thread.
class Book
{
public:
    static constexpr int most = numSlots + skweepy::map::maxRoutes;
    explicit Book (StarProcessor& p) : proc (p)
    {
        for (int i = 0; i < numSlots; ++i)
        {
            src[(size_t) i] = p.apvts.getRawParameterValue (pid::slot (i, "src"));
            dst[(size_t) i] = p.apvts.getRawParameterValue (pid::slot (i, "dst"));
            amt[(size_t) i] = p.apvts.getRawParameterValue (pid::slot (i, "amt"));
            via[(size_t) i] = p.apvts.getRawParameterValue (pid::slot (i, "via"));
        }
        refresh();
    }
    // reads them again; true when anything changed
    bool refresh()
    {
        std::array<Arc, most> now {};
        int n = 0;
        for (int i = 0; i < numSlots; ++i)
        {
            if (src[(size_t) i] == nullptr || dst[(size_t) i] == nullptr || amt[(size_t) i] == nullptr) continue;
            const int s = roundToInt (src[(size_t) i]->load()), d = roundToInt (dst[(size_t) i]->load());
            if (s <= sNone || s >= numSources || d <= dNone || d >= numDests) continue;
            Arc a;
            a.source = s;  a.perVoice = true;  a.index = i;  a.dest = d;  a.amount = amt[(size_t) i]->load();
            a.via = via[(size_t) i] != nullptr ? roundToInt (via[(size_t) i]->load()) : 0;
            now[(size_t) n++] = a;
        }
        auto& m = proc.modMap;
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        {
            const auto v = m.route (r);
            if (v.kind != skweepy::map::mod || v.param < 0 || v.param >= m.numParams() || v.source < 0 || v.source + 1 >= numArcSources) continue;
            Arc a;
            a.source = v.source + 1;  a.perVoice = false;  a.index = r;  a.param = v.param;  a.amount = v.amount;
            now[(size_t) n++] = a;
        }
        bool same = n == count;
        for (int i = 0; i < n && same; ++i) same = now[(size_t) i] == arcs[(size_t) i];
        if (same) return false;
        arcs = now;  count = n;  ++rev;
        return true;
    }
    int revision() const                                   { return rev; }
    int size() const                                       { return count; }
    const Arc& operator[] (int i) const                    { return arcs[(size_t) i]; }
    // does this source reach anything (a row with a destination, or a route)
    bool uses (int source) const
    {
        for (int i = 0; i < count; ++i) if (arcs[(size_t) i].source == source) return true;
        return false;
    }
    // the routes that reach one knob: rows to its destination, routes to its parameter (those of `first` before the others)
    int on (int dest, int param, Arc* out, int room, int first = 0) const
    {
        int n = 0;
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < count; ++i)
            {
                const auto& a = arcs[(size_t) i];
                if ((first > 0 && a.source == first) != (pass == 0)) continue;
                if ((a.perVoice && dest != dNone && a.dest == dest) || (! a.perVoice && param >= 0 && a.param == param))
                {
                    if (n < room) out[n] = a;
                    ++n;
                }
            }
        return n;
    }
private:
    StarProcessor& proc;
    std::array<std::atomic<float>*, numSlots> src {}, dst {}, amt {}, via {};
    std::array<Arc, most> arcs {};
    int count = 0, rev = 0;
};

// ---- connecting a source to a parameter -----------------------------------------------------------------------------------------------
enum AssignResult { assignRefused = 0, assignPerVoice = 1, assignWholeSynth = 2 };
struct Outcome { int result = assignRefused;  int index = -1;  String why; };
inline constexpr float startDepth = -2.0f;                 // "the starting depth": an amount below -1 asks for 25 % of the knob's travel

inline RangedAudioParameter* rangedParam (StarProcessor& p, const String& id)   { return dynamic_cast<RangedAudioParameter*> (p.apvts.getParameter (id)); }

// can a source be dropped on this parameter at all, and if so which way
inline int routeKindFor (StarProcessor& p, const String& id)
{
    auto* prm = rangedParam (p, id);
    if (prm == nullptr) return assignRefused;
    if (assign::destOfParam (id.toStdString()) != dNone) return assignPerVoice;
    return dynamic_cast<AudioParameterFloat*> (prm) != nullptr && p.modMap.indexOf (id) >= 0 ? assignWholeSynth : assignRefused;
}

// a row's amount that moves the knob 25 % of its travel from where it stands (back from the top, if it stands that high)
inline float startingAmount (StarProcessor& p, const String& id)
{
    auto* prm = rangedParam (p, id);
    const auto t = assign::targetOf (id.toStdString());
    if (prm == nullptr || t.dest == dNone) return 0.25f;
    const float n = prm->getValue(), base = prm->convertFrom0to1 (n);
    const float a = n <= 0.75f ? assign::amountForTravel (t.dest, t.way, base, prm->convertFrom0to1 (n + 0.25f))
                               : assign::amountForTravel (t.dest, t.way, prm->convertFrom0to1 (n - 0.25f), base);
    return std::isfinite (a) && std::abs (a) > 1.0e-4f ? jlimit (-1.0f, 1.0f, std::abs (a)) : 0.25f;
}

// the 32 rows: which are free (no source or no destination), which holds a source and a destination already
inline int matrixRowWith (StarProcessor& p, int source, int dest)
{
    for (int i = 0; i < numSlots; ++i)
        if (whole (p.apvts, pid::slot (i, "src")) == source && whole (p.apvts, pid::slot (i, "dst")) == dest) return i;
    return -1;
}
inline bool matrixRowFree (StarProcessor& p, int i)         { return whole (p.apvts, pid::slot (i, "src")) == sNone || whole (p.apvts, pid::slot (i, "dst")) == dNone; }
inline int firstFreeRow (StarProcessor& p)
{
    for (int i = 0; i < numSlots; ++i) if (matrixRowFree (p, i)) return i;
    return -1;
}

// Connects a source to a parameter: the row that already has the pair, else the first free row (per voice); else a MAP route.
// A second drop of the same pair keeps the depth the player gave it, unless an amount is asked for.
inline Outcome assignSource (StarProcessor& p, int source, const String& id, float amount = startDepth)
{
    Outcome o;
    const int kind = routeKindFor (p, id);
    auto* prm = rangedParam (p, id);
    const String name = prm != nullptr ? prm->getName (40) : id;
    if (kind == assignRefused)
    {
        o.why = prm == nullptr ? "Nothing there to modulate."
                               : name + " is a menu or a switch: a modulator can only be dropped on a knob or a fader.";
        return o;
    }
    if (kind == assignPerVoice)
    {
        if (source <= sNone || source >= numSources) { o.why = sourceName (p, source) + " can only move a knob for the whole synth (it is not in the matrix)."; return o; }
        const int dest = assign::destOfParam (id.toStdString());
        int row = matrixRowWith (p, source, dest);
        const bool fresh = row < 0;
        if (fresh) row = firstFreeRow (p);
        if (row < 0)
        {
            o.why = "All 32 rows of the matrix are in use. Free one on the Matrix tab, then drop " + sourceName (p, source) + " again.";
            return o;
        }
        p.undoManager.beginNewTransaction ("Connect " + sourceName (p, source));
        if (fresh)
        {
            setParamValue (p.apvts, pid::slot (row, "amt"), 0.0f);           // silent while the row changes hands
            setParamValue (p.apvts, pid::slot (row, "via"), (float) sNone);
            setParamValue (p.apvts, pid::slot (row, "src"), (float) source);
            setParamValue (p.apvts, pid::slot (row, "dst"), (float) dest);
        }
        if (fresh || amount >= -1.0f)
            setParamValue (p.apvts, pid::slot (row, "amt"), amount >= -1.0f ? jlimit (-1.0f, 1.0f, amount) : startingAmount (p, id));
        o.result = assignPerVoice;  o.index = row;
        return o;
    }
    if (source <= sNone || source - 1 >= p.modMap.numSources()) { o.why = "That is not a modulation source."; return o; }
    auto& m = p.modMap;
    const int param = m.indexOf (id);
    const int r = m.addModRoute (source - 1, param, amount >= -1.0f ? amount : 0.25f);
    if (r < 0) { o.why = "The MAP has no free route left (it holds 32, shared with MIDI learn). Remove one, then drop again.";  return o; }
    if (amount >= -1.0f) m.setAmount (r, amount);
    o.result = assignWholeSynth;  o.index = r;
    return o;
}

// the routes on one parameter, read from the parameters and the MAP now (the Book is a frame old)
inline std::vector<Arc> arcsOn (StarProcessor& p, const String& id)
{
    std::vector<Arc> v;
    const int dest = assign::destOfParam (id.toStdString());
    if (dest != dNone)
        for (int i = 0; i < numSlots; ++i)
        {
            const int s = whole (p.apvts, pid::slot (i, "src"));
            if (s > sNone && whole (p.apvts, pid::slot (i, "dst")) == dest)
                v.push_back ({ s, true, i, dest, -1, real (p.apvts, pid::slot (i, "amt")), whole (p.apvts, pid::slot (i, "via")) });
        }
    const int param = p.modMap.indexOf (id);
    for (int r = 0; r < skweepy::map::maxRoutes && param >= 0; ++r)
    {
        const auto q = p.modMap.route (r);
        if (q.kind == skweepy::map::mod && q.param == param) v.push_back ({ q.source + 1, false, r, dNone, param, q.amount, sNone });
    }
    return v;
}

inline void setArcAmount (StarProcessor& p, const Arc& a, float amount)
{
    amount = jlimit (-1.0f, 1.0f, amount);
    if (a.perVoice) setParamValue (p.apvts, pid::slot (a.index, "amt"), amount);
    else            p.modMap.setAmount (a.index, amount);
}
inline void removeArc (StarProcessor& p, const Arc& a)
{
    if (! a.perVoice) { p.modMap.removeRoute (a.index);  return; }
    p.undoManager.beginNewTransaction ("Remove a matrix row");
    for (const char* w : { "amt", "via", "src", "dst" }) setParamValue (p.apvts, pid::slot (a.index, w), 0.0f);
}
inline void setArcVia (StarProcessor& p, const Arc& a, int via)   { if (a.perVoice) setParamValue (p.apvts, pid::slot (a.index, "via"), (float) jlimit (0, numSources - 1, via)); }
// moves a row to another, free, row (the order of the rows means nothing to the sound: this only tidies the list)
inline bool moveArcToRow (StarProcessor& p, const Arc& a, int row)
{
    if (! a.perVoice || row == a.index || ! isPositiveAndBelow (row, (int) numSlots) || ! matrixRowFree (p, row)) return false;
    p.undoManager.beginNewTransaction ("Move a matrix row");
    setParamValue (p.apvts, pid::slot (row, "amt"), 0.0f);
    setParamValue (p.apvts, pid::slot (row, "via"), (float) a.via);
    setParamValue (p.apvts, pid::slot (row, "src"), (float) a.source);
    setParamValue (p.apvts, pid::slot (row, "dst"), (float) a.dest);
    setParamValue (p.apvts, pid::slot (row, "amt"), a.amount);
    for (const char* w : { "amt", "via", "src", "dst" }) setParamValue (p.apvts, pid::slot (a.index, w), 0.0f);
    return true;
}

// where the knob stands with this route at full swing, as a share of its travel (0..1, not limited here)
inline float arcEnd (RangedAudioParameter& prm, const String& id, const Arc& a)
{
    const float n = prm.getValue();
    if (! a.perVoice) return n + a.amount;
    const auto t = assign::targetOf (id.toStdString());
    const float lo = jmin (prm.getNormalisableRange().start, prm.getNormalisableRange().end), hi = jmax (prm.getNormalisableRange().start, prm.getNormalisableRange().end);
    const float to = assign::travelOf (t.dest, t.way, a.amount, prm.convertFrom0to1 (n));
    if (! std::isfinite (to)) return n;
    if (to <= lo) return 0.0f - (lo - to) / jmax (1.0e-6f, hi - lo);
    if (to >= hi) return 1.0f + (to - hi) / jmax (1.0e-6f, hi - lo);
    return prm.getNormalisableRange().convertTo0to1 (to);
}

// how much amount drags the arc across the knob's whole travel (so a drag as long as the knob turns covers its range)
inline float amountPerTravel (RangedAudioParameter& prm, const String& id, bool perVoice)
{
    if (! perVoice) return 1.0f;
    const auto t = assign::targetOf (id.toStdString());
    const auto& r = prm.getNormalisableRange();
    const float a = std::abs (assign::amountForTravel (t.dest, t.way, r.start, r.end));
    return std::isfinite (a) && a > 1.0e-4f ? a : 1.0f;
}

// ---- what the frame does for the knobs: the Book, the armed source, a word to the player ------------------------------------------------
// The editor's frame is one of these; a knob finds it by looking up its parents.
class ArcHost
{
public:
    explicit ArcHost (StarProcessor& p) : book (p), arcProc (p)  {}
    virtual ~ArcHost() = default;
    Book book;
    int armedSource() const                                { return armed; }
    // arms a source (again: puts it down)
    void arm (int source)
    {
        armed = source == armed || source <= sNone || source >= numArcSources ? 0 : source;
        if (armed > 0) say ("Connecting " + sourceName (arcProc, armed) + ": click any knob to give it an arc. Click its handle again, or STOP, when done.", true);
        else say ({}, false);
    }
    // a source dropped (or clicked, armed) on a parameter: connected, and the player is told where, or why not
    Outcome connect (int source, const String& id, float amount = startDepth)
    {
        auto o = assignSource (arcProc, source, id, amount);
        book.refresh();
        if (o.result == assignRefused) say (o.why, false);
        else
        {
            auto* prm = rangedParam (arcProc, id);
            say (sourceName (arcProc, source) + " moves " + (prm != nullptr ? prm->getName (40) : id)
                 + (o.result == assignPerVoice ? ", each note on its own (matrix row " + String (o.index + 1) + "). Drag the arc to set how far."
                                                : ", the whole synth at once (MAP). Drag the arc to set how far."), armed > 0);
        }
        return o;
    }
    String message() const                                 { return words; }
    virtual void showMatrix() {}                           // "show on the Matrix tab"
protected:
    // the words the frame shows; `lasting`: until the next words, else for a few seconds
    virtual void say (const String& text, bool lasting)    { words = text;  ignoreUnused (lasting); }
    int armed = 0;
    String words;
    StarProcessor& arcProc;
};

// ---- the words the frame shows while a source is armed, or after a drop (over the pattern keys, for a few seconds) ----------------------
class AssignBar final : public Component
{
public:
    AssignBar()
    {
        stop.setButtonText ("STOP");
        stop.onClick = [this] { if (onStop) onStop(); };
        addChildComponent (stop);
    }
    std::function<void()> onStop;
    void show (const String& text, Colour c, bool armedNow)
    {
        words = text;  colour = c;
        stop.setVisible (armedNow);
        setVisible (text.isNotEmpty());
        repaint();
    }
    void resized() override                                { stop.setBounds (getLocalBounds().removeFromRight (64).reduced (4, 2)); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colour (0xf20a0f14));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (colour.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (0.6f), r.getHeight() * 0.5f, 1.2f);
        drawHandle (g, Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getX() + 14.0f, r.getCentreY() }), colour, true);
        g.setColour (Colours::white);
        g.setFont (thin (13.0f));
        g.drawFittedText (words, getLocalBounds().withTrimmedLeft (28).withTrimmedRight (stop.isVisible() ? 70 : 12), Justification::centredLeft, 1, 0.8f);
    }
private:
    String words;
    Colour colour { hue::plain() };
    TextButton stop;
};

// ---- what an ArcKnob and an ArcFader share: the routes on one parameter, dropping, the armed click, the arc's menu --------------------
class ArcControl : public Component, public DragAndDropTarget, private Timer
{
public:
    ArcControl (StarProcessor& p, const String& paramId) : proc (p), id (paramId), prm (rangedParam (p, paramId))
    {
        dest = assign::destOfParam (id.toStdString());
        param = p.modMap.indexOf (id);
        kind = routeKindFor (p, id);
        startTimerHz (20);
    }
    ~ArcControl() override                                 { letGoOfArc(); }
    const String& paramId() const                          { return id; }
    // can it take a modulator at all (a knob that is not a parameter's, or one that only counts, cannot)
    bool takesModulation() const                           { return kind != assignRefused; }

    // the routes on it, as the frame read them this frame (or read now, with no frame round it)
    // The armed source's come first, so they are among those drawn.
    int arcs (Arc* out, int room) const
    {
        int n = 0;
        if (auto* h = host()) n = h->book.on (dest, param, out, room, h->armedSource());
        else
        {
            const auto v = arcsOn (proc, id);
            for (int i = 0; i < jmin (room, (int) v.size()); ++i) out[i] = v[(size_t) i];
            n = (int) v.size();
        }
        return n;
    }
    // where the knob is heard now: its value with the whole-synth routes and the newest note's per-voice ones, as a share of its travel
    float heardNow() const
    {
        if (prm == nullptr) return 0.0f;
        float v = prm->convertFrom0to1 (prm->getValue());
        Arc a[4];
        const int n = arcs (a, 4);
        bool mapped = false, voiced = false;
        for (int i = 0; i < jmin (n, 4); ++i) { mapped = mapped || ! a[i].perVoice;  voiced = voiced || a[i].perVoice; }
        if (n > 4) mapped = voiced = true;
        if (mapped && param >= 0) v = proc.modMap.heardValue (param);
        if (voiced && dest != dNone) v = assign::applyDest (assign::wayOf (id.toStdString()), proc.getDestNow (dest), v);
        const auto& r = prm->getNormalisableRange();
        return r.convertTo0to1 (jlimit (jmin (r.start, r.end), jmax (r.start, r.end), v));
    }

    // a source dropped on it (the check tool drops this way too)
    Outcome takeDrop (int source, float amount = startDepth)
    {
        hover = 0;
        repaint();
        if (auto* h = host()) return h->connect (source, id, amount);
        return assignSource (proc, source, id, amount);
    }

    // the menu of an arc: what each item does (the check tool calls these too)
    enum MenuItem { itemRemove = 1, itemInvert, itemExact, itemMatrix, itemHalf, itemDouble, itemVia0 = 100, itemRow0 = 200 };
    void menuAction (const Arc& a, int item, float exact = 0.0f)
    {
        if (item == itemRemove)      removeArc (proc, a);
        else if (item == itemInvert) setArcAmount (proc, a, -a.amount);
        else if (item == itemHalf)   setArcAmount (proc, a, a.amount * 0.5f);
        else if (item == itemDouble) setArcAmount (proc, a, a.amount * 2.0f);
        else if (item == itemExact)  setArcAmount (proc, a, exact);
        else if (item == itemMatrix) { if (auto* h = host()) h->showMatrix(); }
        else if (item >= itemRow0 && item < itemRow0 + numSlots) moveArcToRow (proc, a, item - itemRow0);
        else if (item >= itemVia0 && item < itemVia0 + numSources) setArcVia (proc, a, item - itemVia0);
        refreshHost();
        repaint();
    }

    // DragAndDropTarget
    bool isInterestedInDragSource (const SourceDetails& d) override   { return takesModulation() && isEnabled() && sourceOfDrag (d.description) > 0; }
    void itemDragEnter (const SourceDetails& d) override               { hover = sourceOfDrag (d.description);  repaint(); }
    void itemDragExit (const SourceDetails&) override                  { hover = 0;  repaint(); }
    void itemDropped (const SourceDetails& d) override                 { takeDrop (sourceOfDrag (d.description)); }

protected:
    ArcHost* host() const                                  { return findParentComponentOfClass<ArcHost>(); }
    void refreshHost()                                     { if (auto* h = host()) h->book.refresh(); }
    int armed() const                                      { if (auto* h = host()) return h->armedSource();  return 0; }
    // an arc's colour: bright for the armed source, dim for the others while one is armed
    Colour arcColour (const Arc& a) const
    {
        const int s = armed();
        const auto c = sourceColour (proc, a.source);
        return s <= 0 ? c : (a.source == s ? c.brighter (0.25f) : c.withMultipliedAlpha (0.28f));
    }

    // a click (no drag) on the control while a source is armed connects it
    bool clickedArmed()
    {
        const int s = armed();
        if (s <= 0 || ! takesModulation() || proc.modMap.isPicking()) return false;
        takeDrop (s);
        return true;
    }

    // dragging an arc: grab, move by pixels (up is more), let go
    void grabArc (const Arc& a)
    {
        letGoOfArc();
        grabbed = a;  grabbedAt = a.amount;  holding = true;
        if (a.perVoice)
            if ((held = rangedParam (proc, pid::slot (a.index, "amt"))) != nullptr) held->beginChangeGesture();
    }
    void dragArc (float pixelsUp, bool fine)
    {
        if (! holding || prm == nullptr) return;
        const float per = amountPerTravel (*prm, id, grabbed.perVoice);
        const float a = jlimit (-1.0f, 1.0f, grabbedAt + pixelsUp / (fine ? 1000.0f : 200.0f) * per);
        if (grabbed.perVoice && held != nullptr) held->setValueNotifyingHost (held->convertTo0to1 (a));
        else if (! grabbed.perVoice) proc.modMap.setAmount (grabbed.index, a);
        grabbed.amount = a;
        refreshHost();
        repaint();
    }
    void letGoOfArc()
    {
        if (held != nullptr) held->endChangeGesture();
        held = nullptr;  holding = false;
    }

    void showArcMenu (const Arc& a)
    {
        PopupMenu m;
        const String what = sourceName (proc, a.source) + String::fromUTF8 (" \xe2\x86\x92 ") + (prm != nullptr ? prm->getName (40) : id);
        m.addSectionHeader (what + (a.perVoice ? "  (per voice, row " + String (a.index + 1) + ")" : "  (whole synth, MAP)"));
        m.addItem (itemInvert, "Turn it round (" + amountText (-a.amount) + ")");
        m.addItem (itemHalf, "Half as far");
        m.addItem (itemDouble, "Twice as far", std::abs (a.amount) < 0.999f);
        m.addItem (itemExact, "Exact amount...");
        if (a.perVoice)
        {
            PopupMenu via;
            for (int s = 0; s < numSources; ++s) via.addItem (itemVia0 + s, s == 0 ? String ("Nothing (full depth)") : sourceName (proc, s), true, a.via == s);
            m.addSubMenu ("Scaled by", via);
            PopupMenu rows;
            for (int r = 0; r < numSlots; ++r) if (r != a.index && matrixRowFree (proc, r)) rows.addItem (itemRow0 + r, "Row " + String (r + 1));
            m.addSubMenu ("Move to row", rows, rows.getNumItems() > 0);
            m.addItem (itemMatrix, "Show on the Matrix tab");
        }
        m.addSeparator();
        m.addItem (itemRemove, "Remove");
        SafePointer<ArcControl> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe, a] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == itemExact) safe->askExact (a);
            else safe->menuAction (a, r);
        });
    }
    void askExact (const Arc& a)
    {
        auto* w = new AlertWindow ("Exact amount", "How far, in percent (-100 to 100):", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("amount", String (roundToInt (a.amount * 100.0f)));
        w->addButton ("Set", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        SafePointer<ArcControl> safe (this);
        w->enterModalState (true, ModalCallbackFunction::create ([safe, w, a] (int r)
        {
            if (safe != nullptr && r == 1) safe->menuAction (a, itemExact, w->getTextEditorContents ("amount").retainCharacters ("-0123456789.").getFloatValue() / 100.0f);
        }), true);
    }
    static String amountText (float a)                     { const int p = roundToInt (a * 100.0f);  return (p > 0 ? "+" : "") + String (p) + " %"; }

    StarProcessor& proc;
    const String id;
    RangedAudioParameter* prm = nullptr;
    int dest = dNone, param = -1, kind = assignRefused;
    int hover = 0;                                         // a source held over it
    Arc grabbed;
    bool holding = false;
    float grabbedAt = 0.0f;
    RangedAudioParameter* held = nullptr;

private:
    // a few times a second: draw again when the routes, the armed source or the dot have moved
    void timerCallback() override
    {
        if (! isShowing()) return;
        auto* h = host();
        const int rev = h != nullptr ? h->book.revision() : 0, arm = armed();
        Arc a[1];
        const bool any = arcs (a, 1) > 0;
        const float now = any ? heardNow() : -1.0f;
        if (rev != seenRev || arm != seenArm || std::abs (now - seenNow) > 0.002f)
        {
            seenRev = rev;  seenArm = arm;  seenNow = now;
            repaint();
        }
    }
    int seenRev = -1, seenArm = -1;
    float seenNow = -2.0f;
};

// ---- a knob with its arcs: the dial, a ring for the arcs round it, the name under it -----------------------------------------------------
// The same surface as bass::ui::Knob (slider, setLabel, setTooltip, valueText, onGesture, paramId), so every page builds it the same way.
class ArcKnob final : public ArcControl
{
public:
    static constexpr int drawn = 3;                        // arcs drawn; more are counted
    ArcKnob (StarProcessor& p, const String& paramId, const String& name) : ArcControl (p, paramId), label (name)
    {
        slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        slider.setMouseDragSensitivity (180);
        slider.addMouseListener (this, false);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart = [this] { if (onGesture) onGesture(); };
        addAndMakeVisible (slider);
        if (p.apvts.getParameter (id) != nullptr) attachment = std::make_unique<APVTS::SliderAttachment> (p.apvts, id, slider);
        else slider.setEnabled (false);
    }
    void setTooltip (const String& t)                      { slider.setTooltip (t); }
    void setLabel (const String& t)                        { label = t;  repaint(); }
    const String& getLabel() const                         { return label; }
    std::function<String()> valueText;                     // when the plain parameter text is not what should show
    std::function<void()> onGesture;
    // a picture drawn in the dial's cap, over the knob (the oscillator's wave in its Position knob): given the cap's circle and
    // where the knob points (radians, as the dial counts them)
    std::function<void (Graphics&, Rectangle<float>, float)> capPicture;
    Slider slider;

    // the dial's cap and bezel, as the look draws them inside the slider: the circle a cap picture may cover
    Rectangle<float> capCircle() const
    {
        const auto s = slider.getBounds().toFloat();
        const float d = jmin (s.getWidth(), s.getHeight());
        const float th = jlimit (1.8f, 4.5f, d * 0.058f);
        const float ra = d * 0.5f - th * 1.25f - 0.5f;
        const float rc = ra - th * 0.5f - jmax (2.2f, d * 0.07f);
        return Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (s.getCentre());
    }
    void paintOverChildren (Graphics& g) override
    {
        if (! capPicture) return;
        const auto rp = slider.getRotaryParameters();
        const float u = (float) slider.valueToProportionOfLength (slider.getValue());
        capPicture (g, capCircle(), rp.startAngleRadians + jlimit (0.0f, 1.0f, u) * (rp.endAngleRadians - rp.startAngleRadians));
    }

    // the dial's square (the slider), and the ring round it where the arcs are drawn
    Rectangle<int> dialSquare() const
    {
        const auto a = dialArea();
        const int s = jmin (a.getWidth(), a.getHeight());
        return a.withSizeKeepingCentre (s, s);
    }
    int ringWidth() const                                  { return jlimit (5, 7, roundToInt ((float) dialSquare().getWidth() * 0.1f)); }
    float arcThickness() const                             { return ringWidth() >= 7 ? 2.0f : 1.6f; }
    float dialRadius() const                               { return (float) slider.getWidth() * 0.5f; }
    float arcRadius (int j) const                          { return dialRadius() + 0.6f + arcThickness() * 0.5f + (float) j * (arcThickness() + 0.3f); }
    // which arc a point of the ring is on (the nearest of those drawn), or -1
    int arcAt (Point<float> at) const
    {
        Arc a[drawn];
        const int n = jmin (drawn, arcs (a, drawn));
        if (n == 0) return -1;
        const float d = at.getDistanceFrom (slider.getBounds().toFloat().getCentre());
        if (d < dialRadius() - 3.0f || d > dialRadius() + (float) ringWidth() + 4.0f) return -1;
        int best = 0;
        for (int j = 1; j < n; ++j) if (std::abs (d - arcRadius (j)) < std::abs (d - arcRadius (best))) best = j;
        return best;
    }
    // for the check tool: grabs arc j as a press on the ring would, drags it up by some pixels, lets go
    bool dragArcForTests (int j, float pixelsUp)
    {
        Arc a[drawn];
        if (j < 0 || j >= jmin (drawn, arcs (a, drawn))) return false;
        grabArc (a[j]);  dragArc (pixelsUp, false);  letGoOfArc();
        return true;
    }
    bool clickForTests()                                   { return clickedArmed(); }
    float dotForTests() const                              { return heardNow(); }

    void resized() override
    {
        const int ring = ringWidth();
        slider.setBounds (dialSquare().reduced (ring));
    }
    void lookAndFeelChanged() override                     { resized();  repaint(); }
    void parentHierarchyChanged() override                 { resized(); }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const bool live = slider.isMouseOverOrDragging() && slider.isEnabled();
        g.setColour (pal.label.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.45f));
        g.setFont (thin ((float) jmin (12, labelHeight() - 1)));
        g.drawFittedText (live ? (valueText ? valueText() : paramText (proc.apvts, id)) : label, getLocalBounds().removeFromBottom (labelHeight()).expanded (6, 0), Justification::centred, 1, 0.75f);
        paintArcs (g);
    }

    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.eventComponent != this) return;              // the dial: it turns, as any knob
        const int j = arcAt (e.position);
        if (j < 0) return;
        Arc a[drawn];
        arcs (a, drawn);
        if (e.mods.isPopupMenu()) { showArcMenu (a[j]);  return; }
        grabArc (a[j]);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (e.eventComponent != this || ! holding) return;
        dragArc ((float) -e.getDistanceFromDragStartY() + (float) e.getDistanceFromDragStartX() * 0.5f, e.mods.isShiftDown());
    }
    void mouseUp (const MouseEvent& e) override
    {
        const bool wasHolding = holding;
        letGoOfArc();
        if (! wasHolding && e.mouseWasClicked() && ! e.mods.isPopupMenu()) clickedArmed();
    }

private:
    int labelHeight() const                                { return jlimit (11, 15, getHeight() / 5); }
    Rectangle<int> dialArea() const                        { return getLocalBounds().withTrimmedBottom (labelHeight()); }

    void paintArcs (Graphics& g)
    {
        if (prm == nullptr) return;
        float start = 0.0f, end = 0.0f;
        { const auto rp = slider.getRotaryParameters();  start = rp.startAngleRadians;  end = rp.endAngleRadians; }
        const auto c = slider.getBounds().toFloat().getCentre();
        const auto angleOf = [&] (float u) { return start + jlimit (0.0f, 1.0f, u) * (end - start); };
        const int s = armed();
        if (hover > 0 || (s > 0 && takesModulation()))     // a source held over it, or armed: the ring shows it can take one
        {
            const auto col = sourceColour (proc, hover > 0 ? hover : s);
            const float rr = dialRadius() + (float) ringWidth() * 0.5f;
            g.setColour (col.withAlpha (hover > 0 ? 0.32f : 0.10f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, (float) ringWidth());
        }
        Arc a[drawn];
        const int n = arcs (a, drawn);
        const float base = prm->getValue(), th = arcThickness();
        for (int j = jmin (drawn, n); --j >= 0;)
        {
            const auto col = arcColour (a[j]);
            const float to = arcEnd (*prm, id, a[j]), r = arcRadius (j);
            const float a0 = angleOf (jmin (base, to)), a1 = angleOf (jmax (base, to));
            if (a1 - a0 < 0.04f)                             // no depth (yet): a short mark where it starts
            {
                const float m = angleOf (base);
                g.setColour (col);
                g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre ({ c.x + r * std::sin (m), c.y - r * std::cos (m) }));
                continue;
            }
            Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
            g.setColour (Colours::black.withAlpha (0.7f));       // a dark bed, so the arc reads apart from the dial's own light
            g.strokePath (p, PathStrokeType (th + 1.4f, PathStrokeType::curved, PathStrokeType::butt));
            g.setColour (col);
            if (a[j].perVoice) g.strokePath (p, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::butt));
            else                                             // a whole-synth route: dashed
            {
                Path dashed;
                const float dash[] = { 3.2f, 2.0f };
                PathStrokeType (th, PathStrokeType::curved, PathStrokeType::butt).createDashedStroke (dashed, p, dash, 2);
                g.fillPath (dashed);
            }
            // a small cap where it ends, so the direction shows
            const float e = angleOf (to);
            g.fillEllipse (Rectangle<float> (3.2f, 3.2f).withCentre ({ c.x + r * std::sin (e), c.y - r * std::cos (e) }));
        }
        if (n > drawn)                                     // the fourth and later: a count
        {
            g.setColour (Colours::white.withAlpha (0.85f));
            g.setFont (strong (9.0f));
            const auto sq = dialSquare();
            g.drawText ("+" + String (n - drawn), Rectangle<int> (sq.getRight() - 16, sq.getY() - 1, 18, 10), Justification::centredRight);
        }
        if (n > 0)                                         // where the knob is heard now: a dot riding the arcs
        {
            const float now = heardNow();
            if (std::abs (now - base) > 0.002f)
            {
                const float m = angleOf (now), r = arcRadius (0);
                const Point<float> at (c.x + r * std::sin (m), c.y - r * std::cos (m));
                g.setColour (Colours::black.withAlpha (0.6f));
                g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (at));
                g.setColour (Colours::white);
                g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (at));
            }
        }
    }

    String label;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// ---- a fader with its routes: thin bars at its side, one for each route, from the fader's value to where the route takes it -----------
// The same surface as bass::ui::LineSlider (slider, setTooltip, labelWidth).
class ArcFader final : public ArcControl
{
public:
    static constexpr int drawn = 3, side = 9;              // bars drawn; the width kept for them beside the groove
    ArcFader (StarProcessor& p, const String& paramId, const String& name, bool vertical = false) : ArcControl (p, paramId), label (name), upright (vertical)
    {
        slider.setSliderStyle (vertical ? Slider::LinearVertical : Slider::LinearHorizontal);
        slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        slider.addMouseListener (this, false);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);
        if (p.apvts.getParameter (id) != nullptr) attachment = std::make_unique<APVTS::SliderAttachment> (p.apvts, id, slider);
    }
    void setTooltip (const String& t)                      { slider.setTooltip (t); }
    int labelWidth = 74;
    Slider slider;
    bool dragBarForTests (int j, float pixelsUp)
    {
        Arc a[drawn];
        if (j < 0 || j >= jmin (drawn, arcs (a, drawn))) return false;
        grabArc (a[j]);  dragArc (pixelsUp, false);  letGoOfArc();
        return true;
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (upright) slider.setBounds (r.withTrimmedBottom (14).withTrimmedRight (side));
        else         slider.setBounds (r.withTrimmedLeft (labelWidth).withTrimmedBottom (side));
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const bool live = slider.isMouseOverOrDragging();
        g.setColour (pal.label.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.45f));
        g.setFont (labelFont (pal, 12.0f));
        const auto text = live ? paramText (proc.apvts, id) : labelText (pal, label);
        if (upright) g.drawFittedText (text, getLocalBounds().removeFromBottom (14).expanded (10, 0), Justification::centred, 1, 0.75f);
        else         g.drawFittedText (text, getLocalBounds().removeFromLeft (labelWidth - 4), Justification::centredLeft, 1, 0.75f);
        paintBars (g);
    }
    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        const int j = barAt (e.position);
        if (j < 0) return;
        Arc a[drawn];
        arcs (a, drawn);
        if (e.mods.isPopupMenu()) { showArcMenu (a[j]);  return; }
        grabArc (a[j]);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (e.eventComponent != this || ! holding) return;
        dragArc (upright ? (float) -e.getDistanceFromDragStartY() : (float) e.getDistanceFromDragStartX(), e.mods.isShiftDown());
    }
    void mouseUp (const MouseEvent& e) override
    {
        const bool wasHolding = holding;
        letGoOfArc();
        if (! wasHolding && e.mouseWasClicked() && ! e.mods.isPopupMenu()) clickedArmed();
    }

private:
    // where a share of the travel lies along the fader, in this component
    float along (float u) const
    {
        if (prm == nullptr) return 0.0f;
        const double v = (double) prm->convertFrom0to1 (jlimit (0.0f, 1.0f, u));
        return (float) slider.getPositionOfValue (v) + (float) (upright ? slider.getY() : slider.getX());
    }
    Rectangle<float> barLane (int j) const
    {
        const auto s = slider.getBounds().toFloat();
        return upright ? Rectangle<float> (s.getRight() + 1.0f + (float) j * 2.8f, s.getY(), 2.0f, s.getHeight())
                       : Rectangle<float> (s.getX(), s.getBottom() + 1.0f + (float) j * 2.8f, s.getWidth(), 2.0f);
    }
    int barAt (Point<float> at) const
    {
        Arc a[drawn];
        const int n = jmin (drawn, arcs (a, drawn));
        for (int j = 0; j < n; ++j) if (barLane (j).expanded (1.5f).contains (at)) return j;
        return n > 0 && (upright ? at.x > (float) slider.getRight() : at.y > (float) slider.getBottom()) ? n - 1 : -1;
    }
    void paintBars (Graphics& g)
    {
        if (prm == nullptr) return;
        const int s = armed();
        const auto lane = Rectangle<float> (barLane (0)).getUnion (barLane (drawn - 1));
        if (hover > 0 || (s > 0 && takesModulation()))
        {
            g.setColour (sourceColour (proc, hover > 0 ? hover : s).withAlpha (hover > 0 ? 0.35f : 0.12f));
            g.fillRoundedRectangle (lane.expanded (1.0f), 1.5f);
        }
        Arc a[drawn];
        const int n = arcs (a, drawn);
        const float base = prm->getValue();
        for (int j = 0; j < jmin (drawn, n); ++j)
        {
            const float p0 = along (base), p1 = along (jlimit (0.0f, 1.0f, arcEnd (*prm, id, a[j])));
            const auto l = barLane (j);
            auto bar = upright ? Rectangle<float> (l.getX(), jmin (p0, p1), l.getWidth(), jmax (2.0f, std::abs (p1 - p0)))
                               : Rectangle<float> (jmin (p0, p1), l.getY(), jmax (2.0f, std::abs (p1 - p0)), l.getHeight());
            g.setColour (arcColour (a[j]).withMultipliedAlpha (a[j].perVoice ? 1.0f : 0.7f));
            g.fillRect (bar);
        }
        if (n > 0)
        {
            const float now = heardNow();
            if (std::abs (now - base) > 0.002f)
            {
                const float p = along (now);
                const auto l = barLane (0);
                g.setColour (Colours::white);
                g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (upright ? Point<float> (l.getCentreX(), p) : Point<float> (p, l.getCentreY())));
            }
        }
    }

    String label;
    bool upright;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// ---- a page makes its knobs and faders with arcs --------------------------------------------------------------------------------------
inline ArcKnob& Page::knob (Component& parent, const String& id, const String& label, const String& tip)
{
    auto* k = own (new ArcKnob (proc, id, label));
    if (tip.isNotEmpty()) k->setTooltip (tip);
    tagParam (*k, id);
    parent.addAndMakeVisible (k);  ids.add (id);
    return *k;
}
inline ArcFader& Page::fader (Component& parent, const String& id, const String& label, bool vertical)
{
    auto* f = own (new ArcFader (proc, id, label, vertical));
    tagParam (*f, id);
    parent.addAndMakeVisible (f);  ids.add (id);
    return *f;
}

} // namespace skweepy::star::gui
