// The mod wheel beside the on-screen keyboard (both faces). It is the "Mod Wheel" parameter: drag it up or down,
// scroll over it, or double-click to send it home. A marker shows the wheel as the synth hears it, so a hardware
// wheel or lip sensor (CC1) moving it shows here too. The wheel adds vibrato and, as set on the sound page,
// brings in the LFO, opens the filter and adds FM.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace skweepy::ui
{

class ModWheel : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    struct Style
    {
        juce::Colour slot, wheelDark, wheelLight, ridge, marker, label;
    };

    ModWheel (juce::RangedAudioParameter& param, std::function<float()> heardNow, Style s)
        : style (s), heardValue (std::move (heardNow)),
          attachment (param, [this] (float v) { value = v; repaint(); })
    {
        attachment.sendInitialUpdate();
        setTooltip ("Mod wheel: adds vibrato, and (on the sound page) brings in the LFO, opens the filter or adds FM. "
                    "A hardware wheel (CC1) moves the gold mark. Double-click to send it home.");
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto labelArea = r.removeFromBottom (14.0f);
        g.setColour (style.label);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("MOD", labelArea, juce::Justification::centred);

        // the recessed slot
        auto slot = r.reduced (3.0f, 2.0f);
        g.setColour (style.slot);
        g.fillRoundedRectangle (slot, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (slot, 5.0f, 1.2f);

        // the wheel: a cylinder seen edge-on, its ridges rolling with the value
        auto wheel = slot.reduced (3.0f, 4.0f);
        juce::ColourGradient body (style.wheelDark, wheel.getX(), 0.0f, style.wheelDark, wheel.getRight(), 0.0f, false);
        body.addColour (0.5, style.wheelLight);
        g.setGradientFill (body);
        g.fillRoundedRectangle (wheel, 4.0f);

        const float roll = value * 1.6f;                         // ridges travel as it turns
        g.setColour (style.ridge);
        for (int i = 0; i < 14; ++i)
        {
            const float a = (float) i / 14.0f * juce::MathConstants<float>::pi + roll;
            const float c = std::cos (std::fmod (a, juce::MathConstants<float>::pi));
            const float y = wheel.getCentreY() - c * wheel.getHeight() * 0.48f;
            const float shade = std::sqrt (std::max (0.0f, 1.0f - c * c));
            g.setOpacity (0.25f + 0.6f * shade);
            g.fillRect (wheel.getX() + 2.0f, y, wheel.getWidth() - 4.0f, 1.2f);
        }
        g.setOpacity (1.0f);

        // the thumb mark at the wheel's position, and the heard value (wheel or CC1)
        const auto yFor = [&wheel] (float v) { return wheel.getBottom() - 4.0f - v * (wheel.getHeight() - 8.0f); };
        g.setColour (style.marker.withAlpha (0.9f));
        g.fillRoundedRectangle (wheel.getX() + 1.0f, yFor (value) - 2.5f, wheel.getWidth() - 2.0f, 5.0f, 2.0f);
        if (heard > value + 0.01f)
        {
            g.setColour (style.marker.brighter (0.4f));
            g.drawRoundedRectangle (wheel.getX(), yFor (heard) - 3.0f, wheel.getWidth(), 6.0f, 2.0f, 1.2f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        attachment.beginGesture();
        dragStartValue = value;
        dragStartY = e.position.y;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float travel = std::max (20.0f, (float) getHeight() - 30.0f);
        set (dragStartValue + (dragStartY - e.position.y) / travel);
    }
    void mouseUp (const juce::MouseEvent&) override          { attachment.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (0.0f); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        attachment.setValueAsCompleteGesture (juce::jlimit (0.0f, 1.0f, value + w.deltaY * 0.5f));
    }

private:
    Style style;
    std::function<float()> heardValue;
    juce::ParameterAttachment attachment;
    float value = 0.0f, heard = 0.0f, dragStartValue = 0.0f, dragStartY = 0.0f;

    void set (float v)              { attachment.setValueAsPartOfGesture (juce::jlimit (0.0f, 1.0f, v)); }

    void timerCallback() override
    {
        const float h = heardValue ? heardValue() : 0.0f;
        if (std::abs (h - heard) > 0.004f)
        {
            heard = h;
            repaint();
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModWheel)
};

} // namespace skweepy::ui
