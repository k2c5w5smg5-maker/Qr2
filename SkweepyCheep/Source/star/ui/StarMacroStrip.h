// Magpipes: the strip under the lower editor, and the pattern keys under it.
//
// The macro strip, left to right:
//   PB, MW, AT        what the player's hands are doing: the pitch wheel, the mod wheel (with its name under it) and the pressure,
//                     each a small upright bar
//   VEL, KEY, BR      three narrow chips: the newest note's velocity and key, and a wind controller's breath
//   ANIMATOR          the animator's on/off switch (anim_on), its lock (anim_lock: a preset that loads keeps the animator as it
//                     is) and a small square with the pad's point
//   1 .. 16           the sixteen macros: a number, a knob, the macro's name under it
//
// Every hand, chip and macro number is a modulation source. Drag it onto a knob and the knob gets an arc (StarKnob.h); click it and
// the source is armed, so a click on any knob connects it. A macro's number is lit when the macro moves something: a matrix row or
// a MAP route reads it (or reads a tracker that reads it), and dim when nothing does. The hands and chips show the same with their
// handle. Double-click a macro's name, or the mod wheel's name, to rename it: the names belong to the sound (StarProcessor keeps them,
// saved with presets and the project; a factory preset brings the names written in the bank).
//
// The pattern keys: twelve keys that choose the performers' pattern (perfN_pattern). "ALL 1 2 3" at the left says which performers
// a key sets; beside it is the octave of real keys that does the same while you play (remote). The pattern playing now is lit,
// with a mark.
#pragma once

#include "StarUiBase.h"
#include "StarKnob.h"

namespace skweepy::star::gui
{

// what goes with the pointer while a source is dragged: its handle and its name, in its colour
inline Image sourceDragPicture (const String& caption, Colour colour)
{
    Image im (Image::ARGB, 96, 24, true);
    Graphics g (im);
    g.setColour (Colour (0xe00a0f14));
    g.fillRoundedRectangle (0.5f, 0.5f, 95.0f, 23.0f, 11.5f);
    g.setColour (colour);
    g.drawRoundedRectangle (0.5f, 0.5f, 95.0f, 23.0f, 11.5f, 1.2f);
    drawHandle (g, { 5.0f, 5.0f, 14.0f, 14.0f }, colour, true);
    g.setFont (thin (12.5f));
    g.drawFittedText (caption, { 24, 0, 68, 24 }, Justification::centredLeft, 1, 0.7f);
    return im;
}

// ---- a modulation source on the strip: drag it onto a knob, or click it to arm it ------------------------------------------------------
// It is not a parameter's control (no knob, menu or switch), so a MAP drop never lands on it.
class SourceChip : public Component, public SettableTooltipClient
{
public:
    SourceChip (StarProcessor& p, int src) : source (src), proc (p)    { setMouseCursor (MouseCursor::PointingHandCursor); }
    const int source;                                      // matrix numbering (Source in StarTypes.h)
    std::function<void()> onRename;                        // double-click on its name (only a chip that has one)
    // what a drag of it carries (a knob reads the source from it)
    String dragDescription() const                         { return dragTextFor (source); }
    // what the strip tells it each frame: does it move anything, which source is armed
    void setUse (bool usedNow, int armedNow)               { if (usedNow != used || armedNow != armed) { used = usedNow;  armed = armedNow;  repaint(); } }
    bool isUsed() const                                    { return used; }
    bool isArmed() const                                   { return armed == source; }
    // the part of it that is its name: a double-click there renames, a click there does not arm
    virtual Rectangle<int> nameArea() const                { return {}; }

    void mouseDown (const MouseEvent&) override            { dragging = false; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 5 || nameArea().contains (e.getMouseDownPosition())) return;
        if (auto* box = DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragging = true;
            box->startDragging (dragDescription(), this, ScaledImage (sourceDragPicture (sourceName (proc, source), colour())), false);
        }
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (dragging || ! e.mouseWasClicked() || e.mods.isPopupMenu() || nameArea().contains (e.getMouseDownPosition())) return;
        arm();
    }
    void mouseDoubleClick (const MouseEvent& e) override   { if (onRename && nameArea().contains (e.getPosition())) onRename(); }
    // as a click on it does: arms the source (again: puts it down)
    void arm()
    {
        if (auto* h = findParentComponentOfClass<ArcHost>()) h->arm (source);
    }
protected:
    Colour colour() const                                  { return sourceColour (proc, source); }
    StarProcessor& proc;
    bool used = false, dragging = false;
    int armed = 0;
};

