// Magpipes: the top row of the frame. Seven sections side by side, in the order the sound runs through them: pitch, the
// wavetable oscillators (with the two phase modulators under them), noise, the filter, the inserts, the amp and the effects.
// Each section holds the controls played most and a "..." button that opens every control of that part.
//
// Eight oscillators in a section drawn for two: two decks are shown at a time. The left deck holds an odd oscillator (1, 3, 5,
// 7) and the right deck an even one, which is how the two split signal flows divide them. The eight numbers in the section's
// header choose which: a lit number is an oscillator that is on, a ring marks the two on the decks.
#pragma once

#include "StarUiBase.h"

namespace skweepy::star::gui
{

// ---- small controls the sections share ------------------------------------------------------------------------------------------------
// a menu that is a parameter, with no caption: the box fills its bounds
class ParamMenu final : public ComboBox
{
public:
    ParamMenu (APVTS& s, const String& paramId)
    {
        if (auto* c = dynamic_cast<AudioParameterChoice*> (s.getParameter (paramId)))
        {
            addItemList (c->choices, 1);
            attachment = std::make_unique<ParameterAttachment> (*c, [this] (float v) { setSelectedItemIndex (roundToInt (v), dontSendNotification); });
            attachment->sendInitialUpdate();
        }
        onChange = [this] { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) getSelectedItemIndex()); };
    }
private:
    std::unique_ptr<ParameterAttachment> attachment;
};

// a value to drag: written in a small window; drag up or down (or turn the wheel) to change it, double-click for its default
class NumberDrag final : public Slider
{
public:
    NumberDrag (APVTS& s, const String& paramId, const String& captionText, bool captionOnTop = false)
        : state (s), id (paramId), caption (captionText), above (captionOnTop)
    {
        setSliderStyle (Slider::RotaryVerticalDrag);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (150);
        if (state.getParameter (id) != nullptr) attachment = std::make_unique<APVTS::SliderAttachment> (state, id, *this);
        else setEnabled (false);
    }
    std::function<String()> valueText;                     // when the plain parameter text is not what should show
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds();
        const bool hot = isMouseOverOrDragging() && isEnabled();
        const float alpha = isEnabled() ? 1.0f : 0.45f;
        if (above)
        {
            g.setColour (pal.label.withMultipliedAlpha (0.8f * alpha));
            g.setFont (spaced (8.5f, 0.1f));
            g.drawFittedText (caption.toUpperCase(), r.removeFromTop (11), Justification::centred, 1, 0.7f);
        }
        const auto box = r.toFloat();
        drawScreen (g, pal, box, 5.0f);
        g.setColour (pal.accent.withAlpha ((hot ? 0.95f : 0.4f) * alpha));
        g.drawRoundedRectangle (box.reduced (0.6f), 5.0f, hot ? 1.3f : 1.0f);
        auto in = r.reduced (6, 0);
        if (! above && caption.isNotEmpty())
        {
            g.setColour (pal.label.withMultipliedAlpha (0.65f * alpha));
            g.setFont (spaced (8.5f, 0.1f));
            g.drawText (caption.toUpperCase(), in, Justification::centredLeft);
            in.removeFromLeft (GlyphArrangement::getStringWidthInt (spaced (8.5f, 0.1f), caption.toUpperCase()) + 4);
        }
        g.setColour ((hot ? Colours::white : pal.line).withMultipliedAlpha (alpha));
        g.setFont (thin (jmin (13.0f, (float) r.getHeight() * 0.62f)));
        g.drawFittedText (valueText ? valueText() : paramText (state, id), in, above || caption.isEmpty() ? Justification::centred : Justification::centredRight, 1, 0.7f);
    }
    void mouseEnter (const MouseEvent& e) override         { Slider::mouseEnter (e);  repaint(); }
    void mouseExit (const MouseEvent& e) override          { Slider::mouseExit (e);  repaint(); }
private:
    APVTS& state;
    String id, caption;
    bool above;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// a depth with its name on it: a small bar that fills with light as far as the value; drag it to set the depth
