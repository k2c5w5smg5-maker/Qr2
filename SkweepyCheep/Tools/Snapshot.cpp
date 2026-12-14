// Renders the real plug-in editor to a PNG without a host or a visible window.
// Usage: skweepy_snapshot <out.png> [scale] [factory preset number, 0 = Bassist; omit for Init]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "ui/LoudnessPanel.h"

#include <cstdlib>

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
