#include "KiwiWidgets.h"

using namespace juce;

namespace skweepy::wt
{

namespace
{
    RangedAudioParameter& param (APVTS& s, const String& id)
    {
        auto* p = s.getParameter (id);
        jassert (p != nullptr);          // an id that is not in createLayout()
        return *p;
    }
}

String paramText (APVTS& s, const String& id)
{
    auto& p = param (s, id);
    return p.getText (p.getValue(), 64);
}

float paramValue (APVTS& s, const String& id)
{
    if (auto* v = s.getRawParameterValue (id))
        return v->load (std::memory_order_relaxed);
    return 0.0f;
}

// ---- Knob -------------------------------------------------------------------------------------------------------------------
Knob::Knob (APVTS& s, const String& id, const String& text, Colour accent) : label (text)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);

    auto& p = param (s, id);
    attachment = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, (double) p.convertFrom0to1 (p.getDefaultValue()));
    slider.setTooltip (p.getName (80));
    slider.addMouseListener (this, false);
    slider.onDragStart = [this] { dragging = true;  repaint(); };
    slider.onDragEnd = [this] { dragging = false;  repaint(); };
    slider.onValueChange = [this] { if (hovered || dragging) repaint(); };
}

Knob::~Knob()
{
    slider.removeMouseListener (this);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (labelHeight);
    const int d = jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void Knob::paint (Graphics& g)
{
    const auto r = getLocalBounds().removeFromBottom (labelHeight);
    const bool showValue = hovered || dragging;
    g.setFont (showValue ? kiwi::font (11.5f, true) : kiwi::caps (10.5f));
    g.setColour (showValue ? slider.findColour (Slider::rotarySliderFillColourId).brighter (0.3f) : kiwi::textDim);
    g.drawFittedText (showValue ? slider.getTextFromValue (slider.getValue()) : label, r.expanded (6, 0), Justification::centred, 1, 0.7f);
}

void Knob::mouseEnter (const MouseEvent&)
{
    hovered = true;
    repaint();
}

void Knob::mouseExit (const MouseEvent& e)
{
    hovered = getLocalBounds().contains (e.getEventRelativeTo (this).getPosition()) && e.eventComponent != this;
    repaint();
}

// ---- BarSlider --------------------------------------------------------------------------------------------------------------
BarSlider::BarSlider (APVTS& s, const String& id, Colour accent)
{
    setSliderStyle (Slider::LinearHorizontal);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setColour (Slider::trackColourId, accent);
    auto& p = param (s, id);
    attachment = std::make_unique<APVTS::SliderAttachment> (s, id, *this);
    setDoubleClickReturnValue (true, (double) p.convertFrom0to1 (p.getDefaultValue()));
    setTooltip (p.getName (80));
}

BarSlider::~BarSlider() = default;

void BarSlider::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kiwi::bgDeep);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (kiwi::outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const auto bar = r.reduced (3.0f);
    const float zero = bar.getX() + (float) valueToProportionOfLength (0.0) * bar.getWidth();
    const float px = bar.getX() + (float) valueToProportionOfLength (getValue()) * bar.getWidth();
    const auto accent = findColour (Slider::trackColourId);
    g.setColour ((isEnabled() ? accent : kiwi::textFaint).withAlpha (0.75f));
    g.fillRoundedRectangle (Rectangle<float> (jmin (zero, px), bar.getY(), std::abs (px - zero), bar.getHeight()), 2.5f);
    g.setColour (kiwi::textFaint);
    g.fillRect (zero - 0.5f, bar.getY(), 1.0f, bar.getHeight());

    g.setColour (kiwi::text);
    g.setFont (kiwi::font (12.0f, true));
    g.drawText (getTextFromValue (getValue()), getLocalBounds(), Justification::centred);
}

// ---- Toggle -----------------------------------------------------------------------------------------------------------------
Toggle::Toggle (APVTS& s, const String& id, const String& buttonText, const char* style, Colour accent) : ToggleButton (buttonText)
{
    getProperties().set (kiwi::styleId, String (style));
    setColour (ToggleButton::tickColourId, accent);
    attachment = std::make_unique<APVTS::ButtonAttachment> (s, id, *this);
    setTooltip (param (s, id).getName (80));
}

Toggle::~Toggle() = default;

// ---- Choice -----------------------------------------------------------------------------------------------------------------
Choice::Choice (APVTS& s, const String& id, const String& cap, Colour accent) : caption (cap)
{
    auto& p = param (s, id);
    if (auto* c = dynamic_cast<AudioParameterChoice*> (&p))
        box.addItemList (c->choices, 1);
    else
        jassertfalse;
    box.setColour (ComboBox::arrowColourId, accent);
    box.setTooltip (p.getName (80));
    addAndMakeVisible (box);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (s, id, box);
}

Choice::~Choice() = default;

void Choice::resized()
{
    auto r = getLocalBounds();
    if (caption.isNotEmpty())
        r.removeFromTop (captionHeight);
    box.setBounds (r);
}

void Choice::paint (Graphics& g)
{
    if (caption.isEmpty())
        return;
    g.setColour (kiwi::textDim);
    g.setFont (kiwi::caps (10.5f));
    g.drawText (caption, getLocalBounds().removeFromTop (captionHeight).withTrimmedLeft (2), Justification::centredLeft);
}

// ---- Panel ------------------------------------------------------------------------------------------------------------------
Panel::Panel (const String& t, Colour a) : title (t), accent (a) {}

void Panel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (kiwi::panel);
    g.fillRoundedRectangle (r, 6.0f);

    auto head = r.removeFromTop ((float) headerHeight);
    Path hp;
    hp.addRoundedRectangle (head.getX(), head.getY(), head.getWidth(), head.getHeight(), 6.0f, 6.0f, true, true, false, false);
    g.setColour (kiwi::panelHi);
    g.fillPath (hp);
    g.setColour (accent);
    g.fillRect (head.getX(), head.getBottom() - 1.0f, head.getWidth(), 1.0f);

    g.setColour (kiwi::text);
    g.setFont (kiwi::caps (12.5f));
    g.drawText (title, headerArea().withTrimmedLeft (titleIndent), Justification::centredLeft);

    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
}

// ---- layout -----------------------------------------------------------------------------------------------------------------
void layoutRow (Rectangle<int> area, const std::vector<Component*>& items, int gap)
{
    const int n = (int) items.size();
    if (n == 0)
        return;
    const float w = (float) (area.getWidth() - gap * (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const int x0 = area.getX() + roundToInt ((float) i * (w + (float) gap));
        const int x1 = area.getX() + roundToInt ((float) i * (w + (float) gap) + w);
        if (items[(size_t) i] != nullptr)
            items[(size_t) i]->setBounds (x0, area.getY(), x1 - x0, area.getHeight());
    }
}

} // namespace skweepy::wt
