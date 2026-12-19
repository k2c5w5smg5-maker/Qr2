// Bittern's Kick Room: a pill in the header ("KICK ROOM") that opens a panel with the 808-vs-kick EQ (a dip where the kick
// punches and a mud cut at 300 Hz), drawn as a curve over the cheat-sheet zones, and the duck that pulls the 808 down under every
// kick (from a sidechain kick, or on every beat). Drawn like the loudness panel, in Bittern's accent colour.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "../BassKickRoom.h"
#include "../../ui/LoudnessPanel.h"

namespace skweepy::bass
{

class KickRoomPanel final : public juce::Component, private juce::Timer
{
public:
    KickRoomPanel (KickRoom& k, juce::Colour a) : room (k), accent (a), look (a)
    {
        setLookAndFeel (&look);
        auto& st = *room.getState();
        for (auto* s : { &punch, &dip, &mud, &duck, &release })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
            addAndMakeVisible (*s);
        }
        for (auto* b : { &onBtn, &followBtn, &lowsBtn }) { b->setClickingTogglesState (true);  addAndMakeVisible (*b); }
        addAndMakeVisible (trigger);  addAndMakeVisible (closeBtn);
        trigger.addItemList (KickRoom::triggerNames(), 1);
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        onBtn.setTooltip ("Turns the kick room on: the EQ and the duck");
        followBtn.setTooltip ("Listens to the kick on the sidechain and puts the dip where it punches");
        lowsBtn.setTooltip ("Ducks only the lows (under 150 Hz), so the 808's top keeps going through the kick");
        trigger.setTooltip ("What pulls the 808 down: the kick on the sidechain input, every beat of the host's tempo, or nothing");

        aPunch = std::make_unique<SA> (st, "kr_punch", punch);
        aDip = std::make_unique<SA> (st, "kr_dip", dip);
        aMud = std::make_unique<SA> (st, "kr_mud", mud);
        aDuck = std::make_unique<SA> (st, "kr_duck", duck);
        aRelease = std::make_unique<SA> (st, "kr_release", release);
        aOn = std::make_unique<BA> (st, "kr_on", onBtn);
        aFollow = std::make_unique<BA> (st, "kr_follow", followBtn);
        aLows = std::make_unique<BA> (st, "kr_lows", lowsBtn);
        aTrigger = std::make_unique<CA> (st, "kr_trigger", trigger);
        startTimerHz (25);
        timerCallback();
    }
    ~KickRoomPanel() override   { setLookAndFeel (nullptr); }