class DepthPill final : public Slider
{
public:
    DepthPill (APVTS& s, const String& paramId, const String& nameOnIt) : state (s), id (paramId), name (nameOnIt)
    {
        setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (120);
        if (state.getParameter (id) != nullptr) attachment = std::make_unique<APVTS::SliderAttachment> (state, id, *this);
        else setEnabled (false);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool hot = isMouseOverOrDragging() && isEnabled();
        const float corner = jmin (8.0f, r.getHeight() * 0.5f);
        const float u = (float) valueToProportionOfLength (getValue());
        g.setColour (Colour (0xff050407));
        g.fillRoundedRectangle (r, corner);
        if (u > 0.004f)
        {
            Graphics::ScopedSaveState save (g);
            Path clip;
            clip.addRoundedRectangle (r, corner);
            g.reduceClipRegion (clip);
            g.setGradientFill (ColourGradient (pal.accent.withAlpha (0.85f), r.getX(), r.getY(), pal.onFill.withAlpha (0.85f), r.getX(), r.getBottom(), false));
            g.fillRect (r.withWidth (r.getWidth() * u));
        }
        g.setColour ((hot ? pal.accent : Colours::white.withAlpha (0.22f)));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, hot ? 1.3f : 1.0f);
        g.setColour (u > 0.55f && ! hot ? pal.ink : Colours::white.withAlpha (0.92f));
        g.setFont (spaced (9.5f, 0.08f));
        g.drawFittedText (hot ? paramText (state, id) : name, getLocalBounds().reduced (3, 0), Justification::centred, 1, 0.7f);
    }
    void mouseEnter (const MouseEvent& e) override         { Slider::mouseEnter (e);  repaint(); }
    void mouseExit (const MouseEvent& e) override          { Slider::mouseExit (e);  repaint(); }
private:
    APVTS& state;
    String id, name;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// a few tabs side by side, each with a letter and a word: which of a section's slots is shown. It is not a parameter.
class SlotTabs final : public Component, public SettableTooltipClient
{
public:
    explicit SlotTabs (const StringArray& lettersOnThem) : letters (lettersOnThem)   { for (int i = 0; i < letters.size(); ++i) words.add ({});  setMouseCursor (MouseCursor::PointingHandCursor); }
    std::function<void (int)> onPick;
    int selected = 0;
    void setWord (int i, const String& w)                  { if (words[i] != w) { words.set (i, w);  repaint(); } }
    void select (int i)                                    { if (i != selected) { selected = i;  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const float w = (float) getWidth() / (float) jmax (1, letters.size());
        for (int i = 0; i < letters.size(); ++i)
        {
            const auto cell = Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight()).reduced (1.5f, 1.0f);
            const bool on = i == selected, idle = words[i] == "Off";
            g.setColour (on ? pal.accent.withAlpha (0.16f) : Colours::white.withAlpha (0.045f));
            g.fillRoundedRectangle (cell, 5.0f);
            if (on)
            {
                g.setColour (pal.accent);
                g.fillRoundedRectangle (cell.getX() + 4.0f, cell.getBottom() - 2.5f, cell.getWidth() - 8.0f, 2.5f, 1.2f);
            }
            auto in = cell.toNearestInt().reduced (4, 0).withTrimmedBottom (2);
            g.setColour (on ? pal.line : pal.label.withMultipliedAlpha (idle ? 0.5f : 0.85f));
            g.setFont (strong (11.0f));
            g.drawText (letters[i], in.removeFromLeft (10), Justification::centredLeft);
            g.setFont (thin (10.5f));
            g.drawFittedText (words[i], in, Justification::centred, 1, 0.7f);
        }
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (! e.mouseWasClicked() || letters.isEmpty()) return;
        const int i = jlimit (0, letters.size() - 1, e.x * letters.size() / jmax (1, getWidth()));
        if (onPick) onPick (i);
    }
private:
    StringArray letters, words;
};

// the eight oscillators' numbers: a lit one is on, a ring marks the two on the decks; a click puts that oscillator on its deck
class OscBadges final : public Component, public SettableTooltipClient
{
public:
    explicit OscBadges (APVTS& s) : state (s)
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
        setTooltip ("Click a number to show that oscillator: odd ones on the left deck, even ones on the right. A lit number is an oscillator that is on");
    }
    std::function<void (int)> onPick;
    std::array<int, 2> onDeck { 0, 1 };
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const float w = (float) getWidth() / (float) numWt;
        for (int k = 0; k < numWt; ++k)
        {
            const bool on = whole (state, pid::osc (k, "on")) != 0, shown = onDeck[(size_t) (k & 1)] == k;
            const float d = jmin (w - 4.0f, (float) getHeight() - 2.0f);
            const auto disc = Rectangle<float> (d, d).withCentre ({ w * ((float) k + 0.5f), (float) getHeight() * 0.5f });
            g.setColour (on ? pal.accent.withAlpha (0.9f) : Colours::white.withAlpha (0.07f));
            g.fillEllipse (disc);
            g.setColour (shown ? Colours::white : Colours::white.withAlpha (on ? 0.0f : 0.2f));
            g.drawEllipse (disc.reduced (0.6f), shown ? 1.6f : 1.0f);
            g.setColour (on ? pal.ink : pal.label.withMultipliedAlpha (shown ? 1.0f : 0.6f));
            g.setFont (strong (10.5f));
            g.drawText (String (k + 1), disc.toNearestInt(), Justification::centred);
        }
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onPick) onPick (jlimit (0, numWt - 1, e.x * numWt / jmax (1, getWidth())));
    }
