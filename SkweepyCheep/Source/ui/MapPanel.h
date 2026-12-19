// MAP on the screen, the same in every Skweepy plug-in: a small MAP pill in the header, and the panel it opens. With the panel
// open the player connects a MIDI controller, or a modulator, to any control of the plug-in, three ways:
//
//   click a control, then move a controller      the controller is learnt for that control
//   click a control, then click a modulator      (or the other way round: the modulator first, then the control)
//   drag a modulator onto a control              the control under the pointer is outlined; let go to connect
//
// The click really reaches the control: the map notes which parameter was touched, and the panel puts the value back once the
// control is let go, so a pick is never an edit. A drop finds the parameter by moving the control a little and back (a
// juce::Slider, a juce::ComboBox, a juce::Button that toggles). A control of another kind can say which parameter it drives
// with setMapParam(); one that does not is picked by clicking it, and the panel says so.
//
// Below the modulators are the two map LFOs' settings and the list of routes, each with its amount and a remove button.
// Nothing here knows about any one plug-in: it all comes from the ModMap. Drawn in each plug-in's own accent colour.
#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "../ModMap.h"

namespace skweepy::ui
{

// A control that is not a slider, a menu or a switch of the usual kind names its parameter here, once, where it is made:
// a modulator dropped on it then finds its target with no guessing, and the control is never moved to find out. An empty id
// says the control is no parameter's (a switch that does something else when it is flipped): it is left alone.
inline const juce::Identifier mapParamProperty { "skweepyMapParam" };
inline void setMapParam (juce::Component& control, const juce::String& paramId)   { control.getProperties().set (mapParamProperty, paramId); }

// the panel's own drawing for its sliders, menus and buttons (the loudness panel's, a little smaller), the same in every plug-in
class MapLook final : public juce::LookAndFeel_V4
{
public:
    explicit MapLook (juce::Colour a) : accent (a)
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff17161d));
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a3946));
        setColour (juce::ComboBox::arrowColourId, accent);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff17161d));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        setColour (juce::ScrollBar::thumbColourId, accent.withAlpha (0.55f));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto r = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 2.5f, (float) w, 5.0f);
        g.setColour (juce::Colour (0xff2a2933));
        g.fillRoundedRectangle (r, 2.5f);
        const bool fromMiddle = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && s.getProperties()["fromZero"];
        const float zero = fromMiddle ? (float) s.getPositionOfValue (0.0) : (float) x;
        g.setColour (accent.withAlpha (s.isEnabled() ? 0.9f : 0.3f));
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (std::min (zero, pos), r.getY(), std::max (zero, pos), r.getBottom()), 2.5f);
        if (fromMiddle)
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (juce::Rectangle<float> (1.0f, 9.0f).withCentre ({ zero, r.getCentreY() }));
        }
        g.setColour (juce::Colours::white.withAlpha (s.isEnabled() ? 1.0f : 0.4f));
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ pos, r.getCentreY() }));
        g.setColour (juce::Colours::black);
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ pos, r.getCentreY() }), 1.5f);
    }
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (juce::FontOptions (12.0f));
        return l;
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? accent : juce::Colour (0xff22212a).brighter (over ? 0.15f : 0.0f).darker (down ? 0.2f : 0.0f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? accent.brighter (0.4f) : juce::Colour (0xff4a4956));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    }
    // a button named "x" is a cross, drawn (it closes the panel, or removes a route)
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool down) override
    {
        if (b.getButtonText() != "x") { juce::LookAndFeel_V4::drawButtonText (g, b, over, down);  return; }
        const auto c = b.getLocalBounds().toFloat().getCentre();
        const float d = juce::jmin (4.0f, (float) juce::jmin (b.getWidth(), b.getHeight()) * 0.2f);
        g.setColour (juce::Colours::white.withAlpha (over ? 1.0f : 0.8f));
        g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 1.6f);
        g.drawLine (c.x - d, c.y + d, c.x + d, c.y - d, 1.6f);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override   { return juce::Font (juce::FontOptions ((float) h * 0.44f, juce::Font::bold)); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
        g.setColour (juce::Colour (0xff17161d));  g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colour (0xff3a3946));  g.drawRoundedRectangle (r, 6.0f, 1.0f);
        juce::Path p;
        const float cx = (float) w - 11.0f, cy = (float) h * 0.5f;
        p.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (accent.withAlpha (box.isEnabled() ? 1.0f : 0.4f));  g.fillPath (p);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override   { return juce::Font (juce::FontOptions (12.0f)); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (4, 1, box.getWidth() - 22, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Colour accent;
};

// ---- the open panel --------------------------------------------------------------------------------------------------------------
// A card floating over the editor (a child of `host`, the editor's content). While it exists the map is in picking mode.
// tick() is what its timer does; the chips call clickSource(), dragTo() and dropAt(). They are public so a check can work
// the panel with no mouse and no waiting.
class MapPanel final : public juce::Component, private juce::Timer
{
public:
    MapPanel (juce::Component& hostComponent, skweepy::map::ModMap& m, juce::Colour a) : host (hostComponent), map (m), accent (a), look (a)
    {
        setLookAndFeel (&look);
        addAndMakeVisible (closeBtn);
        closeBtn.setTooltip ("Close: the controls work as usual again");
        closeBtn.onClick = [this] { if (onClose) onClose(); };

        for (int i = 0; i < map.numSources(); ++i) chips.push_back (std::make_unique<Chip> (*this, i));
        for (auto& c : chips) chipHolder.addAndMakeVisible (*c);
        chipView.setViewedComponent (&chipHolder, false);
        chipView.setScrollBarsShown (true, false);
        chipView.setScrollBarThickness (8);
        addAndMakeVisible (chipView);

        for (int l = 0; l < skweepy::map::numLfos; ++l)
        {
            auto& q = lfos[(size_t) l];
            q.rate.setSliderStyle (juce::Slider::LinearHorizontal);
            q.rate.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 18);
            q.rate.setRange (0.02, 20.0);
            q.rate.setSkewFactorFromMidPoint (1.0);
            q.rate.textFromValueFunction = [] (double v) { return juce::String (v, v < 9.995 ? 2 : 1) + " Hz"; };
            q.rate.setTooltip ("How fast this LFO runs when it is free (not in time with the song)");
            q.shape.addItemList (skweepy::map::lfoShapeNames(), 1);
            q.shape.setTooltip ("The LFO's shape");
            q.sync.addItemList (skweepy::map::lfoSyncNames(), 1);
            q.sync.setTooltip ("Free runs at the rate; a note length follows the song's tempo");
            const auto push = [this, l]
            {
                auto& w = lfos[(size_t) l];
                map.setLfo (l, (float) w.rate.getValue(), w.shape.getSelectedItemIndex(), w.sync.getSelectedItemIndex());
                w.rate.setEnabled (w.sync.getSelectedItemIndex() <= 0);
            };
            q.rate.onValueChange = push;  q.shape.onChange = push;  q.sync.onChange = push;
            addAndMakeVisible (q.rate);  addAndMakeVisible (q.shape);  addAndMakeVisible (q.sync);
        }

        listView.setViewedComponent (&listHolder, false);
        listView.setScrollBarsShown (true, false);
        listView.setScrollBarThickness (8);
        addAndMakeVisible (listView);
        addAndMakeVisible (clearBtn);
        clearBtn.setTooltip ("Removes every route");
        clearBtn.onClick = [this] { map.clear();  selected = -1;  target = -1;  map.startLearn (-1);  say (startText()); };

        sendLookAndFeelChange();                                // the sliders make their value boxes again, in the panel's look
        map.setPicking (true);
        say (startText());
        startTimerHz (30);
        tick();
        for (auto& q : lfos) q.rate.updateText();
    }

    ~MapPanel() override
    {
        stopTimer();
        cancelDrag();
        if (toRestore >= 0) map.restore (toRestore);            // a pick that was still held is not left behind as an edit
        map.setPicking (false);
        setLookAndFeel (nullptr);
    }

    std::function<void()> onClose;
    static constexpr int panelW = 440, panelH = 470;
    // how high the card wants to be: panelH, and more for a plug-in with more modulators than three rows of chips hold
    static int idealHeight (const skweepy::map::ModMap& m)
    {
        const auto grid = chipGrid (m, panelW - 36, 1000);
        return panelH + juce::jlimit (0, 6, grid.rows - 3) * (chipH + chipGap);
    }
    static constexpr float newAmount = 0.25f;                   // how far a new modulator route moves its control, to start with

    // ---- what the timer does ---------------------------------------------------------------------------------------------------
    void tick()
    {
        const int cc = map.takeLearnt();                        // a controller moved while a picked control was waiting for one
        if (cc == skweepy::map::ModMap::learnFull)
        {
            target = -1;
            say ("All " + juce::String (skweepy::map::maxRoutes) + " routes are in use. Remove one to make room.");
        }
        if (cc >= 0 && target >= 0)
        {
            const int p = target;
            target = -1;
            say (skweepy::map::ccName (cc) + " now moves " + nameOf (p) + ". Its range is the slider in the list below.");
            select (routeFor (skweepy::map::midi, cc, p));
        }

        const int t = map.takeTouched();                        // a control was touched
        if (t >= 0) touched (t);

        const bool down = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
        if (toRestore >= 0)                                     // put it back once it is let go (the touch was a pick, not an edit)
        {
            ++waited;
            if (! down && (! map.isHeld (toRestore) || waited > 90)) { map.restore (toRestore);  toRestore = -1; }
        }
        else if (! down) map.refreshSnapshot();                 // nothing held: what the controls show now is what a pick goes back to

        syncRows();
        syncLfos();
        for (auto& c : chips) c->refresh();
    }

    // ---- what the modulator chips do ---------------------------------------------------------------------------------------------
    // a click: connects the modulator to the picked control, or (with none picked) keeps it lit for the next control touched
    void clickSource (int source)
    {
        if (source < 0 || source >= map.numSources()) return;
        if (target >= 0)             connect (source, target);
        else if (armed == source)    { armed = -1;  say (startText()); }
        else                         { armed = source;  say (map.source (source).name + " chosen. Now click any knob, slider or button (or click " + map.source (source).name + " again to let it go)."); }
        repaintChips();
    }

    // while a chip is dragged: outlines the control under the pointer (a point in the host's coordinates)
    void dragTo (int source, juce::Point<int> inHost)
    {
        if (source < 0 || source >= map.numSources()) return;
        if (overlay == nullptr)
        {
            overlay = std::make_unique<Overlay> (accent);
            host.addAndMakeVisible (*overlay);
            overlay->setBounds (host.getLocalBounds());
        }
        overlay->toFront (false);
        const auto hit = hitAt (inHost);
        const auto name = map.source (source).name;
        overlay->show (hit.control != nullptr ? host.getLocalArea (hit.control, hit.control->getLocalBounds()) : juce::Rectangle<int>(), inHost, name);
        say (hit.control != nullptr ? "Let go to connect " + name + " to this control."
                                    : "Drag " + name + " onto a knob, slider, menu or switch.");
    }

    // a chip let go at a point of the host: connects the modulator to the control there. Returns the route, or -1
    int dropAt (int source, juce::Point<int> inHost)
    {
        cancelDrag();
        if (source < 0 || source >= map.numSources()) return -1;
        const auto hit = hitAt (inHost);
        if (hit.overPanel) { say (startText());  return -1; }                       // let go over the panel: nothing meant
        const int p = hit.param >= 0 ? hit.param : (hit.control != nullptr ? probe (*hit.control) : -1);
        if (p < 0)
        {
            armed = source;                                                         // the chip stays lit, so the click finishes the job
            target = -1;
            map.startLearn (-1);
            say ("Could not tell which control that is. Click it instead.");
            repaintChips();
            return -1;
        }
        return connect (source, p);
    }

    void cancelDrag()
    {
        if (overlay != nullptr) { host.removeChildComponent (overlay.get());  overlay.reset(); }
    }

    // Which parameter a control drives, found by moving it and putting it back: a slider a little way (all the way only if that
    // was not enough to tell), a menu to another item, a switch flipped. A button that does not toggle is never clicked, and one
    // of a group (tabs) is left alone. -1: it could not be told.
    int probe (juce::Component& control)
    {
        if (control.getProperties().contains (mapParamProperty))            // it says so itself: nothing is moved
            return map.indexOf (control.getProperties()[mapParamProperty].toString());
        if (auto* s = dynamic_cast<juce::Slider*> (&control))
        {
            if (s->isTwoValue() || s->isThreeValue() || ! (s->getMaximum() > s->getMinimum())) return -1;
            const double was = s->getValue(), lo = s->getMinimum(), hi = s->getMaximum(), up = was - lo < (hi - lo) * 0.5 ? 1.0 : -1.0;
            const double step = juce::jmax (s->getInterval(), (hi - lo) * 0.01);
            for (const double other : { was + up * step, up > 0.0 ? hi : lo })
            {
                map.beginProbe();
                s->setValue (other, juce::sendNotificationSync);
                s->setValue (was, juce::sendNotificationSync);
                const int p = map.endProbe();
                if (p >= 0) return p;
            }
            return -1;
        }
        if (auto* c = dynamic_cast<juce::ComboBox*> (&control))
        {
            const int was = c->getSelectedItemIndex();
            int other = -1;
            for (int i = 0; i < c->getNumItems() && other < 0; ++i)
                if (i != was && c->isItemEnabled (c->getItemId (i))) other = i;
            if (was < 0 || other < 0) return -1;
            map.beginProbe();
            c->setSelectedItemIndex (other, juce::sendNotificationSync);
            c->setSelectedItemIndex (was, juce::sendNotificationSync);
            return map.endProbe();
        }
        if (auto* b = dynamic_cast<juce::Button*> (&control))
        {
            if (! b->getClickingTogglesState() || b->getRadioGroupId() != 0) return -1;
            const bool was = b->getToggleState();
            map.beginProbe();
            b->setToggleState (! was, juce::sendNotificationSync);
            b->setToggleState (was, juce::sendNotificationSync);
            return map.endProbe();
        }
        return -1;
    }

    // the control a modulator would be dropped on at a point of the host (nullptr: none that can be told)
    juce::Component* controlAt (juce::Point<int> inHost) const   { return hitAt (inHost).control; }

    // keeps the whole card inside the host, wherever it is asked to go
    void moveTo (juce::Point<int> topLeft)
    {
        setTopLeftPosition (juce::jlimit (4, juce::jmax (4, host.getWidth() - getWidth() - 4), topLeft.x),
                            juce::jlimit (4, juce::jmax (4, host.getHeight() - getHeight() - 4), topLeft.y));
    }

    // ---- what the panel shows (a check reads these) --------------------------------------------------------------------------------
    const juce::String& statusText() const       { return status; }
    int pickedParam() const                      { return target; }
    int litSource() const                        { return armed; }
    int selectedRoute() const                    { return selected; }
    juce::Rectangle<int> outlined() const        { return overlay != nullptr ? overlay->target : juce::Rectangle<int>(); }
    bool isDragging() const                      { return overlay != nullptr; }
    int numRows() const                          { return (int) rows.size(); }
    int rowRoute (int i) const                   { return rowOk (i) ? rows[(size_t) i]->route : -1; }
    juce::String rowText (int i) const           { return rowOk (i) ? rows[(size_t) i]->text() : juce::String(); }
    juce::Slider* rowAmount (int i)              { return rowOk (i) ? &rows[(size_t) i]->amount : nullptr; }
    juce::Button* rowRemove (int i)              { return rowOk (i) ? &rows[(size_t) i]->remove : nullptr; }
    int numChips() const                         { return (int) chips.size(); }
    juce::Component* chip (int i)                { return i >= 0 && i < (int) chips.size() ? chips[(size_t) i].get() : nullptr; }
    juce::Button& clearButton()                  { return clearBtn; }
    juce::Button& closeButton()                  { return closeBtn; }
    juce::Slider& lfoRate (int l)                { return lfos[(size_t) (l & 1)].rate; }
    juce::ComboBox& lfoShape (int l)             { return lfos[(size_t) (l & 1)].shape; }
    juce::ComboBox& lfoSync (int l)              { return lfos[(size_t) (l & 1)].sync; }

    // ---- drawing -------------------------------------------------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0.0f, 4.0f), 14.0f);
        r = r.reduced (2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141319), 0.0f, r.getY(), juce::Colour (0xff0a0a0e), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);                      // solid: the controls under the card must not show through its words
        g.setColour (accent.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 12.0f, 1.5f);

        g.setColour (accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText ("MAP", titleArea, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (map.takesMidi() ? "controllers and modulators, onto any control" : "modulators, onto any control",
                    titleArea.withTrimmedLeft (44).withTrimmedRight (6), juce::Justification::centredRight);

        // what to do next
        const auto box = statusArea.toFloat();
        g.setColour (juce::Colour (0xff17161d));
        g.fillRoundedRectangle (box, 7.0f);
        g.setColour (accent.withAlpha (0.9f));
        g.fillRoundedRectangle (box.withWidth (3.0f).reduced (0.0f, 6.0f).translated (5.0f, 0.0f), 1.5f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (status, statusArea.withTrimmedLeft (15).withTrimmedRight (8), juce::Justification::centredLeft, 2, 0.85f);

        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText ("MODULATORS", capSources, juce::Justification::centredLeft);
        g.drawText ("MAP LFOS", capLfos, juce::Justification::centredLeft);
        g.drawText ("ROUTES", capRoutes, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (9.5f));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ("click one, or drag it onto a control", capSources, juce::Justification::centredRight);
        g.drawText ("every plug-in has these two", capLfos, juce::Justification::centredRight);
        g.drawText (juce::String ((int) rows.size()) + " of " + juce::String (skweepy::map::maxRoutes), capRoutes, juce::Justification::centredRight);

        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        for (int l = 0; l < skweepy::map::numLfos; ++l)
            g.drawText (l == 0 ? "LFO A" : "LFO B", lfoLabels[(size_t) l], juce::Justification::centredLeft);

        // the list's bed, and a word when it is empty
        g.setColour (juce::Colour (0xff101015));
        g.fillRoundedRectangle (listView.getBounds().toFloat().expanded (3.0f, 2.0f), 6.0f);
        if (rows.empty())
        {
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.setFont (juce::FontOptions (11.5f));
            g.drawText ("No routes yet.", listView.getBounds(), juce::Justification::centred);
        }
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText ("Saved with the project, not with presets.", footNote, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto in = getLocalBounds().reduced (18, 14);
        titleArea = in.removeFromTop (22);
        closeBtn.setBounds (titleArea.removeFromRight (26));
        in.removeFromTop (6);
        statusArea = in.removeFromTop (36);
        in.removeFromTop (8);

        capSources = in.removeFromTop (14);
        in.removeFromTop (2);
        {   // the chips, in rows: as many across as fit their names. The list below keeps room for four routes; rows of chips
            // beyond what is left scroll.
            const int most = juce::jmax (2, (in.getHeight() - (9 + 16 + 55 + 9 + 18 + 32) - (4 * rowH + 4) + chipGap) / (chipH + chipGap));
            const auto grid = chipGrid (map, in.getWidth(), most);
            const int shownRows = juce::jlimit (1, most, grid.rows), n = (int) chips.size();
            chipView.setBounds (in.removeFromTop (shownRows * chipH + (shownRows - 1) * chipGap));
            chipHolder.setSize (grid.width, juce::jmax (1, grid.rows * chipH + (grid.rows - 1) * chipGap));
            const float w = ((float) grid.width - (float) ((grid.perRow - 1) * chipGap)) / (float) grid.perRow;
            for (int i = 0; i < n; ++i)
            {
                const int col = i % grid.perRow, row = i / grid.perRow;
                const int x0 = juce::roundToInt ((float) col * (w + (float) chipGap)), x1 = juce::roundToInt ((float) col * (w + (float) chipGap) + w);
                chips[(size_t) i]->setBounds (x0, row * (chipH + chipGap), x1 - x0, chipH);
            }
        }
        in.removeFromTop (9);

        capLfos = in.removeFromTop (14);
        in.removeFromTop (2);
        for (int l = 0; l < skweepy::map::numLfos; ++l)
        {
            auto row = in.removeFromTop (26);
            if (l == 0) in.removeFromTop (3);
            auto& q = lfos[(size_t) l];
            lfoLabels[(size_t) l] = row.removeFromLeft (46);
            q.sync.setBounds (row.removeFromRight (78).reduced (0, 2));  row.removeFromRight (6);
            q.shape.setBounds (row.removeFromRight (92).reduced (0, 2));  row.removeFromRight (8);
            q.rate.setBounds (row);
        }
        in.removeFromTop (9);

        capRoutes = in.removeFromTop (14);
        in.removeFromTop (4);
        auto foot = in.removeFromBottom (24);
        in.removeFromBottom (8);
        clearBtn.setBounds (foot.removeFromRight (84));
        footNote = foot;
        listView.setBounds (in.reduced (3, 2));
        layoutRows();
    }

    // the title bar moves the card, so it never has to hide the control the player wants
    void mouseDown (const juce::MouseEvent& e) override
    {
        moving = e.getPosition().y < statusArea.getY();
        downAt = e.getEventRelativeTo (&host).getPosition();
        cardAt = getPosition();
    }
    void mouseDrag (const juce::MouseEvent& e) override   { if (moving) moveTo (cardAt + (e.getEventRelativeTo (&host).getPosition() - downAt)); }
    void mouseUp (const juce::MouseEvent&) override       { moving = false; }
    void parentSizeChanged() override                     { moveTo (getPosition()); }

private:
    // ---- a modulator: click it, or drag it onto a control. A small meter along its foot shows what it is doing now --------------
    class Chip final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Chip (MapPanel& p, int i) : panel (p), index (i)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip (panel.map.source (i).name + ": click it and then a control, or drag it onto a control");
        }
        void refresh()
        {
            const float v = juce::jlimit (-1.0f, 1.0f, panel.map.sourceValue (index));
            if (std::abs (v - value) > 0.004f) { value = v;  repaint(); }
        }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f);
            const bool lit = panel.armed == index;
            g.setColour (lit ? panel.accent : juce::Colour (0xff22212a).brighter (isMouseOverOrDragging() ? 0.18f : 0.0f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (lit ? panel.accent.brighter (0.4f) : juce::Colour (0xff4a4956));
            g.drawRoundedRectangle (r, 6.0f, 1.1f);
            g.setColour (lit ? juce::Colours::black : juce::Colours::white);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (panel.map.source (index).name, getLocalBounds().withTrimmedBottom (6).reduced (3, 0), juce::Justification::centred);

            // one-way modulators fill from the left, two-way ones from the middle
            const auto track = juce::Rectangle<float> (r.getX() + 8.0f, r.getBottom() - 7.0f, r.getWidth() - 16.0f, 3.0f);
            g.setColour (lit ? juce::Colours::black.withAlpha (0.3f) : juce::Colour (0xff0d0c11));
            g.fillRoundedRectangle (track, 1.5f);
            const bool twoWay = panel.map.source (index).bipolar;
            const float from = twoWay ? track.getCentreX() : track.getX();
            const float to = twoWay ? track.getCentreX() + value * track.getWidth() * 0.5f : track.getX() + juce::jlimit (0.0f, 1.0f, value) * track.getWidth();
            g.setColour (lit ? juce::Colours::black : panel.accent);
            g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (std::min (from, to), track.getY(), std::max (from, to), track.getBottom()), 1.5f);
        }
        void mouseEnter (const juce::MouseEvent&) override   { repaint(); }
        void mouseExit (const juce::MouseEvent&) override    { repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragged && e.getDistanceFromDragStart() < 6) return;
            dragged = true;
            panel.dragTo (index, e.getEventRelativeTo (&panel.host).getPosition());
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (dragged)  { dragged = false;  panel.dropAt (index, e.getEventRelativeTo (&panel.host).getPosition()); }
            else if (getLocalBounds().contains (e.getPosition())) panel.clickSource (index);
        }

    private:
        MapPanel& panel;
        const int index;
        float value = 0.0f;
        bool dragged = false;
    };

    // ---- one route in the list: what moves what, how much, and a button to remove it ----------------------------------------------
    class Row final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Row (MapPanel& p, int r) : panel (p), route (r)
        {
            const auto v = panel.map.route (route);
            amount.setSliderStyle (juce::Slider::LinearHorizontal);
            amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 18);
            amount.setRange (-100.0, 100.0, 1.0);
            amount.getProperties().set ("fromZero", true);
            amount.textFromValueFunction = [] (double x) { return (x > 0.0 ? "+" : "") + juce::String (juce::roundToInt (x)) + " %"; };
            amount.setScrollWheelEnabled (false);                  // the wheel scrolls the list
            amount.setValue ((double) v.amount * 100.0, juce::dontSendNotification);
            amount.updateText();
            amount.setTooltip (v.kind == skweepy::map::midi ? "The controller's range: 100 % is the whole way. Below zero the control runs backwards."
                                                            : "How far the modulator moves the control: up to 100 % of its range, either way. The knob itself stays where it is.");
            amount.onValueChange = [this] { panel.map.setAmount (route, (float) (amount.getValue() / 100.0)); };
            amount.onDragStart = [this] { panel.highlight (route); };
            remove.setTooltip ("Removes this route");
            remove.onClick = [this] { panel.map.removeRoute (route); };
            addAndMakeVisible (amount);  addAndMakeVisible (remove);
            setTooltip (text());
        }
        juce::String from() const
        {
            const auto v = panel.map.route (route);
            return v.kind == skweepy::map::midi ? skweepy::map::ccName (v.cc) : panel.map.source (v.source).name;
        }
        juce::String to() const      { return panel.map.paramName (panel.map.route (route).param); }
        juce::String text() const    { return from() + " -> " + to(); }

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.0f, 1.0f);
            if (panel.selected == route)
            {
                g.setColour (panel.accent.withAlpha (0.16f));
                g.fillRoundedRectangle (r, 5.0f);
                g.setColour (panel.accent);
                g.fillRoundedRectangle (r.withWidth (3.0f).reduced (0.0f, 4.0f), 1.5f);
            }
            auto t = words.toFloat();
            const auto bold = juce::Font (juce::FontOptions (11.5f, juce::Font::bold));
            const float w = juce::jmin (t.getWidth() * 0.45f, std::ceil (juce::GlyphArrangement::getStringWidth (bold, from())) + 2.0f);
            g.setFont (bold);
            g.setColour (panel.accent);
            g.drawText (from(), t.removeFromLeft (w), juce::Justification::centredLeft);
            const auto a = t.removeFromLeft (18.0f);                  // an arrow
            const float y = a.getCentreY(), x0 = a.getX() + 4.0f, x1 = a.getRight() - 4.0f;
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawLine (x0, y, x1, y, 1.3f);
            g.drawLine (x1 - 3.5f, y - 3.0f, x1, y, 1.3f);
            g.drawLine (x1 - 3.5f, y + 3.0f, x1, y, 1.3f);
            g.setFont (juce::FontOptions (11.5f));
            g.setColour (juce::Colours::white);
            g.drawText (to(), t, juce::Justification::centredLeft);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 2);
            r.removeFromLeft (9);
            remove.setBounds (r.removeFromRight (22).withSizeKeepingCentre (20, 20));
            r.removeFromRight (4);
            amount.setBounds (r.removeFromRight (juce::jmin (156, r.getWidth() / 2)));
            r.removeFromRight (4);
            words = r;
        }
        void mouseDown (const juce::MouseEvent&) override   { panel.highlight (route); }

        MapPanel& panel;
        const int route;
        juce::Slider amount;
        juce::TextButton remove { "x" };
        juce::Rectangle<int> words;
    };

    // ---- what is drawn over the whole editor while a chip is dragged: the control under the pointer, and the chip in hand ---------
    class Overlay final : public juce::Component
    {
    public:
        explicit Overlay (juce::Colour a) : accent (a)   { setInterceptsMouseClicks (false, false); }
        void show (juce::Rectangle<int> control, juce::Point<int> pointer, const juce::String& text)
        {
            if (control == target && pointer == at && text == name) return;
            target = control;  at = pointer;  name = text;
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            if (! target.isEmpty())
            {
                const auto r = target.toFloat().expanded (3.0f);
                g.setColour (accent.withAlpha (0.18f));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (accent);
                g.drawRoundedRectangle (r, 6.0f, 2.0f);
            }
            const auto font = juce::Font (juce::FontOptions (11.0f, juce::Font::bold));
            const float w = std::ceil (juce::GlyphArrangement::getStringWidth (font, name)) + 18.0f;
            auto chip = juce::Rectangle<float> ((float) at.x + 10.0f, (float) at.y + 12.0f, w, 22.0f);
            chip.setX (juce::jlimit (2.0f, juce::jmax (2.0f, (float) getWidth() - w - 2.0f), chip.getX()));
            chip.setY (juce::jlimit (2.0f, juce::jmax (2.0f, (float) getHeight() - 24.0f), chip.getY()));
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (chip.translated (0.0f, 2.0f), 6.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (chip, 6.0f);
            g.setColour (juce::Colours::black);
            g.setFont (font);
            g.drawText (name, chip, juce::Justification::centred);
        }
        juce::Rectangle<int> target;
        juce::Point<int> at;
        juce::String name;
        juce::Colour accent;
    };

    struct Lfo { juce::Slider rate;  juce::ComboBox shape, sync; };
    struct Shown { int route, kind, source, param, cc;  bool operator== (const Shown& o) const { return route == o.route && kind == o.kind && source == o.source && param == o.param && cc == o.cc; } };
    struct Hit { juce::Component* control = nullptr;  int param = -1;  bool overPanel = false; };

    void timerCallback() override   { tick(); }

    juce::String startText() const  { return "Click any knob, slider or button. Or drag a modulator from below onto one."; }
    void say (const juce::String& s)  { if (status != s) { status = s;  repaint(); } }
    void repaintChips()             { for (auto& c : chips) c->repaint(); }
    bool rowOk (int i) const        { return i >= 0 && i < (int) rows.size(); }
    juce::String nameOf (int p) const                               // a parameter's name, short enough for the status line
    {
        const auto n = map.paramName (p);
        return n.length() > 30 ? n.substring (0, 28).trimEnd() + "..." : n;
    }

    // a control was touched while the panel is open: it is the target (or, with a modulator lit, the connection is made)
    void touched (int p)
    {
        if (toRestore >= 0 && toRestore != p) map.restore (toRestore);
        toRestore = p;
        waited = 0;
        if (armed >= 0) { connect (armed, p);  return; }
        target = p;
        map.startLearn (p);                                         // moving a controller now maps it
        say (nameOf (p) + " picked. " + (map.takesMidi() ? "Move a MIDI controller, or click a modulator below." : "Now click a modulator below."));
    }

    // makes the modulator route and shows it in the list, ready for its amount
    int connect (int source, int p)
    {
        const int r = map.addModRoute (source, p, newAmount);
        armed = -1;
        target = -1;
        map.startLearn (-1);
        repaintChips();
        if (r < 0) { say ("All " + juce::String (skweepy::map::maxRoutes) + " routes are in use. Remove one to make room.");  return -1; }
        say (map.source (source).name + " now moves " + nameOf (p) + ". Set how much with its slider in the list below.");
        select (r);
        return r;
    }

    int routeFor (int kind, int sourceOrCc, int p) const
    {
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        {
            const auto v = map.route (r);
            if (v.kind == kind && v.param == p && (kind == skweepy::map::midi ? v.cc : v.source) == sourceOrCc) return r;
        }
        return -1;
    }

    // marks a row (the rows themselves call this: nothing is rebuilt under their feet)
    void highlight (int r)
    {
        if (selected == r) return;
        selected = r;
        listHolder.repaint();
    }
    // marks a route's row and brings it into view
    void select (int r)
    {
        selected = r;
        syncRows();
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i]->route == r)
                listView.setViewPosition (0, juce::jlimit (0, juce::jmax (0, listHolder.getHeight() - listView.getHeight()),
                                                           (int) i * rowH - (listView.getHeight() - rowH) / 2));
        listHolder.repaint();
    }

    // the list follows the map: rows are made again only when the routes themselves changed, never while one is being used
    void syncRows()
    {
        std::vector<Shown> now;
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        {
            const auto v = map.route (r);
            if (v.kind != skweepy::map::none && map.param (v.param) != nullptr) now.push_back ({ r, v.kind, v.source, v.param, v.cc });
        }
        if (! (now == shown))
        {
            shown = now;
            rows.clear();
            for (const auto& s : shown)
            {
                rows.push_back (std::make_unique<Row> (*this, s.route));
                listHolder.addAndMakeVisible (*rows.back());
                rows.back()->sendLookAndFeelChange();
            }
            bool still = false;
            for (const auto& s : shown) still = still || s.route == selected;
            if (! still) selected = -1;
            layoutRows();
            repaint();
        }
        for (auto& row : rows)
        {
            const double a = (double) map.route (row->route).amount * 100.0;
            if (std::abs (row->amount.getValue() - a) > 0.5 && ! row->amount.isMouseButtonDown (true)) row->amount.setValue (a, juce::dontSendNotification);
        }
    }
    void layoutRows()
    {
        const int h = (int) rows.size() * rowH;
        const int w = listView.getWidth() - (h > listView.getHeight() ? 10 : 0);
        listHolder.setSize (juce::jmax (1, w), juce::jmax (1, h));
        for (size_t i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, (int) i * rowH, w, rowH);
    }

    // the LFO controls follow the map too (a project loaded while the panel is open)
    void syncLfos()
    {
        for (int l = 0; l < skweepy::map::numLfos; ++l)
        {
            auto& q = lfos[(size_t) l];
            if (std::abs (q.rate.getValue() - (double) map.lfoRate (l)) > 1.0e-4 && ! q.rate.isMouseButtonDown (true))
                q.rate.setValue ((double) map.lfoRate (l), juce::dontSendNotification);
            if (q.shape.getSelectedItemIndex() != map.lfoShape (l)) q.shape.setSelectedItemIndex (map.lfoShape (l), juce::dontSendNotification);
            if (q.sync.getSelectedItemIndex() != map.lfoSync (l))   q.sync.setSelectedItemIndex (map.lfoSync (l), juce::dontSendNotification);
            q.rate.setEnabled (map.lfoSync (l) == 0);
        }
    }

    // What is under a point of the host, for a drop: the panel itself (nothing meant), a control that names its parameter, a
    // slider, menu or button (the nearest going up from what was hit), or the one control inside what was hit (a knob's name
    // under the knob, a menu's caption).
    Hit hitAt (juce::Point<int> inHost) const
    {
        Hit h;
        if (getBounds().contains (inHost)) { h.overPanel = true;  return h; }
        juce::Component* under = nullptr;
        for (int i = host.getNumChildComponents(); --i >= 0 && under == nullptr;)
        {
            auto* child = host.getChildComponent (i);
            if (child == this || child == overlay.get() || ! child->isVisible()) continue;
            under = child->getComponentAt (child->getLocalPoint (&host, inHost));
        }
        juce::Component* button = nullptr;
        for (auto* c = under; c != nullptr && c != &host; c = c->getParentComponent())
        {
            if (c->getProperties().contains (mapParamProperty))
            {
                const int p = map.indexOf (c->getProperties()[mapParamProperty].toString());
                if (p >= 0) { h.control = c;  h.param = p; }
                return h;                                                   // (named as no parameter's: nothing to drop on)
            }
            if (dynamic_cast<juce::Slider*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr) { h.control = c;  return h; }
            if (button == nullptr && dynamic_cast<juce::Button*> (c) != nullptr) button = c;
        }
        if (button != nullptr) { h.control = button;  return h; }
        if (under != nullptr && under != &host)
        {
            juce::Component* only = nullptr;
            int found = 0;
            for (auto* c : under->getChildren())
                if (c->isVisible() && (dynamic_cast<juce::Slider*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr || dynamic_cast<juce::Button*> (c) != nullptr))
                    { only = c;  ++found; }
            if (found == 1) h.control = only;
        }
        return h;
    }

    // how the chips are laid out in a width: how many across, how many rows, and the width left when they have to scroll
    struct Grid { int perRow, rows, width; };
    static Grid chipGrid (const skweepy::map::ModMap& m, int width, int mostRows)
    {
        float widest = 40.0f;
        for (int i = 0; i < m.numSources(); ++i)
            widest = juce::jmax (widest, juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)), m.source (i).name));
        const int n = m.numSources(), minW = juce::jmax (60, (int) widest + 18);
        Grid g { juce::jmax (1, (width + chipGap) / (minW + chipGap)), 1, width };
        g.rows = (n + g.perRow - 1) / g.perRow;
        if (g.rows > mostRows)                                      // a scroll bar takes some of the width
        {
            g.width = width - 10;
            g.perRow = juce::jmax (1, (g.width + chipGap) / (minW + chipGap));
            g.rows = (n + g.perRow - 1) / g.perRow;
        }
        g.perRow = juce::jmin (g.perRow, juce::jmax (1, n));
        return g;
    }

    static constexpr int rowH = 26, chipH = 26, chipGap = 5;

    juce::Component& host;
    skweepy::map::ModMap& map;
    juce::Colour accent;
    MapLook look;
    juce::TextButton closeBtn { "x" }, clearBtn { "CLEAR ALL" };
    juce::Viewport chipView, listView;
    juce::Component chipHolder, listHolder;
    std::vector<std::unique_ptr<Chip>> chips;
    std::array<Lfo, skweepy::map::numLfos> lfos;
    std::vector<std::unique_ptr<Row>> rows;
    std::vector<Shown> shown;
    std::unique_ptr<Overlay> overlay;
    juce::String status;
    juce::Rectangle<int> titleArea, statusArea, capSources, capLfos, capRoutes, footNote;
    std::array<juce::Rectangle<int>, skweepy::map::numLfos> lfoLabels;
    int target = -1;            // the parameter picked, waiting for a controller or a modulator
    int armed = -1;             // the modulator lit, waiting for a control
    int toRestore = -1;         // the parameter whose touch is put back once it is let go
    int waited = 0;
    int selected = -1;          // the route marked in the list
    bool moving = false;
    juce::Point<int> downAt, cardAt;
};

