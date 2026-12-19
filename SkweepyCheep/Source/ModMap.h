// MAP: what every Skweepy plug-in uses to let the player connect a MIDI controller, or one of the plug-in's modulators, to any
// parameter on the screen.
//
//   a MIDI route      a controller (CC 0-127, or channel pressure) moves the parameter itself, so the knob on the screen turns
//                     and the host sees it. The newest controller value is heard at once on the audio thread; a timer on the
//                     message thread hands it to the parameter.
//   a modulator route one of the sources (the plug-in's own LFOs and envelopes, or the two map LFOs every plug-in has) is added
//                     to the parameter by an amount, -100 % .. +100 % of its range. The knob stays where the player left it.
//
// How it reaches the sound: each plug-in's Binding reads its parameters through skweepy::map::raw(), which gives the address of
// the value "as heard" (the parameter plus its routes) in place of the parameter's own. process() refreshes those values once
// per block, before the Binding reads them, so modulation moves in steps of one block.
//
// Picking a control by touching it: while the MAP panel is open the parameter listener notes which parameter the player
// touches (a gesture starts, or a value changes while the mouse is down); the panel takes it as the target and puts the value
// back. Nothing in the editors has to know about mapping.
//
// The routes and the map LFOs are saved with the project, not with a preset: each processor calls save() on the tree it is
// about to hand the host and load() on the tree the host gives back. A MODMAP child is written only when there is something
// to save, so a plug-in with no routes saves exactly what it did before; loading a preset leaves the routes alone.
#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

