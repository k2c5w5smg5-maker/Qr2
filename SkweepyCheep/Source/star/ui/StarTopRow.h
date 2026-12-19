// Magpipes: the top row of the frame. Seven sections side by side, in the order the sound runs through them: pitch, the
// wavetable oscillators (with the two phase modulators under them), noise, the filter, the inserts, the amp and the effects.
// Each section holds the controls played most and a "..." button that opens every control of that part.
//
// Eight oscillators in a section drawn for two. The section's header holds eight numbered badges and a switch of three views:
//   PAIR    two decks side by side. The left deck holds an odd oscillator (1, 3, 5, 7) and the right deck an even one, which is
//           how the two split signal flows divide them. A click on badge 5 puts oscillator 5 on the left deck.
//   TABLE   one oscillator's frames stacked back to front, with its Position and Level faders, and a tab for each oscillator.
//   ALL     eight narrow strips: on, the wave, Position and Level of every oscillator at a glance.
// A lit badge is an oscillator that is on, a ring marks the two on the decks; a right-click on a badge turns it on or off.
// The two phase modulators and the overall aux amount lie under the views, whichever is shown.
#pragma once

#include <iterator>

#include "StarUiBase.h"

namespace skweepy::star::gui
{

// ---- small controls the sections share ------------------------------------------------------------------------------------------------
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
        auto in = r.reduced (5, 0);
        if (! above && caption.isNotEmpty())
        {
            g.setColour (pal.label.withMultipliedAlpha (0.65f * alpha));
            g.setFont (spaced (8.5f, 0.1f));
            g.drawText (caption.toUpperCase(), in, Justification::centredLeft);
            in.removeFromLeft (GlyphArrangement::getStringWidthInt (spaced (8.5f, 0.1f), caption.toUpperCase()) + 4);
        }
        g.setColour ((hot ? Colours::white : pal.line).withMultipliedAlpha (alpha));
        g.setFont (thin (jmin (13.0f, (float) r.getHeight() * 0.68f)));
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

// A depth with its name on it, and a button too: a small bar that fills with light as far as the value. Drag it to set the depth;
// a click turns it off, and the next click brings back the depth it had. A right-click asks onMenu (the aux source, for the AUX one).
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
    std::function<void()> onMenu;
    // a click: off, or back to the depth it had before it was turned off (half way, if it never had one)
    void toggle()
    {
        const double lo = getMinimum(), v = getValue();
        if (v > lo + 1.0e-4) { last = v;  setValue (lo, sendNotificationSync); }
        else setValue (last > lo + 1.0e-4 ? last : lo + (getMaximum() - lo) * 0.5, sendNotificationSync);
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
        g.setColour ((hot ? pal.accent : Colours::white.withAlpha (u > 0.004f ? 0.35f : 0.22f)));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, hot ? 1.3f : 1.0f);
        g.setColour (u > 0.55f && ! hot ? pal.ink : Colours::white.withAlpha (u > 0.004f || hot ? 0.95f : 0.6f));
        g.setFont (spaced (9.5f, 0.08f));
        g.drawFittedText (hot ? paramText (state, id) : name, getLocalBounds().reduced (3, 0), Justification::centred, 1, 0.7f);
    }
    void mouseEnter (const MouseEvent& e) override         { Slider::mouseEnter (e);  repaint(); }
    void mouseExit (const MouseEvent& e) override          { Slider::mouseExit (e);  repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu();  return; }
        Slider::mouseDown (e);
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        Slider::mouseUp (e);
        if (e.mouseWasClicked() && isEnabled()) toggle();
    }
private:
    APVTS& state;
    String id, name;
    double last = 0.0;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// an on/off written as a word with a lamp before it (the oscillators' sub-options: forward, polarity, blend, strong)
class SubSwitch final : public Button
{
public:
    SubSwitch (APVTS& s, const String& paramId, const String& offWord, const String& onWord = {})
        : Button (paramId), offText (offWord), onText (onWord.isEmpty() ? offWord : onWord)
    {
        setClickingTogglesState (true);
        if (auto* p = s.getParameter (paramId))
        {
            attachment = std::make_unique<ParameterAttachment> (*p, [this] (float v) { setToggleState (v > 0.5f, dontSendNotification);  repaint(); });
            attachment->sendInitialUpdate();
        }
        else setEnabled (false);
        onClick = [this] { if (attachment != nullptr) attachment->setValueAsCompleteGesture (getToggleState() ? 1.0f : 0.0f); };
    }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        const bool on = getToggleState();
        const float alpha = isEnabled() ? 1.0f : 0.4f;
        if (over || down)
        {
            g.setColour (Colours::white.withAlpha (down ? 0.10f : 0.06f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        const float d = jmin (6.0f, r.getHeight() - 4.0f);
        const auto lamp = Rectangle<float> (d, d).withCentre ({ r.getX() + 3.0f + d * 0.5f, r.getCentreY() });
        if (on)
        {
            g.setColour (pal.accent.withAlpha (0.35f * alpha));
            g.fillEllipse (lamp.expanded (2.0f));
            g.setColour (pal.accent.withAlpha (alpha));
            g.fillEllipse (lamp);
        }
        else
        {
            g.setColour (Colours::white.withAlpha (0.4f * alpha));
            g.drawEllipse (lamp.reduced (0.5f), 1.0f);
        }
        g.setColour ((on ? pal.line : pal.label.withMultipliedAlpha (0.62f)).withMultipliedAlpha (alpha));
        g.setFont (spaced (jmin (9.5f, r.getHeight() * 0.72f), 0.06f));
        g.drawFittedText (on ? onText : offText, getLocalBounds().withTrimmedLeft ((int) (d + 7.0f)).withTrimmedRight (1), Justification::centredLeft, 1, 0.7f);
    }
private:
    String offText, onText;
    std::unique_ptr<ParameterAttachment> attachment;
};

// a few fixed places of one value, side by side (Bend's side: late, both, early). The nearest is lit; a value between them shows
// as a small mark. It is a slider underneath, so MAP finds its parameter as it finds any slider's; it is clicked, not dragged.
class PlaceSwitch final : public Slider
{
public:
    PlaceSwitch (APVTS& s, const String& paramId, const StringArray& placeWords, const Array<float>& placeValues) : words (placeWords), values (placeValues)
    {
        setSliderStyle (Slider::LinearHorizontal);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        if (auto* p = dynamic_cast<RangedAudioParameter*> (s.getParameter (paramId)))
        {
            setRange (p->getNormalisableRange().start, p->getNormalisableRange().end, 0.0);
            attachment = std::make_unique<ParameterAttachment> (*p, [this] (float v) { setValue (v, dontSendNotification);  repaint(); });
            attachment->sendInitialUpdate();
        }
        else setEnabled (false);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }
    // the place that is lit, or -1 when the value lies between places
    int selected() const
    {
        const float span = (float) jmax (1.0e-6, getMaximum() - getMinimum()), now = (float) getValue();
        for (int i = 0; i < values.size(); ++i) if (std::abs (now - values[i]) / span < 0.17f / (float) jmax (1, values.size() - 1)) return i;
        return -1;
    }
    void choose (int i)                                    { if (attachment != nullptr && isPositiveAndBelow (i, values.size())) attachment->setValueAsCompleteGesture (values[i]); }
    void valueChanged() override                           { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) getValue()); }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const int n = words.size(), lit = selected();
        const float w = (float) getWidth() / (float) jmax (1, n);
        g.setColour (Colour (0xff050407));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
        for (int i = 0; i < n; ++i)
        {
            const auto cell = Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight()).reduced (1.0f);
            if (i == lit)
            {
                g.setColour (pal.accent.withAlpha (0.85f));
                g.fillRoundedRectangle (cell, 3.5f);
            }
            g.setColour (i == lit ? pal.ink : pal.label.withMultipliedAlpha (0.7f));
            g.setFont (spaced (jmin (8.5f, (float) getHeight() * 0.66f), 0.02f));
            g.drawFittedText (words[i], cell.toNearestInt(), Justification::centred, 1, 0.6f);
        }
        if (lit < 0)                                       // between places: a mark where it stands
        {
            const float u = (float) valueToProportionOfLength (getValue());
            const float x = w * 0.5f + u * (float) getWidth() * (float) (n - 1) / (float) jmax (1, n);
            g.setColour (pal.accent);
            g.fillRect (x - 1.0f, (float) getHeight() - 3.0f, 2.0f, 2.0f);
        }
        g.setColour (pal.accent.withAlpha (0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
    }
    void mouseDown (const MouseEvent&) override            {}
    void mouseDrag (const MouseEvent&) override            {}
    void mouseDoubleClick (const MouseEvent&) override     {}
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override {}
    void mouseUp (const MouseEvent& e) override
    {
        if (e.mouseWasClicked() && words.size() > 0 && isEnabled()) choose (jlimit (0, words.size() - 1, e.x * words.size() / jmax (1, getWidth())));
    }
private:
    StringArray words;
    Array<float> values;
    std::unique_ptr<ParameterAttachment> attachment;
};

