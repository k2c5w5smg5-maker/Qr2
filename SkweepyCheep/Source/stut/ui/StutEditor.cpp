#include "StutEditor.h"

#include "../StutProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

using namespace juce;

namespace skweepy::stut
{
using namespace skweepy::bass::ui;

namespace
{

// ---- MAP ---------------------------------------------------------------------------------------------------------------------------
// With the MAP panel open: takes hold of a parameter and lets go, so the panel picks it. Nothing moves.
void pickForMap (APVTS& s, const String& id)
{
    auto* m = skweepy::map::ModMap::of (s);
    if (m == nullptr || ! m->isPicking()) return;
    if (auto* q = s.getParameter (id)) { q->beginChangeGesture();  q->endChangeGesture(); }
}

// Every knob inside a component names its parameter, so a modulator dropped on it finds its target with nothing moved.
void nameKnobsForMap (Component& in)
{
    for (auto* c : in.getChildren())
    {
        if (auto* k = dynamic_cast<Knob*> (c)) skweepy::ui::setMapParam (k->slider, k->paramId());
        nameKnobsForMap (*c);
    }
}

// ---- the picture: one refresh, left to right, cut into its repeats; the grabbed piece drawn in each ------------------------------
class PatternView final : public Component
{
public:
    explicit PatternView (StutProcessor& p) : proc (p)   {}