// ---- a hand or a chip: a handle on top, an upright bar, a short name under it (or, for the mod wheel, its own name) ------------------
class HandBar final : public SourceChip
{
public:
    HandBar (StarProcessor& p, int src, const String& tagOnIt, bool bothWays) : SourceChip (p, src), tag (tagOnIt), centred (bothWays)  {}
    void set (float v)                                     { v = jlimit (centred ? -1.0f : 0.0f, 1.0f, v);  if (std::abs (v - value) > 0.003f) { value = v;  repaint(); } }
    float get() const                                      { return value; }
    void setName (const String& n)                         { if (n != name) { name = n;  repaint(); } }   // the mod wheel's name; empty: the tag only
    const String& getName() const                          { return name; }
    Rectangle<int> nameArea() const override               { return name.isEmpty() ? Rectangle<int>() : getLocalBounds().removeFromBottom (labelHeight); }
    Rectangle<float> handleArea() const
    {
        const bool wide = getWidth() >= 30;
        return wide ? Rectangle<float> (3.0f, 4.0f, 11.0f, 11.0f) : Rectangle<float> (11.0f, 11.0f).withCentre ({ (float) getWidth() * 0.5f, 9.5f });
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto c = colour();
        const bool wide = getWidth() >= 30, hot = isMouseOver();
        if (hot)
        {
            g.setColour (Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f, 1.0f), 6.0f);
        }
        drawHandle (g, handleArea(), used || isArmed() ? c : c.withMultipliedAlpha (0.45f), isArmed());
        if (wide)                                          // the short name beside the handle
        {
            g.setColour (pal.label.withMultipliedAlpha (0.85f));
            g.setFont (spaced (9.0f, 0.1f));
            g.drawText (tag, Rectangle<int> (16, 3, getWidth() - 17, 13), Justification::centredLeft);
        }
        auto r = getLocalBounds();
        r.removeFromTop (18);
        auto label = r.removeFromBottom (labelHeight);
        const auto slot = r.withSizeKeepingCentre (10, r.getHeight()).toFloat();
        drawScreen (g, pal, slot, 3.0f);
        const float top = slot.getY() + 2.0f, bottom = slot.getBottom() - 2.0f;
        const float mid = centred ? slot.getCentreY() : bottom;
        const float y = centred ? mid - value * (mid - top) : bottom - value * (bottom - top);
        const auto bar = Rectangle<float>::leftTopRightBottom (slot.getX() + 2.5f, jmin (y, mid), slot.getRight() - 2.5f, jmax (y, mid));
        g.setColour (pal.accent.withAlpha (0.85f));
        if (bar.getHeight() > 0.5f) g.fillRoundedRectangle (bar, 1.5f);
        if (centred)
        {
            g.setColour (Colours::white.withAlpha (0.35f));
            g.fillRect (slot.getX() + 1.5f, mid - 0.5f, slot.getWidth() - 3.0f, 1.0f);
        }
        if (name.isNotEmpty())                             // the mod wheel's own name: double-click to rename
        {
            g.setColour (pal.label);
            g.setFont (thin (11.0f));
            g.drawFittedText (name, label.expanded (2, 0), Justification::centred, 1, 0.7f);
        }
        else if (! wide)
        {
            g.setColour (pal.label.withMultipliedAlpha (0.8f));
            g.setFont (spaced (8.0f, 0.05f));
            g.drawFittedText (tag, label.expanded (2, 0), Justification::centred, 1, 0.7f);
        }
    }
    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
    static constexpr int labelHeight = 14;
private:
    String tag, name;
    bool centred;
    float value = 0.0f;
};

