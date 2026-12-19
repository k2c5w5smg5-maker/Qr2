// Magpipes: the small things on the header bar. A button with a drawn sign (the menu's three dots, the arrow that opens the
// undo list), the zoom steps, the help layer that writes short labels over the main parts of the screen, and the namer that
// gives each step of UNDO a name, so the undo list can say what each step was. StarEditor.cpp places them and builds the menus.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

#include "StarUiBase.h"

namespace skweepy::star::gui
{
using namespace juce;

// ---- a small button with a drawn sign on it: three dots (a menu) or an arrow pointing down (a list) ------------------------------------
class GlyphButton final : public Button
{
public:
    enum Glyph { dots, down };
    explicit GlyphButton (Glyph g) : Button ({}), glyph (g)  {}
    void paintButton (Graphics& g, bool highlighted, bool pressed) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, Colour(), highlighted, pressed);
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        const auto c = r.getCentre().translated (0.0f, -0.5f);
        const float u = jmin (r.getWidth(), r.getHeight()) * 0.16f;
        g.setColour ((getToggleState() ? pal.onInk : pal.ink).withMultipliedAlpha (isEnabled() ? 1.0f : 0.45f));
        Path p;
        if (glyph == dots)
            for (int i = -1; i <= 1; ++i) p.addEllipse (Rectangle<float> (u * 0.8f, u * 0.8f).withCentre ({ c.x + (float) i * u * 1.45f, c.y }));
        else
            p.addTriangle (c.x - u * 1.1f, c.y - u * 0.6f, c.x + u * 1.1f, c.y - u * 0.6f, c.x, c.y + u * 0.8f);
        g.fillPath (p);
    }
private:
    Glyph glyph;
};

// ---- zoom: the window's size as a percentage of 1280 x 900 --------------------------------------------------------------------------
namespace zoom
{
    inline const std::vector<int>& steps()                 { static const std::vector<int> s { 60, 75, 100, 125, 150, 200 };  return s; }
    inline constexpr int smallest = 60, largest = 200;
    // where the editor keeps the zoom: a plain property on the plug-in's state, saved with the project (not a parameter, so
    // nothing is marked changed and the host is not told). It is left out at 100 %.
    inline const Identifier property { "magpipesZoom" };
    inline String text (int percent)                       { return String (percent) + " %"; }
}

// ---- the help layer: short labels over the main parts of the screen; a click anywhere (or Esc) puts it away -----------------------------
class HelpLayer final : public Component
{
public:
    struct Tag { Rectangle<int> area;  String text;  bool small = false; };   // small: a header item, labelled just under the bar
    static constexpr int barBottom = 44;                   // the header bar's lower edge: the header items' labels hang in rows under it

    HelpLayer()                                            { setWantsKeyboardFocus (true);  setTitle ("Help labels"); }
    void setTags (std::vector<Tag> t)                      { tags = std::move (t);  repaint(); }
    const std::vector<Tag>& getTags() const                { return tags; }
    std::function<void()> onClose;

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (Colours::black.withAlpha (0.5f));
        for (const auto& t : tags)
        {
            const auto a = t.area.toFloat();
            g.setColour (pal.accent.withAlpha (t.small ? 0.55f : 0.7f));
            g.drawRoundedRectangle (a.reduced (1.0f), t.small ? 5.0f : 10.0f, t.small ? 1.0f : 1.5f);
            if (! t.small) { g.setColour (pal.accent.withAlpha (0.05f));  g.fillRoundedRectangle (a.reduced (1.0f), 10.0f); }
            const auto pill = pillFor (t);
            g.setColour (Colour (0xf00a0f14));
            g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
            g.setColour (pal.accent.withAlpha (0.9f));
            g.drawRoundedRectangle (pill.reduced (0.5f), pill.getHeight() * 0.5f, 1.0f);
            g.setColour (Colours::white);
            g.setFont (fontFor (t));
            g.drawText (t.text, pill, Justification::centred, false);
        }
        g.setColour (Colours::white.withAlpha (0.8f));
        g.setFont (thin (12.0f));
        g.drawText ("Click anywhere to close the labels", getLocalBounds().removeFromBottom (14).withTrimmedRight (12), Justification::centredRight);
    }
    void mouseDown (const MouseEvent&) override            { if (onClose) onClose(); }
    bool keyPressed (const KeyPress& k) override           { if (k == KeyPress::escapeKey && onClose) { onClose();  return true; } return false; }