    struct Block { float x0, x1, pitch;  int index; };
    // where the repeats fall across one refresh (0..1), from the controls as they are now
    std::vector<Block> layout (const Params& q, float bpm) const
    {
        const double beatMs = 60000.0 / jlimit (20.0, 400.0, (double) bpm);
        const double cycle = jmax (1.0, q.refreshSync ? refreshBars (q.refreshDiv) * 4.0 * beatMs : (double) q.refreshMs);
        const double base = q.stutterSync ? stutterBars (q.stutterDiv) * 4.0 * beatMs : (double) q.stutterMs;
        std::vector<Block> blocks;
        double start = 0.0;
        for (int k = 0; k < 400 && start < cycle - 0.001; ++k)
        {
            const double len = repeatLength (q, base, cycle, start, k, 1.5, 6500.0);
            blocks.push_back ({ (float) (start / cycle), (float) jmin (1.0, (start + len) / cycle), (float) (q.pitch * start / cycle), k });
            start += len;
        }
        return blocks;
    }
    int repeatsDrawn() const                             { return (int) layout (proc.currentParams(), proc.getStatus().bpm).size(); }
    String statusText() const
    {
        const auto q = proc.currentParams();
        const auto st = proc.getStatus();
        if (! q.on) return "OFF";
        if (q.trigger != 0 && ! st.engine.engaged) return "WAITING FOR A KEY";
        if (q.freeze) return "FROZEN";
        if (q.depth < 0.005f) return "EFFECTS ONLY";
        return st.engine.live ? String ("LISTENING") : "REPEAT " + String (st.engine.repeatIndex);
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto q = proc.currentParams();
        const auto st = proc.getStatus();
        auto r = getLocalBounds().toFloat();
        sleek::screen (g, r, 14.0f, pal.accent);

        auto inner = r.reduced (14.0f, 10.0f);
        auto head = inner.removeFromTop (20.0f);
        g.setColour (pal.line);
        g.setFont (spaced (12.0f, 0.12f));
        g.drawText (statusText(), head, Justification::centredLeft);
        const String lengths = String ("STUTTER ") + (q.stutterSync ? String (stutterName (q.stutterDiv)) : String (roundToInt (q.stutterMs)) + " ms")
                             + "    REFRESH " + (q.refreshSync ? String (refreshName (q.refreshDiv)) : String (roundToInt (q.refreshMs)) + " ms");
        g.drawText (lengths, head, Justification::centredRight);
        inner.removeFromTop (4.0f);
        auto foot = inner.removeFromBottom (16.0f);

        const bool running = q.on && st.engine.engaged;
        const float pitchSpan = jmin (0.32f, std::abs (q.pitch) / 24.0f * 0.32f) * inner.getHeight();
        const float blockH = inner.getHeight() - pitchSpan;
        const auto blocks = layout (q, st.bpm);
        const float playX = inner.getX() + st.engine.cycle * inner.getWidth();
        const float stopFrom = 1.0f - q.stop;
        for (const auto& b : blocks)
        {
            const float x0 = inner.getX() + b.x0 * inner.getWidth(), x1 = inner.getX() + b.x1 * inner.getWidth();
            const float rise = q.pitch >= 0.0f ? pitchSpan * (1.0f - b.x0) : pitchSpan * b.x0;     // a staircase: up for a rising pitch, down for a falling one
            Rectangle<float> box (x0 + 1.0f, inner.getY() + rise, jmax (1.5f, x1 - x0 - 2.0f), blockH);
            const bool playing = running && playX >= x0 && playX < x1;
            const bool first = b.index == 0 && ! q.freeze;
            g.setColour (first ? pal.fill.withMultipliedAlpha (1.5f) : pal.fill.withMultipliedAlpha (playing ? 1.2f : 0.55f));
            g.fillRoundedRectangle (box, jmin (5.0f, box.getWidth() * 0.5f));
            if (box.getWidth() > 5.0f)
            {
                // the grabbed piece: as much of it as this repeat plays
                const float speed = std::pow (2.0f, b.pitch / 12.0f);
                const float share = jlimit (0.02f, 1.0f, (b.x1 - b.x0) / jmax (1.0e-4f, blocks.front().x1 - blocks.front().x0) * speed);
                // drawn as grains: columns of small specks, as tall as the sound is loud there
                const float pitchX = 4.2f, pitchY = 4.2f, size = 2.3f;
                const int cols = jmax (1, (int) (box.getWidth() / pitchX));
                const float mid = box.getCentreY(), half = box.getHeight() * 0.44f;
                const float x0g = box.getCentreX() - 0.5f * (float) (cols - 1) * pitchX;
                const auto lit = first || playing ? pal.line : pal.line.interpolatedWith (pal.accent, 0.45f);
                for (int c = 0; c < cols; ++c)
                {
                    const float u = cols > 1 ? (float) c / (float) (cols - 1) : 0.5f;
                    const float xu = b.x0 + u * (b.x1 - b.x0);
                    float level = jlimit (0.0f, 1.0f, st.peaks[(size_t) jlimit (0, StutEngine::peakBins - 1, (int) (u * share * (StutEngine::peakBins - 1)))] * 1.6f);
                    if (q.stop > 0.002f && xu > stopFrom) level *= jmax (0.0f, 1.0f - (xu - stopFrom) / q.stop);
                    const int rows = jmax (1, (int) (level * half / pitchY));
                    for (int k = -rows; k <= rows; ++k)
                    {
                        // each grain has its own brightness and sits a little off the grid, the same every time it is drawn
                        const uint32 h = (uint32) (c * 73856093) ^ (uint32) ((k + 64) * 19349663) ^ (uint32) (b.index * 83492791);
                        const float n1 = (float) (h & 255u) / 255.0f, n2 = (float) ((h >> 8) & 255u) / 255.0f, n3 = (float) ((h >> 16) & 255u) / 255.0f;
                        const float fade = 1.0f - 0.55f * (float) std::abs (k) / (float) (rows + 1);
                        g.setColour (lit.withAlpha ((first || playing ? 1.0f : 0.62f) * fade * (0.45f + 0.55f * n1)));
                        g.fillRect (x0g + (float) c * pitchX - size * 0.5f + (n2 - 0.5f) * 1.5f, mid + (float) k * pitchY - size * 0.5f + (n3 - 0.5f) * 1.5f, size, size);
                    }
                }
            }
        }
        if (q.stop > 0.002f)                                       // the tape stop: a wedge over the end
        {
            const float x0 = inner.getX() + stopFrom * inner.getWidth();
            Path wedge;
            wedge.addTriangle (x0, inner.getBottom(), inner.getRight(), inner.getBottom(), inner.getRight(), inner.getY());
            g.setColour (pal.display.withAlpha (0.55f));
            g.fillPath (wedge);
            g.setColour (pal.line.withAlpha (0.8f));
            g.drawLine (x0, inner.getBottom(), inner.getRight(), inner.getY(), 1.2f);
        }
        if (running)
        {
            g.setColour (crestRed().withAlpha (0.25f));                // where it is now: the woodpecker's red
            g.fillRect (playX - 3.0f, inner.getY() - 2.0f, 6.0f, inner.getHeight() + 4.0f);
            g.setColour (crestRed());
            g.fillRect (playX - 1.0f, inner.getY() - 2.0f, 2.0f, inner.getHeight() + 4.0f);
        }
        g.setColour (pal.line.withAlpha (0.75f));
        g.setFont (thin (11.5f));
        StringArray notes;
        if (std::abs (q.roll) > 0.001f) notes.add (q.roll > 0.0f ? "rolls faster" : "rolls slower");
        if (std::abs (q.pitch) > 0.05f) notes.add ((q.pitch > 0.0f ? "rises " : "falls ") + String (std::abs (q.pitch), 1) + " st");
        if (q.reverse > 0.005f) notes.add (String (roundToInt (q.reverse * 100.0f)) + " % backwards");
        if (q.stop > 0.002f) notes.add ("tape stop");
        if (q.swing > 0.005f) notes.add ("swing");
        g.drawText (notes.joinIntoString ("   ·   "), foot, Justification::centredLeft);
        g.drawText (String (blocks.size()) + (blocks.size() == 1 ? " pass" : " passes") + " a refresh", foot, Justification::centredRight);
        sleek::screenEdge (g, r, 14.0f, pal.accent);
    }

private:
    StutProcessor& proc;
};

// ---- a large knob that is one of two parameters: a note length while SYNC is on, milliseconds while it is off ------------------------
class DualKnob final : public Component
{
public:
    DualKnob (APVTS& s, const String& name, const String& syncedId, const String& freeId, const String& syncId)
        : state (s), title (name), idSynced (syncedId), idFree (freeId), idSync (syncId), synced (s, syncedId, {}), free (s, freeId, {}), sync (s, syncId, "FREE", "SYNC")
    {
        addChildComponent (synced);  addChildComponent (free);  addAndMakeVisible (sync);
        skweepy::ui::setMapParam (sync, syncId);
        sync.onUser = [this] { tick(); };
        tick();
    }
    void setTooltips (const String& knob, const String& button)   { synced.setTooltip (knob);  free.setTooltip (knob);  sync.setTooltip (button); }
    String valueText() const                               { return paramText (state, isSynced() ? idSynced : idFree); }
    bool isSynced() const                                  { return paramValue (state, idSync) > 0.5f; }
    void tick()
    {
        const bool s = isSynced();
        if (synced.isVisible() != s || free.isVisible() == s)
        {
            synced.setVisible (s);  free.setVisible (! s);
            skweepy::ui::setMapParam (*this, s ? idSynced : idFree);       // MAP: the title and the value stand for the knob that shows now
        }
        const auto text = valueText();
        if (text != shown) { shown = text;  repaint(); }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromTop (24);
        sync.setBounds (r.removeFromBottom (30).withSizeKeepingCentre (86, 28));
        r.removeFromBottom (30);
        const auto knob = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight() + 14), r.getHeight() + 14).translated (0, 6);
        synced.setBounds (knob);  free.setBounds (knob);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.setColour (pal.title);
        g.setFont (spaced (17.0f));
        g.drawText (title, getLocalBounds().removeFromTop (24), Justification::centred);
        g.setColour (pal.label);
        g.setFont (strong (20.0f));
        g.drawText (shown, getLocalBounds().withTrimmedBottom (30).removeFromBottom (28), Justification::centred);
    }
    ParamButton& syncButton()                              { return sync; }
private:
    APVTS& state;
    String title, idSynced, idFree, idSync, shown;
    Knob synced, free;
    ParamButton sync;
};

