#include "LyreEditor.h"

#include "../LyreProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

using namespace juce;

namespace skweepy::lyre
{
using namespace skweepy::bass::ui;

namespace
{

String dot()                                               { return String::fromUTF8 ("  \xc2\xb7  "); }

class LevelBar final : public Component
{
public:
    void set (float level)                                 { const float v = jlimit (0.0f, 1.0f, level);  if (std::abs (v - shown) > 0.004f) { shown = v;  repaint(); } }
    void paint (Graphics& g) override
    {
        const float db = Decibels::gainToDecibels (shown, -60.0f), frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        sleek::meter (g, getLocalBounds().toFloat(), frac, shown > 0.98f ? defectColour() : palOf (*this).accent);
    }
private:
    float shown = 0.0f;
};

// the menu of everything a slot can hold: the effects by group, then the defects by group
PopupMenu typeMenu (int current)
{
    PopupMenu m;
    m.addItem (1, "Empty", true, current == tEmpty);
    int nGroups = 0;
    const auto* groups = groupNames (nGroups);
    for (int pass = 0; pass < 2; ++pass)
    {
        m.addSectionHeader (pass == 0 ? "EFFECTS" : "DEFECTS");
        for (int gi = 0; gi < nGroups; ++gi)
        {
            PopupMenu sub;
            bool any = false, holds = false;
            for (int t = 1; t < numTypes; ++t)
            {
                const auto& info = unitInfo (t);
                if (info.defect != (pass == 1) || String (info.group) != groups[gi]) continue;
                sub.addItem (t + 1, info.name, true, t == current);
                any = true;  holds = holds || t == current;
            }
            if (any) m.addSubMenu (groups[gi], sub, true, nullptr, holds);
        }
    }
    return m;
}

// ---- one slot of the rack ----------------------------------------------------------------------------------------------------------
class SlotRow final : public Component, public SettableTooltipClient
{
public:
    SlotRow (LyreProcessor& p, int index) : proc (p), slot (index), on (p.apvts, slotParam (index, "on"), "OFF", "ON"), mix (p.apvts, slotParam (index, "mix"), "mix")
    {
        typeButton.onClick = [this] { if (onSelect) onSelect (slot);  showMenu(); };
        typeButton.setTooltip ("What this slot holds: click for every effect and defect");
        skweepy::ui::setMapParam (typeButton, slotParam (index, "type"));     // MAP: the slot's name stands for what the slot holds
        on.setTooltip ("Switches this slot on and off");
        mix.setTooltip ("This slot's effect against the sound coming into it");
        for (Component* c : { (Component*) &on, (Component*) &typeButton, (Component*) &mix }) addAndMakeVisible (c);
        setTooltip ("Drag the grip on the left to move this slot up or down the chain");
    }
    std::function<void (int)> onSelect;
    std::function<void (int, int)> onDrop;             // from, to
    std::function<void (int, float)> onDragMove;       // from, y in the parent

    bool selected = false;
    float activity = 0.0f;