private:
    APVTS& state;
};

// ---- one section of the top row: a card with its name, and a button that opens every control of that part -----------------------------
class SectionCard : public Page
{
public:
    static constexpr int headH = 22;
    SectionCard (StarProcessor& p, const String& title, const String& moreTip, bool moreAtTheFoot = false) : Page (p), name (title), atFoot (moreAtTheFoot)
    {
        more.setButtonText (String::fromUTF8 ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"));
        more.setTooltip (moreTip);
        more.onClick = [this] { if (onMore) onMore(); };
        addAndMakeVisible (more);
    }
    const String name;
    std::function<void()> onMore;                          // asked for the full panel of this part
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 11.5f));
        if (atFoot) g.drawFittedText (name, getLocalBounds().removeFromTop (headH), Justification::centred, 1, 0.7f);
        else        g.drawFittedText (name, getLocalBounds().removeFromTop (headH).withTrimmedLeft (9).withTrimmedRight (32), Justification::centredLeft, 1, 0.7f);
        decorate (g, pal);
    }
    void resized() override
    {
        if (atFoot) more.setBounds (getLocalBounds().removeFromBottom (22).withSizeKeepingCentre (30, 17));
        else        more.setBounds (getWidth() - 31, 3, 27, 17);
        layout();
    }
protected:
    virtual void layout() = 0;
    virtual void decorate (Graphics&, const Palette&) {}
    // a small word written on the card
    static void word (Graphics& g, const Palette& pal, const String& text, Rectangle<int> r, Justification j = Justification::centred, float alpha = 0.7f)
    {
        g.setColour (pal.label.withMultipliedAlpha (alpha));
        g.setFont (spaced (8.5f, 0.1f));
        g.drawFittedText (text, r, j, 1, 0.7f);
    }
    TextButton more;
    bool atFoot;
};

// ---- pitch ------------------------------------------------------------------------------------------------------------------------------
class PitchSection final : public SectionCard
{
public:
    explicit PitchSection (StarProcessor& p) : SectionCard (p, "PITCH", "Open the voices: unison, glide, bend range and the wind controller", true)
    {
        pitch = &tied (*this, new NumberDrag (state, "pitch", "semis", true), "pitch");
        pitch->setTooltip ("The whole sound up or down, in semitones");
        bend = &tied (*this, new NumberDrag (state, "bendrange", "bend", true), "bendrange");
        bend->setTooltip ("How far the pitch wheel bends, in semitones");
        glide = &knob (*this, "glide", "glide", "How long the pitch takes to slide from one note to the next");
        always = &button (*this, "glidealways", "LEGATO", "ALWAYS");
        always->setTooltip ("LEGATO: only notes played while another is held glide. ALWAYS: every note glides");
    }
protected:
    void layout() override
    {
        const int w = getWidth();
        pitch->setBounds (6, 28, w - 12, 36);
        bend->setBounds (6, 72, w - 12, 36);
        glide->setBounds (3, 150, w - 6, 74);
        always->setBounds (3, 232, w - 6, 22);
    }
    void decorate (Graphics& g, const Palette& pal) override   { word (g, pal, "GLIDE", { 0, 134, getWidth(), 12 }); }
private:
    NumberDrag *pitch = nullptr, *bend = nullptr;
    Knob* glide = nullptr;
    ParamButton* always = nullptr;
};