// a phase modulator's shape: its picture and name; a click takes the other shape. A switch underneath (on: the triangle), so MAP
// finds its parameter as it finds any switch's.
class ShapeToggle final : public Button
{
public:
    ShapeToggle (APVTS& s, const String& paramId) : Button (paramId)
    {
        setClickingTogglesState (true);
        if (auto* p = s.getParameter (paramId))
        {
            attachment = std::make_unique<ParameterAttachment> (*p, [this] (float v) { setToggleState (roundToInt (v) == pmTriangle, dontSendNotification);  repaint(); });
            attachment->sendInitialUpdate();
        }
        else setEnabled (false);
        onClick = [this] { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) (getToggleState() ? pmTriangle : pmSine)); };
    }
    int shape() const                                      { return getToggleState() ? pmTriangle : pmSine; }
    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds();
        const auto name = r.removeFromBottom (12);
        const float d = jmin ((float) r.getWidth(), (float) r.getHeight()) - 1.0f;
        const auto disc = r.toFloat().withSizeKeepingCentre (d, d);
        g.setColour (Colour (0xff050407));
        g.fillEllipse (disc);
        g.setColour (pal.accent.withAlpha (over ? 0.8f : 0.3f));
        g.drawEllipse (disc.reduced (0.5f), 1.0f);
        const auto in = disc.withSizeKeepingCentre (d * 0.66f, d * 0.4f);
        Path p;
        for (int i = 0; i <= 48; ++i)
        {
            const float u = (float) i / 48.0f;
            const float w = shape() == pmTriangle ? (u < 0.25f ? 4.0f * u : u < 0.75f ? 2.0f - 4.0f * u : 4.0f * u - 4.0f) : std::sin (MathConstants<float>::twoPi * u);
            const float x = in.getX() + u * in.getWidth(), y = in.getCentreY() - w * in.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        trace (g, p, pal.line, 1.4f);
        g.setColour (pal.label.withMultipliedAlpha (0.85f));
        g.setFont (spaced (8.5f, 0.06f));
        g.drawFittedText (String (pmShapeNames()[(size_t) shape()]).toUpperCase(), name, Justification::centred, 1, 0.7f);
    }
private:
    std::unique_ptr<ParameterAttachment> attachment;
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

// a switch of a few words, one lit: which view a section shows. It is not a parameter.
class ViewSwitch final : public Component, public SettableTooltipClient
{
public:
    explicit ViewSwitch (const StringArray& wordsOnIt) : words (wordsOnIt)   { setMouseCursor (MouseCursor::PointingHandCursor); }
    std::function<void (int)> onPick;
    int selected = 0;
    void select (int i)                                    { if (i != selected) { selected = i;  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colour (0xff050407));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        const float w = r.getWidth() / (float) jmax (1, words.size());
        for (int i = 0; i < words.size(); ++i)
        {
            const auto cell = Rectangle<float> (w * (float) i, 0.0f, w, r.getHeight()).reduced (1.5f);
            if (i == selected)
            {
                g.setColour (pal.accent.withAlpha (0.85f));
                g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
            }
            g.setColour (i == selected ? pal.ink : pal.label.withMultipliedAlpha (0.75f));
            g.setFont (spaced (8.5f, 0.1f));
            g.drawFittedText (words[i], cell.toNearestInt(), Justification::centred, 1, 0.7f);
        }
        g.setColour (Colours::white.withAlpha (0.15f));
        g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (e.mouseWasClicked() && words.size() > 0 && onPick) onPick (jlimit (0, words.size() - 1, e.x * words.size() / jmax (1, getWidth())));
    }
private:
    StringArray words;
};

// the eight oscillators' numbers: a lit one is on, a ring marks the two on the decks; a click puts that oscillator on its deck,
// a right-click asks onMenu (turn it on or off)
class OscBadges final : public Component, public SettableTooltipClient
{
public:
    explicit OscBadges (APVTS& s) : state (s)
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
        setTooltip ("Click a number to show that oscillator: odd ones on the left deck, even ones on the right. A lit number is an oscillator "
                    "that is on; right-click to turn it on or off");
    }
    std::function<void (int)> onPick, onMenu;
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
        if (! e.mouseWasClicked()) return;
        const int k = jlimit (0, numWt - 1, e.x * numWt / jmax (1, getWidth()));
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu (k); }
        else if (onPick) onPick (k);
    }
private:
    APVTS& state;
};

// ---- the filter's response: a picture of how it shapes the spectrum, drawn from its type, mode, cutoff and resonance ------------------
// Not a measurement: a sketch of each kind (low pass, band pass, high pass, notch, comb, vowel) with the slope its mode names.
namespace filterpic
{
    enum Kind { lowPass, highPass, bandPass, notch };
    struct Stage { Kind kind = lowPass;  int slope = 12; };