// ---- one of the 24 effects: its switch and its two knobs ----------------------------------------------------------------------------
class ModuleTile final : public Group
{
public:
    ModuleTile (APVTS& s, int m)
        : module (m), state (s), on (s, moduleParam (m, "on"), moduleInfo (m).name), amount (s, moduleParam (m, "amt"), "amount"),
          second (s, moduleParam (m, "x"), String (moduleInfo (m).second).toLowerCase())
    {
        const auto& info = moduleInfo (m);
        on.setTooltip (info.what);
        amount.setTooltip (info.what);
        second.setTooltip (info.secondWhat);
        addAndMakeVisible (on);  addAndMakeVisible (amount);  addAndMakeVisible (second);
        skweepy::ui::setMapParam (on, moduleParam (m, "on"));
        advanced.setButtonText ("ADVANCED");
        advanced.setTooltip ("Every control of " + String (info.name).toLowerCase() + ": its Main and Advanced tabs");
        advanced.onClick = [this] { if (onAdvanced) onAdvanced (module); };
        addAndMakeVisible (advanced);
        tick();
    }
    bool isOn() const                                      { return paramValue (state, moduleParam (module, "on")) > 0.5f; }
    void tick()
    {
        const float a = isOn() ? 1.0f : 0.5f;
        if (std::abs (amount.getAlpha() - a) > 0.01f) { amount.setAlpha (a);  second.setAlpha (a); }
        // the ADVANCED button is lit when anything on that tab is away from where it starts
        bool moved = false;
        for (const char* id : { "y", "mix", "trim", "lfo", "lforate", "build" })
            if (auto* prm = dynamic_cast<RangedAudioParameter*> (state.getParameter (moduleParam (module, id))))
                moved = moved || std::abs (prm->getValue() - prm->getDefaultValue()) > 1.0e-4f;
        advanced.setToggleState (moved, dontSendNotification);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 5);
        second.setBounds (r.removeFromRight (50).reduced (0, 5));
        amount.setBounds (r.removeFromRight (62));
        r.removeFromRight (4);
        auto top = r.withSizeKeepingCentre (r.getWidth(), 34).translated (0, -9);
        on.setBounds (top);
        advanced.setBounds (top.getX(), top.getBottom() + 3, top.getWidth(), 17);
    }
    const int module;
    APVTS& state;
    ParamButton on;
    Knob amount, second;
    TextButton advanced;
    std::function<void (int)> onAdvanced;
};

