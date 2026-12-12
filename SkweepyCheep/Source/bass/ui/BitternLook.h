// Bittern: the editor's look. Neon purple, white controls, black trim; a dark mode (black, with the purple as the trim).
// The colours live in the LookAndFeel, so two Bitterns in one project can each have their own mode.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <memory>
#include <vector>

namespace skweepy::bass::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

struct Palette
{
    juce::Colour bgTop, bgBottom;        // the window
    juce::Colour panel;                  // laid over the window to group things
    juce::Colour display, displayGrid, line, fill;   // the envelope displays
    juce::Colour control, trim, ink;     // a knob or button, its outline, what is written on it
    juce::Colour onFill, onInk;          // a button that is switched on
    juce::Colour title, label;           // written on the window
    juce::Colour accent, shadow;
    bool dark = false;
};

inline Palette neonPalette()
{
    Palette p;
    p.bgTop = juce::Colour (0xffc23dff);  p.bgBottom = juce::Colour (0xffa01aee);
    p.panel = juce::Colour (0x24000000);
    p.display = juce::Colour (0xff3d0873);  p.displayGrid = juce::Colour (0x26ffffff);  p.line = juce::Colours::white;  p.fill = juce::Colour (0x4dffffff);
    p.control = juce::Colours::white;  p.trim = juce::Colours::black;  p.ink = juce::Colours::black;
    p.onFill = juce::Colours::black;  p.onInk = juce::Colours::white;
    p.title = juce::Colours::white;  p.label = juce::Colour (0xf2ffffff);
    p.accent = juce::Colour (0xffb026ff);  p.shadow = juce::Colour (0x47000000);
    return p;
}
inline Palette darkPalette()
{
    Palette p;
    p.bgTop = juce::Colour (0xff100b17);  p.bgBottom = juce::Colour (0xff050308);
    p.panel = juce::Colour (0x0effffff);
    p.display = juce::Colour (0xff1a0d2b);  p.displayGrid = juce::Colour (0x22c77dff);  p.line = juce::Colour (0xffd9a3ff);  p.fill = juce::Colour (0x40b026ff);
    p.control = juce::Colours::white;  p.trim = juce::Colour (0xffb026ff);  p.ink = juce::Colours::black;
    p.onFill = juce::Colour (0xffb026ff);  p.onInk = juce::Colours::white;
    p.title = juce::Colour (0xffd9a3ff);  p.label = juce::Colour (0xd9ffffff);
    p.accent = juce::Colour (0xffb026ff);  p.shadow = juce::Colour (0x66000000);
    p.dark = true;
    return p;
}

inline juce::Font thin (float h)                           { return juce::Font (juce::FontOptions (h)); }
inline juce::Font spaced (float h, float kerning = 0.16f)  { return thin (h).withExtraKerningFactor (kerning); }
inline juce::Font strong (float h)                         { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }

class BitternLook final : public juce::LookAndFeel_V4
{
public:
    BitternLook()                                          { setMode (false); }
    Palette pal;