    // a stage at x = f / cutoff: its gain (not in dB)
    inline float stageGain (const Stage& s, float x, float q)
    {
        const float x2 = x * x, den = std::sqrt ((1.0f - x2) * (1.0f - x2) + (x / q) * (x / q));
        const float lp2 = 1.0f / den, hp2 = x2 / den, bp2 = (x / q) / den, one = 1.0f / std::sqrt (1.0f + x2);
        const float plain = 1.0f / std::sqrt ((1.0f - x2) * (1.0f - x2) + 2.0f * x2);                // a two-pole stage with no peak
        switch (s.kind)
        {
            case highPass: return s.slope <= 6 ? x / std::sqrt (1.0f + x2) : s.slope <= 12 ? hp2 : hp2 * x2 * plain;
            case bandPass: return bp2;
            case notch:    return std::abs (1.0f - x2) / den;
            case lowPass:  break;
        }
        return s.slope <= 6 ? one : s.slope <= 12 ? lp2 : s.slope <= 18 ? lp2 * one : lp2 * plain;
    }
    // reads a mode's name ("LP 24", "BP", "HP > LP", "Notch x2") into its stages
    inline std::vector<Stage> stagesOf (const String& mode)
    {
        std::vector<Stage> v;
        StringArray parts;
        parts.addTokens (mode.replace (" + ", "|").replace (" > ", "|"), "|", "");
        for (auto t : parts)
        {
            t = t.trim();
            Stage s;
            if (t.startsWith ("HP")) s.kind = highPass;
            else if (t.startsWith ("BP")) s.kind = bandPass;
            else if (t.startsWith ("Notch")) s.kind = notch;
            const int n = t.retainCharacters ("0123456789").getIntValue();
            if (n == 6 || n == 12 || n == 18 || n == 24) s.slope = n;
            v.push_back (s);
        }
        if (v.empty()) v.push_back ({});
        return v;
    }
    // the response in dB at f (Hz)
    inline float responseDb (int type, int mode, float cutoff, float res, float third, float f)
    {
        const float x = f / jmax (10.0f, cutoff), q = 0.62f + res * res * 11.0f;
        float gain = 1.0f;
        if (type == ftComb)                                // a comb: peaks (positive) or dips (negative) at every multiple of the cutoff
        {
            const float g = 0.3f + 0.65f * res, th = MathConstants<float>::twoPi * x, sign = (mode & 1) == 0 ? -1.0f : 1.0f;
            gain = (1.0f - g) / std::sqrt ((1.0f + sign * g * std::cos (th)) * (1.0f + sign * g * std::cos (th)) + g * g * std::sin (th) * std::sin (th));
        }
        else if (type == ftVowel)                          // three formants above the cutoff
        {
            const bool head = (mode & 1) != 0;
            const float at[3] = { 1.0f, head ? 1.7f : 2.4f, head ? 3.0f : 3.8f }, w[3] = { 1.0f, 0.6f, 0.4f };
            gain = 0.04f;
            for (int i = 0; i < 3; ++i) gain += w[i] * stageGain ({ bandPass, 12 }, x / at[i], 3.0f + res * 9.0f);
        }
        else
        {
            const auto stages = stagesOf (filModeName (type, mode));
            const bool parallel = type == ftSvfPar;
            float sum = 0.0f;
            for (size_t i = 0; i < stages.size(); ++i)
            {
                const float xi = i == 0 ? x : x / std::exp2 (0.5f + 2.0f * third);                  // the second stage sits above the first
                const float s = stageGain (stages[i], xi, q);
                if (parallel) sum += s; else gain *= s;
            }
            if (parallel) gain = sum / (float) stages.size();
            if (type == ftCreak) gain *= 1.0f + 0.8f * res * stageGain ({ bandPass, 12 }, x / 2.0f, 6.0f);
        }
        return Decibels::gainToDecibels (jmax (1.0e-5f, gain));
    }
}