// ---- an effect's pop-up: its MAIN tab (the tile's controls, larger) and its ADVANCED tab ---------------------------------------------
class ModulePanel final : public Component
{
public:
    ModulePanel (APVTS& s, int m)
        : module (m), on (s, moduleParam (m, "on"), "OFF", "ON"), amount (s, moduleParam (m, "amt"), "amount"),
          second (s, moduleParam (m, "x"), String (moduleInfo (m).second).toLowerCase()),
          third (s, moduleParam (m, "y"), String (moduleThird (m).name).toLowerCase()), mix (s, moduleParam (m, "mix"), "mix"),
          trim (s, moduleParam (m, "trim"), "trim"), motion (s, moduleParam (m, "lfo"), "motion"), rate (s, moduleParam (m, "lforate"), "motion rate"),
          build (s, moduleParam (m, "build"), "build")
    {
        const auto& info = moduleInfo (m);
        for (auto [b, text, tab] : { std::tuple<TextButton*, const char*, int> { &mainTab, "MAIN", 0 }, { &advTab, "ADVANCED", 1 } })
        {
            b->setButtonText (text);
            b->setRadioGroupId (901);
            b->setClickingTogglesState (true);
            b->onClick = [this, tab] { show (tab); };
            skweepy::ui::setMapParam (*b, {});                 // MAP: it shows a page, it is no parameter's
            addAndMakeVisible (*b);
        }
        skweepy::ui::setMapParam (on, moduleParam (m, "on"));
        skweepy::ui::setMapParam (rate.box, moduleParam (m, "lforate"));
        on.setTooltip (info.what);  amount.setTooltip (info.what);  second.setTooltip (info.secondWhat);
        third.setTooltip (moduleThird (m).what);
        mix.setTooltip ("How much of this effect is heard against the sound going into it");
        trim.setTooltip ("This effect's own output level");
        motion.setTooltip ("The amount swings up and down with an LFO in time with the song");
        build.setTooltip ("The amount climbs (right) or falls (left) across each refresh, then starts again");
        mainText.setText (String (info.what) + "   " + String (info.second) + ": " + info.secondWhat);
        advText.setText (String (moduleThird (m).name) + ": " + moduleThird (m).what);
        for (Component* c : { (Component*) &on, (Component*) &amount, (Component*) &second, (Component*) &mainText }) mainPage.push_back (c);
        for (Component* c : { (Component*) &third, (Component*) &mix, (Component*) &trim, (Component*) &motion, (Component*) &rate, (Component*) &build, (Component*) &advText }) advPage.push_back (c);
        for (auto* c : mainPage) addChildComponent (c);
        for (auto* c : advPage) addChildComponent (c);
        show (1);
    }
    void show (int tab)
    {
        current = tab;
        mainTab.setToggleState (tab == 0, dontSendNotification);
        advTab.setToggleState (tab == 1, dontSendNotification);
        for (auto* c : mainPage) c->setVisible (tab == 0);
        for (auto* c : advPage) c->setVisible (tab == 1);
    }
    int tab() const                                        { return current; }
    void resized() override
    {
        auto r = getLocalBounds();
        auto tabs = r.removeFromTop (30);
        mainTab.setBounds (tabs.removeFromLeft (130).reduced (2, 0));
        advTab.setBounds (tabs.removeFromLeft (130).reduced (2, 0));
        r.removeFromTop (10);
        auto foot = r.removeFromBottom (36);
        mainText.setBounds (foot);  advText.setBounds (foot);
        {
            auto m = r;
            on.setBounds (m.removeFromLeft (110).withSizeKeepingCentre (96, 36));
            const int kw = jmin (150, m.getWidth() / 2);
            amount.setBounds (m.removeFromLeft (kw));
            second.setBounds (m.removeFromLeft (kw));
        }
        {
            auto a = r;
            rate.setBounds (a.removeFromRight (130).withSizeKeepingCentre (124, 54));
            const int kw = a.getWidth() / 5;
            for (auto* k : { &third, &mix, &trim, &motion, &build }) k->setBounds (a.removeFromLeft (kw));
        }
    }
    const int module;
private:
    TextButton mainTab, advTab;
    ParamButton on;
    Knob amount, second, third, mix, trim, motion;
    Choice rate;
    Knob build;
    Title mainText { "", 12.5f }, advText { "", 12.5f };
    std::vector<Component*> mainPage, advPage;
    int current = 1;
};

// the pop-up window: the editor dims and a card holds one effect's panel; Esc, the x or a click outside closes it
class EffectOverlay final : public Component
{
public:
    explicit EffectOverlay (APVTS& s)
    {
        setWantsKeyboardFocus (true);
        close.setButtonText (String::fromUTF8 ("\xc3\x97"));
        close.setTooltip ("Close (Esc)");
        close.onClick = [this] { hide(); };
        addAndMakeVisible (close);
        for (int m = 0; m < numModules; ++m) { panels[(size_t) m] = std::make_unique<ModulePanel> (s, m);  addChildComponent (*panels[(size_t) m]); }
    }
    void open (int m, int tab)
    {
        if (current >= 0) panels[(size_t) current]->setVisible (false);
        current = jlimit (0, numModules - 1, m);
        panels[(size_t) current]->show (tab);
        panels[(size_t) current]->setVisible (true);
        setVisible (true);
        toFront (true);
        resized();
        grabKeyboardFocus();
        repaint();
    }
    void hide()                                            { if (current >= 0) panels[(size_t) current]->setVisible (false);  current = -1;  setVisible (false); }
    int shown() const                                      { return current; }
    ModulePanel* panel()                                   { return current >= 0 ? panels[(size_t) current].get() : nullptr; }
    void resized() override
    {
        card = Rectangle<int> (820, 260).withCentre (getLocalBounds().getCentre());
        if (card.intersects (keepClear))                       // the MAP card is open: the pop-up goes where the least of it is hidden
        {
            const auto hidden = [this] (Rectangle<int> r) { const auto both = r.getIntersection (keepClear);  return both.getWidth() * both.getHeight(); };
            for (const auto other : { card.withY (getHeight() - card.getHeight() - 2), card.withY (2) })
                if (hidden (other) < hidden (card)) card = other;
        }
        close.setBounds (card.getRight() - 46, card.getY() + 10, 34, 26);
        if (current >= 0) panels[(size_t) current]->setBounds (card.reduced (20, 0).withTrimmedTop (48).withTrimmedBottom (14));
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (Colours::black.withAlpha (0.6f));
        auto f = card.toFloat();
        g.setColour (pal.bgTop.brighter (0.05f));
        g.fillRoundedRectangle (f, 12.0f);
        g.setColour (pal.accent.withAlpha (0.7f));
        g.drawRoundedRectangle (f, 12.0f, 1.3f);
        if (current >= 0)
        {
            g.setColour (pal.title);
            g.setFont (spaced (19.0f));
            g.drawText (moduleInfo (current).name, card.reduced (22, 0).removeFromTop (48), Justification::centredLeft);
        }
    }
    void mouseDown (const MouseEvent& e) override          { if (! card.contains (e.getPosition())) hide(); }
    bool keyPressed (const KeyPress& k) override           { if (k == KeyPress::escapeKey) { hide();  return true; } return false; }
    Rectangle<int> keepClear;                              // where the MAP card lies when the pop-up opens (empty: it is closed)
private:
    TextButton close;
    std::array<std::unique_ptr<ModulePanel>, numModules> panels;
    Rectangle<int> card;
    int current = -1;
};

