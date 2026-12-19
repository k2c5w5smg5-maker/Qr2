// Magpipes: the editor. A frame in the arrangement of a large wavetable synth: a slim chrome band on top with running lights
// that glow with what is playing (the name, a small scope, the presets, SAVE, INIT, UNDO, REDO, the loudness and MAP pills and the
// output); under it the top row of seven sections in the order the sound runs through them (pitch, oscillators, noise, filter,
// inserts, amp, effects); a strip of tabs; the lower editor that shows the chosen tab; the macro strip, the pattern keys and a
// keyboard. Each section's "..." button opens every control of that part on a card over the dimmed screen.
// BROWSE on the band (or a click on the preset's name) puts the browse view (StarBrowser.h) where the top row, strip and lower editor are;
// PLAY puts the play view (StarPlayView.h) there: the presets, the pad with its four corners, the animator and the big macros
// (eight at a time: 1-8 or 9-16).
// A parameter that has no control on any of these gets one on a MORE sheet (StarMore.h). Today there is no such parameter.
// The side panel (StarSidePanel.h) opens at the right: variations of the sound, sounds from a recording, six character knobs.
// Night only: deep space with stars, chrome controls in a black trim, phosphor green light, amber running lights.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

#include "../../bass/ui/BitternLook.h"

namespace skweepy::star
{
class StarProcessor;

// deep space, phosphor green light, chrome caps in a black trim
inline bass::ui::Palette ufoPalette()
{
    bass::ui::Palette p;
    p.accent = juce::Colour (0xff3dffb0);
    p.bgTop = juce::Colour (0xff060a12);  p.bgBottom = juce::Colour (0xff010204);
    p.display = juce::Colour (0xff020806);  p.displayGrid = juce::Colour (0x1c7dffc8);  p.line = juce::Colour (0xffa6ffdb);  p.fill = juce::Colour (0x333dffb0);
    p.control = juce::Colour (0xffe9edf2);  p.trim = juce::Colours::black;  p.ink = juce::Colour (0xff0b1014);
    p.onFill = juce::Colour (0xff1fbf82);  p.onInk = juce::Colours::white;
    p.title = juce::Colour (0xffc8ffe9);  p.label = juce::Colour (0xccffffff);
    p.shadow = juce::Colour (0x80000000);
    p.tone = { p.accent, juce::Colour (0xfff4f7fa), juce::Colour (0xff8f99a4), p.ink, juce::Colours::black };
    return p;
}
inline juce::Colour runningLight()                     { return juce::Colour (0xffffb347); }

class StarEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit StarEditor (StarProcessor&);
    ~StarEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // what the mouse does, without it (for the check tool)
    // A "page" is what the lower editor or the card over the screen shows, in pageNames() order: 0 oscillators, 1 PM and noise,
    // 2 inserts, 3 filter, 4 amp envelope and 9 effects open on the card; 5 routing, 6 modulators, 7 performers and trackers,
    // 8 matrix and 10 voices are tabs of the lower editor. -1: the card is closed and the lower editor is as it opens.
    void showPage (int page);                          // shows that page; -1 closes the card and puts the lower editor back as it opens
    int currentPage() const;                           // the page shown last, or -1
    int pageCount() const;                             // the eleven pages, and after them the MORE sheets (none when every parameter has its place)
    juce::StringArray pageParameters() const;          // the parameters the frame, the eleven pages and the pills hold
    juce::StringArray moreParameters() const;          // the parameters that have their control on a MORE sheet
    void pretendUnclaimedForTests (const juce::StringArray& ids);   // makes the MORE sheets again, as if no page claimed these parameters
    static const juce::StringArray& pageNames();
    juce::String shownPresetName() const;
    int countControls() const;                         // controls tied to a parameter, on the screen and in every pop-up
    juce::StringArray controlledParameters() const;    // their parameter ids
    void selectModulator (int slot);
    void selectPerformer (int perf);
    void selectOscillator (int osc);
    juce::Rectangle<int> patchCell (int dst, int src) const;   // a cell of the routing pop-up's patch grid, in the editor's coordinates
    void drawStep (int step, float value);             // as if the step's bar were dragged to this height
    void refreshForTests();

    // the frame (for the check tool)
    juce::StringArray sectionNames() const;            // the top row's sections, left to right as they lie on the screen
    int tabCount() const;                              // the tabs of the navigation strip
    juce::String tabName (int tab) const;
    void selectTab (int tab);                          // as if the tab were clicked
    int shownTab() const;                              // the tab whose part the lower editor shows
    juce::Component* shownTabPanel() const;            // what the lower editor shows for it
    juce::Rectangle<int> frameArea (const juce::String& name) const;   // where a part of the frame lies: "header", "top row", "strip", "lower editor", "macros", "pattern keys", "keyboard"; "browse" (the browse view); "play" (the play view)