class FilterPic final : public Component
{
public:
    explicit FilterPic (APVTS& s) : state (s)  { setInterceptsMouseClicks (false, false); }
    static constexpr float top = 18.0f, bottom = -36.0f;   // the dB the picture spans
    // draws again when anything it shows has moved
    void refresh()
    {
        const auto now = key();
        if (now != seen) { seen = now;  repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 6.0f);
        const auto in = r.reduced (5.0f, 4.0f);
        const int type = whole (state, pid::fil ("type")), mode = whole (state, pid::fil ("mode"));
        const float cutoff = real (state, pid::fil ("cutoff")), res = real (state, pid::fil ("res")), third = real (state, pid::fil ("third"));
        const bool on = whole (state, pid::fil ("on")) != 0;
        const auto xOf = [&] (float hz) { return in.getX() + in.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };
        const auto yOf = [&] (float db) { return in.getY() + in.getHeight() * (top - jlimit (bottom, top, db)) / (top - bottom); };
        g.setColour (pal.displayGrid);
        for (float hz : { 100.0f, 1000.0f, 10000.0f }) g.drawVerticalLine (roundToInt (xOf (hz)), in.getY(), in.getBottom());
        g.drawHorizontalLine (roundToInt (yOf (0.0f)), in.getX(), in.getRight());
        Path curve, fill;
        const int n = jmax (16, (int) in.getWidth());
        for (int i = 0; i <= n; ++i)
        {
            const float x = in.getX() + in.getWidth() * (float) i / (float) n, hz = 20.0f * std::pow (1000.0f, (float) i / (float) n);
            const float y = yOf (filterpic::responseDb (type, mode, cutoff, res, third, hz));
            if (i == 0) { curve.startNewSubPath (x, y);  fill.startNewSubPath (x, in.getBottom());  }
            curve.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (in.getRight(), in.getBottom());
        fill.closeSubPath();
        g.setColour (pal.accent.withAlpha (on ? 0.16f : 0.05f));
        g.fillPath (fill);
        trace (g, curve, pal.line, 1.4f, on ? 1.0f : 0.3f);
        g.setColour (runningLight().withAlpha (on ? 0.7f : 0.25f));                                   // where the cutoff stands
        g.fillRect (xOf (jlimit (20.0f, 20000.0f, cutoff)) - 0.5f, in.getBottom() - 5.0f, 1.0f, 5.0f);
        g.setColour (pal.line.withAlpha (on ? 0.85f : 0.35f));
        g.setFont (spaced (9.0f, 0.08f));
        g.drawText (on ? String (filModeName (type, mode)).toUpperCase() : String ("OFF"), in.toNearestInt().removeFromTop (11), Justification::topRight);
    }
private:
    String key() const
    {
        return String (whole (state, pid::fil ("type"))) + "/" + String (whole (state, pid::fil ("mode"))) + "/" + String (real (state, pid::fil ("cutoff")), 0)
             + "/" + String (real (state, pid::fil ("res")), 3) + "/" + String (real (state, pid::fil ("third")), 2) + "/" + String (whole (state, pid::fil ("on")));
    }
    APVTS& state;
    String seen;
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
// One read-out for the whole sound's pitch: the semitones with the fine tuning as decimals (12.25 is twelve semitones and a quarter).
class PitchSection final : public SectionCard
{
public:
    explicit PitchSection (StarProcessor& p) : SectionCard (p, "PITCH", "Open the voices: unison, glide, bend range and the wind controller", true)
    {
        pitch = &tied (*this, new NumberDrag (state, "pitch", "semis", true), "pitch");
        pitch->valueText = [this]
        {
            const float v = real (state, "pitch") + real (state, "pitchfine") / 100.0f;
            return (v > 0.004f ? "+" : "") + String (v, 2);
        };
        pitch->setTooltip ("The whole sound up or down: whole semitones here, the fine tuning on the knob below (both are in the read-out)");
        fine = &knob (*this, "pitchfine", "fine", "Fine tuning of the whole sound, up to a semitone either way (in cents)");
        bend = &tied (*this, new NumberDrag (state, "bendrange", "bend", true), "bendrange");
        bend->setTooltip ("How far the pitch wheel bends, in semitones");
        glideOn = &button (*this, "glideon", "GLIDE", "GLIDE");
        glideOn->setTooltip ("Glide on or off: when off, notes jump straight to their pitch whatever the time says");
        glide = &knob (*this, "glide", "time", "How long the pitch takes to slide from one note to the next");
        always = &button (*this, "glidealways", "LEGATO", "ALWAYS");
        always->setTooltip ("LEGATO: only notes played while another is held glide. ALWAYS: every note glides");
    }
    void tick() override
    {
        const auto now = pitch->valueText();
        if (now != shown) { shown = now;  pitch->repaint(); }
    }
protected:
    void layout() override
    {
        const int w = getWidth();
        pitch->setBounds (5, 25, w - 10, 34);
        fine->setBounds (3, 61, w - 6, 56);
        bend->setBounds (5, 120, w - 10, 34);
        glideOn->setBounds (5, 162, w - 10, 20);
        glide->setBounds (3, 184, w - 6, 64);
        always->setBounds (5, 252, w - 10, 20);
    }
private:
    NumberDrag *pitch = nullptr, *bend = nullptr;
    ArcKnob *fine = nullptr, *glide = nullptr;
    ParamButton *glideOn = nullptr, *always = nullptr;
    String shown;
};

// ---- one oscillator on a deck -----------------------------------------------------------------------------------------------------------
// The left deck is drawn as written here; the right deck is its mirror image (as in the reference: the pictures face each other).
//   top        the number, ON, the wavetable
//   one side   octave, semitones, fine and the key switch; the mode with its arrows; the sub-options (forward, polarity, blend,
//              strong) and, in Bend mode, the side it bends (late, both, early: Bend's second control in three places)
//   middle     the Position knob with the wave drawn in its cap, the Level fader, the PM 1 / AUX / PM 2 buttons
//   bottom     the mode's two controls and the oscillator's own filter
class OscDeck final : public Page
{
public:
    OscDeck (StarProcessor& p, int index) : Page (p), k (index), mirrored ((index & 1) != 0)
    {
        const auto id = [this] (const char* what) { return pid::osc (k, what); };
        const String n = "Oscillator " + String (k + 1);
        on = &button (*this, id ("on"), "OFF", "ON");
        on->setTooltip (n + " on or off");
        table = &tied (*this, new ParamMenu (state, id ("table")), id ("table"));
        table->setTooltip (n + ": the wavetable it reads");
        const auto signedWhole = [this] (const char* what) { return [this, what] { const int v = whole (state, pid::osc (k, what));  return (v > 0 ? "+" : "") + String (v); }; };
        oct = &tied (*this, new NumberDrag (state, id ("oct"), "oct"), id ("oct"));
        oct->valueText = signedWhole ("oct");
        oct->setTooltip ("Octaves up or down: drag");
        semi = &tied (*this, new NumberDrag (state, id ("semi"), "semi"), id ("semi"));
        semi->valueText = signedWhole ("semi");
        semi->setTooltip ("Semitones up or down: drag");
        fine = &tied (*this, new NumberDrag (state, id ("fine"), "fine"), id ("fine"));
        fine->valueText = signedWhole ("fine");
        fine->setTooltip ("Fine tuning, in cents: drag");
        key = &tied (*this, new SubSwitch (state, id ("key"), "FIXED PITCH", "KEYS"), id ("key"));
        key->setTooltip ("KEYS: the pitch follows the keyboard. FIXED PITCH: always the same pitch, whatever key is played");
        pos = &knob (*this, id ("pos"), "position", "Where in the table it reads: the waves morph from first to last. The wave it reads now is drawn in the cap");
        pos->capPicture = [this] (Graphics& g, Rectangle<float> cap, float angle) { drawCap (g, cap, angle); };
        level = &fader (*this, id ("level"), "level");
        level->setTooltip (n + ": how loud");
        pm1 = &tied (*this, new DepthPill (state, id ("pm1"), "PM 1"), id ("pm1"));
        pm1->setTooltip ("How much phase modulator 1 bends this wave: drag for the depth, click to turn it off or back on");
        aux = &tied (*this, new DepthPill (state, id ("aux"), "AUX"), id ("aux"));
        aux->setTooltip ("How much the aux source bends this wave's phase: drag for the depth, click to turn it off or on, right-click to choose the source");
        aux->onMenu = [this] { auxMenu(); };
        pm2 = &tied (*this, new DepthPill (state, id ("pm2"), "PM 2"), id ("pm2"));
        pm2->setTooltip ("How much phase modulator 2 bends this wave: drag for the depth, click to turn it off or back on");
        mode = &tied (*this, new ModeStepper (state, id ("mode")), id ("mode"));
        mode->nameOf = [] (int m) { return String (oscModeNames()[(size_t) jlimit (0, numOscModes - 1, m)]); };
        mode->setTooltip ("How the table is read: the arrows step through the ten modes, a click on the name lists them");
        rev = &tied (*this, new SubSwitch (state, id ("rev"), "FORWARD", "BACKWARD"), id ("rev"));
        rev->setTooltip ("Read the wave forwards or backwards");
        inv = &tied (*this, new SubSwitch (state, id ("inv"), "POLARITY +", String::fromUTF8 ("POLARITY \xe2\x88\x92")), id ("inv"));
        inv->setTooltip ("Turn the wave upside down: against another oscillator it cancels where it used to add");
        interp = &tied (*this, new SubSwitch (state, id ("interp"), "BLEND", "BLEND"), id ("interp"));
        interp->setTooltip ("Lit: the waves blend smoothly between the table's frames. Dark: the nearest frame only, so the sound steps as the position moves");
        strongly = &tied (*this, new SubSwitch (state, id ("strong"), "STRONG", "STRONG"), id ("strong"));
        strongly->setTooltip ("Lit: the mode's first control reaches twice as far");
        side = &tied (*this, new PlaceSwitch (state, id ("b"), { "LATE", "BOTH", "EARLY" }, { 0.0f, 0.5f, 1.0f }), id ("b"));
        side->setTooltip ("Bend mode: which part of the wave is bent. Late, both halves, or early (it sets the mode's second control)");
        a = &knob (*this, id ("a"), "control 1");
        b = &knob (*this, id ("b"), "control 2");
        filter = &knob (*this, id ("filter"), "filter", "The oscillator's own tone: to the left it dulls, to the right it thins");
    }
    int index() const                                      { return k; }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Colours::white.withAlpha (0.035f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        const bool isOn = whole (state, pid::osc (k, "on")) != 0;
        const auto disc = at (4, 3, 19, 19).toFloat();
        g.setColour (isOn ? pal.accent : Colours::white.withAlpha (0.12f));
        g.fillEllipse (disc);
        g.setColour (isOn ? pal.ink : pal.label);
        g.setFont (strong (11.0f));
        g.drawText (String (k + 1), disc.toNearestInt(), Justification::centred);
    }
    void resized() override
    {
        on->setBounds (at (26, 2, 36, 20));
        table->setBounds (at (65, 2, 179, 20));
        oct->setBounds (at (3, 26, 76, 17));
        semi->setBounds (at (3, 45, 76, 17));
        fine->setBounds (at (3, 64, 76, 17));
        key->setBounds (at (3, 83, 76, 15));
        mode->setBounds (at (3, 101, 76, 20));
        rev->setBounds (at (3, 124, 76, 14));
        inv->setBounds (at (3, 138, 76, 14));
        interp->setBounds (at (3, 152, 76, 14));
        strongly->setBounds (at (3, 166, 76, 14));
        side->setBounds (at (3, 181, 76, 14));
        pos->setBounds (at (81, 22, 90, 104));
        level->setBounds (at (172, 24, 26, 100));
        pm1->setBounds (at (200, 27, 45, 22));
        aux->setBounds (at (200, 53, 45, 22));
        pm2->setBounds (at (200, 79, 45, 22));
        a->setBounds (at (81, 126, 55, 70));
        b->setBounds (at (136, 126, 55, 70));
        filter->setBounds (at (191, 126, 55, 70));
    }
    void tick() override
    {
        const int m = whole (state, pid::osc (k, "mode"));
        a->setLabel (String (oscModeLabel (m, 0)).toLowerCase());
        b->setLabel (String (oscModeLabel (m, 1)).toLowerCase());
        side->setVisible (m == omBend);
        mode->refresh();
        const bool isOn = whole (state, pid::osc (k, "on")) != 0;
        if (isOn != wasOn) { wasOn = isOn;  repaint(); }
        const auto now = String (real (state, pid::osc (k, "pos")), 4) + "/" + String (whole (state, pid::osc (k, "table"))) + (isOn ? "+" : "-");
        if (now != wave) { wave = now;  pos->repaint(); }
    }
private:
    Rectangle<int> at (int x, int y, int w, int h) const   { return { mirrored ? getWidth() - x - w : x, y, w, h }; }
    // the Position knob's cap: a dark round screen with the wave the oscillator reads now, and a lamp on its rim where the knob points
    void drawCap (Graphics& g, Rectangle<float> cap, float angle)
    {
        const auto& pal = palOf (*this);
        const bool isOn = whole (state, pid::osc (k, "on")) != 0;
        g.setColour (Colour (0xff030605));
        g.fillEllipse (cap);
        {
            Graphics::ScopedSaveState save (g);
            Path round;
            round.addEllipse (cap.reduced (2.0f));
            g.reduceClipRegion (round);
            g.setColour (pal.displayGrid);
            g.drawHorizontalLine (roundToInt (cap.getCentreY()), cap.getX(), cap.getRight());
            trace (g, oscWavePath (proc, k, cap.withSizeKeepingCentre (cap.getWidth() * 0.66f, cap.getHeight() * 0.62f), 0.46f), pal.line, 1.4f, isOn ? 1.0f : 0.3f);
        }
        g.setColour (pal.accent.withAlpha (0.35f));
        g.drawEllipse (cap.reduced (0.6f), 1.0f);
        const float r = cap.getWidth() * 0.5f - 4.0f;
        const Point<float> dot (cap.getCentreX() + r * std::sin (angle), cap.getCentreY() - r * std::cos (angle));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (dot));
    }
    void auxMenu()
    {
        PopupMenu m;
        m.addSectionHeader ("Oscillator " + String (k + 1) + ": the aux source");
        const int now = whole (state, pid::osc (k, "auxsrc"));
        for (int i = 0; i < numAux; ++i) m.addItem (i + 1, auxNames()[(size_t) i], true, i == now);
        SafePointer<OscDeck> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (aux), [safe] (int r)
        {
            if (safe != nullptr && r > 0) setParamValue (safe->state, pid::osc (safe->k, "auxsrc"), (float) (r - 1));
        });
    }
    int k;
    bool mirrored, wasOn = false;
    String wave;
    ParamButton* on = nullptr;
    ParamMenu* table = nullptr;
    ModeStepper* mode = nullptr;
    SubSwitch *key = nullptr, *rev = nullptr, *inv = nullptr, *interp = nullptr, *strongly = nullptr;
    PlaceSwitch* side = nullptr;
    ArcKnob *pos = nullptr, *a = nullptr, *b = nullptr, *filter = nullptr;
    ArcFader* level = nullptr;
    DepthPill *pm1 = nullptr, *aux = nullptr, *pm2 = nullptr;
    NumberDrag *oct = nullptr, *semi = nullptr, *fine = nullptr;
};