class LevelBar final : public Component
{
public:
    void set (float level)                                 { const float v = jlimit (0.0f, 1.0f, level);  if (std::abs (v - shown) > 0.004f) { shown = v;  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const float db = Decibels::gainToDecibels (shown, -60.0f), frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        sleek::meter (g, getLocalBounds().toFloat(), frac, shown > 0.98f ? crestRed() : pal.accent);
    }
private:
    float shown = 0.0f;
};

} // namespace

// =================================================================================================================================
class StutEditor::Content final : public Component
{
public:
    Content (StutEditor& ed, StutProcessor& p)
        : editor (ed), proc (p), pattern (p),
          stutter (p.apvts, "STUTTER", "stutter", "stutter_ms", "stutter_sync"), refresh (p.apvts, "REFRESH", "refresh", "refresh_ms", "refresh_sync"),
          onButton (p.apvts, "on", "OFF", "ON"), freezeButton (p.apvts, "freeze", "FREEZE", "FROZEN"),
          depth (p.apvts, "depth", "depth"), swing (p.apvts, "swing", "swing"), mix (p.apvts, "mix", "mix"), volume (p.apvts, "volume", "volume"),
          roll (p.apvts, "roll", "roll"), pitch (p.apvts, "pitch", "pitch"), reverse (p.apvts, "reverse", "reverse"), stop (p.apvts, "stop", "tape stop"),
          trigger (p.apvts, "trigger", { "ALWAYS", "HOLD A KEY", "KEYS" }),
          keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), grainTile (sleek::makeGrain()),
          mapButton (*this, p.modMap, palOf (ed).accent.brighter (0.6f)), loudness (*this, p.loudness, palOf (ed).accent.brighter (0.6f)), overlay (p.apvts)
    {
        keyboard.accent = palOf (ed).accent;
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        for (int m = 0; m < numModules; ++m)
        {
            tiles[(size_t) m] = std::make_unique<ModuleTile> (p.apvts, m);
            tiles[(size_t) m]->onAdvanced = [this] (int mod) { openEffect (mod, 1); };
            addAndMakeVisible (*tiles[(size_t) m]);
        }
        addChildComponent (overlay);

        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset");
        preset.prev.setTooltip ("Previous preset");
        preset.next.setTooltip ("Next preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        saveButton.setButtonText ("SAVE");
        saveButton.setTooltip ("Save the setting as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        dice.setTooltip ("A new setting by chance");
        dice.onClick = [this] { random(); };
        learnButton.setButtonText ("LEARN");
        learnButton.setTooltip ("MIDI learn: press this, move a control here, then move a knob on your controller. Click again for more.");
        learnButton.onClick = [this] { learnMenu(); };

        stutter.setTooltips ("STUTTER: how long the repeated piece is", "SYNC: note lengths at the song's tempo. FREE: milliseconds.");
        refresh.setTooltips ("REFRESH: how often a new piece is grabbed", "SYNC: note lengths at the song's tempo. FREE: milliseconds.");
        onButton.setTooltip ("Switches the whole effect on and off (automate this for fills)");
        freezeButton.setTooltip ("Keeps the piece that was grabbed: it repeats until this is switched off");
        depth.setTooltip ("How much of the repeats replaces the sound coming in. At zero only the effects are heard.");
        swing.setTooltip ("Every other repeat arrives late. Full: a triplet feel.");
        mix.setTooltip ("The processed sound against the untouched sound");
        volume.setTooltip ("Output level");
        roll.setTooltip ("Roll: across each refresh the repeats get shorter (right) or longer (left), halving or doubling step by step");
        pitch.setTooltip ("Pitch: by the end of each refresh the repeats have risen (or fallen) this far, one step a repeat");
        reverse.setTooltip ("Reverse: the chance that a repeat plays backwards. Full: all of them.");
        stop.setTooltip ("Tape stop: the last part of each refresh slows to a halt. The knob is how much of the refresh that takes.");
        trigger.setTooltip ("ALWAYS: it runs while it is on. HOLD A KEY: it runs while a MIDI key is held, starting on the key press. KEYS: the same, and the key chooses the length (C: 1 bar ... B: 1/32T).");

        keyboard.setAvailableRange (48, 60);
        keyboard.setScrollButtonsVisible (false);

        words.setTextToShowWhenEmpty ("describe it: fast dark roll with tape stop and echo", Colours::grey);
        words.setFont (thin (15.0f));
        words.setTooltip ("Sets the controls from plain words. It knows about a hundred of them: speeds (slow, fast, triplet), moves (roll, rise, fall, reverse, glitch, tape stop, swing, freeze) and sounds (dark, bright, dirty, crushed, lofi, vinyl, tape, wide, echo, reverb, gated, pumping, loud...).");
        words.onReturnKey = [this] { go(); };
        goButton.setButtonText ("GO");
        goButton.onClick = [this] { go(); };

        for (Component* c : { (Component*) &title, (Component*) &preset, (Component*) &saveButton, (Component*) &dice, (Component*) &learnButton, (Component*) &tempo,
                              (Component*) &inBar, (Component*) &outBar, (Component*) &pattern, (Component*) &stutter, (Component*) &refresh, (Component*) &onButton, (Component*) &freezeButton,
                              (Component*) &depth, (Component*) &swing, (Component*) &mix, (Component*) &volume, (Component*) &moves, (Component*) &trigger, (Component*) &keyboard,
                              (Component*) &words, (Component*) &goButton, (Component*) &reply })
            addAndMakeVisible (c);
        for (Component* c : { (Component*) &roll, (Component*) &pitch, (Component*) &reverse, (Component*) &stop }) moves.addAndMakeVisible (c);
        overlay.toFront (false);

        // MAP: every control says which parameter it is, so a modulator dropped on it finds its target with nothing moved. With
        // the MAP panel open a click on the trigger choice that is already lit picks it too (that click changes nothing).
        nameKnobsForMap (*this);
        skweepy::ui::setMapParam (onButton, "on");
        skweepy::ui::setMapParam (freezeButton, "freeze");
        skweepy::ui::setMapParam (trigger, "trigger");
        trigger.onChange = [this] { pickForMap (proc.apvts, "trigger"); };
        refreshPresetName();
        tick();
    }
    ~Content() override                                    { closing = true; }

    EffectOverlay& effects()                               { return overlay; }

    // An effect's pop-up. With the MAP card open the pop-up keeps clear of it where it can.
    void openEffect (int m, int tab)
    {
        auto* card = mapButton.getPanel();
        overlay.keepClear = card != nullptr ? card->getBounds() : Rectangle<int>();
        overlay.open (m, tab);
    }

    // The MAP card stays in front of an effect's pop-up and of the loudness card: a modulator can be dragged from it onto their
    // controls, and its title bar can always be reached to move it out of the way.
    void childrenChanged() override
    {
        auto* card = closing ? nullptr : mapButton.getPanel();
        if (card == nullptr || card->getParentComponent() != this) return;
        for (int i = getIndexOfChildComponent (card) + 1; i < getNumChildComponents(); ++i)
            if (getChildComponent (i) == &overlay || dynamic_cast<skweepy::ui::LoudnessPanel*> (getChildComponent (i)) != nullptr)
            {
                card->toFront (false);
                return;
            }
    }

    void refreshPresetName()                               { preset.setText (proc.getCurrentPresetName() + (proc.isModified() ? " *" : "")); }
    String presetText() const                              { return preset.getText(); }
    String learnText() const                               { return learnButton.getButtonText(); }
    String replyText() const                               { return replyShown; }

    void tick()
    {
        stutter.tick();  refresh.tick();
        for (auto& t : tiles) t->tick();
        pattern.repaint();
        const auto st = proc.getStatus();
        inBar.set (st.inLevel);  outBar.set (st.engine.level);
        tempo.setText (String (st.bpm, 1) + " BPM" + (st.hostPlaying ? "  ·  SYNC" : "  ·  FREE"));
        const auto target = proc.learnTarget();
        const String text = ! proc.isLearning() ? String ("LEARN") : target.isEmpty() ? String ("MOVE A CONTROL") : "NOW A MIDI KNOB";
        if (learnButton.getButtonText() != text) learnButton.setButtonText (text);
        learnButton.setToggleState (proc.isLearning(), dontSendNotification);
        const auto name = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (preset.getText() != name) preset.setText (name);
    }

    String go()
    {
        const auto text = words.getText().trim();
        if (text.isEmpty()) { showReply ("Type a few words, then GO.");  return replyShown; }
        const auto got = proc.describe (text);
        showReply (got.isEmpty() ? String ("No words I know there. Try: fast, dark, roll, reverse, tape stop, echo, wide, crushed.") : "Set from: " + got.joinIntoString (", "));
        return replyShown;
    }
    void typeWords (const String& t)                       { words.setText (t, false); }
    void random()                                          { proc.randomise (++randomCount * 7919 + (int64) Time::getMillisecondCounter()); }
    void pressLearn()                                      { proc.setLearning (! proc.isLearning());  tick(); }
    ModuleTile& tile (int m)                               { return *tiles[(size_t) jlimit (0, numModules - 1, m)]; }
    PatternView& view()                                    { return pattern; }
    DualKnob& stutterKnob()                                { return stutter; }
    DualKnob& refreshKnob()                                { return refresh; }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::window (g, getLocalBounds().toFloat(), pal.accent, pal.bgTop, pal.bgBottom);
        sleek::grain (g, getLocalBounds().toFloat(), grainTile);          // the whole window is grained
        sleek::card (g, leftPanel.toFloat());
        sleek::card (g, bottomPanel.toFloat());
    }

    void resized() override
    {
        const int w = getWidth();
        // ---- the top bar ----
        int x = 12;
        auto place = [&x] (Component& c, int width, int y = 12, int h = 36) { c.setBounds (x, y, width, h);  x += width + 8; };
        x += 4;
        place (title, 216);
        place (preset, 310);
        place (saveButton, 64);
        place (dice, 38);
        place (mapButton, 52, 16, 28);                         // the MAP pill, right beside the loudness pill
        outBar.setBounds (w - 12 - 10, 10, 10, 40);
        inBar.setBounds (w - 12 - 24, 10, 10, 40);
        learnButton.setBounds (w - 12 - 34 - 150, 12, 150, 36);
        tempo.setBounds (w - 12 - 34 - 150 - 8 - 160, 12, 160, 36);
        loudness.setBounds (x, 16, tempo.getX() - 8 - x, 28);

        // ---- the left side ----
        const int leftW = 556, top = 62;
        pattern.setBounds (12, top, leftW, 196);
        leftPanel = { 12, top + 204, leftW, 428 };
        auto area = leftPanel.reduced (10, 8);
        auto big = area.removeFromTop (212);
        stutter.setBounds (big.removeFromLeft (196));
        refresh.setBounds (big.removeFromRight (196));
        const auto middle = big.reduced (10, 0);
        onButton.setBounds (middle.withSizeKeepingCentre (middle.getWidth(), 54).translated (0, -34));
        freezeButton.setBounds (middle.withSizeKeepingCentre (middle.getWidth(), 40).translated (0, 28));
        area.removeFromTop (6);
        auto row = area.removeFromTop (84);
        const int kw = row.getWidth() / 4;
        for (auto* k : { &depth, &swing, &mix, &volume }) k->setBounds (row.removeFromLeft (kw).reduced (16, 0));
        area.removeFromTop (6);
        moves.setBounds (area);
        auto mv = moves.getLocalBounds().reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (6);
        const int mw = mv.getWidth() / 4;
        for (auto* k : { &roll, &pitch, &reverse, &stop }) k->setBounds (mv.removeFromLeft (mw).reduced (14, 0));

        // ---- the 24 effects ----
        const int gridX = 12 + leftW + 10, gridW = w - 12 - gridX, gap = 6;
        const int tw = (gridW - 2 * gap) / 3, th = (632 - 7 * gap) / 8;
        for (int m = 0; m < numModules; ++m)
            tiles[(size_t) displayOrder (m)]->setBounds (gridX + (m % 3) * (tw + gap), top + (m / 3) * (th + gap), tw, th);

        // ---- along the bottom ----
        bottomPanel = { 12, top + 640, w - 24, baseHeight - (top + 640) - 10 };
        auto b = bottomPanel.reduced (10, 8);
        trigger.setBounds (b.removeFromLeft (300).withSizeKeepingCentre (300, 32));
        b.removeFromLeft (10);
        auto keys = b.removeFromLeft (236);
        keyboard.setBounds (keys.reduced (0, 2));
        keyboard.setKeyWidth ((float) keys.getWidth() / 8.0f);
        b.removeFromLeft (14);
        goButton.setBounds (b.removeFromRight (54).withSizeKeepingCentre (54, 32));
        b.removeFromRight (8);
        auto text = b;
        words.setBounds (text.removeFromTop (30));
        reply.setBounds (text.withTrimmedTop (2));
        overlay.setBounds (getLocalBounds());
    }

    // the tiles in the order they are shown: eight rows of three
    static int displayOrder (int slot)
    {
        static const int order[numModules] = { modGate, modDuck, modFade, modLoPass, modHiPass, modPhone, modSaturate, modDistort, modExcite, modCrush, modLofi, modVinyl,
                                               modVibrato, modTremolo, modTape, modChorus, modFlanger, modPhaser, modDeEss, modDelay, modReverb, modSpread, modComp, modLimiter };
        return order[slot];
    }

    int countControls() const
    {
        int n = 0;
        std::function<void (const Component&)> walk = [&] (const Component& c)
        {
            if (dynamic_cast<const Slider*> (&c) != nullptr || dynamic_cast<const Button*> (&c) != nullptr || dynamic_cast<const TextEditor*> (&c) != nullptr) ++n;
            for (auto* child : c.getChildren()) walk (*child);
        };
        walk (*this);
        return n;
    }

private:
    void showReply (const String& t)                       { replyShown = t;  reply.setText (t); }

    void presetMenu()
    {
        PopupMenu m, user;
        m.addItem (1, "Init", true, proc.getCurrentPresetName() == "Init");
        const auto& fp = proc.getFactoryPresets();
        StringArray tags;
        for (const auto& f : fp) tags.addIfNotAlreadyThere (f.tag);
        for (const auto& tag : tags)
        {
            PopupMenu group;
            for (int i = 0; i < (int) fp.size(); ++i)
                if (fp[(size_t) i].tag == tag) group.addItem (100 + i, fp[(size_t) i].name, true, proc.getCurrentPresetName() == fp[(size_t) i].name);
            m.addSubMenu (tag, group);
        }
        const auto names = proc.getUserPresetNames();
        for (int i = 0; i < names.size(); ++i) user.addItem (10000 + i, names[i], true, proc.getCurrentPresetName() == names[i]);
        if (names.isEmpty()) user.addItem (-1, "(none saved yet)", false);
        m.addSeparator();
        m.addSubMenu ("Your presets", user);
        m.addItem (2, "Save as...");
        m.addItem (3, "Delete \"" + proc.getCurrentPresetName() + "\"", names.contains (proc.getCurrentPresetName()));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset), [this, names] (int r)
        {
            if (r == 1) proc.initPatch();
            else if (r == 2) askToSave();
            else if (r == 3) proc.deleteUserPreset (proc.getCurrentPresetName());
            else if (r >= 10000) proc.loadUserPreset (names[r - 10000]);
            else if (r >= 100) proc.loadFactoryPreset (r - 100);
        });
    }

    void askToSave()
    {
        auto* w = new AlertWindow ("Save preset", "Name your setting:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Stutter") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Woodpecker", res.getErrorMessage());
            }
        }), true);
    }

    void learnMenu()
    {
        if (proc.isLearning()) { proc.setLearning (false);  tick();  return; }
        int learned = 0;
        for (auto* p : proc.getParameters())
            if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p))
                if (proc.controllerFor (withId->paramID) >= 0) ++learned;
        if (learned == 0) { proc.setLearning (true);  tick();  return; }
        PopupMenu m;
        m.addItem (1, "Learn another: move a control, then a knob on your controller");
        m.addSeparator();
        for (auto* p : proc.getParameters())
            if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p))
                if (const int cc = proc.controllerFor (withId->paramID); cc >= 0) m.addItem (-1, "CC " + String (cc) + "  ->  " + p->getName (40), false);
        m.addSeparator();
        m.addItem (2, "Forget all " + String (learned));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (learnButton), [this] (int r)
        {
            if (r == 1) proc.setLearning (true);
            else if (r == 2) proc.forgetControllers();
            tick();
        });
    }

    StutEditor& editor;
    StutProcessor& proc;
    SignButton dice { SignButton::die };
    Title title { "WOODPECKER", 25.0f }, tempo { "120.0 BPM", 13.0f, Justification::centredRight }, reply { "", 12.5f };
    Stepper preset;
    TextButton saveButton, learnButton, goButton;
    LevelBar inBar, outBar;
    PatternView pattern;
    DualKnob stutter, refresh;
    ParamButton onButton, freezeButton;
    Knob depth, swing, mix, volume;
    Group moves { "MOVE" };
    Knob roll, pitch, reverse, stop;
    Segmented trigger;
    sleek::Keyboard keyboard;
    TextEditor words;
    std::array<std::unique_ptr<ModuleTile>, numModules> tiles;
    Rectangle<int> leftPanel, bottomPanel;
    String replyShown;
    int64 randomCount = 0;
    Image grainTile;
    skweepy::ui::MapButton mapButton;                      // (before the loudness pill and the pop-up: it is asked about when they change)
    skweepy::ui::LoudnessButton loudness;
    EffectOverlay overlay;
    bool closing = false;
};