namespace skweepy::map
{

inline constexpr int maxRoutes = 32, maxOwnSources = 40, numLfos = 2, pressureCc = 128, numCc = 129;
enum Kind { none = 0, midi = 1, mod = 2, claimed = 3 };       // claimed: a route being filled in, not yet in use

struct Source { juce::String name;  bool bipolar = false; };          // bipolar: -1..+1 (an LFO); otherwise 0..1 (an envelope)

inline juce::StringArray lfoShapeNames()   { return { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random" }; }
inline juce::StringArray lfoSyncNames()    { return { "Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/4 T", "1/8 T" }; }
inline double lfoSyncBeats (int i)         { static const double b[] = { 0.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0 };  return b[juce::jlimit (0, 9, i)]; }
inline juce::String ccName (int cc)        { return cc == pressureCc ? juce::String ("Aftertouch") : "CC " + juce::String (cc); }

class ModMap;
namespace detail
{
    struct Registry { std::mutex lock;  std::map<const juce::AudioProcessorValueTreeState*, ModMap*> maps; };
    inline Registry& registry()   { static Registry r;  return r; }
}

class ModMap final : private juce::AudioProcessorParameter::Listener, private juce::Timer
{
public:
    struct RouteView { int kind = none, source = 0, param = -1, cc = -1;  float amount = 1.0f; };

    // the plug-in's own modulators, in the order setSource() numbers them; the two map LFOs are added after them
    ModMap (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state, std::vector<Source> own = {}, bool midiIn = true)
        : proc (p), apvts (state), hasMidi (midiIn)
    {
        jassert ((int) own.size() <= maxOwnSources);
        own.resize ((size_t) std::min ((int) own.size(), maxOwnSources));
        numOwn = (int) own.size();
        sources = std::move (own);
        sources.push_back ({ "LFO A", true });
        sources.push_back ({ "LFO B", true });

        const auto& all = p.getParameters();
        fromProc.assign ((size_t) all.size(), -1);
        for (int i = 0; i < all.size(); ++i)
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (all[i]))
                if (auto* a = state.getRawParameterValue (r->paramID))
                {
                    fromProc[(size_t) i] = (int) params.size();
                    index[r->paramID] = (int) params.size();
                    params.push_back ({ r, a });
                    r->addListener (this);
                }
        heard = std::make_unique<std::atomic<float>[]> (params.size() + 1);
        gestureOpen = std::make_unique<std::atomic<bool>[]> (params.size() + 1);
        for (size_t i = 0; i < params.size(); ++i) { heard[i].store (params[i].raw->load());  gestureOpen[i].store (false); }
        snapshot.assign (params.size(), 0.0f);
        for (auto& c : ccValue) c.store (-1.0f);
        for (auto& v : sourceNow) v.store (0.0f);
        lfo[1].rate.store (0.25f);

        { const std::lock_guard<std::mutex> g (detail::registry().lock);  detail::registry().maps[&apvts] = this; }
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr) startTimerHz (30);
    }

    ~ModMap() override
    {
        stopTimer();
        for (auto& q : params) q.param->removeListener (this);
        const std::lock_guard<std::mutex> g (detail::registry().lock);
        detail::registry().maps.erase (&apvts);
    }

    static ModMap* of (const juce::AudioProcessorValueTreeState& state)
    {
        const std::lock_guard<std::mutex> g (detail::registry().lock);
        const auto it = detail::registry().maps.find (&state);
        return it != detail::registry().maps.end() ? it->second : nullptr;
    }

    // the value as heard: what a Binding keeps the address of
    std::atomic<float>* value (const juce::String& id)
    {
        const auto it = index.find (id);
        return it != index.end() ? &heard[(size_t) it->second] : nullptr;
    }

    // ---- the audio thread ------------------------------------------------------------------------------------------
    void setSource (int i, float v)   { if (i >= 0 && i < numOwn) sourceNow[(size_t) i].store (v, std::memory_order_relaxed); }

    // once per block, before the Binding reads the parameters
    void process (const juce::MidiBuffer& midiIn, int numSamples)
    {
        const size_t n = params.size();
        for (size_t i = 0; i < n; ++i) heard[i].store (params[i].raw->load (std::memory_order_relaxed), std::memory_order_relaxed);

        if (hasMidi)
            for (const auto meta : midiIn)
            {
                // read from the bytes: getMessage() would allocate for a long message (system exclusive)
                if (meta.numBytes == 3 && (meta.data[0] & 0xf0) == 0xb0)       controller (meta.data[1] & 0x7f, (float) (meta.data[2] & 0x7f) / 127.0f);
                else if (meta.numBytes == 2 && (meta.data[0] & 0xf0) == 0xd0)  controller (pressureCc, (float) (meta.data[1] & 0x7f) / 127.0f);
            }

        double bpm = 120.0, ppq = -1.0;
        if (auto* head = proc.getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                    if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 44100.0;
        for (int l = 0; l < numLfos; ++l) sourceNow[(size_t) (numOwn + l)].store (lfo[(size_t) l].tick (numSamples, sr, bpm, ppq), std::memory_order_relaxed);

        struct Target { int param;  float sum, over; };
        Target t[maxRoutes];  int used = 0;
        std::uint64_t own = 0;
        for (auto& r : routes)
        {
            const int kind = r.kind.load (std::memory_order_relaxed), p = r.param.load (std::memory_order_relaxed);
            if ((kind != midi && kind != mod) || p < 0 || p >= (int) n) continue;
            int j = 0;
            while (j < used && t[j].param != p) ++j;
            if (j == used) t[used++] = { p, 0.0f, -1.0f };
            if (kind == midi)
            {
                const float pend = r.pending.load (std::memory_order_relaxed);
                if (pend >= 0.0f) t[j].over = pend;
            }
            else
            {
                const int s = r.source.load (std::memory_order_relaxed);
                if (s >= 0 && s < (int) sources.size()) t[j].sum += r.amount.load (std::memory_order_relaxed) * sourceNow[(size_t) s].load (std::memory_order_relaxed);
                if (s >= 0 && s < numOwn) own |= (std::uint64_t) 1 << s;
            }
        }
        ownRouted.store (own, std::memory_order_relaxed);
        for (int j = 0; j < used; ++j)
        {
            if (! (t[j].sum < 0.0f || t[j].sum > 0.0f) && t[j].over < 0.0f) continue;       // nothing to add: the parameter's own value stands
            auto& q = params[(size_t) t[j].param];
            const float base = t[j].over >= 0.0f ? t[j].over : q.param->convertTo0to1 (q.raw->load (std::memory_order_relaxed));
            heard[(size_t) t[j].param].store (q.param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, base + t[j].sum)), std::memory_order_relaxed);
        }
    }