    void refresh()
    {
        const int t = proc.slotType (slot);
        const auto& info = unitInfo (t);
        const String text = t == tEmpty ? String ("+  add an effect or defect") : String (info.name);
        if (typeButton.getButtonText() != text) typeButton.setButtonText (text);
        type = t;
        on.setVisible (t != tEmpty);  mix.setVisible (t != tEmpty);
        repaint();
    }
    String shownName() const                             { return typeButton.getButtonText(); }
    void showMenu()
    {
        // MAP: with the MAP panel open a click only picks what the slot holds, and no menu opens. A new effect sets all the
        // slot's knobs, which the panel could not put back.
        if (proc.modMap.isPicking())
        {
            if (auto* q = proc.apvts.getParameter (slotParam (slot, "type"))) { q->beginChangeGesture();  q->endChangeGesture(); }
            return;
        }
        typeMenu (type).showMenuAsync (PopupMenu::Options().withTargetComponent (typeButton), [this] (int r) { if (r > 0) proc.chooseType (slot, r - 1); });
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool defect = type != tEmpty && unitInfo (type).defect;
        const auto tint = defect ? defectColour() : pal.accent;
        g.setColour (Colours::black.withAlpha (selected ? 0.55f : 0.35f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (selected ? tint : Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (r, 10.0f, selected ? 1.6f : 1.0f);
        // the grip and the number
        auto grip = r.removeFromLeft (34.0f);
        g.setColour (pal.label.withAlpha (0.55f));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j)
                g.fillEllipse (grip.getX() + 10.0f + 7.0f * (float) j, grip.getCentreY() + 8.0f + 6.0f * (float) i - 6.0f, 3.0f, 3.0f);
        g.setColour (pal.title);
        g.setFont (spaced (15.0f));
        g.drawText (String (slot + 1), grip.withTrimmedBottom (grip.getHeight() * 0.5f), Justification::centred);
        // what it is, small, under the button
        if (type != tEmpty)
        {
            g.setColour (tint.withAlpha (0.9f));
            g.setFont (spaced (10.0f, 0.12f));
            g.drawText ((defect ? String ("DEFECT") + dot() : String ("EFFECT") + dot()) + String (unitInfo (type).group).toUpperCase(),
                        typeButton.getBounds().translated (0, typeButton.getHeight() + 1).withHeight (14).toFloat(), Justification::centredLeft);
        }
        // the meter: how hard this slot is working
        auto meter = getLocalBounds().toFloat().removeFromRight (12.0f).reduced (3.0f, 10.0f);
        const float frac = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (activity, -60.0f) + 60.0f) / 60.0f);
        sleek::meter (g, meter, frac, tint);
        if (dropLine >= 0) { g.setColour (tint);  g.fillRect (0.0f, dropLine < 1 ? 0.0f : (float) getHeight() - 3.0f, (float) getWidth(), 3.0f); }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 8);
        r.removeFromLeft (34);
        r.removeFromRight (14);
        mix.setBounds (r.removeFromRight (52));
        r.removeFromRight (6);
        on.setBounds (r.removeFromRight (52).withSizeKeepingCentre (52, 28));
        r.removeFromRight (8);
        typeButton.setBounds (r.withHeight (30).translated (0, 2));
    }

    void mouseDown (const MouseEvent& e) override       { if (onSelect) onSelect (slot);  dragging = e.x < 40; }
    void mouseDrag (const MouseEvent& e) override       { if (dragging && onDragMove) onDragMove (slot, (float) e.getEventRelativeTo (getParentComponent()).y); }
    void mouseUp (const MouseEvent& e) override
    {
        if (dragging && onDrop && e.getDistanceFromDragStart() > 6) onDrop (slot, -1);
        dragging = false;
    }
    MouseCursor getMouseCursor() override               { return getMouseXYRelative().x < 40 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor; }

    int dropLine = -1;                                  // 0: a line over this row, 1: under it, -1: none

private:
    LyreProcessor& proc;
    const int slot;
    int type = tEmpty;
    bool dragging = false;
    ParamButton on;
    Knob mix;
    TextButton typeButton;
};

} // namespace