// ---- a macro's number: the handle a macro is dragged by. Lit when the macro moves something, dim when it does not --------------------
class MacroBadge final : public SourceChip
{
public:
    MacroBadge (StarProcessor& p, int macro) : SourceChip (p, sMacro1 + macro), index (macro)  {}
    const int index;
    void paint (Graphics& g) override
    {
        const auto c = colour();
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool hot = isMouseOver();
        if (isArmed())
        {
            g.setColour (c.withAlpha (0.35f));
            g.fillRoundedRectangle (r.expanded (1.5f), 5.0f);
            g.setColour (c);
            g.fillRoundedRectangle (r, 4.0f);
        }
        else if (used)
        {
            g.setColour (c.withAlpha (hot ? 0.30f : 0.20f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (c.withAlpha (0.75f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }
        else if (hot)
        {
            g.setColour (Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        g.setColour (isArmed() ? Colours::black.withAlpha (0.85f) : used ? c.brighter (0.3f) : Colours::white.withAlpha (hot ? 0.55f : 0.32f));
        g.setFont (strong (index >= 9 ? 9.5f : 11.0f));
        g.drawText (String (index + 1), getLocalBounds(), Justification::centred);
    }
    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
};

// ---- an on/off parameter drawn as an icon: the animator's switch and its lock. A real toggle, so the MAP can find it -----------------
class IconToggle final : public Button
{
public:
    enum Icon { power, lock };
    IconToggle (APVTS& s, const String& paramId, Icon i) : Button (paramId), icon (i)
    {
        setClickingTogglesState (true);
        if (auto* prm = s.getParameter (paramId))
        {
            attachment = std::make_unique<ParameterAttachment> (*prm, [this] (float v) { setToggleState (v > 0.5f, dontSendNotification); });
            attachment->sendInitialUpdate();
        }
        onClick = [this] { if (attachment != nullptr) attachment->setValueAsCompleteGesture (getToggleState() ? 1.0f : 0.0f); };
    }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto& pal = palOf (*this);
        const bool on = getToggleState();
        const auto lit = icon == power ? pal.accent : runningLight();
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? lit.withAlpha (down ? 0.32f : 0.22f) : Colours::white.withAlpha (over ? 0.10f : 0.05f));
        g.fillEllipse (r);
        g.setColour (on ? lit : Colours::white.withAlpha (over ? 0.35f : 0.18f));
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        const auto ink = on ? lit : pal.label.withMultipliedAlpha (over ? 0.9f : 0.6f);
        g.setColour (ink);
        const auto c = r.getCentre();
        const float d = r.getWidth();
        if (icon == power)                                 // a ring open at the top, with a stroke through the gap: our own drawing
        {
            Path ring;
            const float rr = d * 0.27f;
            ring.addCentredArc (c.x, c.y + d * 0.02f, rr, rr, 0.0f, 0.75f, MathConstants<float>::twoPi - 0.75f, true);
            g.strokePath (ring, PathStrokeType (jmax (1.4f, d * 0.07f), PathStrokeType::curved, PathStrokeType::rounded));
            g.drawLine (c.x, c.y - d * 0.33f, c.x, c.y - d * 0.04f, jmax (1.4f, d * 0.07f));
        }
        else                                               // a padlock: a body and a shackle, open when off
        {
            const float w = d * 0.40f, h = d * 0.30f;
            const auto body = Rectangle<float> (w, h).withCentre ({ c.x, c.y + d * 0.10f });
            g.fillRoundedRectangle (body, 1.2f);
            Path shackle;
            const float sw = w * 0.62f, top = body.getY() - d * 0.20f;
            const float lift = on ? 0.0f : d * 0.08f;
            shackle.startNewSubPath (c.x - sw * 0.5f, body.getY());
            shackle.lineTo (c.x - sw * 0.5f, top + sw * 0.5f - lift);
            shackle.addCentredArc (c.x, top + sw * 0.5f - lift, sw * 0.5f, sw * 0.5f, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi);
            shackle.lineTo (c.x + sw * 0.5f, on ? body.getY() : body.getY() - d * 0.10f);
            g.strokePath (shackle, PathStrokeType (jmax (1.2f, d * 0.08f)));
        }
    }
private:
    Icon icon;
    std::unique_ptr<ParameterAttachment> attachment;
};

// ---- a name typed in place: shown only while it is being edited, over the name it replaces -----------------------------------------------
class NameField final : public Label
{
public:
    NameField()
    {
        setJustificationType (Justification::centred);
        setFont (thin (11.0f));
        setColour (Label::textWhenEditingColourId, Colours::white);
        setColour (Label::backgroundWhenEditingColourId, Colour (0xff0b1014));
        setColour (Label::outlineWhenEditingColourId, hue::macro());
        setColour (TextEditor::highlightColourId, hue::macro().withAlpha (0.4f));
        setInterceptsMouseClicks (false, true);            // nothing of it but the editor takes a click
    }
    std::function<void (const String&)> onCommit;          // the player pressed return or clicked away, with a changed name
    TextEditor* createEditorComponent() override
    {
        auto* e = Label::createEditorComponent();
        e->setInputRestrictions (StarProcessor::maxNameLength);
        e->setJustification (Justification::centred);
        e->setIndents (2, 1);
        return e;
    }
    void textWasEdited() override                          { if (onCommit) onCommit (getText()); }
    void paint (Graphics&) override                        {}   // the name under it shows through until the editor opens
};

// ---- the macro strip ------------------------------------------------------------------------------------------------------------------
class MacroStrip final : public Page
{
public:
    // where each part lies, in the strip (1264 x 60 at scale 1)
    static constexpr int macrosX = 268, cellW = 62, animX = 200, animW = 62;
    static constexpr int wheelName = numMacro;             // the rename number of the mod wheel's name (0..15 are the macros)

    explicit MacroStrip (StarProcessor& p) : Page (p)
    {
        const auto chip = [this] (int src, const String& tag, bool centred, const String& tip)
        {
            auto* h = own (new HandBar (proc, src, tag, centred));
            h->setTooltip (tip);
            addAndMakeVisible (h);
            hands.push_back (h);
            return h;
        };
        const String how = ". Drag it onto a knob to make it move that knob, or click it and then click knobs";
        bend   = chip (sBend, "PB", true, "The pitch wheel, as the synth hears it" + how);
        wheel  = chip (sModWheel, "MW", false, "The mod wheel (CC 1), as the synth hears it" + how + ". Double-click its name to rename it");
        press  = chip (sAftertouch, "AT", false, "Aftertouch: how hard a held key is pressed" + how);
        vel    = chip (sVelocity, "VEL", false, "The newest note's velocity" + how);
        key    = chip (sKey, "KEY", false, "The newest note's key" + how);
        breath = chip (sBreath, "BR", false, "A wind controller's breath (CC 2)" + how);
        wheel->onRename = [this] { startRename (wheelName); };

        animOn = &tied (*this, new IconToggle (state, "anim_on", IconToggle::power), "anim_on");
        animOn->setTooltip ("The animator: moves the pad's point along a shape, so the macros linked to the pad move with it");
        animLock = &tied (*this, new IconToggle (state, "anim_lock", IconToggle::lock), "anim_lock");
        animLock->setTooltip ("Lock: a preset that loads leaves the animator as it is");

        for (int k = 0; k < numMacro; ++k)
        {
            auto* cell = own (new Component());
            cell->setInterceptsMouseClicks (false, true);
            addAndMakeVisible (cell);
            auto* b = own (new MacroBadge (proc, k));
            b->setTooltip ("Macro " + String (k + 1) + ": drag its number onto a knob to make the macro move that knob, or click it and then click knobs. Lit: the macro moves something");
            cell->addAndMakeVisible (b);
            auto& kn = knob (*cell, pid::macro (k), {});
            kn.addMouseListener (this, false);             // a double-click on its name renames the macro
            cells.push_back (cell);
            badges.push_back (b);
            macros.push_back (&kn);
        }
        nameField.onCommit = [this] (const String& t) { commitRename (t); };
        addAndMakeVisible (nameField);
        showNames();
        tick();
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillRect (animX - 4, 10, 1, getHeight() - 20);                         // the hands | the animator | the macros
        g.fillRect (macrosX - 3, 10, 1, getHeight() - 20);
        // the animator: its name, and the pad's point in a small square
        g.setColour (pal.label.withMultipliedAlpha (0.8f));
        g.setFont (spaced (8.5f, 0.08f));
        g.drawText ("ANIMATOR", Rectangle<int> (animX, getHeight() - 16, animW, 12), Justification::centred);
        const auto pad = padSquare();
        drawScreen (g, pal, pad, 3.0f);
        const Point<float> at (pad.getX() + 2.0f + padNow.x * (pad.getWidth() - 4.0f), pad.getBottom() - 2.0f - padNow.y * (pad.getHeight() - 4.0f));
        g.setColour (animating ? pal.accent : pal.label.withMultipliedAlpha (0.5f));
        g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (at));
        for (int k = 0; k < numMacro; ++k)                                       // each macro as the synth hears it (its knob, the MAP, the pad)
        {
            const auto cell = cells[(size_t) k]->getBounds();
            const float heard = jlimit (0.0f, 1.0f, heardNow[(size_t) k]);
            const auto slot = Rectangle<float> ((float) cell.getX() + 20.0f, (float) cell.getBottom() - 2.5f, (float) cell.getWidth() - 26.0f, 1.5f);
            g.setColour (Colours::white.withAlpha (0.07f));
            g.fillRoundedRectangle (slot, 0.75f);
            if (heard > 0.004f)
            {
                g.setColour (hue::macro().withAlpha (0.75f));
                g.fillRoundedRectangle (slot.withWidth (jmax (1.5f, slot.getWidth() * heard)), 0.75f);
            }
        }
    }
    void resized() override
    {
        const int h = getHeight();
        bend->setBounds (4, 1, 32, h - 2);
        wheel->setBounds (40, 1, 52, h - 2);
        press->setBounds (96, 1, 32, h - 2);
        vel->setBounds (132, 1, 20, h - 2);
        key->setBounds (152, 1, 20, h - 2);
        breath->setBounds (172, 1, 20, h - 2);
        animOn->setBounds (animX + 4, 8, 28, 28);
        animLock->setBounds (animX + animW - 22, 5, 18, 18);
        for (int k = 0; k < numMacro; ++k)
        {
            auto* cell = cells[(size_t) k];
            cell->setBounds (macrosX + k * cellW, 0, cellW, h);
            macros[(size_t) k]->setBounds (16, 1, cellW - 18, h - 4);
            badges[(size_t) k]->setBounds (1, 17, 15, 15);
        }
        if (renaming >= 0) nameField.setBounds (nameAreaOf (renaming));
    }

    void tick() override
    {
        const auto st = proc.getStatus();
        bend->set (st.bend);
        wheel->set (st.wheel);
        press->set (st.aftertouch);
        breath->set (st.breath);
        const bool sounding = st.key >= 0;
        vel->set (sounding ? st.velocity : 0.0f);
        key->set (sounding ? (float) st.key / 127.0f : 0.0f);
        const int keyNow = sounding ? st.key : -1;
        if (keyNow != shownKey)
        {
            shownKey = keyNow;
            key->setTooltip ("The newest note's key" + (sounding ? " (now " + MidiMessage::getMidiNoteName (st.key, true, true, 3) + ")" : String())
                             + ". Drag it onto a knob to make it move that knob, or click it and then click knobs");
        }
        bool changed = false;
        for (int k = 0; k < numMacro; ++k)
            if (std::abs (st.macroHeard[(size_t) k] - heardNow[(size_t) k]) > 0.003f) { heardNow[(size_t) k] = st.macroHeard[(size_t) k];  changed = true; }
        if (std::abs (st.padX - padNow.x) > 0.002f || std::abs (st.padY - padNow.y) > 0.002f || st.animating != animating)
        {
            padNow = { st.padX, st.padY };  animating = st.animating;
            repaint (padSquare().expanded (3.0f).toNearestInt());
        }
        if (changed) repaint();
        // which sources move something, and which one is armed
        readUse();
        const int armedNow = armedSource();
        for (auto* c : hands) c->setUse (used[(size_t) c->source], armedNow);
        for (auto* b : badges) b->setUse (used[(size_t) b->source], armedNow);
        if (proc.getNamesRevision() != namesSeen) showNames();
    }

    // ---- what the check tool asks
    bool isUsed (int source) const                         { return isPositiveAndBelow (source, (int) numSources) && used[(size_t) source]; }
    bool isMacroLit (int macro) const                      { return isPositiveAndBelow (macro, (int) numMacro) && badges[(size_t) macro]->isUsed(); }
    String shownName (int which) const                     { return which == wheelName ? wheel->getName() : isPositiveAndBelow (which, (int) numMacro) ? shown[(size_t) which] : String(); }
    MacroBadge* badge (int macro) const                    { return isPositiveAndBelow (macro, (int) numMacro) ? badges[(size_t) macro] : nullptr; }
    ArcKnob* macroKnob (int macro) const                   { return isPositiveAndBelow (macro, (int) numMacro) ? macros[(size_t) macro] : nullptr; }
    // the chip of a hand or a note's value, by its source (sBend, sModWheel, sAftertouch, sVelocity, sKey, sBreath), or null
    SourceChip* chipFor (int source) const
    {
        for (auto* c : hands) if (c->source == source) return c;
        if (source >= sMacro1 && source < sMacro1 + numMacro) return badges[(size_t) (source - sMacro1)];
        return nullptr;
    }
    IconToggle* animatorSwitch() const                     { return animOn; }
    IconToggle* animatorLock() const                       { return animLock; }
    NameField& nameEditor()                                { return nameField; }
    int renamingNow() const                                { return nameField.isBeingEdited() ? renaming : -1; }

    // opens the name of macro `which` (0..15), or of the mod wheel (wheelName), for typing in place
    void startRename (int which)
    {
        if (! isPositiveAndBelow (which, wheelName + 1)) return;
        if (nameField.isBeingEdited()) nameField.hideEditor (false);
        renaming = which;
        nameField.setText (which == wheelName ? proc.getWheelName() : proc.getMacroName (which), dontSendNotification);
        nameField.setBounds (nameAreaOf (which));
        nameField.toFront (false);
        nameField.showEditor();
    }
    // where a name is drawn, in the strip
    Rectangle<int> nameAreaOf (int which) const
    {
        if (which == wheelName) return getLocalArea (wheel, wheel->nameArea()).expanded (4, 1);
        if (! isPositiveAndBelow (which, (int) numMacro)) return {};
        const auto cell = cells[(size_t) which]->getBounds();
        return { cell.getX() + 4, cell.getBottom() - 16, cell.getWidth() - 6, 14 };
    }

    void mouseDoubleClick (const MouseEvent& e) override   // on a macro knob's name (the knob passes its own clicks here)
    {
        for (int k = 0; k < numMacro; ++k)
            if (e.eventComponent == macros[(size_t) k] && e.y >= macros[(size_t) k]->getHeight() - 14) { startRename (k);  return; }
    }

private:
    Rectangle<float> padSquare() const                     { return { (float) animX + animW - 22.0f, 26.0f, 18.0f, 16.0f }; }
    int armedSource() const
    {
        if (auto* h = findParentComponentOfClass<ArcHost>()) return h->armedSource();
        return 0;
    }
    void commitRename (const String& text)
    {
        if (renaming == wheelName) proc.setWheelName (text);
        else if (isPositiveAndBelow (renaming, (int) numMacro)) proc.setMacroName (renaming, text);
        showNames();
    }
    // the names, as the sound has them
    void showNames()
    {
        namesSeen = proc.getNamesRevision();
        for (int k = 0; k < numMacro; ++k)
        {
            const auto n = proc.getMacroName (k);
            if (n == shown[(size_t) k]) continue;
            shown[(size_t) k] = n;
            macros[(size_t) k]->setLabel (n);
            macros[(size_t) k]->setTooltip ("Macro " + String (k + 1) + (n != StarProcessor::defaultMacroName (k) ? " (" + n + ")" : String())
                                            + ": route it by dragging its number onto a knob. Double-click its name to rename it");
        }
        wheel->setName (proc.getWheelName());
    }
    // A source is used when a matrix row with a destination reads it (as its source or as its "scaled by"), when a MAP route reads
    // it, or when a tracker that is used reads it.
    void readUse()
    {
        used.fill (false);
        const auto num = [this] (const String& id) { auto* v = state.getRawParameterValue (id);  return v != nullptr ? roundToInt (v->load()) : 0; };
        for (int i = 0; i < numSlots; ++i)
        {
            const int s = num (pid::slot (i, "src")), d = num (pid::slot (i, "dst")), v = num (pid::slot (i, "via"));
            if (s <= sNone || s >= numSources || d <= dNone || d >= numDests) continue;
            used[(size_t) s] = true;
            if (v > sNone && v < numSources) used[(size_t) v] = true;
        }
        auto& m = proc.modMap;
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        {
            const auto q = m.route (r);
            if (q.kind == skweepy::map::mod && q.param >= 0 && q.source >= 0 && q.source + 1 < numSources) used[(size_t) q.source + 1] = true;
        }
        // a tracker's input (trackSrcNames() order): Key, Velocity, Mod Wheel, Aftertouch, Breath, Pitch Bend, Random, Macro 1 to 4
        static constexpr int input[] = { sKey, sVelocity, sModWheel, sAftertouch, sBreath, sBend, sNone, sMacro1, sMacro1 + 1, sMacro1 + 2, sMacro1 + 3 };
        for (int t = 0; t < numTrack; ++t)
            if (used[(size_t) (sTrack1 + t)])
            {
                const int in = num (pid::track (t, "src"));
                if (isPositiveAndBelow (in, (int) std::size (input)) && input[in] > sNone) used[(size_t) input[in]] = true;
            }
    }

    HandBar *bend = nullptr, *wheel = nullptr, *press = nullptr, *vel = nullptr, *key = nullptr, *breath = nullptr;
    std::vector<HandBar*> hands;
    IconToggle *animOn = nullptr, *animLock = nullptr;
    std::vector<Component*> cells;
    std::vector<MacroBadge*> badges;
    std::vector<ArcKnob*> macros;
    std::array<String, numMacro> shown;
    NameField nameField;
    int renaming = -1, namesSeen = -1, shownKey = -2;
    std::array<float, numMacro> heardNow {};
    std::array<bool, numSources> used {};
    Point<float> padNow;
    bool animating = false;
};

// ---- the pattern keys: twelve keys, one for each of the performers' patterns ------------------------------------------------------------
class PatternKeys final : public Component, public SettableTooltipClient
{
public:
    explicit PatternKeys (APVTS& s) : state (s)
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
        setTarget (-1);
    }
    int lit = 0;                                           // the pattern that is lit (0 to 11)
    void setLit (int p)                                    { p = jlimit (0, perfPatterns - 1, p);  if (p != lit) { lit = p;  repaint(); } }
    // which performers a key sets: -1 all three, else that one (0..2)
    void setTarget (int perf)
    {
        target = jlimit (-1, numPerf - 1, perf);
        setTooltip (target < 0 ? "Click a key to send all three performers to that pattern. The lit key is the pattern performer 1 plays now"
                               : "Click a key to send performer " + String (target + 1) + " to that pattern. The lit key is the pattern it plays now");
    }
    int getTarget() const                                  { return target; }
    // sends the performers the keys set to one pattern (0 to 11): perfN_pattern is that number plus one
    void choose (int p)
    {
        p = jlimit (0, perfPatterns - 1, p);
        for (int k = 0; k < numPerf; ++k)
            if (target < 0 || target == k) setParamValue (state, pid::perf (k, "pattern"), (float) (p + 1));
        setLit (p);
    }
    // where key i (0..11) lies
    Rectangle<int> keyArea (int i) const
    {
        const float w = (float) getWidth() / (float) perfPatterns;
        return Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight()).toNearestInt();
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        for (int i = 0; i < perfPatterns; ++i)
        {
            const auto cell = keyArea (i).toFloat().reduced (1.0f, 1.0f);
            const bool on = i == lit, hot = isMouseOver() && i == over;
            g.setColour (on ? runningLight().withAlpha (0.20f) : Colours::white.withAlpha (hot ? 0.10f : 0.055f));
            g.fillRoundedRectangle (cell, 3.0f);
            g.setColour (on ? runningLight() : Colours::white.withAlpha (0.10f));
            g.drawRoundedRectangle (cell.reduced (0.5f), 3.0f, on ? 1.4f : 1.0f);
            if (on)                                        // the mark on the pattern that plays
            {
                Path tri;
                const float cx = cell.getX() + 9.0f, cy = cell.getCentreY();
                tri.addTriangle (cx - 3.0f, cy - 4.0f, cx - 3.0f, cy + 4.0f, cx + 4.0f, cy);
                g.setColour (runningLight());
                g.fillPath (tri);
            }
            g.setColour (on ? runningLight() : pal.label.withMultipliedAlpha (0.75f));
            g.setFont (strong (11.0f));
            g.drawText (String (i + 1), cell.toNearestInt().withTrimmedLeft (18), Justification::centredLeft);
        }
    }
    void mouseMove (const MouseEvent& e) override          { const int i = at (e.x);  if (i != over) { over = i;  repaint(); } }
    void mouseExit (const MouseEvent&) override            { over = -1;  repaint(); }
    void mouseUp (const MouseEvent& e) override            { if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition())) choose (at (e.x)); }