// ---- one oscillator on a deck -----------------------------------------------------------------------------------------------------------
// The left deck is drawn as written here; the right deck is its mirror image.
class OscDeck final : public Page
{
public:
    OscDeck (StarProcessor& p, int index) : Page (p), k (index), mirrored ((index & 1) != 0)
    {
        const auto id = [this] (const char* what) { return pid::osc (k, what); };
        on = &button (*this, id ("on"), "OFF", "ON");
        table = &tied (*this, new ParamMenu (state, id ("table")), id ("table"));
        table->setTooltip ("The wavetable this oscillator reads");
        wave = own (new MiniWave (p, k));
        wave->setTooltip ("Oscillator " + String (k + 1) + ": its wave as it is now. Click for every control of this oscillator");
        wave->onClick = [this] { if (onOpen) onOpen (k); };
        addAndMakeVisible (wave);
        pos = &knob (*this, id ("pos"), "position", "Where in the table it reads: the waves morph from first to last");
        level = &tied (*this, new LineSlider (state, id ("level"), "level", true), id ("level"));
        pm1 = &tied (*this, new DepthPill (state, id ("pm1"), "PM 1"), id ("pm1"));
        pm1->setTooltip ("How much phase modulator 1 bends this wave: drag");
        aux = &tied (*this, new DepthPill (state, id ("aux"), "AUX"), id ("aux"));
        aux->setTooltip ("How much the aux source bends this wave's phase: drag (the source is in the full panel)");
        pm2 = &tied (*this, new DepthPill (state, id ("pm2"), "PM 2"), id ("pm2"));
        pm2->setTooltip ("How much phase modulator 2 bends this wave: drag");
        mode = &tied (*this, new ParamMenu (state, id ("mode")), id ("mode"));
        mode->setTooltip ("How the table is read");
        rev = &button (*this, id ("rev"), "FWD", "BACK");
        rev->setTooltip ("Read the wave forwards or backwards");
        inv = &button (*this, id ("inv"), "POL +", String::fromUTF8 ("POL \xe2\x88\x92"));
        inv->setTooltip ("Turn the wave upside down: against another oscillator it cancels where it used to add");
        const auto signedWhole = [this] (const char* what) { return [this, what] { const int v = whole (state, pid::osc (k, what));  return (v > 0 ? "+" : "") + String (v); }; };
        oct = &tied (*this, new NumberDrag (state, id ("oct"), "oct", true), id ("oct"));
        oct->valueText = signedWhole ("oct");
        oct->setTooltip ("Octaves up or down");
        semi = &tied (*this, new NumberDrag (state, id ("semi"), "semi", true), id ("semi"));
        semi->valueText = signedWhole ("semi");
        semi->setTooltip ("Semitones up or down");
        fine = &tied (*this, new NumberDrag (state, id ("fine"), "fine", true), id ("fine"));
        fine->valueText = signedWhole ("fine");
        fine->setTooltip ("Fine tuning, in cents");
        a = &knob (*this, id ("a"), "control 1");
        b = &knob (*this, id ("b"), "control 2");
    }
    std::function<void (int)> onOpen;                      // asked for this oscillator's full panel
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Colours::white.withAlpha (0.035f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        const bool isOn = whole (state, pid::osc (k, "on")) != 0;
        const auto disc = at (5, 4, 18, 18).toFloat();
        g.setColour (isOn ? pal.accent : Colours::white.withAlpha (0.12f));
        g.fillEllipse (disc);
        g.setColour (isOn ? pal.ink : pal.label);
        g.setFont (strong (11.0f));
        g.drawText (String (k + 1), disc.toNearestInt(), Justification::centred);
    }
    void resized() override
    {
        on->setBounds (at (27, 3, 40, 20));
        table->setBounds (at (70, 3, 173, 20));
        wave->setBounds (at (5, 28, 99, 70));
        pos->setBounds (at (106, 24, 68, 76));
        level->setBounds (at (175, 26, 26, 74));
        pm1->setBounds (at (203, 28, 40, 21));
        aux->setBounds (at (203, 52, 40, 21));
        pm2->setBounds (at (203, 76, 40, 21));
        mode->setBounds (at (5, 104, 103, 22));
        rev->setBounds (at (5, 129, 51, 22));
        inv->setBounds (at (57, 129, 51, 22));
        oct->setBounds (at (5, 156, 33, 34));
        semi->setBounds (at (40, 156, 33, 34));
        fine->setBounds (at (75, 156, 33, 34));
        a->setBounds (at (112, 104, 66, 88));
        b->setBounds (at (178, 104, 66, 88));
    }
    void tick() override
    {
        const int m = whole (state, pid::osc (k, "mode"));
        a->setLabel (String (oscModeLabel (m, 0)).toLowerCase());
        b->setLabel (String (oscModeLabel (m, 1)).toLowerCase());
        const bool isOn = whole (state, pid::osc (k, "on")) != 0;
        if (isOn != wasOn) { wasOn = isOn;  repaint(); }
        wave->repaint();
    }
private:
    Rectangle<int> at (int x, int y, int w, int h) const   { return { mirrored ? getWidth() - x - w : x, y, w, h }; }
    int k;
    bool mirrored, wasOn = false;
    ParamButton *on = nullptr, *rev = nullptr, *inv = nullptr;
    ParamMenu *table = nullptr, *mode = nullptr;
    MiniWave* wave = nullptr;
    Knob *pos = nullptr, *a = nullptr, *b = nullptr;
    LineSlider* level = nullptr;
    DepthPill *pm1 = nullptr, *aux = nullptr, *pm2 = nullptr;
    NumberDrag *oct = nullptr, *semi = nullptr, *fine = nullptr;
};