    void setMode (bool dark)
    {
        pal = dark ? darkPalette() : neonPalette();
        setColour (juce::ResizableWindow::backgroundColourId, pal.bgBottom);
        setColour (juce::PopupMenu::backgroundColourId, pal.dark ? juce::Colour (0xff17101f) : juce::Colours::white);
        setColour (juce::PopupMenu::textColourId, pal.dark ? juce::Colours::white : juce::Colours::black);
        setColour (juce::PopupMenu::headerTextColourId, pal.accent);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, pal.accent);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::ComboBox::backgroundColourId, pal.control);
        setColour (juce::ComboBox::textColourId, pal.ink);
        setColour (juce::ComboBox::outlineColourId, pal.trim);
        setColour (juce::ComboBox::arrowColourId, pal.ink);
        setColour (juce::TextButton::textColourOffId, pal.ink);
        setColour (juce::TextButton::textColourOnId, pal.onInk);
        setColour (juce::Label::textColourId, pal.label);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colours::black);
        setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
        setColour (juce::TooltipWindow::outlineColourId, pal.accent);
        setColour (juce::AlertWindow::backgroundColourId, pal.dark ? juce::Colour (0xff17101f) : juce::Colours::white);
        setColour (juce::AlertWindow::textColourId, pal.dark ? juce::Colours::white : juce::Colours::black);
        setColour (juce::AlertWindow::outlineColourId, pal.accent);
        setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
        setColour (juce::TextEditor::textColourId, juce::Colours::black);
        setColour (juce::TextEditor::outlineColourId, juce::Colours::black);
        setColour (juce::TextEditor::highlightColourId, pal.accent.withAlpha (0.4f));
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colours::white);
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colours::black);
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colours::black);
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal.accent.withAlpha (0.35f));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, pal.accent);
        setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff555555));
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colour (0x30000000));
    }

    // a white disc with a trim, a dot that shows the value, and two small dots under it where the travel starts and ends
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float d = juce::jmin (area.getWidth(), area.getHeight());
        const auto c = area.getCentre();
        const float dot = juce::jmax (1.3f, d * 0.04f);
        const float r = d * 0.5f - dot * 2.6f - 1.0f;
        const float trim = juce::jmax (1.4f, d * 0.042f);
        const float alpha = s.isEnabled() ? 1.0f : 0.45f;
        auto at = [c] (float angle, float radius) { return juce::Point<float> (c.x + radius * std::sin (angle), c.y - radius * std::cos (angle)); };

        g.setColour (pal.shadow.withMultipliedAlpha (alpha));
        g.fillEllipse (c.x - r, c.y - r + d * 0.055f, r * 2.0f, r * 2.0f);
        g.setColour (pal.control.withMultipliedAlpha (alpha));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (pal.trim.withMultipliedAlpha (alpha));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, trim);
        if (s.isMouseOverOrDragging() && s.isEnabled())
        {
            g.setColour (pal.accent.withAlpha (0.55f));
            g.drawEllipse (c.x - r + trim, c.y - r + trim, (r - trim) * 2.0f, (r - trim) * 2.0f, trim * 0.8f);
        }
        const auto p = at (startAngle + pos * (endAngle - startAngle), r * 0.6f);
        const float ind = juce::jmax (1.8f, d * 0.075f);
        g.setColour (pal.ink.withMultipliedAlpha (alpha));
        g.fillEllipse (p.x - ind, p.y - ind, ind * 2.0f, ind * 2.0f);
        g.setColour ((pal.dark ? pal.title : pal.trim).withMultipliedAlpha (alpha));
        for (float a : { startAngle, endAngle })
        {
            const auto q = at (a, r + dot * 2.0f);
            g.fillEllipse (q.x - dot, q.y - dot, dot * 2.0f, dot * 2.0f);
        }
    }

    // a thin line with a round white thumb
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        const bool vertical = style == juce::Slider::LinearVertical;
        const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float alpha = s.isEnabled() ? 1.0f : 0.45f;
        const float th = 2.0f, r = juce::jmin (8.0f, 0.5f * (vertical ? area.getWidth() : area.getHeight()) - 1.0f);
        g.setColour ((pal.dark ? pal.trim : juce::Colours::black).withMultipliedAlpha (alpha));
        if (vertical) g.fillRoundedRectangle (area.getCentreX() - th * 0.5f, area.getY(), th, area.getHeight(), 1.0f);
        else          g.fillRoundedRectangle (area.getX(), area.getCentreY() - th * 0.5f, area.getWidth(), th, 1.0f);
        g.setColour (pal.control.withMultipliedAlpha (alpha));
        if (vertical) g.fillRoundedRectangle (area.getCentreX() - th * 0.5f, pos, th, area.getBottom() - pos, 1.0f);
        else          g.fillRoundedRectangle (area.getX(), area.getCentreY() - th * 0.5f, pos - area.getX(), th, 1.0f);
        const auto c = vertical ? juce::Point<float> (area.getCentreX(), pos) : juce::Point<float> (pos, area.getCentreY());
        g.setColour (pal.shadow.withMultipliedAlpha (alpha));
        g.fillEllipse (c.x - r, c.y - r + 1.5f, r * 2.0f, r * 2.0f);
        g.setColour (pal.control.withMultipliedAlpha (alpha));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (pal.trim.withMultipliedAlpha (alpha));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.6f);
    }
    int getSliderThumbRadius (juce::Slider&) override       { return 8; }

    // a white, rounded button with a trim; switched on, it fills with the trim colour
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        const float corner = juce::jmin (9.0f, r.getHeight() * 0.5f);
        const float alpha = b.isEnabled() ? 1.0f : 0.45f;
        g.setColour (pal.shadow.withMultipliedAlpha (alpha * 0.8f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), corner);
        g.setColour ((on ? pal.onFill : pal.control).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, corner);
        if (down) { g.setColour (pal.accent.withAlpha (0.35f));  g.fillRoundedRectangle (r, corner); }
        g.setColour ((on && pal.dark ? juce::Colours::white : pal.trim).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, corner, highlighted ? 2.0f : 1.5f);
        if (! on && r.getWidth() > 30.0f)                                   // the thin coloured line a button carries
        {
            g.setColour (pal.accent.withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (r.getCentreX() - juce::jmin (9.0f, r.getWidth() * 0.2f), r.getBottom() - 4.5f, juce::jmin (18.0f, r.getWidth() * 0.4f), 1.6f, 0.8f);
        }
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override    { return spaced (juce::jmin (12.5f, (float) h * 0.5f), 0.1f); }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour ((b.getToggleState() ? pal.onInk : pal.ink).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 1).translated (0, -1), juce::Justification::centred, 1, 0.8f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
        const float corner = juce::jmin (8.0f, r.getHeight() * 0.5f);
        g.setColour (pal.control.withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (pal.trim);
        g.drawRoundedRectangle (r, corner, 1.5f);
        juce::Path arrow;
        const float cx = r.getRight() - 11.0f, cy = r.getCentreY();
        arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (pal.ink);
        g.fillPath (arrow);
    }
    juce::Font getComboBoxFont (juce::ComboBox& box) override          { return thin (juce::jmin (13.0f, (float) box.getHeight() * 0.58f)); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setColour (juce::Label::textColourId, pal.ink);
    }
    juce::Font getPopupMenuFont() override                             { return thin (14.0f); }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (pal.dark ? pal.accent : juce::Colours::black);
        g.drawRect (0, 0, w, h, 1);
    }
    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (pal.accent);
        g.drawRoundedRectangle (r.reduced (0.75f), 5.0f, 1.5f);
        g.setColour (juce::Colours::white);
        g.setFont (thin (13.0f));
        g.drawFittedText (text, r.toNearestInt().reduced (8, 4), juce::Justification::centredLeft, 6);
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const int w = juce::jlimit (60, 340, 20 + juce::GlyphArrangement::getStringWidthInt (thin (13.0f), text));
        const int lines = juce::jmax (1, (int) std::ceil ((float) juce::GlyphArrangement::getStringWidthInt (thin (13.0f), text) / 320.0f));
        const int h = 12 + lines * 17;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 20, pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 20, w, h).constrainedWithin (parent);
    }
};