// ---- the oscillators' TABLE view: one oscillator's frames, its Position and Level faders, a tab for each oscillator -----------------------
class OscTableView final : public Page
{
public:
    explicit OscTableView (StarProcessor& p) : Page (p)
    {
        StringArray numbers;
        for (int k = 0; k < numWt; ++k) numbers.add (String (k + 1));
        tabs = own (new SlotTabs (numbers));
        tabs->setTooltip ("The eight oscillators: click one to show its table");
        tabs->onPick = [this] (int k) { if (onPick) onPick (k); };
        addAndMakeVisible (tabs);
        for (int k = 0; k < numWt; ++k)
        {
            auto& S = sets[(size_t) k];
            const auto id = [k] (const char* what) { return pid::osc (k, what); };
            S.pic = own (new TablePic (p, k));
            S.pic->setInterceptsMouseClicks (false, false);
            addAndMakeVisible (S.pic);
            S.on = &button (*this, id ("on"), "OFF", "ON");
            S.table = &tied (*this, new ParamMenu (state, id ("table")), id ("table"));
            S.table->setTooltip ("The wavetable oscillator " + String (k + 1) + " reads");
            S.pos = &fader (*this, id ("pos"), "position");
            S.pos->setTooltip ("Where in the table it reads: the lit frame");
            S.level = &fader (*this, id ("level"), "level");
            S.mode = &tied (*this, new ModeStepper (state, id ("mode")), id ("mode"));
            S.mode->nameOf = [] (int m) { return String (oscModeNames()[(size_t) jlimit (0, numOscModes - 1, m)]); };
            S.mode->setTooltip ("How the table is read");
            const auto signedWhole = [this, k] (const char* what) { return [this, k, what] { const int v = whole (state, pid::osc (k, what));  return (v > 0 ? "+" : "") + String (v); }; };
            S.oct = &tied (*this, new NumberDrag (state, id ("oct"), "oct"), id ("oct"));
            S.oct->valueText = signedWhole ("oct");
            S.semi = &tied (*this, new NumberDrag (state, id ("semi"), "semi"), id ("semi"));
            S.semi->valueText = signedWhole ("semi");
            S.fine = &tied (*this, new NumberDrag (state, id ("fine"), "fine"), id ("fine"));
            S.fine->valueText = signedWhole ("fine");
            S.interp = &tied (*this, new SubSwitch (state, id ("interp"), "BLEND", "BLEND"), id ("interp"));
            S.interp->setTooltip ("Lit: the waves blend smoothly between the frames. Dark: the nearest frame only");
        }
        select (0);
    }
    std::function<void (int)> onPick;                      // a tab was clicked
    int shown = 0;
    void select (int k)
    {
        shown = jlimit (0, numWt - 1, k);
        tabs->select (shown);
        for (int i = 0; i < numWt; ++i)
            for (auto* c : sets[(size_t) i].all()) c->setVisible (i == shown);
        tick();
    }
    void resized() override
    {
        tabs->setBounds (4, 2, getWidth() - 8, 20);
        for (auto& S : sets)
        {
            S.pic->setBounds (4, 26, 330, 168);
            S.on->setBounds (340, 26, 40, 20);
            S.table->setBounds (384, 26, 112, 20);
            S.pos->setBounds (340, 52, 36, 142);
            S.level->setBounds (378, 52, 36, 142);
            S.mode->setBounds (420, 52, 76, 20);
            S.oct->setBounds (420, 78, 76, 18);
            S.semi->setBounds (420, 98, 76, 18);
            S.fine->setBounds (420, 118, 76, 18);
            S.interp->setBounds (420, 142, 76, 15);
        }
    }
    void tick() override
    {
        for (int k = 0; k < numWt; ++k)
        {
            const auto* t = proc.getDisplayTable (k);
            tabs->setWord (k, whole (state, pid::osc (k, "on")) == 0 ? String ("Off") : t != nullptr ? String (t->name) : String());
        }
        sets[(size_t) shown].mode->refresh();
        const auto now = String (real (state, pid::osc (shown, "pos")), 4) + "/" + String (whole (state, pid::osc (shown, "table")));
        if (now != wave) { wave = now;  sets[(size_t) shown].pic->repaint(); }
    }
private:
    struct Set
    {
        TablePic* pic = nullptr;  ParamButton* on = nullptr;  ParamMenu* table = nullptr;  ArcFader *pos = nullptr, *level = nullptr;
        ModeStepper* mode = nullptr;  NumberDrag *oct = nullptr, *semi = nullptr, *fine = nullptr;  SubSwitch* interp = nullptr;
        std::array<Component*, 10> all() const             { return { pic, on, table, pos, level, mode, oct, semi, fine, interp }; }
    };
    SlotTabs* tabs = nullptr;
    std::array<Set, numWt> sets;
    String wave;
};