    // which of the plug-in's own modulators have a route, as of the last process() (bit i: the source setSource (i) feeds). An
    // engine that only runs the modulators something reads asks this, so a modulator the player mapped is kept running.
    std::uint64_t ownSourcesRouted() const       { return ownRouted.load (std::memory_order_relaxed); }

    // ---- everything below: the message thread ------------------------------------------------------------------------
    juce::AudioProcessorValueTreeState& state() const   { return apvts; }
    bool takesMidi() const                       { return hasMidi; }
    // what the MAP panel says about where routes are kept (a plug-in that keeps some routes with its sounds says so)
    void setSavingNote (const juce::String& s)   { savingNote = s; }
    juce::String getSavingNote() const           { return savingNote; }
    int numParams() const                        { return (int) params.size(); }
    int indexOf (const juce::String& id) const   { const auto it = index.find (id);  return it != index.end() ? it->second : -1; }
    juce::String paramId (int i) const           { return ok (i) ? params[(size_t) i].param->paramID : juce::String(); }
    juce::String paramName (int i) const         { return ok (i) ? params[(size_t) i].param->getName (64) : juce::String(); }
    juce::RangedAudioParameter* param (int i) const   { return ok (i) ? params[(size_t) i].param : nullptr; }
    float heardValue (int i) const               { return ok (i) ? heard[(size_t) i].load() : 0.0f; }

    int numSources() const                       { return (int) sources.size(); }
    int numOwnSources() const                    { return numOwn; }
    const Source& source (int i) const           { return sources[(size_t) juce::jlimit (0, (int) sources.size() - 1, i)]; }
    float sourceValue (int i) const              { return i >= 0 && i < (int) sources.size() ? sourceNow[(size_t) i].load() : 0.0f; }

    RouteView route (int r) const
    {
        RouteView v;
        if (r < 0 || r >= maxRoutes) return v;
        const auto& q = routes[(size_t) r];
        v.kind = q.kind.load();  if (v.kind == claimed) v.kind = none;
        v.source = q.source.load();  v.param = q.param.load();  v.cc = q.cc.load();  v.amount = q.amount.load();
        return v;
    }
    int numRoutes() const        { int c = 0;  for (auto& r : routes) { const int k = r.kind.load();  c += k == midi || k == mod ? 1 : 0; }  return c; }
    int revision() const         { return rev.load(); }                 // goes up whenever the routes change: the panel redraws

    // a modulator to a parameter; the same pair again gives the route it already has. -1: no free route
    int addModRoute (int sourceIndex, int paramIndex, float amount = 0.5f)
    {
        if (! ok (paramIndex) || sourceIndex < 0 || sourceIndex >= (int) sources.size()) return -1;
        for (int r = 0; r < maxRoutes; ++r)
            if (routes[(size_t) r].kind.load() == mod && routes[(size_t) r].source.load() == sourceIndex && routes[(size_t) r].param.load() == paramIndex) return r;
        const int r = claimRoute();
        if (r < 0) return -1;
        auto& q = routes[(size_t) r];
        q.source.store (sourceIndex);  q.param.store (paramIndex);  q.cc.store (-1);  q.amount.store (juce::jlimit (-1.0f, 1.0f, amount));  q.pending.store (-1.0f);
        q.kind.store (mod);
        changed();
        return r;
    }
    // a controller to a parameter (one controller per parameter: a second one replaces the first)
    int addMidiRoute (int cc, int paramIndex, float amount = 1.0f)
    {
        if (! ok (paramIndex) || cc < 0 || cc >= numCc) return -1;
        const int r = setMidi (cc, paramIndex, amount);
        changed();
        return r;
    }
    void setAmount (int r, float a)    { if (r >= 0 && r < maxRoutes) { routes[(size_t) r].amount.store (juce::jlimit (-1.0f, 1.0f, a));  changed(); } }
    void removeRoute (int r)           { if (r >= 0 && r < maxRoutes) { routes[(size_t) r].kind.store (none);  routes[(size_t) r].pending.store (-1.0f);  changed(); } }
    void clear()                       { for (auto& r : routes) { r.kind.store (none);  r.pending.store (-1.0f); }  changed(); }