    std::function<void()> onClose;
    static constexpr int panelW = 480, panelH = 448;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0.0f, 4.0f), 14.0f);
        r = r.reduced (2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141319), 0.0f, r.getY(), juce::Colour (0xff0a0a0e), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (accent.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 12.0f, 1.5f);

        auto in = r.reduced (16.0f, 12.0f);
        auto title = in.removeFromTop (22.0f);
        g.setColour (accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText ("KICK ROOM", title, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("808 vs kick: give the kick its own space", title.withTrimmedRight (34.0f), juce::Justification::centredRight);

        // the curve, 30 Hz to 1 kHz, -12 to +3 dB, over the cheat sheet's zones
        in.removeFromTop (8.0f);
        plot = in.removeFromTop (150.0f);
        g.setColour (juce::Colour (0xff111016));
        g.fillRoundedRectangle (plot, 6.0f);
        const float lo = std::log (30.0f), hi = std::log (1000.0f);
        auto xOf = [&] (double f) { return plot.getX() + plot.getWidth() * (float) ((std::log (f) - lo) / (hi - lo)); };
        auto yOf = [&] (double db) { return plot.getY() + 14.0f + (plot.getHeight() - 28.0f) * (float) ((3.0 - db) / 15.0); };
        auto zone = [&] (double a, double b, juce::Colour c, const char* name, int row) {
            const auto z = juce::Rectangle<float>::leftTopRightBottom (xOf (a), plot.getY(), xOf (b), plot.getBottom());
            g.setColour (c.withAlpha (0.13f));  g.fillRect (z);
            g.setColour (c.withAlpha (0.85f));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText (name, z.withHeight (12.0f).translated (0.0f, 2.0f + 11.0f * (float) row).expanded (30.0f, 0.0f), juce::Justification::centred);
        };
        zone (40.0, 60.0, juce::Colour (0xff6fa8ff), "808", 0);
        zone (60.0, 120.0, juce::Colour (0xffffb04a), "KICK PUNCH", 0);
        {   // the clash: where both live, marked as a bracket under the names
            const float x0 = xOf (40.0), x1 = xOf (120.0), y = plot.getY() + 30.0f;
            g.setColour (juce::Colour (0xffff5a5a));
            g.fillRect (x0, y, x1 - x0, 1.5f);  g.fillRect (x0, y - 3.0f, 1.5f, 6.0f);  g.fillRect (x1 - 1.5f, y - 3.0f, 1.5f, 6.0f);
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText ("CLASH 40-120", juce::Rectangle<float> (x0, y + 2.0f, x1 - x0, 12.0f), juce::Justification::centred);
        }
        zone (200.0, 500.0, juce::Colour (0xffb08cff), "MUD", 0);
        g.setFont (juce::FontOptions (9.0f));
        for (double f : { 40.0, 60.0, 100.0, 200.0, 300.0, 500.0 })
        {
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (juce::Rectangle<float> (1.0f, plot.getHeight()).withPosition (xOf (f), plot.getY()));
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText (juce::String (juce::roundToInt (f)), juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ xOf (f), plot.getBottom() - 7.0f }), juce::Justification::centred);
        }
        for (double db : { 0.0, -6.0, -12.0 })
        {
            g.setColour (juce::Colours::white.withAlpha (juce::exactlyEqual (db, 0.0) ? 0.25f : 0.08f));
            g.fillRect (plot.getX(), yOf (db), plot.getWidth(), 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (24.0f, 12.0f).withPosition (plot.getX() + 3.0f, yOf (db) - 12.0f), juce::Justification::centredLeft);
        }
        juce::Path curve;
        const double f0 = eqHz > 0.0 ? eqHz : punch.getValue();
        for (int i = 0; i <= 160; ++i)
        {
            const double f = std::exp (lo + (hi - lo) * i / 160.0);
            const float y = yOf (juce::jlimit (-12.0, 3.0, KickRoom::responseDb (f, f0, dip.getValue(), mud.getValue())));
            if (i == 0) curve.startNewSubPath (xOf (f), y); else curve.lineTo (xOf (f), y);
        }
        g.setColour (active ? accent : juce::Colours::white.withAlpha (0.35f));
        g.strokePath (curve, juce::PathStrokeType (2.2f));
        if (found > 0.0f)
        {
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ xOf (found), yOf (0.0) }));
        }

        // the duck meter and the readings
        in.removeFromTop (10.0f);
        auto meterRow = in.removeFromTop (20.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("DUCK", meterRow.removeFromLeft (52.0f), juce::Justification::centredLeft);
        auto info = meterRow.removeFromRight (190.0f);
        meter = meterRow.reduced (0.0f, 5.0f);
        g.setColour (juce::Colour (0xff22212a));
        g.fillRoundedRectangle (meter, 4.0f);
        const float depth = juce::jlimit (0.0f, 1.0f, 1.0f - duckGain);
        g.setColour (accent.withAlpha (0.9f));
        g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * depth), 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.setFont (juce::FontOptions (10.5f));
        const auto db = duckGain < 0.999f ? juce::String (juce::Decibels::gainToDecibels (duckGain), 1) + " dB" : juce::String ("0 dB");
        g.drawText ((found > 0.0f ? "kick heard at " + juce::String (juce::roundToInt (found)) + " Hz   " : juce::String ("no kick heard   ")) + db,
                    info, juce::Justification::centredRight);

        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        for (const auto& [text, rect] : labels) g.drawText (text, rect, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto in = getLocalBounds().reduced (18, 12);
        closeBtn.setBounds (in.getRight() - 26, in.getY(), 26, 22);
        in.removeFromTop (22 + 8 + 150 + 10 + 20 + 10);
        labels.clear();
        auto row = [&] (const char* text) {
            auto r = in.removeFromTop (26);  in.removeFromTop (5);
            labels.push_back ({ text, r.removeFromLeft (84).toFloat() });
            return r;
        };
        auto r0 = row ("KICK ROOM");
        onBtn.setBounds (r0.removeFromLeft (64).reduced (0, 1));  r0.removeFromLeft (10);
        lowsBtn.setBounds (r0.removeFromRight (110).reduced (0, 1));
        auto r1 = row ("PUNCH");
        followBtn.setBounds (r1.removeFromLeft (64).reduced (0, 1));  r1.removeFromLeft (10);
        punch.setBounds (r1);
        dip.setBounds (row ("PUNCH DIP").withTrimmedLeft (74));
        mud.setBounds (row ("MUD CUT").withTrimmedLeft (74));
        auto r4 = row ("DUCK ON");
        trigger.setBounds (r4.removeFromLeft (150).reduced (0, 1));  r4.removeFromLeft (10);
        duck.setBounds (r4);
        release.setBounds (row ("RELEASE").withTrimmedLeft (74));
    }

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override
    {
        active = onBtn.getToggleState();
        duckGain = active && room.isActive() ? room.duckNow() : 1.0f;
        found = room.foundPunch();
        eqHz = room.currentEqHz();
        const bool on = onBtn.getToggleState();
        for (auto* c : std::initializer_list<juce::Component*> { &punch, &dip, &mud, &duck, &release, &followBtn, &lowsBtn, &trigger }) c->setEnabled (on);
        punch.setEnabled (on && ! (followBtn.getToggleState() && found > 0.0f));
        duck.setEnabled (on && trigger.getSelectedItemIndex() != KickRoom::noDuck);
        release.setEnabled (duck.isEnabled());
        repaint();
    }

    KickRoom& room;
    juce::Colour accent;
    skweepy::ui::LoudLook look;
    juce::Slider punch, dip, mud, duck, release;
    juce::TextButton onBtn { "ON" }, followBtn { "FOLLOW" }, lowsBtn { "LOWS ONLY" }, closeBtn { juce::String::fromUTF8 ("\xc3\x97") };
    juce::ComboBox trigger;
    std::unique_ptr<SA> aPunch, aDip, aMud, aDuck, aRelease;
    std::unique_ptr<BA> aOn, aFollow, aLows;
    std::unique_ptr<CA> aTrigger;
    bool active = false;
    float duckGain = 1.0f, found = -1.0f;
    double eqHz = -1.0;
    juce::Rectangle<float> plot, meter;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> labels;
};