// =================================================================================================================================
class LyreEditor::Content final : public Component
{
public:
    Content (LyreEditor& ed, LyreProcessor& p)
        : editor (ed), proc (p), grainTile (sleek::makeGrain()),
          rackOn (p.apvts, "on", "BYPASSED", "ON"), input (p.apvts, "input", "input"), mix (p.apvts, "mix", "mix"), output (p.apvts, "output", "output"),
          loudness (*this, p.loudness, palOf (ed).accent.brighter (0.6f)), mapButton (*this, p.modMap, palOf (ed).accent.brighter (0.6f))
    {
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        for (int s = 0; s < numSlots; ++s)
        {
            auto row = std::make_unique<SlotRow> (p, s);
            row->onSelect = [this] (int i) { select (i); };
            row->onDragMove = [this] (int from, float y) { showDrop (from, y); };
            row->onDrop = [this] (int from, int) { finishDrop (from); };
            addAndMakeVisible (*row);
            rows[(size_t) s] = std::move (row);
            for (int k = 0; k < numKnobs; ++k)
            {
                auto knob = std::make_unique<Knob> (p.apvts, knobParam (s, k), "");
                addChildComponent (*knob);
                knobs[(size_t) s][(size_t) k] = std::move (knob);
            }
            auto sm = std::make_unique<Knob> (p.apvts, slotParam (s, "mix"), "slot mix");
            sm->setTooltip ("This slot's effect against the sound coming into it");
            addChildComponent (*sm);
            slotMix[(size_t) s] = std::move (sm);
            auto so = std::make_unique<ParamButton> (p.apvts, slotParam (s, "on"), "OFF", "ON");
            so->setTooltip ("Switches this slot on and off");
            addChildComponent (*so);
            slotOn[(size_t) s] = std::move (so);
        }

        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        saveButton.setButtonText ("SAVE");
        saveButton.setTooltip ("Save the rack as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        dice.setTooltip ("A new rack of effects, by chance");
        dice.onClick = [this] { random (false); };
        wreck.setButtonText ("WRECK");
        wreck.setTooltip ("A new rack of defects, by chance: break the sound");
        wreck.onClick = [this] { random (true); };
        learnButton.setButtonText ("LEARN");
        learnButton.setTooltip ("MIDI learn: press this, move a control here, then move a knob on your controller. Click again for more.");
        learnButton.onClick = [this] { learnMenu(); };
        changeButton.setButtonText ("CHANGE");
        changeButton.setTooltip ("Put another effect or defect in this slot");
        changeButton.onClick = [this] { rows[(size_t) current]->showMenu(); };
        clearButton.setButtonText ("CLEAR");
        clearButton.setTooltip ("Empty this slot");
        clearButton.onClick = [this] { rackEdit ([this] { proc.clearSlot (current); }); };
        copyButton.setButtonText ("COPY TO...");
        copyButton.setTooltip ("Copy this slot, with its settings, into another slot");
        copyButton.onClick = [this] { copyMenu(); };
        rackOn.setTooltip ("Switches the whole rack on, or bypasses it");
        input.setTooltip ("Level into the rack: more drives the drive effects and the defects harder");
        mix.setTooltip ("The whole rack against the untouched sound");
        output.setTooltip ("Level out of the rack");
        // MAP: these do a job and are no parameter's, so a modulator held over one finds nothing to connect to. (CHANGE stands
        // for what the opened slot holds: select() names it.)
        for (Component* c : { (Component*) &preset, (Component*) &saveButton, (Component*) &dice, (Component*) &wreck, (Component*) &learnButton,
                              (Component*) &clearButton, (Component*) &copyButton })
            skweepy::ui::setMapParam (*c, {});

        for (Component* c : { (Component*) &title, (Component*) &preset, (Component*) &saveButton, (Component*) &dice, (Component*) &wreck, (Component*) &learnButton,
                              (Component*) &inBar, (Component*) &outBar, (Component*) &rackTitle, (Component*) &changeButton, (Component*) &clearButton, (Component*) &copyButton,
                              (Component*) &rackOn, (Component*) &input, (Component*) &mix, (Component*) &output, (Component*) &tempo })
            addAndMakeVisible (c);
        select (jlimit (0, numSlots - 1, proc.getUiValue ("slot", 0)));
        tick();
    }

    ~Content() override                                    { closing = true; }

    void select (int s)
    {
        current = jlimit (0, numSlots - 1, s);
        proc.setUiValue ("slot", current);
        skweepy::ui::setMapParam (changeButton, slotParam (current, "type"));
        for (int i = 0; i < numSlots; ++i) rows[(size_t) i]->selected = i == current;
        shownType = -2;
        tick();
        resized();
        repaint();
    }
    int selected() const                                   { return current; }

    void tick()
    {
        const auto st = proc.getStatus();
        for (int s = 0; s < numSlots; ++s) { rows[(size_t) s]->activity = st.activity[(size_t) s];  rows[(size_t) s]->refresh(); }
        inBar.set (st.inLevel);  outBar.set (st.outLevel);
        tempo.setText (String (st.bpm, 1) + " BPM" + (st.hostPlaying ? dot() + "SYNC" : String()));
        const int t = proc.slotType (current);
        if (t != shownType)
        {
            shownType = t;
            const auto& info = unitInfo (t);
            for (int s = 0; s < numSlots; ++s)
            {
                for (int k = 0; k < numKnobs; ++k)
                {
                    auto& knob = *knobs[(size_t) s][(size_t) k];
                    const bool show = s == current && t != tEmpty && info.k[k].kind != Kind::none;
                    if (s == current) knob.setLabel (String (info.k[k].name).toLowerCase());
                    knob.setVisible (show);
                }
                slotMix[(size_t) s]->setVisible (s == current && t != tEmpty);
                slotOn[(size_t) s]->setVisible (s == current && t != tEmpty);
            }
            const bool full = t != tEmpty;
            clearButton.setVisible (full);  copyButton.setVisible (full);
            changeButton.setButtonText (full ? "CHANGE" : "CHOOSE");
            repaint();
        }
        const auto target = proc.learnTarget();
        const String text = ! proc.isLearning() ? String ("LEARN") : target.isEmpty() ? String ("MOVE A CONTROL") : "NOW A MIDI KNOB";
        if (learnButton.getButtonText() != text) learnButton.setButtonText (text);
        learnButton.setToggleState (proc.isLearning(), dontSendNotification);
        refreshPresetName();
    }

    void refreshPresetName()                               { preset.setText (proc.getCurrentPresetName() + (proc.isModified() ? " *" : "")); }
    String presetText() const                              { return preset.getText(); }
    String slotName (int s) const                          { return rows[(size_t) jlimit (0, numSlots - 1, s)]->shownName(); }
    String titleText() const                               { return unitInfo (proc.slotType (current)).name; }
    StringArray knobLabels() const
    {
        StringArray out;
        const auto& info = unitInfo (proc.slotType (current));
        for (int k = 0; k < numKnobs; ++k) out.add (knobs[(size_t) current][(size_t) k]->isVisible() ? String (info.k[k].name) : String());
        return out;
    }
    void random (bool defects)                             { proc.randomise (++randomCount * 7919 + (int64) Time::getMillisecondCounter(), defects); }
    void drag (int from, int to)                           { rackEdit ([this, from, to] { proc.moveSlot (from, to); });  select (to); }

    // MAP: moving, clearing or copying a slot sets many parameters at once. With the MAP panel open that is still an edit and
    // not a pick: what the map noted is dropped, or the panel would take the last of them for a control the player chose.
    template <typename Action>
    void rackEdit (Action&& action)
    {
        action();
        if (proc.modMap.isPicking()) proc.modMap.takeTouched();
    }
    // The MAP card stays in front of the loudness card, which opens in the same place: its title bar can always be reached, to
    // drag it off the control the player wants.
    void childrenChanged() override
    {
        auto* card = closing ? nullptr : mapButton.getPanel();
        if (card == nullptr || card->getParentComponent() != this) return;
        for (int i = getIndexOfChildComponent (card) + 1; i < getNumChildComponents(); ++i)
            if (dynamic_cast<skweepy::ui::LoudnessPanel*> (getChildComponent (i)) != nullptr) { card->toFront (false);  return; }
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::window (g, getLocalBounds().toFloat(), pal.accent, pal.bgTop, pal.bgBottom);
        sleek::grain (g, getLocalBounds().toFloat(), grainTile, 0.35f);
        sleek::card (g, rackPanel.toFloat());
        sleek::card (g, detailPanel.toFloat());

        // the signal path: a line down the rack, in at the top and out at the bottom
        const float x = (float) rackPanel.getX() + 9.0f;
        g.setColour (pal.accent.withAlpha (0.45f));
        g.drawLine (x, (float) rows[0]->getY() - 6.0f, x, (float) rows[numSlots - 1]->getBottom() + 6.0f, 1.4f);
        Path arrow;
        arrow.addTriangle (x - 4.0f, (float) rows[numSlots - 1]->getBottom() + 2.0f, x + 4.0f, (float) rows[numSlots - 1]->getBottom() + 2.0f, x, (float) rows[numSlots - 1]->getBottom() + 9.0f);
        g.fillPath (arrow);

        // the opened slot
        const int t = proc.slotType (current);
        const auto& info = unitInfo (t);
        auto head = detailHead;
        g.setColour (pal.label.withAlpha (0.7f));
        g.setFont (spaced (12.0f, 0.2f));
        g.drawText ("SLOT " + String (current + 1), head.removeFromTop (18), Justification::centredLeft);
        g.setColour (pal.title);
        g.setFont (spaced (34.0f, 0.06f));
        g.drawText (t == tEmpty ? String ("Empty slot") : String (info.name), head.removeFromTop (44), Justification::centredLeft);
        if (t != tEmpty)
        {
            const auto tint = info.defect ? defectColour() : pal.accent;
            auto badge = head.removeFromTop (22).removeFromLeft (260).toFloat();
            const String tag = (info.defect ? String ("DEFECT") : String ("EFFECT")) + dot() + String (info.group).toUpperCase();
            g.setFont (spaced (11.0f, 0.14f));
            const float w = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), tag) + 20.0f;
            g.setColour (tint.withAlpha (0.18f));
            g.fillRoundedRectangle (badge.withWidth (w), 11.0f);
            g.setColour (tint);
            g.drawRoundedRectangle (badge.withWidth (w), 11.0f, 1.0f);
            g.drawText (tag, badge.withWidth (w), Justification::centred);
        }
        head.removeFromTop (6);
        g.setColour (pal.label);
        g.setFont (thin (15.0f));
        g.drawFittedText (t == tEmpty ? String ("Choose an effect or a defect for this slot. The sound goes down the rack from slot 1 to slot 8; drag a slot's grip to move it.")
                                      : String (info.what), head, Justification::topLeft, 2, 0.9f);
        // the rack's own controls
        g.setColour (pal.label.withAlpha (0.6f));
        g.setFont (spaced (11.0f, 0.2f));
        g.drawText ("THE WHOLE RACK", rackStrip.withHeight (14), Justification::centredLeft);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawLine ((float) rackStrip.getX(), (float) rackStrip.getY() - 8.0f, (float) rackStrip.getRight(), (float) rackStrip.getY() - 8.0f, 1.0f);
    }

    void resized() override
    {
        const int w = getWidth();
        int x = 16;
        auto place = [&x] (Component& c, int width, int y = 12, int h = 36) { c.setBounds (x, y, width, h);  x += width + 8; };
        place (title, 152);
        place (preset, 310);
        place (saveButton, 64);
        place (dice, 38);
        place (wreck, 76);
        outBar.setBounds (w - 12 - 10, 10, 10, 40);
        inBar.setBounds (w - 12 - 24, 10, 10, 40);
        learnButton.setBounds (w - 12 - 34 - 140, 12, 140, 36);
        tempo.setBounds (w - 12 - 34 - 140 - 8 - 130, 12, 130, 36);
        mapButton.setBounds (tempo.getX() - 8 - 52, 16, 52, 28);                // the MAP pill, right beside the loudness pill
        loudness.setBounds (x, 16, mapButton.getX() - 6 - x, 28);

        const int top = 62;
        rackPanel = { 12, top, 440, baseHeight - top - 12 };
        rackTitle.setBounds (rackPanel.getX() + 22, top + 8, 300, 20);
        auto r = rackPanel.reduced (12, 10).withTrimmedTop (26).withTrimmedLeft (8);
        const int rowH = (r.getHeight() - 7 * 6) / numSlots;
        for (int s = 0; s < numSlots; ++s) rows[(size_t) s]->setBounds (r.getX(), r.getY() + s * (rowH + 6), r.getWidth(), rowH);

        detailPanel = { rackPanel.getRight() + 10, top, w - 12 - (rackPanel.getRight() + 10), baseHeight - top - 12 };
        auto d = detailPanel.reduced (24, 18);
        detailHead = d.removeFromTop (136);
        auto tools = d.removeFromTop (34);
        changeButton.setBounds (tools.removeFromLeft (110));
        tools.removeFromLeft (8);
        clearButton.setBounds (tools.removeFromLeft (90));
        tools.removeFromLeft (8);
        copyButton.setBounds (tools.removeFromLeft (120));
        d.removeFromTop (14);
        rackStrip = d.removeFromBottom (112);
        rackStrip.removeFromTop (0);
        auto strip = rackStrip.withTrimmedTop (20);
        rackOn.setBounds (strip.removeFromLeft (120).withSizeKeepingCentre (120, 40));
        strip.removeFromLeft (20);
        for (auto* k : { &input, &mix, &output }) k->setBounds (strip.removeFromLeft (100));
        d.removeFromBottom (16);
        // the six knobs: two rows of three, and the slot's own mix and switch beside them
        auto side = d.removeFromRight (110);
        const int kw = d.getWidth() / 3, kh = d.getHeight() / 2;
        for (int s = 0; s < numSlots; ++s)
        {
            for (int k = 0; k < numKnobs; ++k)
                knobs[(size_t) s][(size_t) k]->setBounds (Rectangle<int> (d.getX() + (k % 3) * kw, d.getY() + (k / 3) * kh, kw, kh).reduced (22, 10));
            slotOn[(size_t) s]->setBounds (side.getX() + 10, side.getY() + 24, 90, 34);
            slotMix[(size_t) s]->setBounds (side.getX(), side.getY() + 90, 110, 110);
        }
    }

    int countControls() const
    {
        int n = 0;
        std::function<void (const Component&)> walk = [&] (const Component& c)
        {
            if (c.isVisible() && (dynamic_cast<const Slider*> (&c) != nullptr || dynamic_cast<const Button*> (&c) != nullptr)) ++n;
            for (auto* child : c.getChildren()) if (child->isVisible()) walk (*child);
        };
        walk (*this);
        return n;
    }

