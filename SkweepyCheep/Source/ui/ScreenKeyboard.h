// The on-screen keyboard both faces use: five octaves, computer keys from "A" = middle C, and no held
// note left sounding when it is destroyed. Each face derives from it and draws its own keys.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace skweepy::ui
{

class ScreenKeyboard : public juce::MidiKeyboardComponent
{
public:
    explicit ScreenKeyboard (juce::MidiKeyboardState& keyboardState)
        : MidiKeyboardComponent (keyboardState, horizontalKeyboard)
    {
        setOctaveForMiddleC (4);            // MIDI 60 = C4
        setKeyPressBaseOctave (5);          // the computer key "A" plays middle C
        setScrollButtonWidth (1);           // JUCE's own buttons sit on top of the end keys; the editor has its own beside them
                                            // (1, not 0: JUCE asserts on 0)
        setLowestVisibleKey (36);
        setVelocity (0.8f, true);
        setBlackNoteLengthProportion (0.62f);

        // only the keyboard itself takes the focus, so typing always plays notes
        for (auto* child : getChildren())
            child->setWantsKeyboardFocus (false);
    }

    // Closing the window while a key is held (finger, mouse or computer key) must not leave
    // the note sounding: JUCE only releases keys when the keyboard loses focus normally.
    ~ScreenKeyboard() override
    {
        MidiKeyboardComponent::focusLost (focusChangedDirectly);
    }

    void drawUpDownButton (juce::Graphics&, int, int, bool, bool, bool) override {}

    void shiftOctave (int direction)
    {
        setLowestVisibleKey (juce::jlimit (0, 120, getLowestVisibleKey() + 12 * direction));
    }
};

} // namespace skweepy::ui