// The pill in the header; opens the panel over the editor, under the pill.
class KickRoomButton final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    KickRoomButton (juce::Component& host, KickRoom& k, juce::Colour a) : editor (host), room (k), accent (a)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Kick Room: carve the 808 around the kick (EQ) and duck it under every kick");
        setTitle ("Kick Room");
        startTimerHz (15);
        timerCallback();
    }
    ~KickRoomButton() override   { close(); }

    bool isOpen() const          { return panel != nullptr; }
    static void openAllIn (juce::Component& c)
    {
        for (int i = 0; i < c.getNumChildComponents(); ++i)          // by number: opening a panel adds a child, often to c itself
        {
            auto* child = c.getChildComponent (i);
            if (auto* b = dynamic_cast<KickRoomButton*> (child)) { if (! b->isOpen()) b->open(); }
            else openAllIn (*child);
        }
    }
    void open()
    {
        if (panel != nullptr || room.getState() == nullptr) return;
        panel = std::make_unique<KickRoomPanel> (room, accent);
        const juce::Component::SafePointer<KickRoomButton> safe (this);
        panel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->close(); }); };
        editor.addAndMakeVisible (*panel);
        placePanel();
        repaint();
    }
    void close()                 { if (panel != nullptr) { editor.removeChildComponent (panel.get());  panel.reset();  repaint(); } }

    void mouseUp (const juce::MouseEvent& e) override   { if (getLocalBounds().contains (e.getPosition())) { if (isOpen()) close(); else open(); } }
    void moved() override        { placePanel(); }
    void resized() override      { placePanel(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = r.getHeight() * 0.5f;
        g.setColour (juce::Colour (0xff0d0c11).withAlpha (0.92f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (isOpen() ? accent : accent.withAlpha (0.55f));
        g.drawRoundedRectangle (r, rad, isOpen() ? 1.8f : 1.2f);
        auto in = r.reduced (rad * 0.8f, 2.0f);
        // the duck as a fill along the bottom
        g.setColour (accent.withAlpha (0.35f));
        g.fillRoundedRectangle (in.withTop (in.getBottom() - 3.0f).withWidth (in.getWidth() * juce::jlimit (0.0f, 1.0f, 1.0f - duckGain)), 1.5f);
        g.setColour (on ? accent : juce::Colours::white.withAlpha (0.55f));
        g.setFont (juce::FontOptions (in.getHeight() * 0.46f, juce::Font::bold));
        g.drawText ("KICK ROOM", in, juce::Justification::centred);
        if (on)
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getRight() - rad * 0.55f, r.getY() + rad * 0.55f }));
    }

private:
    void timerCallback() override
    {
        const bool nowOn = room.getState() != nullptr && room.getState()->getRawParameterValue ("kr_on")->load() > 0.5f;
        const float g = nowOn && room.isActive() ? room.duckNow() : 1.0f;
        if (nowOn != on || std::abs (g - duckGain) > 0.005f) { on = nowOn;  duckGain = g;  repaint(); }
    }
    void placePanel()
    {
        if (panel == nullptr) return;
        const auto pill = editor.getLocalArea (this, getLocalBounds());
        const int w = KickRoomPanel::panelW, h = KickRoomPanel::panelH;
        int x = pill.getCentreX() - w / 2, y = pill.getBottom() + 6;
        x = juce::jlimit (4, juce::jmax (4, editor.getWidth() - w - 4), x);
        if (y + h > editor.getHeight() - 4) y = juce::jmax (4, pill.getY() - h - 6);
        panel->setBounds (x, y, w, h);
        panel->toFront (false);
    }

    juce::Component& editor;
    KickRoom& room;
    juce::Colour accent;
    std::unique_ptr<KickRoomPanel> panel;
    bool on = false;
    float duckGain = 1.0f;
};

} // namespace skweepy::bass