inline const Palette& palOf (const juce::Component& c)
{
    if (auto* l = dynamic_cast<BitternLook*> (&c.getLookAndFeel())) return l->pal;
    static const Palette fallback = neonPalette();
    return fallback;
}
inline juce::String paramText (APVTS& s, const juce::String& id)
{
    if (auto* p = s.getParameter (id)) return p->getCurrentValueAsText();
    return {};
}
inline float paramValue (APVTS& s, const juce::String& id)
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (id))) return p->convertFrom0to1 (p->getValue());
    return 0.0f;
}
inline void setParamValue (APVTS& s, const juce::String& id, float real)
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (id)))
    {
        p->beginChangeGesture();  p->setValueNotifyingHost (p->convertTo0to1 (real));  p->endChangeGesture();
    }
}

// ---- a knob: the disc, its name under it; the value in place of the name while the mouse is on it ---------------------------------
class Knob final : public juce::Component
{
public:
    Knob (APVTS& s, const juce::String& paramId, const juce::String& name) : state (s), id (paramId), label (name)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setMouseDragSensitivity (180);
        slider.addMouseListener (this, false);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart = [this] { if (onGesture) onGesture(); };
        addAndMakeVisible (slider);
        if (state.getParameter (id) != nullptr) attachment = std::make_unique<APVTS::SliderAttachment> (state, id, slider);
        else slider.setEnabled (false);
    }
    void setTooltip (const juce::String& t)                 { slider.setTooltip (t); }
    void setLabel (const juce::String& t)                   { label = t;  repaint(); }
    const juce::String& paramId() const                     { return id; }
    std::function<juce::String()> valueText;                // when the plain parameter text is not what should show
    std::function<void()> onGesture;
    juce::Slider slider;

    void resized() override                                 { slider.setBounds (getLocalBounds().withTrimmedBottom (labelHeight())); }
    void paint (juce::Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const bool live = slider.isMouseOverOrDragging() && slider.isEnabled();
        g.setColour (pal.label.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.45f));
        g.setFont (thin ((float) juce::jmin (12, labelHeight() - 1)));
        g.drawFittedText (live ? (valueText ? valueText() : paramText (state, id)) : label, getLocalBounds().removeFromBottom (labelHeight()).expanded (6, 0), juce::Justification::centred, 1, 0.75f);
    }

    void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { repaint(); }