// ---- the oscillators: two decks, and the two phase modulators under them ----------------------------------------------------------------
class OscSection final : public SectionCard
{
public:
    explicit OscSection (StarProcessor& p) : SectionCard (p, "OSCILLATORS", "Open every control of the oscillator on the left deck (pan, start phase, unison, the aux source, your own wavetable)")
    {
        badges = own (new OscBadges (state));
        badges->onPick = [this] (int osc) { put (osc); };
        addAndMakeVisible (badges);
        for (int k = 0; k < numWt; ++k)
        {
            auto* d = own (new OscDeck (p, k));
            d->onOpen = [this] (int osc) { if (onOpenOsc) onOpenOsc (osc); };
            addChildComponent (d);
            decks.push_back (d);
            ids.addArray (d->ids);
        }
        for (int k = 0; k < numPm; ++k)
        {
            auto& P = pm[(size_t) k];
            P.ratio = &knob (*this, pid::pm (k, "ratio"), "ratio", "Phase modulator " + String (k + 1) + ": its pitch, as a multiple of the note");
            P.fine = &knob (*this, pid::pm (k, "fine"), "fine");
            P.level = &knob (*this, pid::pm (k, "level"), "level", "Phase modulator " + String (k + 1) + ": how loud it is before the oscillators' own PM " + String (k + 1) + " depths");
            P.fixed = &button (*this, pid::pm (k, "fixed"), "KEYS", "FIXED");
            P.fixed->setTooltip ("KEYS: follows the keyboard. FIXED: always the same pitch");
        }
        onMore = [this] { if (onOpenOsc) onOpenOsc (last); };
        show();
    }
    std::function<void (int)> onOpenOsc;                   // asked for an oscillator's full panel
    // puts an oscillator on its deck: an odd one (1, 3, 5, 7) on the left, an even one on the right
    void put (int osc)
    {
        osc = jlimit (0, numWt - 1, osc);
        badges->onDeck[(size_t) (osc & 1)] = osc;
        last = osc;
        show();
    }
    int onDeck (int deck) const                            { return badges->onDeck[(size_t) (deck & 1)]; }
    void tick() override
    {
        for (int side = 0; side < 2; ++side) decks[(size_t) onDeck (side)]->tick();
        int lit = 0;
        for (int k = 0; k < numWt; ++k) lit |= (whole (state, pid::osc (k, "on")) != 0 ? 1 : 0) << k;
        if (lit != wasLit) { wasLit = lit;  badges->repaint(); }
    }
protected:
    void layout() override
    {
        badges->setBounds (112, 2, numWt * 22, 19);
        for (int k = 0; k < numWt; ++k) decks[(size_t) k]->setBounds ((k & 1) == 0 ? 0 : 252, headH, 248, 196);
        const int y = 222 + 10, h = 64;
        pm[0].ratio->setBounds (4, y, 60, h);    pm[0].fine->setBounds (64, y, 60, h);    pm[0].level->setBounds (124, y, 60, h);
        pm[0].fixed->setBounds (188, y + 22, 54, 22);
        pm[1].fixed->setBounds (258, y + 22, 54, 22);
        pm[1].level->setBounds (316, y, 60, h);  pm[1].fine->setBounds (376, y, 60, h);   pm[1].ratio->setBounds (436, y, 60, h);
    }
    void decorate (Graphics& g, const Palette& pal) override
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillRect (250, 228, 1, 66);
        g.setColour (pal.title.withMultipliedAlpha (0.9f));
        g.setFont (titleFont (pal, 10.5f));
        g.drawText ("PM 1", Rectangle<int> (188, 236, 54, 14), Justification::centred);
        g.drawText ("PM 2", Rectangle<int> (258, 236, 54, 14), Justification::centred);
        word (g, pal, "PHASE MOD", { 188, 280, 54, 10 }, Justification::centred, 0.45f);
        word (g, pal, "PHASE MOD", { 258, 280, 54, 10 }, Justification::centred, 0.45f);
    }
private:
    void show()
    {
        for (int k = 0; k < numWt; ++k) decks[(size_t) k]->setVisible (onDeck (k & 1) == k);
        for (int side = 0; side < 2; ++side) decks[(size_t) onDeck (side)]->tick();
        badges->repaint();
    }
    struct Pm { Knob *ratio = nullptr, *fine = nullptr, *level = nullptr;  ParamButton* fixed = nullptr; };
    OscBadges* badges = nullptr;
    std::vector<OscDeck*> decks;
    std::array<Pm, numPm> pm;
    int last = 0, wasLit = -1;
};

