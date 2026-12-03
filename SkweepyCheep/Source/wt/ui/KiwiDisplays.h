// Kiwibird: the drawn displays: the wavetable stack, filter response, envelope and LFO shapes, the effect curves, the meter.
#pragma once

#include "KiwiWidgets.h"

namespace skweepy::wt
{
class WtProcessor;

// remembers a few parameters' values and says when any of them moved (read on the message thread, no locks)
class ParamWatch
{
public:
    void watch (APVTS&, const juce::String& paramId);
    void clear()                     { params.clear(); last.clear(); }
    bool changed();                  // true the first time, then whenever a value moved
private:
    std::vector<const std::atomic<float>*> params;
    std::vector<float> last;
    bool first = true;
};

// a dark display panel with a faint grid; subclasses draw in plotArea()
class Display : public juce::Component, public Animated
{
public:
    void paint (juce::Graphics&) override;
    virtual void paintContent (juce::Graphics&, juce::Rectangle<float> area) = 0;
    void tick() override             { if (watch.changed()) repaint(); }

protected:
    ParamWatch watch;
    bool drawGrid = true;
};

// the oscillator's wavetable: its frames stacked in depth, the frame at the current position lit
class WavetableView final : public Display, private juce::ChangeListener
{
public:
    WavetableView (WtProcessor&, int osc);
    ~WavetableView() override;
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    void tick() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { repaint(); }
    WtProcessor& proc;
    int osc;
    const void* lastTable = nullptr;
};

// the filter's magnitude response (approximate: the analogue prototype of each type)
class FilterView final : public Display
{
public:
    FilterView (APVTS&, int filter);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& state;
    int filter;
};

// one envelope (the shown one can change)
class EnvView final : public Display
{
public:
    explicit EnvView (APVTS&);
    void setIndex (int);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& state;
    int index = 0;
};

// one LFO's shape over a cycle
class LfoView final : public Display
{
public:
    explicit LfoView (APVTS&);
    void setIndex (int);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& state;
    int index = 0;
};

// the three-band EQ's curve
class EqView final : public Display
{
public:
    explicit EqView (APVTS&);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& state;
};

// the distortion's transfer curve
class DistView final : public Display
{
public:
    explicit DistView (APVTS&);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& state;
};

// the compressor's gain curve
class CompView final : public Display
{
public:
    explicit CompView (APVTS&);
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
private:
    APVTS& state;
};

// a stereo-less level meter with a decaying peak line
class LevelMeter final : public juce::Component, public Animated
{
public:
    explicit LevelMeter (WtProcessor&);
    void paint (juce::Graphics&) override;
    void tick() override;
private:
    WtProcessor& proc;
    float shown = 0.0f, peak = 0.0f;
    int peakHold = 0;
};

} // namespace skweepy::wt