    // MIDI learn: the next controller that moves is mapped to this parameter (-1 stops waiting)
    void startLearn (int paramIndex)   { learnt.store (-1);  learnParam.store (ok (paramIndex) && hasMidi ? paramIndex : -1); }
    int learning() const               { return learnParam.load(); }
    int takeLearnt()                   { return learnt.exchange (-1); }      // the controller just learnt, once; -1 if none; learnFull if there was no route left for it
    static constexpr int learnFull = -2;

    // the map LFOs
    float lfoRate (int l) const        { return lfo[l & 1].rate.load(); }
    int lfoShape (int l) const         { return lfo[l & 1].shape.load(); }
    int lfoSync (int l) const          { return lfo[l & 1].sync.load(); }
    void setLfo (int l, float rateHz, int shape, int sync)
    {
        auto& q = lfo[l & 1];
        q.rate.store (juce::jlimit (0.02f, 20.0f, rateHz));  q.shape.store (juce::jlimit (0, lfoShapeNames().size() - 1, shape));  q.sync.store (juce::jlimit (0, lfoSyncNames().size() - 1, sync));
        changed();
    }

    // ---- picking a control by touching it -----------------------------------------------------------------------------
    void setPicking (bool on)
    {
        touched.store (-1);
        if (on) refreshSnapshot();
        picking.store (on);
        if (! on) { probing.store (false);  learnParam.store (-1); }
    }
    bool isPicking() const             { return picking.load(); }
    int takeTouched()                  { return touched.exchange (-1); }
    void refreshSnapshot()             { for (size_t i = 0; i < params.size(); ++i) snapshot[i] = params[i].param->getValue(); }
    // puts a touched control back where it was when the panel last looked (the touch was a pick, not an edit)
    void restore (int paramIndex)
    {
        if (! ok (paramIndex)) return;
        auto* q = params[(size_t) paramIndex].param;
        if (std::abs (q->getValue() - snapshot[(size_t) paramIndex]) < 1.0e-6f) return;
        const bool open = gestureOpen[(size_t) paramIndex].load();      // the player still holds the control: its own gesture is the one the host sees
        restoring.store (true);
        if (! open) q->beginChangeGesture();
        q->setValueNotifyingHost (snapshot[(size_t) paramIndex]);
        if (! open) q->endChangeGesture();
        restoring.store (false);
    }
    // the player still has hold of the parameter's control (a gesture is open on it): the panel waits for it to be let go
    // before it puts the value back
    bool isHeld (int paramIndex) const   { return ok (paramIndex) && gestureOpen[(size_t) paramIndex].load(); }
    // finding out which parameter a control drives, by moving it: beginProbe(), change the control, endProbe() gives the parameter
    void beginProbe()                  { touched.store (-1);  probing.store (true); }
    int endProbe()                     { probing.store (false);  return touched.exchange (-1); }