// ---- noise ------------------------------------------------------------------------------------------------------------------------------
class NoiseSection final : public SectionCard
{
public:
    explicit NoiseSection (StarProcessor& p) : SectionCard (p, "NOISE", "Open every control of the phase modulators and the noises (how the colour follows the keys)")
    {
        for (int k = 0; k < numNoise; ++k)
        {
            auto& N = noise[(size_t) k];
            N.on = &button (*this, pid::noise (k, "on"), String (k + 1));
            N.on->setTooltip ("Noise " + String (k + 1) + " on or off");
            N.level = &tied (*this, new LineSlider (state, pid::noise (k, "level"), "level", true), pid::noise (k, "level"));
            N.type = &tied (*this, new ParamMenu (state, pid::noise (k, "type")), pid::noise (k, "type"));
            N.type->setTooltip ("Noise " + String (k + 1) + ": the kind of noise");
            N.color = &knob (*this, pid::noise (k, "color"), "colour", "Noise " + String (k + 1) + ": darker to the left, brighter to the right");
        }
    }
protected:
    void layout() override
    {
        const int half = getWidth() / 2;
        for (int k = 0; k < numNoise; ++k)
        {
            auto& N = noise[(size_t) k];
            const int x = k * half;
            N.on->setBounds (x + 5, 26, half - 10, 20);
            N.level->setBounds (x + 6, 50, half - 12, 104);
            N.type->setBounds (17, 160 + k * 24, getWidth() - 21, 22);
            N.color->setBounds (x + 2, 212, half - 4, 72);
        }
    }
    void decorate (Graphics& g, const Palette& pal) override
    {
        g.setColour (pal.label.withMultipliedAlpha (0.8f));
        g.setFont (strong (10.5f));
        for (int k = 0; k < numNoise; ++k) g.drawText (String (k + 1), Rectangle<int> (4, 160 + k * 24, 12, 22), Justification::centred);
    }
private:
    struct Noise { ParamButton* on = nullptr;  LineSlider* level = nullptr;  ParamMenu* type = nullptr;  Knob* color = nullptr; };
    std::array<Noise, numNoise> noise;
};

// ---- the filter -------------------------------------------------------------------------------------------------------------------------
class FilterSection final : public SectionCard
{
public:
    explicit FilterSection (StarProcessor& p) : SectionCard (p, "FILTER", "Open every control of the filter (where its FM comes from)")
    {
        on = &button (*this, pid::fil ("on"), "OFF", "ON");
        type = &tied (*this, new ParamMenu (state, pid::fil ("type")), pid::fil ("type"));
        type->setTooltip ("The kind of filter");
        mode = &tied (*this, new NumberDrag (state, pid::fil ("mode"), "mode"), pid::fil ("mode"));
        mode->valueText = [this] { return String (filModeName (whole (state, pid::fil ("type")), whole (state, pid::fil ("mode")))); };
        mode->setTooltip ("The filter's mode: drag up or down to change it");
        cutoff = &knob (*this, pid::fil ("cutoff"), "cutoff");
        res = &knob (*this, pid::fil ("res"), "resonance");
        key = &knob (*this, pid::fil ("key"), "keys", "How far the cutoff follows the note");
        gain = &knob (*this, pid::fil ("gain"), "gain");
        fm = &knob (*this, pid::fil ("fm"), "fm", "Swings the cutoff at audio rate from the FM source: growls, buzzes and metal");
        third = &knob (*this, pid::fil ("third"), "drive");
        mix = &knob (*this, pid::fil ("mix"), "mix");
    }
    void tick() override
    {
        const int t = whole (state, pid::fil ("type")), m = whole (state, pid::fil ("mode"));
        third->setLabel (String (filThirdLabel (t)).toLowerCase());
        if (t != wasType || m != wasMode) { wasType = t;  wasMode = m;  mode->repaint(); }
    }
protected:
    void layout() override
    {
        on->setBounds (4, 26, 40, 20);
        type->setBounds (47, 25, 117, 22);
        mode->setBounds (5, 52, 158, 22);
        cutoff->setBounds (5, 80, 79, 82);
        res->setBounds (84, 80, 79, 82);
        key->setBounds (4, 166, 53, 64);
        gain->setBounds (57, 166, 54, 64);
        fm->setBounds (111, 166, 53, 64);
        third->setBounds (28, 232, 56, 64);
        mix->setBounds (84, 232, 56, 64);
    }
private:
    ParamButton* on = nullptr;
    ParamMenu* type = nullptr;
    NumberDrag* mode = nullptr;
    Knob *cutoff = nullptr, *res = nullptr, *key = nullptr, *gain = nullptr, *fm = nullptr, *third = nullptr, *mix = nullptr;
    int wasType = -1, wasMode = -1;
};