// ---- the oscillators' ALL view: eight narrow strips (on, the wave, Position, Level) ---------------------------------------------------------
class OscAllView final : public Page
{
public:
    explicit OscAllView (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numWt; ++k)
        {
            auto& S = strips[(size_t) k];
            S.on = &button (*this, pid::osc (k, "on"), String (k + 1), String (k + 1));
            S.on->setTooltip ("Oscillator " + String (k + 1) + " on or off");
            S.wave = own (new MiniWave (p, k));
            S.wave->setTooltip ("Oscillator " + String (k + 1) + ": its wave as it is now. Click to show it on its deck");
            S.wave->onClick = [this, k] { if (onPick) onPick (k); };
            addAndMakeVisible (S.wave);
            S.pos = &knob (*this, pid::osc (k, "pos"), "position");
            S.level = &knob (*this, pid::osc (k, "level"), "level");
        }
    }
    std::function<void (int)> onPick;                      // a wave was clicked
    void resized() override
    {
        const int w = 58, step = 62;
        for (int k = 0; k < numWt; ++k)
        {
            auto& S = strips[(size_t) k];
            const int x = 4 + k * step;
            S.on->setBounds (x + 9, 2, w - 18, 20);
            S.wave->setBounds (x, 26, w, 50);
            S.pos->setBounds (x, 80, w, 58);
            S.level->setBounds (x, 138, w, 56);
        }
    }
    void tick() override                                   { for (auto& S : strips) S.wave->repaint(); }
private:
    struct Strip { ParamButton* on = nullptr;  MiniWave* wave = nullptr;  ArcKnob *pos = nullptr, *level = nullptr; };
    std::array<Strip, numWt> strips;
};

// ---- the oscillators: the view switch, the eight badges, the views, and the two phase modulators under them ----------------------------
class OscSection final : public SectionCard
{
public:
    enum View { viewPair = 0, viewTable, viewAll, numViews };
    static constexpr int viewTop = headH, viewH = 196, pmTop = 222;

    explicit OscSection (StarProcessor& p) : SectionCard (p, "OSCILLATORS", "Open every control of the oscillator shown last (pan, start phase, unison, the aux source, your own wavetable)")
    {
        badges = own (new OscBadges (state));
        badges->onPick = [this] (int osc) { put (osc); };
        badges->onMenu = [this] (int osc) { badgeMenu (osc); };
        addAndMakeVisible (badges);
        views = own (new ViewSwitch ({ "PAIR", "TABLE", "ALL" }));
        views->setTooltip ("PAIR: two oscillators on their decks. TABLE: one oscillator's frames. ALL: the eight side by side");
        views->onPick = [this] (int v) { setView (v); };
        addAndMakeVisible (views);
        for (int k = 0; k < numWt; ++k)
        {
            auto* d = own (new OscDeck (p, k));
            addChildComponent (d);
            decks.push_back (d);
            ids.addArray (d->ids);
        }
        table = own (new OscTableView (p));
        table->onPick = [this] (int osc) { put (osc); };
        addChildComponent (table);
        ids.addArray (table->ids);
        all = own (new OscAllView (p));
        all->onPick = [this] (int osc) { put (osc);  setView (viewPair); };
        addChildComponent (all);
        ids.addArray (all->ids);
        for (int k = 0; k < numPm; ++k)
        {
            auto& P = pm[(size_t) k];
            const String n = "Phase modulator " + String (k + 1);
            P.ratio = &knob (*this, pid::pm (k, "ratio"), "ratio", n + ": its pitch, as a multiple of the note");
            P.fine = &knob (*this, pid::pm (k, "fine"), "fine", n + ": fine tuning, in cents");
            P.level = &knob (*this, pid::pm (k, "level"), "pm " + String (k + 1), n + ": how strongly it bends the oscillators, before each one's own PM " + String (k + 1) + " depth");
            P.fixed = &button (*this, pid::pm (k, "fixed"), "KEYS", "FIXED");
            P.fixed->setTooltip ("KEYS: follows the keyboard. FIXED: always the same pitch");
            P.shape = &tied (*this, new ShapeToggle (state, pid::pm (k, "shape")), pid::pm (k, "shape"));
            P.shape->setTooltip (n + ": the shape of its wave (click for the other)");
        }
        auxLevel = &knob (*this, "aux_level", "aux", "How strongly the aux source bends the oscillators, before each one's own aux depth");
        onMore = [this] { if (onOpenOsc) onOpenOsc (last); };
        show();
    }
    std::function<void (int)> onOpenOsc;                   // asked for an oscillator's full panel

    // puts an oscillator on its deck: an odd one (1, 3, 5, 7) on the left, an even one on the right. The TABLE view shows it too.
    void put (int osc)
    {
        osc = jlimit (0, numWt - 1, osc);
        badges->onDeck[(size_t) (osc & 1)] = osc;
        last = osc;
        table->select (osc);
        show();
    }
    void setView (int v)
    {
        shownView = jlimit (0, numViews - 1, v);
        views->select (shownView);
        show();
    }
    int view() const                                       { return shownView; }
    int onDeck (int deck) const                            { return badges->onDeck[(size_t) (deck & 1)]; }
    int tableShows() const                                 { return table->shown; }
    OscDeck& deck (int osc)                                { return *decks[(size_t) jlimit (0, numWt - 1, osc)]; }
    Component& tableView()                                 { return *table; }
    Component& allView()                                   { return *all; }