private:
    // dragging a slot's grip: a line shows where it will land
    int dropTarget (float y) const
    {
        for (int s = 0; s < numSlots; ++s) if (y < (float) rows[(size_t) s]->getBounds().getCentreY()) return s;
        return numSlots - 1;
    }
    void showDrop (int from, float y)
    {
        const int to = dropTarget (y);
        for (int s = 0; s < numSlots; ++s) { rows[(size_t) s]->dropLine = s == to && to != from ? (to < from ? 0 : 1) : -1;  rows[(size_t) s]->repaint(); }
        pendingDrop = to;
    }
    void finishDrop (int from)
    {
        for (auto& row : rows) { row->dropLine = -1;  row->repaint(); }
        if (pendingDrop >= 0 && pendingDrop != from) drag (from, pendingDrop);
        pendingDrop = -1;
    }

    void copyMenu()
    {
        PopupMenu m;
        for (int s = 0; s < numSlots; ++s)
            if (s != current) m.addItem (s + 1, "Slot " + String (s + 1) + "  (" + String (unitInfo (proc.slotType (s)).name) + ")");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (copyButton), [this] (int r) { if (r > 0) rackEdit ([this, r] { proc.copySlot (current, r - 1); }); });
    }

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
        auto* w = new AlertWindow ("Save preset", "Name your rack:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Rack") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Lyrebird", res.getErrorMessage());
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

    LyreEditor& editor;
    LyreProcessor& proc;
    Image grainTile;
    Title title { "LYREBIRD", 25.0f }, rackTitle { "THE RACK" + dot() + "IN AT 1, OUT AT 8", 11.0f }, tempo { "120.0 BPM", 13.0f, Justification::centredRight };
    Stepper preset;
    SignButton dice { SignButton::die };
    TextButton saveButton, wreck, learnButton, changeButton, clearButton, copyButton;
    LevelBar inBar, outBar;
    std::array<std::unique_ptr<SlotRow>, numSlots> rows;
    std::array<std::array<std::unique_ptr<Knob>, numKnobs>, numSlots> knobs;
    std::array<std::unique_ptr<Knob>, numSlots> slotMix;
    std::array<std::unique_ptr<ParamButton>, numSlots> slotOn;
    ParamButton rackOn;
    Knob input, mix, output;
    Rectangle<int> rackPanel, detailPanel, detailHead, rackStrip;
    int current = 0, shownType = -2, pendingDrop = -1;
    int64 randomCount = 0;
    bool closing = false;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
};