private:
    int labelHeight() const                                 { return juce::jlimit (11, 15, getHeight() / 5); }
    APVTS& state;
    juce::String id, label;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// ---- a line slider with its name beside (or over) it ---------------------------------------------------------------------------------
class LineSlider final : public juce::Component
{
public:
    LineSlider (APVTS& s, const juce::String& paramId, const juce::String& name, bool vertical = false) : state (s), id (paramId), label (name), upright (vertical)
    {
        slider.setSliderStyle (vertical ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.addMouseListener (this, false);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);
        if (state.getParameter (id) != nullptr) attachment = std::make_unique<APVTS::SliderAttachment> (state, id, slider);
    }
    void setTooltip (const juce::String& t)                 { slider.setTooltip (t); }
    int labelWidth = 74;
    juce::Slider slider;

    void resized() override
    {
        auto r = getLocalBounds();
        if (upright) slider.setBounds (r.withTrimmedBottom (14));
        else         slider.setBounds (r.withTrimmedLeft (labelWidth));
    }
    void paint (juce::Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const bool live = slider.isMouseOverOrDragging();
        g.setColour (pal.label.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.45f));
        g.setFont (thin (12.0f));
        const auto text = live ? paramText (state, id) : label;
        if (upright) g.drawFittedText (text, getLocalBounds().removeFromBottom (14).expanded (10, 0), juce::Justification::centred, 1, 0.75f);
        else         g.drawFittedText (text, getLocalBounds().removeFromLeft (labelWidth - 4), juce::Justification::centredLeft, 1, 0.75f);
    }
    void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { repaint(); }

private:
    APVTS& state;
    juce::String id, label;
    bool upright;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// ---- a button that is a parameter (on / off) ---------------------------------------------------------------------------------------
class ParamButton final : public juce::TextButton
{
public:
    ParamButton (APVTS& s, const juce::String& paramId, const juce::String& label, const juce::String& labelWhenOn = {}) : offText (label), onText (labelWhenOn.isEmpty() ? label : labelWhenOn)
    {
        setClickingTogglesState (true);
        setButtonText (offText);
        if (auto* p = s.getParameter (paramId))
        {
            attachment = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v) { show (v > 0.5f); });
            attachment->sendInitialUpdate();
        }
        onClick = [this]
        {
            if (attachment != nullptr) attachment->setValueAsCompleteGesture (getToggleState() ? 1.0f : 0.0f);
            show (getToggleState());
            if (onUser) onUser();
        };
    }
    std::function<void()> onUser;                           // the user clicked it (not: the host or a preset changed it)