    // ---- saving ---------------------------------------------------------------------------------------------------------
    bool isEmpty() const
    {
        if (numRoutes() > 0) return false;
        return std::abs (lfo[0].rate.load() - 1.0f) < 1.0e-6f && std::abs (lfo[1].rate.load() - 0.25f) < 1.0e-6f
            && lfo[0].shape.load() == 0 && lfo[1].shape.load() == 0 && lfo[0].sync.load() == 0 && lfo[1].sync.load() == 0;
    }
    juce::ValueTree toTree() const
    {
        juce::ValueTree t (treeType());
        for (int l = 0; l < numLfos; ++l)
        {
            juce::ValueTree c ("LFO");
            const auto& q = lfo[(size_t) l];
            c.setProperty ("rate", q.rate.load(), nullptr);  c.setProperty ("shape", q.shape.load(), nullptr);  c.setProperty ("sync", q.sync.load(), nullptr);
            t.appendChild (c, nullptr);
        }
        for (auto& r : routes)
        {
            const int kind = r.kind.load(), p = r.param.load();
            if ((kind != midi && kind != mod) || ! ok (p)) continue;
            juce::ValueTree c ("ROUTE");
            c.setProperty ("to", params[(size_t) p].param->paramID, nullptr);
            c.setProperty ("amount", r.amount.load(), nullptr);
            if (kind == midi) c.setProperty ("cc", r.cc.load(), nullptr);
            else              c.setProperty ("from", sources[(size_t) juce::jlimit (0, (int) sources.size() - 1, r.source.load())].name, nullptr);
            t.appendChild (c, nullptr);
        }
        return t;
    }
    void fromTree (const juce::ValueTree& t)
    {
        for (auto& r : routes) { r.kind.store (none);  r.pending.store (-1.0f); }
        lfo[0].rate.store (1.0f);  lfo[1].rate.store (0.25f);
        for (auto& l : lfo) { l.shape.store (0);  l.sync.store (0); }
        if (t.hasType (treeType()))
        {
            int l = 0, slot = 0;
            for (const auto& c : t)
            {
                if (c.hasType ("LFO") && l < numLfos)
                {
                    auto& q = lfo[(size_t) l];
                    q.rate.store (juce::jlimit (0.02f, 20.0f, (float) c.getProperty ("rate", 1.0f)));
                    q.shape.store (juce::jlimit (0, lfoShapeNames().size() - 1, (int) c.getProperty ("shape", 0)));
                    q.sync.store (juce::jlimit (0, lfoSyncNames().size() - 1, (int) c.getProperty ("sync", 0)));
                    ++l;
                }
                else if (c.hasType ("ROUTE") && slot < maxRoutes)
                {
                    const int p = indexOf (c.getProperty ("to").toString());
                    if (p < 0) continue;
                    auto& r = routes[(size_t) slot];
                    r.param.store (p);  r.amount.store (juce::jlimit (-1.0f, 1.0f, (float) c.getProperty ("amount", 1.0f)));
                    if (c.hasProperty ("cc"))
                    {
                        const int cc = (int) c.getProperty ("cc");
                        if (cc < 0 || cc >= numCc) continue;
                        r.cc.store (cc);  r.kind.store (midi);
                    }
                    else
                    {
                        int s = -1;
                        for (int i = 0; i < (int) sources.size(); ++i) if (sources[(size_t) i].name == c.getProperty ("from").toString()) s = i;
                        if (s < 0) continue;
                        r.source.store (s);  r.cc.store (-1);  r.kind.store (mod);
                    }
                    ++slot;
                }
            }
        }
        rev.fetch_add (1);
    }
    // getStateInformation: adds the routes to the tree about to be saved (nothing is added when there is nothing to save)
    void save (juce::ValueTree& state) const
    {
        auto old = state.getChildWithName (treeType());
        if (old.isValid()) state.removeChild (old, nullptr);
        if (! isEmpty()) state.appendChild (toTree(), nullptr);
    }
    // setStateInformation: takes the routes from a saved tree (a tree with none in it means there were none). The MODMAP child is
    // taken out of the tree, so it does not stay in the plug-in's own state and end up in a preset the player saves later.
    void load (const juce::ValueTree& state)
    {
        const auto child = state.getChildWithName (treeType());
        fromTree (child);
        if (child.isValid()) juce::ValueTree (state).removeChild (child, nullptr);
    }
    // hands the newest value of each mapped controller to its parameter (the timer calls this; the check tools call it too)
    void serviceMidi()
    {
        for (auto& r : routes)
        {
            if (r.kind.load() != midi) continue;
            float v = r.pending.load();
            const int p = r.param.load();
            if (v < 0.0f || ! ok (p)) continue;
            auto* q = params[(size_t) p].param;
            if (std::abs (q->getValue() - v) > 1.0e-6f)
            {
                const bool open = gestureOpen[(size_t) p].load();    // the player holds the control too: that gesture is the one the host sees
                servicing.store (true);                              // the controller moved it, not the player's hand: not a touch to pick
                if (! open) q->beginChangeGesture();                 // hosts that record only inside a gesture then record the controller
                q->setValueNotifyingHost (v);
                if (! open) q->endChangeGesture();
                servicing.store (false);
            }
            r.pending.compare_exchange_strong (v, -1.0f);
        }
    }

