// The loudness controls every Skweepy plug-in shows: a small pill in the header with the live reading, which opens a panel with
// the meter (momentary, short-term, integrated, true peak) and the player's settings: auto level, target, speed, most boost,
// output trim, true-peak limiter and its ceiling. Drawn in each plug-in's own accent colour.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "../LoudnessControl.h"

namespace skweepy::ui
{

inline juce::String lufsText (float v)   { return v <= loud::silentLufs + 1.0f ? juce::String::fromUTF8 ("\xe2\x80\x93") : juce::String (v, 1); }
inline juce::String dbText (float v, bool sign = true)
{
    if (v <= -150.0f) return juce::String::fromUTF8 ("\xe2\x80\x93");
    return (sign && v > 0.05f ? "+" : "") + juce::String (v, 1);
}

// the panel's own drawing for its sliders, switches and buttons, so it looks the same in every plug-in
class LoudLook final : public juce::LookAndFeel_V4
{
public:
    explicit LoudLook (juce::Colour a) : accent (a)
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
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto r = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 3.0f, (float) w, 6.0f);
        g.setColour (juce::Colour (0xff2a2933));
        g.fillRoundedRectangle (r, 3.0f);
        const bool fromMiddle = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && s.getProperties()["fromZero"];
        const float zero = fromMiddle ? (float) s.getPositionOfValue (0.0) : (float) x;
        g.setColour (accent.withAlpha (s.isEnabled() ? 0.9f : 0.3f));
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (std::min (zero, pos), r.getY(), std::max (zero, pos), r.getBottom()), 3.0f);
        g.setColour (juce::Colours::white.withAlpha (s.isEnabled() ? 1.0f : 0.4f));
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ pos, r.getCentreY() }));
        g.setColour (juce::Colours::black);
        g.drawEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ pos, r.getCentreY() }), 1.5f);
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
    juce::Font getTextButtonFont (juce::TextButton&, int h) override   { return juce::Font (juce::FontOptions ((float) h * 0.42f, juce::Font::bold)); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
        g.setColour (juce::Colour (0xff17161d));  g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colour (0xff3a3946));  g.drawRoundedRectangle (r, 6.0f, 1.0f);
        juce::Path p;
        const float cx = (float) w - 12.0f, cy = (float) h * 0.5f;
        p.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (accent);  g.fillPath (p);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override   { return juce::Font (juce::FontOptions (13.0f)); }

    juce::Colour accent;
};

// ---- the open panel --------------------------------------------------------------------------------------------------------------
class LoudnessPanel final : public juce::Component, private juce::Timer
{
public:
    LoudnessPanel (LoudnessControl& c, juce::Colour a) : control (c), accent (a), look (a)
    {
        setLookAndFeel (&look);
        auto& st = *control.getState();
        auto slider = [this] (juce::Slider& s) {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 20);
            addAndMakeVisible (s);
        };
        slider (target);  slider (boost);  slider (trim);  slider (ceiling);
        trim.getProperties().set ("fromZero", true);
        for (auto* b : { &autoBtn, &limitBtn }) { b->setClickingTogglesState (true);  addAndMakeVisible (*b); }
        addAndMakeVisible (resetBtn);  addAndMakeVisible (closeBtn);  addAndMakeVisible (speed);
        addAndMakeVisible (logOpenBtn);  addAndMakeVisible (logFolderBtn);
        logOpenBtn.setTooltip ("Opens this plug-in's error log (a text file) for debugging");
        logFolderBtn.setTooltip ("Shows the error log in its folder, to send it to someone");
        logOpenBtn.onClick = [this]
        {
            auto& log = control.log;
            log.flushAudio();
            if (! log.getFile().existsAsFile()) log.info ("log opened from the loudness panel");
            if (! log.getFile().startAsProcess()) log.getFile().revealToUser();
        };
        logFolderBtn.onClick = [this] { control.log.flushAudio();  control.log.getFile().revealToUser(); };
        speed.addItemList (LoudnessControl::speedNames(), 1);
        resetBtn.onClick = [this] { control.resetReadings(); };
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        autoBtn.setTooltip ("Turns the sound up or down, slowly, until it sits at the target loudness");
        limitBtn.setTooltip ("Keeps the peaks, including those between samples, under the ceiling");
        resetBtn.setTooltip ("Starts the integrated reading and the peak hold again");