private:
    void show (bool on)                                     { setToggleState (on, juce::dontSendNotification);  setButtonText (on ? onText : offText); }
    juce::String offText, onText;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// ---- a menu that is a parameter, with its name over it -------------------------------------------------------------------------------
class Choice final : public juce::Component
{
public:
    Choice (APVTS& s, const juce::String& paramId, const juce::String& name) : label (name)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (paramId)))
        {
            box.addItemList (c->choices, 1);
            attachment = std::make_unique<juce::ParameterAttachment> (*c, [this] (float v) { box.setSelectedItemIndex (juce::roundToInt (v), juce::dontSendNotification); });
            attachment->sendInitialUpdate();
        }
        box.onChange = [this]
        {
            if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) box.getSelectedItemIndex());
            if (onUser) onUser();
        };
        addAndMakeVisible (box);
    }
    std::function<void()> onUser;
    juce::ComboBox box;
    void resized() override
    {
        auto r = getLocalBounds();
        const int h = juce::jmin (26, r.getHeight() - 14);
        box.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, h).translated (0, -4));
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (palOf (*this).label);
        g.setFont (thin (12.0f));
        g.drawFittedText (label, getLocalBounds().removeFromBottom (juce::jlimit (11, 15, getHeight() / 5)), juce::Justification::centred, 1, 0.75f);
    }
private:
    juce::String label;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// ---- a few choices side by side: one is on ---------------------------------------------------------------------------------------------
class Segmented final : public juce::Component
{
public:
    Segmented (APVTS& s, const juce::String& paramId, const juce::StringArray& names)
    {
        param = s.getParameter (paramId);
        for (int i = 0; i < names.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (names[i]));
            b->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < names.size() - 1 ? juce::Button::ConnectedOnRight : 0));
            b->onClick = [this, i] { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) i); if (onChange) onChange(); };
            addAndMakeVisible (b);
        }
        if (param != nullptr)
        {
            attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { show (juce::roundToInt (v)); });
            attachment->sendInitialUpdate();
        }
    }
    void setTooltip (const juce::String& t)                 { for (auto* b : buttons) b->setTooltip (t); }
    std::function<void()> onChange;
    void resized() override
    {
        auto r = getLocalBounds();
        const int n = buttons.size();
        for (int i = 0; i < n; ++i) buttons[i]->setBounds (r.removeFromLeft (r.getWidth() / (n - i)));
    }
private:
    void show (int index)                                   { for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == index, juce::dontSendNotification); }
    juce::RangedAudioParameter* param = nullptr;
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// ---- a small button with a drawn sign on it: an arrow, a die, a sun or a moon ------------------------------------------------------------
class SignButton final : public juce::Button
{
public:
    enum Sign { left, right, die, sun, moon };
    explicit SignButton (Sign s) : juce::Button ({}), sign (s)  {}
    Sign sign;
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, juce::Colour(), highlighted, down);
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        const auto c = r.getCentre().translated (0.0f, -1.0f);
        const float u = juce::jmin (r.getWidth(), r.getHeight()) * 0.2f;
        g.setColour ((getToggleState() ? pal.onInk : pal.ink).withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
        juce::Path p;
        if (sign == left)       p.addTriangle (c.x + u * 0.8f, c.y - u, c.x + u * 0.8f, c.y + u, c.x - u, c.y);
        else if (sign == right) p.addTriangle (c.x - u * 0.8f, c.y - u, c.x - u * 0.8f, c.y + u, c.x + u, c.y);
        else if (sign == die)
        {
            g.drawRoundedRectangle (juce::Rectangle<float> (u * 3.0f, u * 3.0f).withCentre (c), u * 0.6f, 1.4f);
            for (auto d : { juce::Point<float> (-0.75f, -0.75f), juce::Point<float> (0.75f, 0.75f), juce::Point<float> (0.0f, 0.0f), juce::Point<float> (-0.75f, 0.75f), juce::Point<float> (0.75f, -0.75f) })
                p.addEllipse (juce::Rectangle<float> (u * 0.55f, u * 0.55f).withCentre (c + d * u));
        }
        else if (sign == sun)
        {
            p.addEllipse (juce::Rectangle<float> (u * 1.7f, u * 1.7f).withCentre (c));
            for (int i = 0; i < 8; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
                p.addLineSegment ({ c.x + std::cos (a) * u * 1.35f, c.y + std::sin (a) * u * 1.35f, c.x + std::cos (a) * u * 1.95f, c.y + std::sin (a) * u * 1.95f }, 1.5f);
            }
        }
        else                                                                 // a moon: a disc with a bite out of it
        {
            g.fillEllipse (juce::Rectangle<float> (u * 2.8f, u * 2.8f).withCentre (c));
            g.setColour (getToggleState() ? pal.onFill : pal.control);
            g.fillEllipse (juce::Rectangle<float> (u * 2.4f, u * 2.4f).withCentre (c.translated (u * 0.8f, -u * 0.6f)));
            return;
        }
        g.fillPath (p);
    }
};

