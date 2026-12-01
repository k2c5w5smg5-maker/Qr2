#include "OscillatorBank.h"
#include "WaveEditor.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    // Each row: on/off light with the wave menu under it, the big wave window, then the knobs.
    constexpr int firstRowY = 26, rowHeight = 96;
    constexpr int lampX = 8, lampW = 116, waveX = 8, waveW = 116, editorX = 132, editorW = 380,
                  knobX = 516, knobW = 50, sharedX = 674;
}

struct OscillatorBank::Row
{
    Row (UiContext& c, int i)
        : number (String (i + 1)),
          power (c, oscParam (i, "On"), number, LampToggle::TextStyle::number,
                 "Oscillator " + number + " on/off."),
          wave (c, oscParam (i, "Wave"), {},
                "Oscillator " + number + " waveform. Custom plays the wave in the window beside it: one you drew, or one made from a sample you dropped there."),
          level (c, oscParam (i, "Level"), "Level", "Oscillator " + number + " volume in the mix.", ParamKnob::Style::valueBelow),
          pitch (c, oscParam (i, "Semis"), "Pitch", "Oscillator " + number + " pitch offset in semitones. +12 is an octave up, +7 a fifth.", ParamKnob::Style::valueBelow),
          fine (c, oscParam (i, "Detune"), "Fine", "Oscillator " + number + " fine tuning in cents. Detune two oscillators slightly against each other for a fatter sound.", ParamKnob::Style::valueBelow),
          editor (c, i),
          onParam (c.params.getRawParameterValue (oscParam (i, "On")))
    {
        wave.getProperties().set (props::insetY, 8);
    }

    void setDimmed (bool dimmed)
    {
        wave.setAlpha (dimmed ? dimmedAlpha : 1.0f);
        level.setDimmed (dimmed);
        pitch.setDimmed (dimmed);
        fine.setDimmed (dimmed);
    }

    const String number;
    LampToggle power;
    ChoiceBox wave;
    ParamKnob level, pitch, fine;
    WaveEditor editor;
    std::atomic<float>* onParam = nullptr;
    int shownOn = -1;
};

OscillatorBank::OscillatorBank (UiContext& c)
    : context (c),
      pulseWidth (c, id::pulseWidth, "Pulse W", "Pulse width of the Square wave. 50 % is a pure square; towards either end it gets thinner and more nasal.", ParamKnob::Style::textRight),
      noise (c, id::noiseLevel, "Noise", "Mixes breathy noise in with the oscillators.", ParamKnob::Style::textRight),
      octave (c, id::octave, "Octave", "Shifts the whole instrument up or down by octaves.", ParamKnob::Style::textRight)
{
    for (int i = 0; i < numOscillators; ++i)
    {
        auto row = std::make_unique<Row> (context, i);
        addAndMakeVisible (row->power);
        addAndMakeVisible (row->wave);
        addAndMakeVisible (row->level);
        addAndMakeVisible (row->pitch);
        addAndMakeVisible (row->fine);
        addAndMakeVisible (row->editor);
        rows.push_back (std::move (row));
    }

    addAndMakeVisible (pulseWidth);
    addAndMakeVisible (noise);
    addAndMakeVisible (octave);
    refresh();
}

OscillatorBank::~OscillatorBank() = default;

void OscillatorBank::loadWaveFile (int osc, const File& file)
{
    if (isPositiveAndBelow (osc, (int) rows.size()))
        rows[(size_t) osc]->editor.filesDropped (StringArray (file.getFullPathName()), 0, 0);
}

void OscillatorBank::refreshFromHost()
{
    for (auto& row : rows)
        row->editor.refreshFromHost();
}

void OscillatorBank::refresh()
{
    for (auto& row : rows)
    {
        row->editor.refresh();

        const int on = row->onParam != nullptr && row->onParam->load() >= 0.5f ? 1 : 0;

        if (on != row->shownOn)
        {
            row->shownOn = on;
            row->setDimmed (on == 0);
        }
    }
}

void OscillatorBank::resized()
{
    int y = firstRowY;
    ParamKnob* shared[] = { &pulseWidth, &noise, &octave };

    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& row = *rows[i];
        row.power.setBounds (lampX, y + 6, 52, 40);
        row.wave.setBounds (waveX, y + 50, waveW, 40);
        row.editor.setBounds (editorX, y + 4, editorW, rowHeight - 8);
        row.level.setBounds (knobX, y + 14, knobW, 66);
        row.pitch.setBounds (knobX + knobW, y + 14, knobW, 66);
        row.fine.setBounds (knobX + knobW * 2, y + 14, knobW, 66);

        if (i < (size_t) numElementsInArray (shared))
            shared[i]->setBounds (sharedX, y + 20, getWidth() - sharedX - 6, 56);

        y += rowHeight;
    }
}

void OscillatorBank::paint (Graphics& g)
{
    // column headings on the title line
    g.setColour (palette::inkSoft);
    g.setFont (capsFont (11.0f));
    const char* headings[] = { "LEVEL", "PITCH", "FINE" };

    for (int i = 0; i < 3; ++i)
        g.drawText (headings[i], knobX + knobW * i, 4, knobW, 17, Justification::centred, false);

    g.drawText ("WAVE  -  DRAW ON IT", editorX, 4, editorW, 17, Justification::centred, false);

    g.drawText ("ALL OSCS", sharedX, 4, getWidth() - sharedX - 8, 17, Justification::centred, false);

    // engraved dividers between the rows and before the shared knobs
    for (int i = 1; i < (int) rows.size(); ++i)
    {
        const float y = (float) (firstRowY + rowHeight * i);
        g.setColour (palette::ink.withAlpha (0.16f));
        g.fillRect ((float) lampX + 4.0f, y - 0.5f, (float) (sharedX - lampX - 14), 1.0f);
        g.setColour (Colours::white.withAlpha (0.4f));
        g.fillRect ((float) lampX + 4.0f, y + 0.5f, (float) (sharedX - lampX - 14), 1.0f);
    }

    const float x = (float) sharedX - 6.0f;
    g.setColour (palette::ink.withAlpha (0.2f));
    g.fillRect (x, 12.0f, 1.0f, (float) getHeight() - 24.0f);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.fillRect (x + 1.0f, 12.0f, 1.0f, (float) getHeight() - 24.0f);
}

} // namespace skweepy::ui