// ---- the pill in the header, and the panel it opens --------------------------------------------------------------------------------
// Give it the editor's content (the panel opens over it, under the pill, and can be moved) and place the pill with setBounds like
// any control: about 52 x 28 beside the loudness pill. It lights up while the panel is open and counts the routes.
class MapButton final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    MapButton (juce::Component& hostComponent, skweepy::map::ModMap& m, juce::Colour a, juce::Colour ink = juce::Colours::white)
        : host (hostComponent), map (m), accent (a), text (ink)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (map.takesMidi() ? "Map: connect a MIDI controller, or a modulator, to any control"
                                    : "Map: connect a modulator to any control");
        setTitle ("Map");
        shown = map.numRoutes();
        startTimerHz (10);
    }
    ~MapButton() override        { close(); }

    bool isOpen() const          { return panel != nullptr; }
    MapPanel* getPanel() const   { return panel.get(); }
    int shownRoutes() const      { return shown; }

    // the first MAP pill inside a window (nullptr: there is none)
    static MapButton* findIn (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (auto* b = dynamic_cast<MapButton*> (child)) return b;
            if (auto* b = findIn (*child)) return b;
        }
        return nullptr;
    }
    // Opens the panel of every pill inside a window (the check tools use it to take a picture of the panel).
    static void openAllIn (juce::Component& c)
    {
        for (int i = 0; i < c.getNumChildComponents(); ++i)          // by number: opening a panel adds a child, often to c itself
        {
            auto* child = c.getChildComponent (i);
            if (auto* b = dynamic_cast<MapButton*> (child)) { if (! b->isOpen()) b->open(); }
            else openAllIn (*child);
        }
    }

    void open()
    {
        if (panel != nullptr) return;
        panel = std::make_unique<MapPanel> (host, map, accent);
        const juce::Component::SafePointer<MapButton> safe (this);
        panel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->close(); }); };
        host.addAndMakeVisible (*panel);
        placePanel();
        tick();
        repaint();
    }
    void close()
    {
        if (panel == nullptr) return;
        leftAt = panel->getPosition();                               // it opens again where the player left it
        placed = true;
        host.removeChildComponent (panel.get());
        panel.reset();
        repaint();
    }

    // what the timer does: the count on the pill follows the map
    void tick()
    {
        const int n = map.numRoutes();
        if (n != shown) { shown = n;  repaint(); }
    }

    void mouseUp (const juce::MouseEvent& e) override   { if (getLocalBounds().contains (e.getPosition())) { if (isOpen()) close(); else open(); } }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = r.getHeight() * 0.5f;
        const auto dark = juce::Colour (0xff0d0c11);
        g.setColour (isOpen() ? accent : dark.withAlpha (0.92f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (isOpen() ? accent.brighter (0.4f) : accent.withAlpha (isMouseOver() ? 0.9f : 0.55f));
        g.drawRoundedRectangle (r, rad, isOpen() ? 1.8f : 1.2f);

        auto in = r.reduced (rad * 0.55f, 2.0f);
        const float hgt = in.getHeight();
        if (shown > 0)                                               // the number of routes, in a small disc at the right
        {
            const auto count = juce::String (shown);
            const float d = hgt * 0.62f, w = count.length() > 1 ? d * 1.3f : d;
            const auto disc = juce::Rectangle<float> (w, d).withCentre ({ in.getRight() - w * 0.5f, in.getCentreY() });
            in.removeFromRight (w + 1.0f);
            g.setColour (isOpen() ? dark : accent);
            g.fillRoundedRectangle (disc, d * 0.5f);
            g.setColour (isOpen() ? text : dark);
            g.setFont (juce::FontOptions (d * 0.74f, juce::Font::bold));
            g.drawText (count, disc, juce::Justification::centred);
        }
        g.setColour (isOpen() ? dark : accent);
        g.setFont (juce::FontOptions (hgt * 0.46f, juce::Font::bold));
        g.drawText ("MAP", in, juce::Justification::centred);
    }
    void mouseEnter (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { repaint(); }

private:
    void timerCallback() override   { tick(); }

    void placePanel()
    {
        if (panel == nullptr) return;
        const int w = juce::jmin (MapPanel::panelW, juce::jmax (120, host.getWidth() - 8)), h = juce::jmin (MapPanel::idealHeight (map), juce::jmax (120, host.getHeight() - 8));
        panel->setSize (w, h);
        if (placed) panel->moveTo (leftAt);
        else
        {
            const auto pill = host.getLocalArea (this, getLocalBounds());       // through any scaling the pill's parents have
            int y = pill.getBottom() + 6;
            if (y + h > host.getHeight() - 4) y = juce::jmax (4, pill.getY() - h - 6);
            panel->moveTo ({ pill.getCentreX() - w / 2, y });
        }
        panel->toFront (false);
    }

    juce::Component& host;
    skweepy::map::ModMap& map;
    juce::Colour accent, text;
    std::unique_ptr<MapPanel> panel;
    juce::Point<int> leftAt;
    bool placed = false;
    int shown = 0;
};

} // namespace skweepy::ui