private:
    static Font fontFor (const Tag& t)                     { return thin (t.small ? 11.0f : 13.5f); }
    // the label's pill: a header item's sits just under the bar, below the item; a part's sits in the middle of it
    Rectangle<float> pillFor (const Tag& t) const
    {
        const auto f = fontFor (t);
        const float w = GlyphArrangement::getStringWidth (f, t.text) + (t.small ? 14.0f : 22.0f);
        const float h = t.small ? 17.0f : 24.0f;
        auto pill = Rectangle<float> (w, h).withCentre (t.area.toFloat().getCentre());
        if (t.small) pill.setY ((float) barBottom + 2.0f + (float) smallRow (t) * 19.0f);
        return pill.constrainedWithin (getLocalBounds().toFloat().reduced (2.0f));
    }
    // header labels that would overlap the one before them drop a row
    int smallRow (const Tag& t) const
    {
        int row = 0;
        float lastRight[3] = { -1.0e9f, -1.0e9f, -1.0e9f };
        for (const auto& o : tags)
        {
            if (! o.small) continue;
            const float w = GlyphArrangement::getStringWidth (fontFor (o), o.text) + 14.0f;
            const float x = o.area.toFloat().getCentreX() - w * 0.5f;
            int r = 0;
            while (r < 2 && x < lastRight[r] + 4.0f) ++r;
            lastRight[r] = x + w;
            if (&o == &t) { row = r;  break; }
        }
        return row;
    }
    std::vector<Tag> tags;
};

// ---- names for the steps of UNDO ----------------------------------------------------------------------------------------------------
// Each change to a parameter reaches the plug-in's state tree through the undo manager. The namer notes which parameters a step
// changed; once a frame, before the editor starts the next step, it names the newest step after them ("Filter Cutoff", "Osc 1
// Level and 3 more", or the preset that was just loaded). A step that already has a name (one an action gave it) keeps it.
// Message thread only: a change made on another thread (a host saving the project flushes the tree) is not noted.
class UndoNamer final : private ValueTree::Listener
{
public:
    UndoNamer (AudioProcessorValueTreeState& s, UndoManager& u) : apvts (s), undo (u)   { apvts.state.addListener (this); }
    ~UndoNamer() override                                  { apvts.state.removeListener (this); }

    // once a frame, before a new step is begun
    void nameNewest (const String& presetName)
    {
        if (presetName != lastPreset) { presetPending = started;  lastPreset = presetName;  presetAge = 0; }   // not the preset the editor opened on
        else if (presetPending && touched.isEmpty() && ++presetAge > 45) presetPending = false;   // a preset that changed nothing
        started = true;
        if (touched.isEmpty() || undo.getNumActionsInCurrentTransaction() == 0) return;          // nothing new in the newest step
        const auto now = undo.getUndoDescription();
        if (now.isNotEmpty() && now != given) return;                                              // named by the action that made it
        given = describe();
        undo.setCurrentTransactionName (given);
    }
    // a new step begins: what is noted from here on belongs to it
    void startStep()                                       { touched.clear();  given.clear(); }

private:
    String describe()
    {
        if (presetPending && touched.size() > 1) { presetPending = false;  return "Load " + lastPreset; }
        const auto nameOf = [this] (const String& id) { auto* prm = apvts.getParameter (id);  return prm != nullptr ? prm->getName (48) : id; };
        if (touched.size() == 1) return nameOf (touched[0]);
        return nameOf (touched[0]) + " and " + String (touched.size() - 1) + " more";
    }
    void valueTreePropertyChanged (ValueTree& t, const Identifier& prop) override
    {
        static const Identifier valueId ("value"), idId ("id");
        if (prop != valueId || undo.isPerformingUndoRedo() || ! MessageManager::existsAndIsCurrentThread()) return;
        const auto id = t.getProperty (idId).toString();
        if (id.isNotEmpty()) touched.addIfNotAlreadyThere (id);
    }

    AudioProcessorValueTreeState& apvts;
    UndoManager& undo;
    StringArray touched;
    String given, lastPreset;
    bool presetPending = false, started = false;
    int presetAge = 0;
};

} // namespace skweepy::star::gui
