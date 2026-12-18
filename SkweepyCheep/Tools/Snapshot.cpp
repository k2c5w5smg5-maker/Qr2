// Renders the real plug-in editor to a PNG without a host or a visible window.
// Usage: skweepy_snapshot <out.png> [scale] [factory preset number, 0 = Bassist; omit for Init]
// SKWEEPY_SHOT_LUFS in the environment opens the loudness panel first. SKWEEPY_SHOT_MAP opens the MAP panel with two
// routes in its list (=drag: LFO A held over the Ophan's Level knob; =drop: let go there; =sound: with the sound page open).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "ui/SkweepyEditor.h"

#include <cstdlib>

// how many pixels of the editor one unit of the design is
static float scaleOf (const juce::Component& editor)   { return (float) editor.getWidth() / 1240.0f; }

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: skweepy_snapshot <out.png> [scale] [factory preset number]\n";
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI gui;
    const float scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;

    skweepy::SkweepyProcessor processor;
    processor.setPlayConfigDetails (0, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);
    if (argc > 3)
        processor.getPresets().loadFactoryPreset (juce::String (argv[3]).getIntValue());

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*editor);
    if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                             // the MAP panel, with two routes in its list
    {
        const juce::String how (std::getenv ("SKWEEPY_SHOT_MAP"));
        auto& m = processor.modMap;
        for (int i = 0; i < m.numOwnSources(); ++i)
            if (m.source (i).name == "LFO") m.addModRoute (i, m.indexOf ("cutoff"), 0.35f);
        m.addMidiRoute (74, m.indexOf ("osc1Position"));

        // a held chord with the LFO running, so the modulators' meters have something to show
        processor.getParameters().getParameter ("lfoOn")->setValueNotifyingHost (1.0f);
        processor.getKeyboardState().noteOn (1, 48, 0.8f);
        processor.getKeyboardState().noteOn (1, 55, 0.8f);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < 35; ++b) { buffer.clear();  midi.clear();  processor.processBlock (buffer, midi); }

        if (how == "sound")
            if (auto* se = dynamic_cast<skweepy::SkweepyEditor*> (editor.get())) se->previewOpenSoundPage();
        skweepy::ui::MapButton::openAllIn (*editor);
        if (auto* b = skweepy::ui::MapButton::findIn (*editor))
            if (auto* panel = b->getPanel())
            {
                const auto at = juce::Point<int> (juce::roundToInt (69.0f * scaleOf (*editor)), juce::roundToInt (738.0f * scaleOf (*editor)));
                if (how == "drag") panel->dragTo (m.numOwnSources(), at);
                if (how == "drop") panel->dropAt (m.numOwnSources(), at);
            }
    }
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);

    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
    {
        std::cerr << "could not write " << out.getFullPathName() << "\n";
        return 1;
    }

    std::cout << "wrote " << out.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")\n";
    editor.reset();
    return 0;
}