private:
    int at (int x) const                                   { return jlimit (0, perfPatterns - 1, x * perfPatterns / jmax (1, getWidth())); }
    APVTS& state;
    int over = -1, target = -1;
};

// ---- "ALL 1 2 3": which performers the pattern keys set. Not a parameter: it only says where the next click goes --------------------------
class KeysFor final : public Component, public SettableTooltipClient
{
public:
    KeysFor()                                              { setMouseCursor (MouseCursor::PointingHandCursor);  setTooltip ("Which performers the pattern keys set: all three, or one"); }
    std::function<void (int)> onPick;                      // -1 all, else a performer (0..2)
    int chosen = -1;
    void pick (int perf)                                   { perf = jlimit (-1, numPerf - 1, perf);  if (perf != chosen) { chosen = perf;  repaint(); }  if (onPick) onPick (chosen); }
    Rectangle<int> optionArea (int option) const           // option 0: ALL, 1..3: a performer
    {
        const int allW = getWidth() - 3 * 20;
        return option == 0 ? Rectangle<int> (0, 0, allW, getHeight()) : Rectangle<int> (allW + (option - 1) * 20, 0, 20, getHeight());
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (0.5f, 1.5f);
        g.setColour (Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        for (int o = 0; o < 1 + numPerf; ++o)
        {
            const auto a = optionArea (o).toFloat().reduced (1.5f, 3.0f);
            const bool on = chosen == o - 1;
            if (on)
            {
                g.setColour (hue::performer().withAlpha (0.25f));
                g.fillRoundedRectangle (a, 3.0f);
            }
            g.setColour (on ? hue::performer() : pal.label.withMultipliedAlpha (0.6f));
            g.setFont (o == 0 ? spaced (8.5f, 0.08f) : strong (10.0f));
            g.drawText (o == 0 ? String ("ALL") : String (o), a.toNearestInt(), Justification::centred);
        }
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (! e.mouseWasClicked()) return;
        for (int o = 0; o < 1 + numPerf; ++o)
            if (optionArea (o).contains (e.getPosition())) { pick (o - 1);  return; }
    }
};

// the row of pattern keys, with "ALL 1 2 3" and the octave of real keys that does the same at its left
class PatternRow final : public Page
{
public:
    explicit PatternRow (StarProcessor& p) : Page (p)
    {
        remote = &tied (*this, new ComboBox(), "remote");
        if (auto* c = dynamic_cast<AudioParameterChoice*> (state.getParameter ("remote")))
        {
            remote->addItemList (c->choices, 1);
            attachment = std::make_unique<ParameterAttachment> (*c, [this] (float v) { remote->setSelectedItemIndex (roundToInt (v), dontSendNotification); });
            attachment->sendInitialUpdate();
            remote->onChange = [this] { attachment->setValueAsCompleteGesture ((float) remote->getSelectedItemIndex()); };
        }
        remote->setTooltip ("The octave of real keys that chooses the pattern as you play");
        keys = own (new PatternKeys (state));
        addAndMakeVisible (keys);
        keysFor = own (new KeysFor());
        keysFor->onPick = [this] (int perf) { keys->setTarget (perf);  tick(); };
        addAndMakeVisible (keysFor);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.setColour (pal.label.withMultipliedAlpha (0.7f));
        g.setFont (spaced (8.5f, 0.12f));
        g.drawText ("PATTERN", Rectangle<int> (MacroStrip::animX, 0, MacroStrip::animW, getHeight()), Justification::centred);
    }
    void resized() override
    {
        keysFor->setBounds (4, 0, 96, getHeight());
        remote->setBounds (104, 1, 90, getHeight() - 2);
        keys->setBounds (MacroStrip::macrosX, 0, MacroStrip::cellW * numMacro - 8, getHeight());
    }
    void tick() override                                   { keys->setLit (proc.getStatus().pattern[(size_t) jmax (0, keys->getTarget())]); }
    PatternKeys& patternKeys()                             { return *keys; }
    KeysFor& keysChooser()                                 { return *keysFor; }
private:
    ComboBox* remote = nullptr;
    PatternKeys* keys = nullptr;
    KeysFor* keysFor = nullptr;
    std::unique_ptr<ParameterAttachment> attachment;
};

} // namespace skweepy::star::gui