    static juce::Identifier treeType()   { return "MODMAP"; }

    // While one of these lives, a parameter change is the plug-in's own doing (a controller it learnt by itself moving a
    // control), not the player's hand: MAP does not take it for a pick. Message thread.
    struct NotAPick
    {
        explicit NotAPick (ModMap& m) : map (m), was (m.servicing.exchange (true)) {}
        ~NotAPick()   { map.servicing.store (was); }
        ModMap& map;  const bool was;
    };

private:
    struct Param { juce::RangedAudioParameter* param;  std::atomic<float>* raw; };
    struct Route { std::atomic<int> kind { none }, source { 0 }, param { -1 }, cc { -1 };  std::atomic<float> amount { 1.0f }, pending { -1.0f }; };
    struct Lfo
    {
        std::atomic<float> rate { 1.0f };  std::atomic<int> shape { 0 }, sync { 0 };
        double phase = 0.0;  float held = 0.0f;  juce::uint32 seed = 0x2545f491u;
        bool newCycle = true;                                                                    // Random draws a new value at the start of each cycle

        float tick (int numSamples, double sr, double bpm, double ppq)
        {
            const double beats = lfoSyncBeats (sync.load (std::memory_order_relaxed));
            const double hz = beats > 0.0 ? bpm / (60.0 * beats) : (double) rate.load (std::memory_order_relaxed);
            const bool locked = beats > 0.0 && ppq >= 0.0;                                       // in time with the song while it plays
            if (locked)
            {
                const double now = ppq / beats - std::floor (ppq / beats);
                if (now < phase) newCycle = true;
                phase = now;
            }
            const float out = shapeAt (phase);
            if (! locked)
            {
                phase += hz * (double) numSamples / sr;
                if (phase >= 1.0) { phase -= std::floor (phase);  newCycle = true; }
            }
            return out;
        }
        float shapeAt (double ph)
        {
            const float x = (float) ph;
            switch (shape.load (std::memory_order_relaxed))
            {
                case 1:  return x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x;
                case 2:  return 2.0f * x - 1.0f;
                case 3:  return 1.0f - 2.0f * x;
                case 4:  return x < 0.5f ? 1.0f : -1.0f;
                case 5:  if (newCycle) { seed = seed * 1664525u + 1013904223u;  held = (float) (seed >> 8) / 8388608.0f - 1.0f;  newCycle = false; }  return held;
                default: return std::sin (juce::MathConstants<float>::twoPi * x);
            }
        }
    };

    bool ok (int i) const    { return i >= 0 && i < (int) params.size(); }
    // takes a free route for the caller alone (the message thread and MIDI learn on the audio thread may both want one at once)
    int claimRoute()
    {
        for (int r = 0; r < maxRoutes; ++r)
        {
            int free = none;
            if (routes[(size_t) r].kind.compare_exchange_strong (free, claimed)) return r;
        }
        return -1;
    }
    void changed()           { rev.fetch_add (1); }

    int setMidi (int cc, int paramIndex, float amount)           // any thread: atomics only
    {
        int r = -1;
        for (int i = 0; i < maxRoutes; ++i)
            if (routes[(size_t) i].kind.load() == midi && routes[(size_t) i].param.load() == paramIndex) r = i;
        if (r < 0) r = claimRoute();
        if (r < 0) return -1;
        auto& q = routes[(size_t) r];
        q.param.store (paramIndex);  q.cc.store (cc);  q.amount.store (juce::jlimit (-1.0f, 1.0f, amount));  q.pending.store (-1.0f);  q.source.store (0);
        q.kind.store (midi);
        return r;
    }