// what is written on a slot's tab: short names of our own for the insert and effect types
inline const char* insShortName (int type)
{
    static const char* n[numInsTypes] = { "Off", "Osc", "PM", "Crush", "Dist", "Fold", "Shift", "Ring", "S+H", "Delay", "Util", "Anima" };
    return n[type < 0 || type >= numInsTypes ? 0 : type];
}
inline const char* fxShortName (int type)
{
    static const char* n[numFxTypes] = { "Off", "Dim", "EQ", "Flange", "Lab", "Phase", "Chorus", "Reverb", "Delay", "Wide" };
    return n[type < 0 || type >= numFxTypes ? 0 : type];
}

// ---- the inserts: three slots, one shown at a time ----------------------------------------------------------------------------------------
class InsertSection final : public SectionCard
{
public:
    explicit InsertSection (StarProcessor& p) : SectionCard (p, "INSERTS", "Open the three inserts side by side")
    {
        tabs = own (new SlotTabs ({ "A", "B", "C" }));
        tabs->setTooltip ("The three insert slots: click one to show its controls");
        tabs->onPick = [this] (int i) { select (i); };
        addAndMakeVisible (tabs);
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            const String slot = String ("Insert ") + (char) ('A' + k);
            I.type = &tied (*this, new ParamMenu (state, pid::ins (k, "type")), pid::ins (k, "type"));
            I.type->setTooltip (slot + ": what it does");
            I.key = &button (*this, pid::ins (k, "key"), "FIXED", "KEYS");
            I.key->setTooltip ("KEYS: an oscillator or delay insert follows the note");
            I.p1 = &knob (*this, pid::ins (k, "p1"), "control 1");
            I.p2 = &knob (*this, pid::ins (k, "p2"), "control 2");
            I.mix = &knob (*this, pid::ins (k, "mix"), "mix");
        }
        select (0);
    }
    void select (int slot)
    {
        shown = jlimit (0, numIns - 1, slot);
        tabs->select (shown);
        for (int k = 0; k < numIns; ++k)
            for (Component* c : ins[(size_t) k].all()) c->setVisible (k == shown);
    }
    int selected() const                                   { return shown; }
    void tick() override
    {
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            const int t = whole (state, pid::ins (k, "type"));
            tabs->setWord (k, insShortName (t));
            I.p1->setLabel (t == itOff ? String ("control 1") : String (insLabel (t, 0)).toLowerCase());
            I.p2->setLabel (t == itOff ? String ("control 2") : String (insLabel (t, 1)).toLowerCase());
        }
    }
protected:
    void layout() override
    {
        tabs->setBounds (4, 25, getWidth() - 8, 22);
        for (auto& I : ins)
        {
            I.type->setBounds (5, 52, 104, 22);
            I.key->setBounds (111, 52, 53, 22);
            I.p1->setBounds (32, 80, 104, 104);
            I.p2->setBounds (8, 190, 76, 96);
            I.mix->setBounds (84, 190, 76, 96);
        }
    }
private:
    struct Ins
    {
        ParamMenu* type = nullptr;  ParamButton* key = nullptr;  Knob *p1 = nullptr, *p2 = nullptr, *mix = nullptr;
        std::array<Component*, 5> all() const              { return { type, key, p1, p2, mix }; }
    };
    SlotTabs* tabs = nullptr;
    std::array<Ins, numIns> ins;
    int shown = 0;
};

// ---- the amp ----------------------------------------------------------------------------------------------------------------------------
class AmpSection final : public SectionCard
{
public:
    explicit AmpSection (StarProcessor& p) : SectionCard (p, "AMP", "Open the amp envelope on one large card", true)
    {
        vel = &knob (*this, pid::amp ("vel"), "velocity", "How much a harder key makes a louder note");
        pan = &knob (*this, pid::amp ("pan"), "pan");
        feedback = &knob (*this, "feedback", "feedback", "Sends some of the voice back into the start: growl and scream");
        fbHp = &button (*this, "fbhp", "FULL", "LOW CUT");
        fbHp->setTooltip ("LOW CUT: the feedback loses its lows, so a bass does not swamp the loop");
    }
protected:
    void layout() override
    {
        const int w = getWidth();
        vel->setBounds (3, 26, w - 6, 74);
        pan->setBounds (3, 102, w - 6, 74);
        feedback->setBounds (3, 178, w - 6, 74);
        fbHp->setBounds (3, 255, w - 6, 21);
    }
private:
    Knob *vel = nullptr, *pan = nullptr, *feedback = nullptr;
    ParamButton* fbHp = nullptr;
};