    void tick() override
    {
        if (shownView == viewPair)       for (int side = 0; side < 2; ++side) decks[(size_t) onDeck (side)]->tick();
        else if (shownView == viewTable) table->tick();
        else                             all->tick();
        int lit = 0;
        for (int k = 0; k < numWt; ++k) lit |= (whole (state, pid::osc (k, "on")) != 0 ? 1 : 0) << k;
        if (lit != wasLit) { wasLit = lit;  badges->repaint(); }
    }
protected:
    void layout() override
    {
        badges->setBounds (110, 2, numWt * 21, 19);
        views->setBounds (290, 3, 132, 17);
        for (int k = 0; k < numWt; ++k) decks[(size_t) k]->setBounds ((k & 1) == 0 ? 0 : 252, viewTop, 248, viewH);
        table->setBounds (0, viewTop, getWidth(), viewH);
        all->setBounds (0, viewTop, getWidth(), viewH);
        // the phase modulators: PM 1 at the left, PM 2 its mirror image at the right, the aux amount between them
        const auto mirror = [this] (int k, int x, int y, int w, int h) { return Rectangle<int> (k == 0 ? x : getWidth() - x - w, y, w, h); };
        const int y = pmTop + 2, h = 72;
        for (int k = 0; k < numPm; ++k)
        {
            auto& P = pm[(size_t) k];
            P.ratio->setBounds (mirror (k, 4, y, 52, h));
            P.fine->setBounds (mirror (k, 58, y, 48, h));
            P.level->setBounds (mirror (k, 108, y, 52, h));
            P.fixed->setBounds (mirror (k, 163, y + 14, 46, 18));
            P.shape->setBounds (mirror (k, 163, y + 35, 46, 37));
        }
        auxLevel->setBounds (216, y, 68, h);
    }
    void decorate (Graphics& g, const Palette& pal) override
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillRect (6, pmTop - 1, getWidth() - 12, 1);
        g.setColour (pal.title.withMultipliedAlpha (0.9f));
        g.setFont (titleFont (pal, 10.0f));
        g.drawText ("PM 1", Rectangle<int> (163, pmTop + 1, 46, 13), Justification::centred);
        g.drawText ("PM 2", Rectangle<int> (getWidth() - 163 - 46, pmTop + 1, 46, 13), Justification::centred);
    }
private:
    void show()
    {
        for (int k = 0; k < numWt; ++k) decks[(size_t) k]->setVisible (shownView == viewPair && onDeck (k & 1) == k);
        table->setVisible (shownView == viewTable);
        all->setVisible (shownView == viewAll);
        tick();
        badges->repaint();
    }
    void badgeMenu (int osc)
    {
        const bool isOn = whole (state, pid::osc (osc, "on")) != 0;
        PopupMenu m;
        m.addSectionHeader ("Oscillator " + String (osc + 1));
        m.addItem (1, isOn ? "Turn it off" : "Turn it on");
        m.addItem (2, "Show it on its deck");
        m.addItem (3, "Every control of it...");
        SafePointer<OscSection> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (badges), [safe, osc, isOn] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) setParamValue (safe->state, pid::osc (osc, "on"), isOn ? 0.0f : 1.0f);
            if (r == 2) { safe->put (osc);  safe->setView (viewPair); }
            if (r == 3 && safe->onOpenOsc) safe->onOpenOsc (osc);
        });
    }
    struct Pm { ArcKnob *ratio = nullptr, *fine = nullptr, *level = nullptr;  ParamButton* fixed = nullptr;  ShapeToggle* shape = nullptr; };
    OscBadges* badges = nullptr;
    ViewSwitch* views = nullptr;
    std::vector<OscDeck*> decks;
    OscTableView* table = nullptr;
    OscAllView* all = nullptr;
    std::array<Pm, numPm> pm;
    ArcKnob* auxLevel = nullptr;
    int last = 0, wasLit = -1, shownView = viewPair;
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
            const String n = "Noise " + String (k + 1);
            N.on = &button (*this, pid::noise (k, "on"), String (k + 1));
            N.on->setTooltip (n + " on or off");
            N.level = &fader (*this, pid::noise (k, "level"), "level");
            N.type = &tied (*this, new ParamMenu (state, pid::noise (k, "type")), pid::noise (k, "type"));
            N.type->setTooltip (n + ": the kind of noise");
            N.track = &tied (*this, new SubSwitch (state, pid::noise (k, "track"), "FIXED", "KEYS"), pid::noise (k, "track"));
            N.track->setTooltip (n + ". KEYS: its pitch follows the note. FIXED: the same whatever the key");
            N.pitch = &knob (*this, pid::noise (k, "pitch"), "pitch", n + ": how fast the generator runs, in semitones up or down");
            N.color = &knob (*this, pid::noise (k, "color"), "colour", n + ": darker to the left, brighter to the right");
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
            N.on->setBounds (x + 5, 26, half - 10, 19);
            N.level->setBounds (x + 9, 48, half - 18, 84);
            N.type->setBounds (17, 135 + k * 22, getWidth() - 21, 20);
            N.track->setBounds (x + 3, 181, half - 6, 14);
            N.pitch->setBounds (x + 2, 197, half - 4, 50);
            N.color->setBounds (x + 2, 247, half - 4, 50);
        }
    }
    void decorate (Graphics& g, const Palette& pal) override
    {
        g.setColour (pal.label.withMultipliedAlpha (0.8f));
        g.setFont (strong (10.5f));
        for (int k = 0; k < numNoise; ++k) g.drawText (String (k + 1), Rectangle<int> (4, 135 + k * 22, 12, 20), Justification::centred);
    }
private:
    struct Noise { ParamButton* on = nullptr;  ArcFader* level = nullptr;  ParamMenu* type = nullptr;  SubSwitch* track = nullptr;  ArcKnob *pitch = nullptr, *color = nullptr; };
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
        pic = own (new FilterPic (state));
        addAndMakeVisible (pic);
        mode = &tied (*this, new ModeStepper (state, pid::fil ("mode")), pid::fil ("mode"));
        mode->count = [this] { return filModeCount (whole (state, pid::fil ("type"))); };
        mode->nameOf = [this] (int m) { return String (filModeName (whole (state, pid::fil ("type")), m)); };
        mode->setTooltip ("The filter's mode: the arrows step through the modes of this kind of filter");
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
        third->setLabel (String (filThirdLabel (whole (state, pid::fil ("type")))).toLowerCase());
        mode->refresh();
        pic->refresh();
    }
protected:
    void layout() override
    {
        on->setBounds (4, 26, 40, 20);
        type->setBounds (47, 25, 117, 22);
        pic->setBounds (5, 51, 158, 46);
        mode->setBounds (5, 100, 158, 20);
        cutoff->setBounds (5, 122, 79, 68);
        res->setBounds (84, 122, 79, 68);
        key->setBounds (4, 190, 53, 54);
        gain->setBounds (57, 190, 54, 54);
        fm->setBounds (111, 190, 53, 54);
        third->setBounds (28, 244, 56, 53);
        mix->setBounds (84, 244, 56, 53);
    }
private:
    ParamButton* on = nullptr;
    ParamMenu* type = nullptr;
    FilterPic* pic = nullptr;
    ModeStepper* mode = nullptr;
    ArcKnob *cutoff = nullptr, *res = nullptr, *key = nullptr, *gain = nullptr, *fm = nullptr, *third = nullptr, *mix = nullptr;
};