    void controller (int cc, float v)                             // the audio thread
    {
        ccValue[(size_t) cc].store (v, std::memory_order_relaxed);
        int lp = learnParam.load (std::memory_order_relaxed);
        if (lp >= 0 && ! (cc >= 120 && cc < pressureCc)              // 120-127 are not controllers (all notes off and the like, which hosts send on stop)
            && learnParam.compare_exchange_strong (lp, -1))          // taken once, even if the panel stops waiting at this very moment
        {
            if (setMidi (cc, lp, 1.0f) >= 0) { learnt.store (cc);  rev.fetch_add (1); }
            else learnt.store (learnFull);                           // every route is in use: the panel says so
        }
        for (auto& r : routes)
            if (r.kind.load (std::memory_order_relaxed) == midi && r.cc.load (std::memory_order_relaxed) == cc)
            {
                const float a = r.amount.load (std::memory_order_relaxed);
                r.pending.store (a >= 0.0f ? v * a : 1.0f + v * a, std::memory_order_relaxed);       // a negative range runs the control backwards
            }
    }

    void touch (int procIndex)
    {
        const int i = procIndex >= 0 && procIndex < (int) fromProc.size() ? fromProc[(size_t) procIndex] : -1;
        if (i >= 0) touched.store (i);
    }
    void parameterValueChanged (int procIndex, float newValue) override
    {
        const int i = procIndex >= 0 && procIndex < (int) fromProc.size() ? fromProc[(size_t) procIndex] : -1;
        if (i < 0) return;
        // Heard at once, even with no audio running. Not for a parameter a modulator moves: process() works that one out
        // every block, and the plain value written here from another thread would be heard for a block as a click.
        bool modulated = false;
        for (auto& r : routes)
            if (r.kind.load (std::memory_order_relaxed) == mod && r.param.load (std::memory_order_relaxed) == i) { modulated = true;  break; }
        if (! modulated) heard[(size_t) i].store (params[(size_t) i].param->convertFrom0to1 (newValue), std::memory_order_relaxed);
        if (! picking.load() || restoring.load() || servicing.load()) return;
        auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        if (mm == nullptr || ! mm->isThisTheMessageThread()) return;     // host automation arrives on other threads: never a touch
        if (probing.load()) { touched.store (i);  return; }
        if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) touched.store (i);
    }
    void parameterGestureChanged (int procIndex, bool starting) override
    {
        const int i = procIndex >= 0 && procIndex < (int) fromProc.size() ? fromProc[(size_t) procIndex] : -1;
        if (restoring.load() || servicing.load()) return;        // the map's own moves are not the player's hand
        if (i >= 0) gestureOpen[(size_t) i].store (starting);
        if (starting && picking.load()) touch (procIndex);
    }

    void timerCallback() override   { serviceMidi(); }

    juce::AudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    const bool hasMidi;
    std::vector<Param> params;
    std::vector<int> fromProc;
    std::map<juce::String, int> index;
    std::unique_ptr<std::atomic<float>[]> heard;
    std::unique_ptr<std::atomic<bool>[]> gestureOpen;            // a gesture is open on the parameter (the player holds its control)
    std::atomic<std::uint64_t> ownRouted { 0 };
    std::vector<Source> sources;
    juce::String savingNote { "Saved with the project, not with presets." };
    int numOwn = 0;
    std::array<std::atomic<float>, maxOwnSources + numLfos> sourceNow;
    std::array<Route, maxRoutes> routes;
    std::array<std::atomic<float>, numCc> ccValue;
    std::array<Lfo, numLfos> lfo;
    std::atomic<int> learnParam { -1 }, learnt { -1 }, touched { -1 }, rev { 0 };
    std::atomic<bool> picking { false }, probing { false }, restoring { false }, servicing { false };
    std::vector<float> snapshot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModMap)
};

// What a Binding asks in place of state.getRawParameterValue (id): the address of the parameter's value as heard, mapping
// included. A plug-in with no ModMap gets the parameter's own value, as before.
inline std::atomic<float>* raw (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    if (auto* m = ModMap::of (state))
        if (auto* v = m->value (id)) return v;
    return state.getRawParameterValue (id);
}

} // namespace skweepy::map