// ---- the effects: three slots, one shown at a time, and the order they run in -------------------------------------------------------------
class FxSection final : public SectionCard
{
public:
    explicit FxSection (StarProcessor& p) : SectionCard (p, "EFFECTS", "Open the three effects side by side")
    {
        tabs = own (new SlotTabs ({ "X", "Y", "Z" }));
        tabs->setTooltip ("The three effect slots: click one to show its controls");
        tabs->onPick = [this] (int i) { select (i); };
        addAndMakeVisible (tabs);
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            F.type = &tied (*this, new ParamMenu (state, pid::fx (k, "type")), pid::fx (k, "type"));
            F.type->setTooltip (String ("Effect ") + (char) ('X' + k) + ": what it does");
            F.p[0] = &knob (*this, pid::fx (k, "p1"), "control 1");
            F.p[1] = &knob (*this, pid::fx (k, "p2"), "control 2");
            F.p[2] = &knob (*this, pid::fx (k, "p3"), "control 3");
            F.mix = &knob (*this, pid::fx (k, "mix"), "mix");
        }
        order = &tied (*this, new ParamMenu (state, "fxroute"), "fxroute");
        order->setTooltip ("The order the three effects run in: one after another, or side by side");
        select (0);
    }
    void select (int slot)
    {
        shown = jlimit (0, numFx - 1, slot);
        tabs->select (shown);
        for (int k = 0; k < numFx; ++k)
            for (Component* c : fx[(size_t) k].all()) c->setVisible (k == shown);
    }
    int selected() const                                   { return shown; }
    void tick() override
    {
        for (int k = 0; k < numFx; ++k)
        {
            const int t = whole (state, pid::fx (k, "type"));
            tabs->setWord (k, fxShortName (t));
            for (int j = 0; j < 3; ++j) fx[(size_t) k].p[(size_t) j]->setLabel (t == fxOff ? "control " + String (j + 1) : String (fxLabel (t, j)).toLowerCase());
        }
    }
protected:
    void layout() override
    {
        tabs->setBounds (4, 25, getWidth() - 8, 22);
        for (auto& F : fx)
        {
            F.type->setBounds (5, 52, 158, 22);
            F.p[0]->setBounds (5, 80, 79, 88);
            F.p[1]->setBounds (84, 80, 79, 88);
            F.p[2]->setBounds (5, 172, 79, 88);
            F.mix->setBounds (84, 172, 79, 88);
        }
        order->setBounds (52, 270, 111, 22);
    }
    void decorate (Graphics& g, const Palette& pal) override   { word (g, pal, "ORDER", { 6, 270, 44, 22 }, Justification::centredLeft); }
private:
    struct Fx
    {
        ParamMenu* type = nullptr;  std::array<Knob*, 3> p {};  Knob* mix = nullptr;
        std::array<Component*, 5> all() const              { return { type, p[0], p[1], p[2], mix }; }
    };
    SlotTabs* tabs = nullptr;
    std::array<Fx, numFx> fx;
    ParamMenu* order = nullptr;
    int shown = 0;
};

// ---- the row ----------------------------------------------------------------------------------------------------------------------------
class TopRow final : public Component
{
public:
    enum { secPitch = 0, secOsc, secNoise, secFilter, secInserts, secAmp, secFx, numSections };
    static constexpr int gap = 4;
    static int widthOf (int section)                       { static const int w[numSections] = { 64, 500, 104, 168, 168, 68, 168 };  return w[jlimit (0, numSections - 1, section)]; }

    explicit TopRow (StarProcessor& p) : pitch (p), osc (p), noise (p), filter (p), inserts (p), amp (p), fx (p)
    {
        setInterceptsMouseClicks (false, true);
        for (auto* s : sections()) addAndMakeVisible (s);
    }
    PitchSection pitch;
    OscSection osc;
    NoiseSection noise;
    FilterSection filter;
    InsertSection inserts;
    AmpSection amp;
    FxSection fx;

    std::array<SectionCard*, numSections> sections()       { return { &pitch, &osc, &noise, &filter, &inserts, &amp, &fx }; }
    // every parameter the row has a control for
    StringArray ids()
    {
        StringArray s;
        for (auto* c : sections()) s.addArray (c->ids);
        return s;
    }
    // the sections' names as they lie on the screen, left to right
    StringArray names()
    {
        auto all = sections();
        std::sort (all.begin(), all.end(), [] (const SectionCard* a, const SectionCard* b) { return a->getX() < b->getX(); });
        StringArray s;
        for (auto* c : all) s.add (c->name);
        return s;
    }
    void tick()                                            { for (auto* s : sections()) s->tick(); }
    void resized() override
    {
        int x = 0;
        auto all = sections();
        for (int i = 0; i < numSections; ++i)
        {
            all[(size_t) i]->setBounds (x, 0, widthOf (i), getHeight());
            x += widthOf (i) + gap;
        }
    }
};

} // namespace skweepy::star::gui
