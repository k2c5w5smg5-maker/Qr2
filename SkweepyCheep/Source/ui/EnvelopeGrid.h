// A breakpoint envelope drawn on a grid. Click to add a point, drag points (they snap to the grid; hold Shift to move
// freely), drag the small diamond in the middle of a segment up or down to bend it, double-click a point to remove it.
// Right-click a point to make it the sustain point (the note waits there) or the loop point (the part from there to
// the sustain point repeats while the note is held). Right-click the empty grid for ready-made shapes. The mouse wheel
// zooms the time.
#pragma once

#include "Controls.h"
#include "../dsp/Envelope.h"

namespace skweepy::ui
{

class EnvelopeGrid : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    EnvelopeGrid();

    struct Look
    {
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> drawWindow;   // frame and glass
        std::function<juce::Font (float height, bool bold)> font;
        juce::Colour text { juce::Colours::white }, textDim { juce::Colours::grey }, grid { juce::Colours::grey };
    };
    void setLook (const Look&);

    void setShape (const EnvShape&);                   // from the host: a preset, another envelope chosen, the library
    const EnvShape& getShape() const noexcept          { return shape; }
    void setColour (juce::Colour c)                    { trace = c; repaint(); }
    void setLabel (const juce::String& text)           { label = text; repaint(); }
    void setPlayPosition (double timeInShapeUnits);    // the newest note's place in the envelope, < 0 = none
    void setDimmed (bool d)                            { if (dimmed != d) { dimmed = d; repaint(); } }

    std::function<void (const EnvShape&)> onChange;    // every edit, also while dragging

    // ready-made shapes (the right-click menu): Pluck, Swell, ADSR, Ramp Up, Ramp Down, Stutter 1/16, Wobble 1/8, Gate 1/8 T
    static juce::StringArray readyMadeNames();
    static EnvShape readyMade (int index);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // for tests and the preview: the same edits the mouse makes
    int  addPoint (float time, float level);           // returns its index
    void movePoint (int index, float time, float level);
    void removePoint (int index);
    void setSustain (int index);                       // -1 = none
    void setLoop (int index);                          // -1 = none
    void setSync (bool sync);                          // converts the times (at 120 BPM: a quarter note is 0.5 s)

private:
    juce::Rectangle<float> plot() const;
    float viewLength() const;
    double gridStep() const;
    float  timeToX (float t) const;
    float  levelToY (float l) const;
    float  xToTime (float x) const;
    float  yToLevel (float y) const;
    float  snapTime (float t, bool free) const;
    float  snapLevel (float l, bool free) const;
    juce::Point<float> pointPos (int i) const;
    juce::Point<float> handlePos (int seg) const;     // seg = the point the segment ends at
    bool  hasHandle (int seg) const;
    int   pointAt (juce::Point<float>) const;
    int   handleAt (juce::Point<float>) const;
    juce::String timeText (double t) const;
    void  showMenu (int point);
    void  changed();

    EnvShape shape;
    Look look;
    juce::Colour trace { juce::Colours::gold };
    juce::String label;
    double playPos = -1.0;
    bool dimmed = false;

    float zoomLength = 0.0f;                          // 0 = fit the shape
    float fittedLength = 0.5f;                        // the view while editing (refitted after each gesture)
    int dragPoint = -1, dragHandle = -1, hoverPoint = -1, hoverHandle = -1;
    float handleStartCurve = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopeGrid)
};

} // namespace skweepy::ui
