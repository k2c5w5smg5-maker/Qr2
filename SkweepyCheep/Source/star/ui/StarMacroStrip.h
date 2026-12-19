// Magpipes: the strip under the lower editor. At the left what the player's hands are doing (the pitch wheel, the mod wheel,
// the pressure, and the newest note's velocity and key, and the breath); then the sixteen macros. Under it the pattern keys:
// twelve keys that choose the performers' pattern, and the octave of real keys that does the same.
// Later packages add here: the macros' names and the bars of what they do (B5), and the animator's switch (A7, B7).
#pragma once

#include "StarUiBase.h"

namespace skweepy::star::gui
{

// ---- what one of the player's hands is doing: a small upright bar with its name under it. It is not a control. -------------------------
class HandBar final : public Component, public SettableTooltipClient
{
public:
    HandBar (const String& nameOnIt, bool bothWays) : name (nameOnIt), centred (bothWays)  {}
    void set (float v)                                     { v = jlimit (centred ? -1.0f : 0.0f, 1.0f, v);  if (std::abs (v - value) > 0.003f) { value = v;  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds();
        auto label = r.removeFromBottom (14);
        const auto slot = r.reduced (jmax (2, (r.getWidth() - 12) / 2), 4).toFloat();
        drawScreen (g, pal, slot, 4.0f);
        const float mid = centred ? slot.getCentreY() : slot.getBottom() - 2.0f;
        const float top = slot.getY() + 2.0f, bottom = slot.getBottom() - 2.0f;
        const float y = centred ? mid - value * (mid - top) : bottom - value * (bottom - top);
        const auto bar = Rectangle<float>::leftTopRightBottom (slot.getX() + 3.0f, jmin (y, mid), slot.getRight() - 3.0f, jmax (y, mid));
        g.setColour (pal.accent.withAlpha (0.85f));
        if (bar.getHeight() > 0.5f) g.fillRoundedRectangle (bar, 1.5f);
        if (centred)
        {
            g.setColour (Colours::white.withAlpha (0.35f));
            g.fillRect (slot.getX() + 2.0f, mid - 0.5f, slot.getWidth() - 4.0f, 1.0f);
        }
        g.setColour (pal.label.withMultipliedAlpha (0.8f));
        g.setFont (spaced (9.0f, 0.1f));
        g.drawText (name, label, Justification::centred);
    }
private:
    String name;
    bool centred;
    float value = 0.0f;
};

// ---- a small read-out: a name over a value ------------------------------------------------------------------------------------------------
class ReadOut final : public Component, public SettableTooltipClient
{
public:
    explicit ReadOut (const String& nameOnIt) : name (nameOnIt)  {}
    void set (const String& v, float lit)                  { if (v != value || std::abs (lit - glow) > 0.02f) { value = v;  glow = lit;  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().reduced (2, 4);
        const auto box = r.withTrimmedBottom (14).toFloat();
        drawScreen (g, pal, box, 5.0f);
        g.setColour (pal.accent.withAlpha (0.15f + 0.5f * glow));
        g.drawRoundedRectangle (box.reduced (0.6f), 5.0f, 1.0f);
        g.setColour (value.isEmpty() || value == "-" ? pal.line.withAlpha (0.35f) : pal.line);
        g.setFont (thin (13.0f));
        g.drawFittedText (value, box.toNearestInt().reduced (3, 0), Justification::centred, 1, 0.7f);
        g.setColour (pal.label.withMultipliedAlpha (0.8f));
        g.setFont (spaced (9.0f, 0.1f));
        g.drawText (name, r.removeFromBottom (14), Justification::centred);
    }
private:
    String name, value;
    float glow = 0.0f;
};

// ---- the macro strip ------------------------------------------------------------------------------------------------------------------
class MacroStrip final : public Page
{
public:
    explicit MacroStrip (StarProcessor& p) : Page (p)
    {
        bend = own (new HandBar ("PB", true));
        bend->setTooltip ("The pitch wheel, as the synth hears it");
        wheel = own (new HandBar ("MW", false));
        wheel->setTooltip ("The mod wheel (CC 1), as the synth hears it. Route it on the Matrix tab");
        press = own (new HandBar ("AT", false));
        press->setTooltip ("Aftertouch: how hard a held key is pressed, as the synth hears it");
        vel = own (new ReadOut ("VEL"));
        vel->setTooltip ("The newest note's velocity");
        key = own (new ReadOut ("KEY"));
        key->setTooltip ("The newest note");
        breath = own (new HandBar ("BREATH", false));
        breath->setTooltip ("A wind controller's breath (CC 2), as the synth hears it");
        for (Component* c : { (Component*) bend, (Component*) wheel, (Component*) press, (Component*) vel, (Component*) key, (Component*) breath }) addAndMakeVisible (c);
        for (int k = 0; k < numMacro; ++k)
            macros.push_back (&knob (*this, pid::macro (k), "macro " + String (k + 1), "Macro " + String (k + 1) + ": route it on the Matrix tab (most presets use 1 to 4)"));
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillRect (handsWidth, 10, 1, getHeight() - 20);                        // where the hands end and the macros start
        for (int k = 0; k < numMacro; ++k)                                       // each macro as the synth hears it: its knob, with the MAP added
        {
            const auto cell = macroCell (k);
            const float heard = jlimit (0.0f, 1.0f, heardNow[(size_t) k]);
            const auto slot = Rectangle<float> ((float) cell.getX() + 8.0f, (float) cell.getBottom() - 4.0f, (float) cell.getWidth() - 16.0f, 2.0f);
            g.setColour (Colours::white.withAlpha (0.07f));
            g.fillRoundedRectangle (slot, 1.0f);
            if (heard > 0.004f)
            {
                g.setColour (pal.accent.withAlpha (0.7f));
                g.fillRoundedRectangle (slot.withWidth (jmax (2.0f, slot.getWidth() * heard)), 1.0f);
            }
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 3);
        auto hands = r.removeFromLeft (handsWidth - 8);
        bend->setBounds (hands.removeFromLeft (34));
        wheel->setBounds (hands.removeFromLeft (34));
        press->setBounds (hands.removeFromLeft (34));
        hands.removeFromLeft (6);
        vel->setBounds (hands.removeFromLeft (44));
        key->setBounds (hands.removeFromLeft (44));
        breath->setBounds (hands.removeFromLeft (46));
        for (int k = 0; k < numMacro; ++k) macros[(size_t) k]->setBounds (macroCell (k).withTrimmedBottom (5));
    }
    void tick() override
    {
        const auto st = proc.getStatus();
        bend->set (st.bend);
        wheel->set (st.wheel);
        press->set (st.aftertouch);
        breath->set (st.breath);
        const bool sounding = st.key >= 0;
        vel->set (sounding ? String (roundToInt (st.velocity * 127.0f)) : String ("-"), sounding ? st.velocity : 0.0f);
        key->set (sounding ? MidiMessage::getMidiNoteName (st.key, true, true, 3) : String ("-"), sounding ? 1.0f : 0.0f);
        bool changed = false;
        for (int k = 0; k < numMacro; ++k)
            if (std::abs (st.macroHeard[(size_t) k] - heardNow[(size_t) k]) > 0.003f) { heardNow[(size_t) k] = st.macroHeard[(size_t) k];  changed = true; }
        if (changed) repaint();
    }
    static constexpr int handsWidth = 268;                 // the hands at the left, then the sixteen macros
private:
    Rectangle<int> macroCell (int k) const
    {
        const int x0 = handsWidth + 6, w = (getWidth() - x0 - 6) / numMacro;
        return { x0 + k * w, 2, w, getHeight() - 4 };
    }
    HandBar *bend = nullptr, *wheel = nullptr, *press = nullptr, *breath = nullptr;
    ReadOut *vel = nullptr, *key = nullptr;
    std::vector<ArcKnob*> macros;
    std::array<float, numMacro> heardNow {};
};

// ---- the pattern keys: twelve keys, one for each of the performers' patterns. A click sends every performer to that pattern ---------
class PatternKeys final : public Component, public SettableTooltipClient
{
public:
    explicit PatternKeys (APVTS& s) : state (s)
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
        setTooltip ("Click a key to send all three performers to that pattern. The lit key is the pattern performer 1 plays now");
    }
    int lit = 0;                                           // the pattern that is lit (0 to 11)
    void setLit (int p)                                    { p = jlimit (0, perfPatterns - 1, p);  if (p != lit) { lit = p;  repaint(); } }
    // sends every performer to one pattern (0 to 11)
    void choose (int p)
    {
        for (int k = 0; k < numPerf; ++k) setParamValue (state, pid::perf (k, "pattern"), (float) (jlimit (0, perfPatterns - 1, p) + 1));
        setLit (p);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const float w = (float) getWidth() / (float) perfPatterns;
        for (int i = 0; i < perfPatterns; ++i)
        {
            const auto cell = Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight()).reduced (1.0f, 1.0f);
            const bool on = i == lit, black = isBlack (i), hot = isMouseOver() && i == over;
            g.setColour (on ? runningLight().withAlpha (0.22f) : Colours::white.withAlpha (black ? 0.03f : (hot ? 0.10f : 0.06f)));
            g.fillRoundedRectangle (cell, 4.0f);
            g.setColour (on ? runningLight() : Colours::white.withAlpha (0.10f));
            g.drawRoundedRectangle (cell.reduced (0.5f), 4.0f, on ? 1.2f : 1.0f);
            if (on)
            {
                Path tri;
                const float cx = cell.getX() + 9.0f, cy = cell.getCentreY();
                tri.addTriangle (cx - 3.0f, cy - 4.0f, cx - 3.0f, cy + 4.0f, cx + 4.0f, cy);
                g.setColour (runningLight());
                g.fillPath (tri);
            }
            g.setColour (on ? runningLight() : pal.label.withMultipliedAlpha (black ? 0.55f : 0.8f));
            g.setFont (strong (11.0f));
            g.drawText (String (i + 1), cell.toNearestInt().withTrimmedLeft (18), Justification::centredLeft);
        }
    }
    void mouseMove (const MouseEvent& e) override          { const int i = at (e.x);  if (i != over) { over = i;  repaint(); } }
    void mouseExit (const MouseEvent&) override            { over = -1;  repaint(); }
    void mouseUp (const MouseEvent& e) override            { if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition())) choose (at (e.x)); }
private:
    int at (int x) const                                   { return jlimit (0, perfPatterns - 1, x * perfPatterns / jmax (1, getWidth())); }
    static bool isBlack (int i)                            { return i == 1 || i == 3 || i == 6 || i == 8 || i == 10; }
    APVTS& state;
    int over = -1;
};

// the row of pattern keys, with the octave of real keys that does the same at its left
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
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.setColour (pal.label.withMultipliedAlpha (0.75f));
        g.setFont (spaced (9.0f, 0.12f));
        g.drawText ("PATTERN KEYS", Rectangle<int> (6, 0, 92, getHeight()), Justification::centredLeft);
    }
    void resized() override
    {
        remote->setBounds (100, 1, MacroStrip::handsWidth - 104, getHeight() - 2);
        keys->setBounds (MacroStrip::handsWidth + 6, 0, getWidth() - MacroStrip::handsWidth - 12, getHeight());
    }
    void tick() override                                   { keys->setLit (proc.getStatus().pattern[0]); }
    PatternKeys& patternKeys()                             { return *keys; }
private:
    ComboBox* remote = nullptr;
    PatternKeys* keys = nullptr;
    std::unique_ptr<ParameterAttachment> attachment;
};

} // namespace skweepy::star::gui