// =================================================================================================================================
LyreEditor::LyreEditor (LyreProcessor& p) : AudioProcessorEditor (p), proc (p)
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

LyreEditor::~LyreEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void LyreEditor::paint (Graphics& g)        { g.fillAll (look.pal.bgBottom); }

void LyreEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void LyreEditor::selectSlot (int slot)                 { content->select (slot); }
int LyreEditor::selectedSlot() const                   { return content->selected(); }
void LyreEditor::pickType (int slot, int type)         { content->select (slot);  proc.chooseType (slot, type);  content->tick(); }
void LyreEditor::dragSlot (int from, int to)           { content->drag (from, to);  content->tick(); }
void LyreEditor::clickRandom (bool defects)            { content->random (defects);  content->tick(); }
String LyreEditor::shownPresetName() const             { return content->presetText(); }
String LyreEditor::shownSlotName (int slot) const      { return content->slotName (slot); }
String LyreEditor::shownTitle() const                  { return content->titleText(); }
StringArray LyreEditor::shownKnobLabels() const        { return content->knobLabels(); }
int LyreEditor::countControls() const                  { return content->countControls(); }
void LyreEditor::timerCallback()                       { content->tick(); }
void LyreEditor::refreshForTests()                     { content->tick();  content->refreshPresetName(); }

void LyreEditor::changeListenerCallback (ChangeBroadcaster*)
{
    content->refreshPresetName();
    content->repaint();
}

} // namespace skweepy::lyre