    // the modulator cards and the trackers' cards (for the check tool). A slot is 0 for the amp envelope, 1 to 8 for Mod 1 to 8;
    // the modulator tabs show three slots at a time, group = slot / 3.
    juce::String tabCaption (int tab) const;           // what is written on a tab now ("LFO 5"); tabName() is what the tab stands for ("Mod 5")
    juce::Colour tabColour (int tab) const;            // the colour of its kind
    int shownModGroup() const;                         // the group of three cards the lower editor shows (0 to 2), or -1
    juce::Component* modCard (int slot) const;
    int modCardFace (int slot) const;                  // 0: the envelope's face, 1: the LFO's, 2: every control (the MAP panel is open)
    juce::Component* trackCard (int tracker) const;
    // as if a point of a card's envelope curve were dragged to (x, y), as fractions of the curve's area (0, 0: bottom left).
    // Points: 0 delay, 1 peak (attack, and the peak level), 2 hold, 3 sustain (decay and sustain), 4 hold 2, 5 release.
    // False when the card's curve is not on the screen or the point is not there.
    bool dragCurvePoint (int slot, int point, float x, float y);
    bool dragTrackPoint (int tracker, int point, float y);        // as if a tracker's point were dragged to that height (0..1)
    std::vector<float> modTrace (int slot) const;      // what a modulator card's live trace holds, oldest first

    // modulation on the knobs (for the check tool). A source is numbered as the matrix numbers it (Source in StarTypes.h).
    // assign: as if the source were dropped on the parameter's control (on the screen as it is now; straight to the routes when
    // no control of it is showing). An amount below -1 asks for the starting depth (25 % of the knob's travel).
    // Gives 1 for a per-voice route (a matrix row), 2 for a whole-synth route (the MAP), 0 when the drop is refused.
    int assign (int source, const juce::String& paramId, float amount = -2.0f);
    int assignmentsOn (const juce::String& paramId) const;     // how many routes reach that parameter (rows and MAP routes)
    void armSource (int source);                       // as if that source's handle were clicked (the armed one again: put down; 0: none)
    int armedSource() const;
    bool clickControl (const juce::String& paramId);   // as if the parameter's control on the screen were clicked, not dragged
    juce::String assignMessage() const;                // what the screen last said about modulation
    juce::Component* controlFor (const juce::String& paramId) const;   // the knob or fader on the screen a drop would land on, or null

    // the views (for the check tool). BROWSE on the header, or a click on the preset's name, opens the browse view
    // (StarBrowser.h) in place of the top row, the strip and the lower editor; a second click goes back to EDIT. PLAY on the
    // header does the same with the play view (StarPlayView.h): frameArea ("play") is where it lies.
    // The open view, the oscillators' view (PAIR, TABLE, ALL), the tab chosen in the strip and the play view's macro page are kept
    // in the processor (StarProcessor::getViewSetting) as they change, saved with the project only, and shown again when the
    // editor opens (or when a project is loaded while it is open). The zoom and the side panel are kept on the state as before.
    enum View { viewPlay = 0, viewEdit, viewBrowse };
    void setView (int view);
    int currentView() const;

    static constexpr int baseWidth = 1280, baseHeight = 900;

    // the header's extras (StarHeaderExtras.h; for the check tool too). The zoom button sets the window to a percentage of
    // 1280 x 900 (60 to 200 %); the zoom is kept with the project, and the corner drag is kept the same way. The "?" button
    // lays short labels over the main parts of the screen. The arrow beside UNDO lists the recent steps: choosing one takes it
    // back with every step after it. The three dots beside the name open the main menu.
    void setZoom (int percent);
    int zoomPercent() const;                           // the window's height as a percentage of 900, rounded
    void showHelp (bool shown);
    bool isHelpShown() const;
    juce::StringArray helpLabels() const;              // what the help layer writes, in the order it lays the labels
    juce::StringArray undoHistory() const;             // the steps UNDO can take back, newest first (the names the undo list shows)
    juce::StringArray redoHistory() const;             // the steps REDO can put back, the next one first
    void stepBack (int entry);                         // takes back undoHistory()[entry] and every step newer than it
    void stepForward (int entry);                      // puts back redoHistory()[entry] and every step before it
    juce::PopupMenu mainMenu();                        // what the three dots open
    juce::PopupMenu zoomMenu();                        // what the zoom button opens
    juce::PopupMenu undoMenu();                        // what the arrow beside UNDO opens

    // the side panel (StarSidePanel.h; for the check tool too). It opens at the right of the window: the window grows from 1280
    // to 1560 wide at 100 % (sideWidth more at the same zoom) and the main area keeps every rectangle it had; frameArea
    // ("side panel") is where the panel lies. Two tabs: VARY (variations of the sound, and the six character knobs) and FROM
    // AUDIO (four sounds made from a recording). The header's panel button opens and closes it; the spray of arrows opens it on
    // VARY; the die makes four new variations and plays the first. Whether it is open, and its tab, are kept with the project.
    enum SideTab { sideVary = 0, sideFromAudio };
    static constexpr int sideWidth = 280, openWidth = baseWidth + sideWidth;
    void setSidePanel (bool open, int tab = -1);       // tab -1: the tab it showed last
    bool isSidePanelOpen() const                       { return sideOpen; }
    int sidePanelTab() const;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    StarProcessor& proc;
    bass::ui::BitternLook look { ufoPalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;
    void keepZoom();                                   // puts the window's zoom in the plug-in's state
    bool sideOpen = false;
    void keepSide();                                   // puts whether the side panel is open (and its tab) in the plug-in's state
    void applyWidth (double scale);                    // the window's limits, shape and size for the panel as it is, at that zoom

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StarEditor)
};

} // namespace skweepy::star
