// The celestial face of the instrument: oscillator 1 is an all-seeing eye in the sky, oscillators 2 and 3
// are two angels, each with its own wave window, with pre-rendered 3D controls.
// (The trailer view, SkweepyEditor::Content, stays available as the troubleshooting view.)
#pragma once

#include "../Controls.h"

namespace skweepy::ui
{

class CelestialView : public juce::Component
{
public:
    explicit CelestialView (EditorHost&);
    ~CelestialView() override;

    void tick();                              // ~30 Hz while visible

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    EditorHost& host;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CelestialView)
};

} // namespace skweepy::ui