// ---- back / name / forward: steps through a list; a click on the name opens it ---------------------------------------------------------
class Stepper final : public juce::Component
{
public:
    Stepper()
    {
        prev.onClick = [this] { if (onStep) onStep (-1); };
        next.onClick = [this] { if (onStep) onStep (1); };
        name.onClick = [this] { if (onOpen) onOpen(); };
        for (juce::Button* b : { (juce::Button*) &prev, (juce::Button*) &name, (juce::Button*) &next }) addAndMakeVisible (*b);
    }
    void setText (const juce::String& t)                    { if (name.getButtonText() != t) name.setButtonText (t); }
    juce::String getText() const                            { return name.getButtonText(); }
    void setTooltip (const juce::String& t)                 { name.setTooltip (t); }
    std::function<void (int)> onStep;
    std::function<void()> onOpen;
    SignButton prev { SignButton::left }, next { SignButton::right };
    juce::TextButton name;
    int arrowWidth = 26;
    void resized() override
    {
        auto r = getLocalBounds();
        prev.setBounds (r.removeFromLeft (arrowWidth));
        next.setBounds (r.removeFromRight (arrowWidth));
        name.setBounds (r.reduced (3, 0));
    }
};

// ---- a title written on the window: large, thin, spaced capitals -------------------------------------------------------------------
class Title final : public juce::Component
{
public:
    explicit Title (const juce::String& t, float size = 15.0f, juce::Justification j = juce::Justification::centredLeft) : text (t), height (size), just (j)   { setInterceptsMouseClicks (false, false); }
    void setText (const juce::String& t)                    { if (t != text) { text = t;  repaint(); } }
    void paint (juce::Graphics& g) override
    {
        g.setColour (palOf (*this).title.withMultipliedAlpha (dim ? 0.7f : 1.0f));
        g.setFont (spaced (height));
        g.drawFittedText (text, getLocalBounds(), just, 1, 0.7f);
    }
    bool dim = false;
private:
    juce::String text;  float height;  juce::Justification just;
};

// ---- a group: a panel laid over the window, with a title ---------------------------------------------------------------------------
class Group : public juce::Component
{
public:
    explicit Group (const juce::String& t = {}) : title (t)  {}
    void paint (juce::Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.setColour (pal.panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
        if (title.isNotEmpty())
        {
            g.setColour (pal.title);
            g.setFont (spaced (titleSize));
            g.drawFittedText (title, getLocalBounds().reduced (12, 0).removeFromTop (titleHeight), juce::Justification::centredLeft, 1, 0.7f);
        }
    }
    juce::Rectangle<int> body() const                       { return getLocalBounds().reduced (10, 0).withTrimmedTop (title.isNotEmpty() ? titleHeight : 8).withTrimmedBottom (8); }
    juce::String title;
    int titleHeight = 30;  float titleSize = 15.0f;
};

} // namespace skweepy::bass::ui
