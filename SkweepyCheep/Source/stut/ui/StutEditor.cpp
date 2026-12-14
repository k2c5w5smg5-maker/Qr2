#include "StutEditor.h"

#include "../StutProcessor.h"
#include "../../ui/LoudnessPanel.h"

using namespace juce;

namespace skweepy::stut
{
using namespace skweepy::bass::ui;

namespace
{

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
        sync.onUser = [this] { tick(); };
        tick();
    }
    void setTooltips (const String& knob, const String& button)   { synced.setTooltip (knob);  free.setTooltip (knob);  sync.setTooltip (button); }
    String valueText() const                               { return paramText (state, isSynced() ? idSynced : idFree); }
    bool isSynced() const                                  { return paramValue (state, idSync) > 0.5f; }
    void tick()
    {
        const bool s = isSynced();
        if (synced.isVisible() != s || free.isVisible() == s) { synced.setVisible (s);  free.setVisible (! s); }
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
        tick();
    }
    bool isOn() const                                      { return paramValue (state, moduleParam (module, "on")) > 0.5f; }
    void tick()
    {
        const float a = isOn() ? 1.0f : 0.5f;
        if (std::abs (amount.getAlpha() - a) > 0.01f) { amount.setAlpha (a);  second.setAlpha (a); }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 5);
        second.setBounds (r.removeFromRight (50).reduced (0, 5));
        amount.setBounds (r.removeFromRight (62));
        r.removeFromRight (4);
        on.setBounds (r.withSizeKeepingCentre (r.getWidth(), 34));
    }
    const int module;
    APVTS& state;
    ParamButton on;
    Knob amount, second;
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
          loudness (*this, p.loudness, palOf (ed).accent.brighter (0.6f))
    {
        keyboard.accent = palOf (ed).accent;
        addAndMakeVisible (loudness);
        for (int m = 0; m < numModules; ++m) { tiles[(size_t) m] = std::make_unique<ModuleTile> (p.apvts, m);  addAndMakeVisible (*tiles[(size_t) m]); }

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
        refreshPresetName();
        tick();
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
        place (title, 248);
        place (preset, 330);
        place (saveButton, 64);
        place (dice, 38);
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
                if (res.failed()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Woodpecker", res.getErrorMessage());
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
    skweepy::ui::LoudnessButton loudness;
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