// What is written on a slot's tab: short names of our own for the insert and effect types. A type added later, with no short name
// here yet, is written with the first word of its full name, so a new type never breaks the screen.
inline String insShortName (int type)
{
    static const char* n[] = { "Off", "Osc", "PM", "Crush", "Dist", "Fold", "Shift", "Ring", "S+H", "Delay", "Util", "Anima" };
    static_assert ((int) std::size (n) <= numInsTypes, "more short names than insert types");
    if (type < 0 || type >= numInsTypes) return n[0];
    return type < (int) std::size (n) ? String (n[type]) : String (insNames()[(size_t) type]).upToFirstOccurrenceOf (" ", false, false);
}
inline String fxShortName (int type)
{
    static const char* n[] = { "Off", "Dim", "EQ", "Flange", "Lab", "Phase", "Chorus", "Reverb", "Delay", "Wide", "Ring" };
    static_assert ((int) std::size (n) <= numFxTypes, "more short names than effect types");
    if (type < 0 || type >= numFxTypes) return n[0];
    return type < (int) std::size (n) ? String (n[type]) : String (fxNames()[(size_t) type]).upToFirstOccurrenceOf (" ", false, false);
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
            I.mode = &tied (*this, new ModeStepper (state, pid::ins (k, "mode")), pid::ins (k, "mode"));
            I.mode->count = [this, k] { return insModeCount (whole (state, pid::ins (k, "type"))); };
            I.mode->nameOf = [this, k] (int m) { return String (insModeName (whole (state, pid::ins (k, "type")), m)); };
            I.mode->setTooltip (slot + ": its mode, a choice inside its type (the wavefolder's shape, the distortion's family, what the phase mod is moved by)");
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
            I.mode->refresh();
        }
    }
protected:
    void layout() override
    {
        tabs->setBounds (4, 25, getWidth() - 8, 22);
        for (auto& I : ins)
        {
            I.type->setBounds (5, 51, 104, 22);
            I.key->setBounds (111, 51, 53, 22);
            I.mode->setBounds (5, 77, 159, 20);
            I.p1->setBounds (34, 100, 100, 92);
            I.p2->setBounds (8, 196, 76, 96);
            I.mix->setBounds (84, 196, 76, 96);
        }
    }
private:
    struct Ins
    {
        ParamMenu* type = nullptr;  ParamButton* key = nullptr;  ModeStepper* mode = nullptr;  ArcKnob *p1 = nullptr, *p2 = nullptr, *mix = nullptr;
        std::array<Component*, 6> all() const              { return { type, key, mode, p1, p2, mix }; }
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
    ArcKnob *vel = nullptr, *pan = nullptr, *feedback = nullptr;
    ParamButton* fbHp = nullptr;
};

// ---- the effects: three slots, one shown at a time, and the order they run in -------------------------------------------------------------
// Each slot has its type, its mode and five controls and a mix. A control the type has no use for (its name is "-") is hidden.
// The reverb and the delay also show a send (how much goes in), and their mix is labelled "return": they then need seven knobs,
// so their slot lays them out smaller, in three rows. The other types have no send: it is hidden.
class FxSection final : public SectionCard
{
public:
    static constexpr int numControls = 5;
    explicit FxSection (StarProcessor& p) : SectionCard (p, "EFFECTS", "Open the three effects side by side")
    {
        tabs = own (new SlotTabs ({ "X", "Y", "Z" }));
        tabs->setTooltip ("The three effect slots: click one to show its controls");
        tabs->onPick = [this] (int i) { select (i); };
        addAndMakeVisible (tabs);
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            const String slot = String ("Effect ") + (char) ('X' + k);
            F.type = &tied (*this, new ParamMenu (state, pid::fx (k, "type")), pid::fx (k, "type"));
            F.type->setTooltip (slot + ": what it does");
            F.mode = &tied (*this, new ModeStepper (state, pid::fx (k, "mode")), pid::fx (k, "mode"));
            F.mode->count = [this, k] { return fxModeCount (whole (state, pid::fx (k, "type"))); };
            F.mode->nameOf = [this, k] (int m) { return String (fxModeName (whole (state, pid::fx (k, "type")), m)); };
            F.mode->setTooltip (slot + ": its mode, a choice inside its type (the reverb's character, the delay's timing)");
            for (int j = 0; j < numControls; ++j)
                F.p[(size_t) j] = &knob (*this, pid::fx (k, ("p" + String (j + 1)).toRawUTF8()), "control " + String (j + 1));
            F.mix = &knob (*this, pid::fx (k, "mix"), "mix");
            F.send = &knob (*this, pid::fx (k, "send"), "send", slot + ": how much of the sound goes into the reverb or the delay (the return sets how much comes back)");
        }
        order = &tied (*this, new ParamMenu (state, "fxroute"), "fxroute");
        order->setTooltip ("The order the three effects run in: one after another, or side by side");
        select (0);
    }
    void select (int slot)
    {
        shown = jlimit (0, numFx - 1, slot);
        tabs->select (shown);
        showControls();
    }
    int selected() const                                   { return shown; }
    void tick() override
    {
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            const int t = whole (state, pid::fx (k, "type"));
            tabs->setWord (k, fxShortName (t));
            for (int j = 0; j < numControls; ++j)
            {
                const String label (fxLabel (t, j));
                F.p[(size_t) j]->setLabel (t == fxOff || label == "-" ? "control " + String (j + 1) : label.toLowerCase());
            }
            F.mix->setLabel (String (fxMixLabel (t)).toLowerCase());
            F.mode->refresh();
            if (t != F.typeWas) { F.typeWas = t;  place (k);  if (k == shown) showControls(); }
        }
    }
protected:
    void layout() override
    {
        tabs->setBounds (4, 25, getWidth() - 8, 22);
        for (int k = 0; k < numFx; ++k) place (k);
        order->setBounds (52, 272, 111, 22);
    }
    // a slot's knobs: three across and two down (five controls and the mix); a reverb or a delay, with its send, three rows of
    // smaller knobs (the five controls, then the send and the return side by side)
    void place (int k)
    {
        auto& F = fx[(size_t) k];
        F.type->setBounds (5, 51, 158, 22);
        F.mode->setBounds (5, 77, 158, 20);
        if (fxHasSend (whole (state, pid::fx (k, "type"))))
        {
            for (int j = 0; j < numControls; ++j) F.p[(size_t) j]->setBounds (4 + (j % 3) * 53, 99 + (j / 3) * 57, 53, 56);
            F.send->setBounds (30, 213, 53, 56);
            F.mix->setBounds (84, 213, 53, 56);
        }
        else
        {
            for (int j = 0; j < numControls; ++j) F.p[(size_t) j]->setBounds (4 + (j % 3) * 53, 100 + (j / 3) * 84, 53, 82);
            F.mix->setBounds (4 + 2 * 53, 184, 53, 82);
            F.send->setBounds (F.mix->getBounds());                    // hidden: no send for this type
        }
    }
    void decorate (Graphics& g, const Palette& pal) override   { word (g, pal, "ORDER", { 6, 272, 44, 22 }, Justification::centredLeft); }
private:
    // the shown slot's controls, without those its type has no use for; the other slots' are hidden
    void showControls()
    {
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            const bool here = k == shown;
            const int t = whole (state, pid::fx (k, "type"));
            F.type->setVisible (here);
            F.mode->setVisible (here);
            F.mix->setVisible (here);
            F.send->setVisible (here && fxHasSend (t));
            for (int j = 0; j < numControls; ++j)
                F.p[(size_t) j]->setVisible (here && (j < 3 || String (fxLabel (t, j)) != "-"));
        }
    }
    struct Fx { ParamMenu* type = nullptr;  ModeStepper* mode = nullptr;  std::array<ArcKnob*, numControls> p {};  ArcKnob* mix = nullptr;  ArcKnob* send = nullptr;  int typeWas = -1; };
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