        aTarget = std::make_unique<SA> (st, "lufs_target", target);
        aBoost = std::make_unique<SA> (st, "lufs_boost", boost);
        aTrim = std::make_unique<SA> (st, "lufs_trim", trim);
        aCeiling = std::make_unique<SA> (st, "lufs_ceiling", ceiling);
        aAuto = std::make_unique<BA> (st, "lufs_auto", autoBtn);
        aLimit = std::make_unique<BA> (st, "lufs_limit", limitBtn);
        aSpeed = std::make_unique<CA> (st, "lufs_speed", speed);
        startTimerHz (20);
        timerCallback();
    }
    ~LoudnessPanel() override   { setLookAndFeel (nullptr); }

    std::function<void()> onClose;
    static constexpr int panelW = 460, panelH = 368;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0.0f, 4.0f), 14.0f);
        r = r.reduced (2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xf2141319), 0.0f, r.getY(), juce::Colour (0xf20a0a0e), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (accent.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 12.0f, 1.5f);

        auto in = r.reduced (16.0f, 12.0f);
        auto title = in.removeFromTop (22.0f);
        g.setColour (accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText ("LOUDNESS", title, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("EBU R128 / ITU-R BS.1770", title.withTrimmedRight (34.0f), juce::Justification::centredRight);

        // the big reading and the small ones
        in.removeFromTop (6.0f);
        auto read = in.removeFromTop (56.0f);
        auto big = read.removeFromLeft (150.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (38.0f, juce::Font::bold));
        g.drawText (lufsText (now.shortTerm), big.removeFromTop (40.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText ("LUFS SHORT-TERM", big, juce::Justification::centredLeft);
        const std::pair<const char*, juce::String> cells[] = {
            { "MOMENTARY", lufsText (now.momentary) }, { "INTEGRATED", lufsText (now.integrated) }, { "TRUE PEAK", dbText (now.truePeakMax, false) },
            { "GAIN", dbText (now.gain) }, { "LIMITING", now.limiting < -0.05f ? dbText (now.limiting) : juce::String ("0.0") } };
        const float cw = read.getWidth() / 5.0f;
        for (const auto& [name, value] : cells)
        {
            auto c = read.removeFromLeft (cw);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (name, c.removeFromTop (16.0f), juce::Justification::centred);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
            g.drawText (value, c.removeFromTop (24.0f), juce::Justification::centred);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.setFont (juce::FontOptions (9.0f));
            g.drawText (juce::String (name) == "TRUE PEAK" ? "dBTP max" : juce::String (name) == "GAIN" || juce::String (name) == "LIMITING" ? "dB" : "LUFS",
                        c, juce::Justification::centredTop);
        }

        // the bar: -48 to 0 LUFS, momentary filled, short-term and integrated marked, the target as a notch
        in.removeFromTop (8.0f);
        bar = in.removeFromTop (16.0f);
        g.setColour (juce::Colour (0xff22212a));
        g.fillRoundedRectangle (bar, 4.0f);
        auto xOf = [this] (float v) { return bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, (v + 48.0f) / 48.0f); };
        g.setColour (accent.withAlpha (0.85f));
        g.fillRoundedRectangle (bar.withRight (xOf (now.momentary)), 4.0f);
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (2.0f, bar.getHeight() + 4.0f).withCentre ({ xOf (now.shortTerm), bar.getCentreY() }));
        if (now.integrated > -70.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (2.0f, bar.getHeight()).withCentre ({ xOf (now.integrated), bar.getCentreY() }));
        }
        const float tx = xOf ((float) target.getValue());
        juce::Path notch;
        notch.addTriangle (tx - 5.0f, bar.getY() - 7.0f, tx + 5.0f, bar.getY() - 7.0f, tx, bar.getY() - 1.0f);
        g.setColour (juce::Colours::white);
        g.fillPath (notch);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.setFont (juce::FontOptions (9.0f));
        for (int v = -48; v <= 0; v += 12)
            g.drawText (juce::String (v), juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ xOf ((float) v), bar.getBottom() + 9.0f }), juce::Justification::centred);

        // the labels by the controls
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        for (const auto& [text, rect] : labels) g.drawText (text, rect, juce::Justification::centredLeft);

        // the error log: how many problems this session
        const int e = control.log.errorCount(), w = control.log.warningCount();
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (e > 0 ? juce::Colour (0xffff7a6b) : juce::Colours::white.withAlpha (0.55f));
        g.drawText (e == 0 && w == 0 ? juce::String ("no problems this session")
                                     : juce::String (e) + (e == 1 ? " error, " : " errors, ") + juce::String (w) + (w == 1 ? " warning" : " warnings"),
                    logStatus, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto in = getLocalBounds().reduced (18, 12);
        closeBtn.setBounds (in.getRight() - 26, in.getY(), 26, 22);
        in.removeFromTop (22 + 6 + 56 + 8 + 16 + 22);
        labels.clear();
        auto row = [&] (const char* text) {
            auto r = in.removeFromTop (28);  in.removeFromTop (6);
            labels.push_back ({ text, r.removeFromLeft (96).toFloat() });
            return r;
        };
        auto r1 = row ("AUTO LEVEL");
        autoBtn.setBounds (r1.removeFromLeft (64).reduced (0, 2));  r1.removeFromLeft (10);
        speed.setBounds (r1.removeFromRight (96).reduced (0, 2));  r1.removeFromRight (8);
        target.setBounds (r1);
        auto r2 = row ("MOST BOOST");
        boost.setBounds (r2.withTrimmedLeft (74));
        auto r3 = row ("OUTPUT TRIM");
        trim.setBounds (r3.withTrimmedLeft (74));
        auto r4 = row ("LIMITER");
        limitBtn.setBounds (r4.removeFromLeft (64).reduced (0, 2));  r4.removeFromLeft (10);
        resetBtn.setBounds (r4.removeFromRight (96).reduced (0, 2));  r4.removeFromRight (8);
        ceiling.setBounds (r4);
        auto r5 = row ("ERROR LOG");
        logFolderBtn.setBounds (r5.removeFromRight (96).reduced (0, 2));  r5.removeFromRight (8);
        logOpenBtn.setBounds (r5.removeFromRight (64).reduced (0, 2));  r5.removeFromRight (8);
        logStatus = r5.toFloat();
    }

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override
    {
        now = control.read();
        boost.setEnabled (autoBtn.getToggleState());  speed.setEnabled (autoBtn.getToggleState());
        ceiling.setEnabled (limitBtn.getToggleState());
        repaint();
    }

    LoudnessControl& control;
    juce::Colour accent;
    LoudLook look;
    juce::Slider target, boost, trim, ceiling;
    juce::TextButton autoBtn { "AUTO" }, limitBtn { "ON" }, resetBtn { "RESET" }, closeBtn { juce::String::fromUTF8 ("\xc3\x97") };
    juce::TextButton logOpenBtn { "OPEN" }, logFolderBtn { "FOLDER" };
    juce::Rectangle<float> logStatus;
    juce::ComboBox speed;
    std::unique_ptr<SA> aTarget, aBoost, aTrim, aCeiling;
    std::unique_ptr<BA> aAuto, aLimit;
    std::unique_ptr<CA> aSpeed;
    LoudnessControl::Readings now {};
    juce::Rectangle<float> bar;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> labels;
};