// =================================================================================================================================
StutEditor::StutEditor (StutProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    proc.getPresetBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

StutEditor::~StutEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void StutEditor::paint (Graphics& g)        { g.fillAll (look.pal.bgBottom); }

void StutEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

String StutEditor::describe (const String& text)       { content->typeWords (text);  return content->go(); }
void StutEditor::clickModule (int module)              { auto& b = content->tile (module).on;  b.setToggleState (! b.getToggleState(), sendNotificationSync); }
void StutEditor::openEffect (int module, int tab)      { content->openEffect (module, tab); }
void StutEditor::closeEffect()                         { content->effects().hide(); }
int StutEditor::shownEffect() const                    { return content->effects().shown(); }
int StutEditor::shownEffectTab() const                 { auto* p = content->effects().panel();  return p != nullptr ? p->tab() : -1; }
void StutEditor::clickAdvanced (int module)            { auto& b = content->tile (module).advanced;  if (b.onClick) b.onClick(); }
void StutEditor::clickRandom()                         { content->random(); }
void StutEditor::clickLearn()                          { content->pressLearn(); }
String StutEditor::shownPresetName() const             { return content->presetText(); }
String StutEditor::shownStutter() const                { content->stutterKnob().tick();  return content->stutterKnob().valueText(); }
String StutEditor::shownRefresh() const                { content->refreshKnob().tick();  return content->refreshKnob().valueText(); }
String StutEditor::shownStatus() const                 { return content->view().statusText(); }
String StutEditor::shownLearn() const                  { content->tick();  return content->learnText(); }
int StutEditor::countRepeatsDrawn() const              { return content->view().repeatsDrawn(); }
int StutEditor::countControls() const                  { return content->countControls(); }

void StutEditor::timerCallback()                       { content->tick(); }
void StutEditor::refreshForTests()                     { content->tick();  content->refreshPresetName(); }

void StutEditor::changeListenerCallback (ChangeBroadcaster*)
{
    content->refreshPresetName();
    content->repaint();
}

} // namespace skweepy::stut