// ---- the pill in the header, and the panel it opens --------------------------------------------------------------------------------
// Give it the editor (the panel opens over it, under the pill) and place the pill with setBounds like any control.
class LoudnessButton final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    LoudnessButton (juce::Component& host, LoudnessControl& c, juce::Colour a, juce::Colour ink = juce::Colours::white)
        : editor (host), control (c), accent (a), text (ink)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Loudness: the meter, auto level, output trim and the true-peak limiter");
        setTitle ("Loudness");
        startTimerHz (10);
    }
    ~LoudnessButton() override   { close(); }

    bool isOpen() const          { return panel != nullptr; }

    // Opens the panel of every pill inside a window (the check tools use it to take a picture of the panel).
    static void openAllIn (juce::Component& c)
    {
        for (int i = 0; i < c.getNumChildComponents(); ++i)          // by number: opening a panel adds a child, often to c itself
        {
            auto* child = c.getChildComponent (i);
            if (auto* b = dynamic_cast<LoudnessButton*> (child)) { if (! b->isOpen()) b->open(); }
            else openAllIn (*child);
        }
    }
    void open()
    {
        if (panel != nullptr || control.getState() == nullptr) return;
        panel = std::make_unique<LoudnessPanel> (control, accent);
        const juce::Component::SafePointer<LoudnessButton> safe (this);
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
        const float hgt = in.getHeight();
        // a tiny meter: momentary as a fill along the bottom
        const float m = juce::jlimit (0.0f, 1.0f, (reading.momentary + 48.0f) / 48.0f);
        g.setColour (accent.withAlpha (0.35f));
        g.fillRoundedRectangle (in.withTop (in.getBottom() - 3.0f).withWidth (in.getWidth() * m), 1.5f);
        g.setColour (accent);
        g.setFont (juce::FontOptions (hgt * 0.42f, juce::Font::bold));
        g.drawText ("LUFS", in.removeFromLeft (hgt * 1.25f), juce::Justification::centredLeft);
        g.setColour (text);
        g.setFont (juce::FontOptions (hgt * 0.56f, juce::Font::bold));
        g.drawText (lufsText (reading.shortTerm), in, juce::Justification::centredRight);
        if (limiterOn || autoOn)
        {
            g.setColour (accent);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getRight() - rad * 0.55f, r.getY() + rad * 0.55f }));
        }
    }

private:
    void timerCallback() override
    {
        reading = control.read();
        if (auto* st = control.getState())
        {
            autoOn = st->getRawParameterValue ("lufs_auto")->load() > 0.5f;
            limiterOn = st->getRawParameterValue ("lufs_limit")->load() > 0.5f;
        }
        repaint();
    }

    void placePanel()
    {
        if (panel == nullptr) return;
        const auto pill = editor.getLocalArea (this, getLocalBounds());        // through any scaling the pill's parents have
        const int w = LoudnessPanel::panelW, h = LoudnessPanel::panelH;
        int x = pill.getCentreX() - w / 2, y = pill.getBottom() + 6;
        x = juce::jlimit (4, juce::jmax (4, editor.getWidth() - w - 4), x);
        if (y + h > editor.getHeight() - 4) y = juce::jmax (4, pill.getY() - h - 6);
        panel->setBounds (x, y, w, h);
        panel->toFront (false);
    }

    juce::Component& editor;
    LoudnessControl& control;
    juce::Colour accent, text;
    std::unique_ptr<LoudnessPanel> panel;
    LoudnessControl::Readings reading {};
    bool autoOn = false, limiterOn = false;
};

} // namespace skweepy::ui
