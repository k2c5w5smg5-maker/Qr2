// Magpipes: the editor itself. The saucer on top, the main screen, the card that holds one pop-up panel at a time, and what the
// check tool asks of it. The parts are in headers beside this file: StarUiBase.h (the page, the helpers, the pictures),
// StarPanels.h (the eleven pop-up panels), StarMain.h (the main screen's tiles and the macro deck), StarMore.h (the MORE panel).
#include "StarEditor.h"

#include "../StarProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

#include "StarUiBase.h"
#include "StarPanels.h"
#include "StarMain.h"
#include "StarMore.h"

using namespace juce;

namespace skweepy::star
{
using namespace skweepy::bass::ui;
using namespace skweepy::star::gui;

namespace
{

// ---- the pop-up: the window dims, and a card in the middle holds one part's controls; a click outside it or Esc closes it ---------
class Overlay final : public Component
{
public:
    Overlay()
    {
        setWantsKeyboardFocus (true);
        close.setButtonText (String::fromUTF8 ("\xc3\x97"));
        close.setTooltip ("Close (Esc)");
        close.onClick = [this] { if (onClose) onClose(); };
        closeBox.addAndMakeVisible (close);
        addAndMakeVisible (closeBox);
    }
    void show (Component* panel, const String& t, Rectangle<int> card)
    {
        if (current != nullptr) current->setVisible (false);
        current = panel;  title = t;  frame = card;
        closeBox.setBounds (frame.getRight() - 46, frame.getY() + 8, 34, 26);
        close.setBounds (closeBox.getLocalBounds());
        if (current != nullptr) { current->setBounds (frame.reduced (18, 0).withTrimmedTop (44).withTrimmedBottom (16));  current->setVisible (true); }
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
        repaint();
    }
    void hide()                                            { if (current != nullptr) current->setVisible (false);  current = nullptr;  setVisible (false); }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (Colours::black.withAlpha (0.62f));
        auto f = frame.toFloat();
        g.setColour (pal.accent.withAlpha (0.18f));
        g.drawRoundedRectangle (f.expanded (3.0f), 14.0f, 4.0f);
        g.setColour (pal.bgTop.brighter (0.06f));
        g.fillRoundedRectangle (f, 12.0f);
        g.setColour (pal.accent.withAlpha (0.55f));
        g.drawRoundedRectangle (f, 12.0f, 1.2f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 17.0f));
        g.drawText (title, frame.reduced (20, 0).removeFromTop (44), Justification::centredLeft);
    }
    void mouseDown (const MouseEvent& e) override          { if (! frame.contains (e.getPosition()) && onClose) onClose(); }
    bool keyPressed (const KeyPress& k) override           { if (k == KeyPress::escapeKey && onClose) { onClose();  return true; } return false; }
    std::function<void()> onClose;
    TextButton close;
private:
    Component closeBox;                                    // the close button's own holder: the MAP then does not take the button for the one control the whole card stands for
    Component* current = nullptr;
    String title;
    Rectangle<int> frame;
};

} // namespace

// =====================================================================================================================================
// the saucer, the main screen and the pop-ups
// =====================================================================================================================================

class StarEditor::Content final : public Component
{
public:
    // the pop-ups, in the order the check tool and showPage() number them, with each card's size
    struct PopInfo { const char* name;  int w, h; };
    static const PopInfo& popInfo (int i)
    {
        static const PopInfo info[] = { { "OSCILLATORS", 1080, 350 }, { "PHASE MODULATORS AND NOISE", 1000, 320 }, { "INSERTS", 1000, 320 }, { "FILTER", 1000, 270 },
                                        { "AMP ENVELOPE", 900, 340 }, { "ROUTING", 1120, 580 }, { "MODULATORS", 1240, 560 }, { "PERFORMERS AND TRACKERS", 1240, 460 },
                                        { "MODULATION MATRIX", 1240, 580 }, { "EFFECTS", 1100, 340 }, { "VOICES, UNISON AND NURAD", 1240, 320 } };
        return info[jlimit (0, MainScreen::numPops - 1, i)];
    }

    Content (StarEditor& ed, StarProcessor& p)
        : editor (ed), proc (p), scope (p), screen (p), deck (p), master (p.apvts, "master", "master"),
          keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), loudness (*this, p.loudness, ufoPalette().accent),
          mapButton (*this, p.modMap, ufoPalette().accent)
    {
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        addAndMakeVisible (screen);
        screen.open = [this] (int pop, int item) { open (pop, item); };

        pops.push_back (std::make_unique<OscPopup> (p));
        pops.push_back (std::make_unique<PmNoisePanel> (p));
        pops.push_back (std::make_unique<InsertsPanel> (p));
        pops.push_back (std::make_unique<FilterPanel> (p));
        pops.push_back (std::make_unique<AmpPanel> (p));
        pops.push_back (std::make_unique<RoutingPanel> (p));
        pops.push_back (std::make_unique<MotionPage> (p));
        pops.push_back (std::make_unique<PerformPage> (p));
        pops.push_back (std::make_unique<MatrixPage> (p));
        pops.push_back (std::make_unique<FxPanel> (p));
        pops.push_back (std::make_unique<VoicePanel> (p));
        for (auto& pg : pops) overlay.addChildComponent (*pg);
        overlay.onClose = [this] { close(); };
        addChildComponent (overlay);

        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset: 300 for bass house, in twenty families");
        preset.prev.setTooltip ("Previous preset");
        preset.next.setTooltip ("Next preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        const auto setup = [this] (TextButton& b, const char* text, const char* tip, std::function<void()> f)
        {
            b.setButtonText (text);  b.setTooltip (tip);  b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setup (saveButton, "SAVE", "Save the setting as one of your presets", [this] { askToSave(); });
        setup (initButton, "INIT", "Start from a plain saw", [this] { proc.initPatch(); });
        setup (undoButton, "UNDO", "Take back the last change", [this] { proc.undoManager.undo(); });
        setup (redoButton, "REDO", "Put back what UNDO took back", [this] { proc.undoManager.redo(); });
        master.setTooltip ("Output level");
        keyboard.accent = palOf (ed).accent;
        keyboard.setAvailableRange (24, 96);
        keyboard.setScrollButtonsVisible (false);
        for (Component* c : { (Component*) &scope, (Component*) &preset, (Component*) &master, (Component*) &deck, (Component*) &keyboard })
            addAndMakeVisible (c);
        buildMore();
        overlay.toFront (false);
        tick();
    }

    void open (int pop, int item = 0)
    {
        if (pop < 0 || pop >= (int) pops.size()) { close();  return; }
        if (pop == MainScreen::popOsc)     dynamic_cast<OscPopup&> (*pops[(size_t) pop]).select (item);
        if (pop == MainScreen::popMods)    dynamic_cast<MotionPage&> (*pops[(size_t) pop]).select (item);
        if (pop == MainScreen::popPerform) dynamic_cast<PerformPage&> (*pops[(size_t) pop]).select (item);
        current = pop;
        PopInfo in = popInfo (pop);
        String name (in.name);
        if (auto* more = dynamic_cast<MorePanel*> (pops[(size_t) pop].get()))  // a MORE sheet: as large as its controls need
        {
            name = more->name();
            in.w = more->wanted().getWidth() + 36;
            in.h = more->wanted().getHeight() + 60;
        }
        const auto card = Rectangle<int> (in.w, in.h).withCentre ({ getWidth() / 2, jmax (in.h / 2 + 16, getHeight() / 2 - 20) });
        overlay.setBounds (getLocalBounds());
        overlay.show (pops[(size_t) pop].get(), name, card);
        raiseMap();
        pops[(size_t) pop]->tick();
    }
    void close()                                           { overlay.hide();  current = -1; }
    // MAP works with a pop-up open: the pill stays in reach above the dimmed screen, and the open MAP panel lies over the
    // pop-up's card, so a modulator can be dragged onto a control inside the pop-up.
    void raiseMap()
    {
        mapButton.toFront (false);
        if (auto* panel = mapButton.getPanel()) panel->toFront (false);
    }
    // a cell of the patch grid, in the editor's coordinates (for the check tool)
    Rectangle<int> patchCell (int dst, int src)
    {
        auto& grid = dynamic_cast<RoutingPanel&> (*pops[MainScreen::popRouting]).patch();
        return editor.getLocalArea (&grid, grid.cellBounds (dst, src));
    }
    int page() const                                       { return current; }
    int pageCount() const                                  { return (int) pops.size(); }

    // MORE: a control for every parameter that the main screen, the eleven panels, the deck and the two pills do not claim.
    // Each fifty make a sheet, shown as one more pop-up after the eleven, and a MORE button on the hull opens the first.
    // Today every parameter has its place: no sheet is made, and there is no button.
    // `disowned` is for the check tool: parameters to treat as if no page claimed them.
    void buildMore (const StringArray& disowned = {})
    {
        if (current >= MainScreen::numPops) close();
        while ((int) pops.size() > MainScreen::numPops)
        {
            overlay.removeChildComponent (pops.back().get());
            pops.pop_back();
        }
        moreButton.reset();
        auto claimed = claimedIds();
        for (const auto& id : disowned) claimed.removeString (id);
        const auto table = moreRows (proc.apvts, unclaimedParameters (proc, claimed));
        const int sheets = MorePanel::sheetsFor ((int) table.size());
        for (int i = 0; i < sheets; ++i)
        {
            auto sheet = std::make_unique<MorePanel> (proc.apvts, table, i, sheets);
            sheet->onTurn = [this] (int to) { open (MainScreen::numPops + to); };
            overlay.addChildComponent (*sheet);
            pops.push_back (std::move (sheet));
        }
        if (sheets > 0)
        {
            moreButton = std::make_unique<TextButton> ("MORE");
            moreButton->setTooltip ("Controls that have no place of their own on the screen yet");
            moreButton->onClick = [this] { open (MainScreen::numPops); };
            addAndMakeVisible (*moreButton, getIndexOfChildComponent (&redoButton) + 1);   // beside REDO, and under the pop-up's card
            placeMoreButton();
        }
    }
    StringArray moreIds() const
    {
        StringArray s;
        for (size_t i = (size_t) MainScreen::numPops; i < pops.size(); ++i) s.addArray (pops[i]->ids);
        return s;
    }
    MotionPage& motion()                                   { return dynamic_cast<MotionPage&> (*pops[MainScreen::popMods]); }
    PerformPage& perform()                                 { return dynamic_cast<PerformPage&> (*pops[MainScreen::popPerform]); }
    String presetText() const                              { return preset.getText(); }
    // what the main screen, the eleven panels, the deck and the pills hold
    StringArray claimedIds() const
    {
        StringArray s;
        s.addArray (screen.ids);
        for (size_t i = 0; i < (size_t) MainScreen::numPops; ++i) s.addArray (pops[i]->ids);
        s.addArray (deck.ids);
        s.add ("master");
        for (const char* id : { "lufs_auto", "lufs_target", "lufs_speed", "lufs_boost", "lufs_trim", "lufs_limit", "lufs_ceiling" }) s.add (id);   // behind the LUFS pill
        return s;
    }
    // every parameter with a control: those, and what is on the MORE sheets
    StringArray allIds() const
    {
        auto s = claimedIds();
        s.addArray (moreIds());
        s.removeDuplicates (false);
        return s;
    }

    void tick()
    {
        const auto name = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (preset.getText() != name) preset.setText (name);
        if (! ModifierKeys::currentModifiers.isAnyMouseButtonDown()) proc.undoManager.beginNewTransaction();   // one drag, one undo
        undoButton.setEnabled (proc.undoManager.canUndo());
        redoButton.setEnabled (proc.undoManager.canRedo());
        screen.tick();
        if (current >= 0) pops[(size_t) current]->tick();
        const auto st = proc.getStatus();
        glow = glow * 0.8f + 0.2f * jlimit (0.0f, 1.0f, st.level * 3.0f);
        voices = st.voices;
        ++frame;
        scope.repaint();
        repaint (Rectangle<int> (0, 0, getWidth(), 116));
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (pal.bgBottom);
        if (stars.isNull() || stars.getWidth() != getWidth()) makeStars();
        g.drawImageAt (stars, 0, 0);
        drawSaucer (g, pal);
    }

    void resized() override
    {
        const int w = getWidth(), cx = w / 2;
        hull = { 16.0f, 46.0f, (float) w - 32.0f, 64.0f };
        scope.setBounds (cx - 100, 8, 200, 36);
        preset.setBounds (70, 52, 316, 26);
        const int bw = 74;
        for (auto [b, i] : { std::pair<TextButton*, int> { &saveButton, 0 }, { &initButton, 1 }, { &undoButton, 2 }, { &redoButton, 3 } })
            b->setBounds (70 + i * (bw + 6), 82, bw, 22);
        placeMoreButton();
        loudness.setBounds (w - 400, 82, 120, 22);
        mapButton.setBounds (loudness.getRight() + 6, 82, 52, 22);              // the MAP pill, right beside the loudness pill
        master.setBounds (w - 140, 42, 76, 70);
        screen.setBounds (16, 120, w - 32, 548);
        deck.setBounds (16, 674, w - 32, 108);
        keyboard.setBounds (16, 788, w - 32, baseHeight - 788 - 10);
        keyboard.setKeyWidth ((float) (w - 32) / 42.0f);
        overlay.setBounds (getLocalBounds());
        if (current >= 0) open (current);
    }

    void presetMenu()
    {
        PopupMenu m, user;
        m.addItem (1, "Init", true, proc.getCurrentPresetName() == "Init");
        const auto& fp = proc.getFactoryPresets();
        StringArray cats;
        for (const auto& f : fp) cats.addIfNotAlreadyThere (f.category);
        for (const auto& cat : cats)
        {
            PopupMenu group;
            for (int i = 0; i < (int) fp.size(); ++i)
                if (String (fp[(size_t) i].category) == cat) group.addItem (100 + i, fp[(size_t) i].name, true, proc.getCurrentPresetName() == String (fp[(size_t) i].name));
            m.addSubMenu (cat, group);
        }
        const auto names = proc.getUserPresetNames();
        for (int i = 0; i < names.size(); ++i) user.addItem (10000 + i, names[i], true, proc.getCurrentPresetName() == names[i]);
        if (names.isEmpty()) user.addItem (-1, "(none saved yet)", false);
        m.addSeparator();
        m.addSubMenu ("Your presets", user);
        m.addItem (2, "Save as...");
        m.addItem (3, "Delete \"" + proc.getCurrentPresetName() + "\"", names.contains (proc.getCurrentPresetName()));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset), [this, names] (int r)
        {
            if (r == 1) proc.initPatch();
            else if (r == 2) askToSave();
            else if (r == 3) proc.deleteUserPreset (proc.getCurrentPresetName());
            else if (r >= 10000) proc.loadUserPreset (names[r - 10000]);
            else if (r >= 100) proc.loadFactoryPreset (r - 100);
        });
    }

    void askToSave()
    {
        auto* w = new AlertWindow ("Save preset", "Name your setting:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Bass") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Magpipes", res.getErrorMessage());
            }
        }), true);
    }

private:
    void placeMoreButton()                                 { if (moreButton != nullptr) moreButton->setBounds (70 + 4 * (74 + 6), 82, 74, 22); }

    void makeStars()
    {
        stars = Image (Image::ARGB, jmax (1, getWidth()), jmax (1, getHeight()), true);
        Graphics g (stars);
        const auto& pal = palOf (*this);
        g.setGradientFill (ColourGradient (pal.bgTop, 0.0f, 0.0f, pal.bgBottom, 0.0f, (float) getHeight(), false));
        g.fillAll();
        Random r (1957);
        for (int i = 0; i < 260; ++i)
        {
            const float x = r.nextFloat() * (float) getWidth(), y = r.nextFloat() * (float) getHeight();
            const float s = r.nextFloat() < 0.94f ? 1.0f : 1.8f;
            const float a = 0.08f + 0.35f * r.nextFloat() * (y < 120.0f ? 1.6f : 0.6f);
            g.setColour ((r.nextFloat() < 0.2f ? Colour (0xffcfe6ff) : Colours::white).withAlpha (jmin (1.0f, a)));
            g.fillEllipse (x, y, s, s);
        }
    }

    // the saucer, seen from the side: a chrome band with running lights along its rim and a glass dome on top
    void drawSaucer (Graphics& g, const Palette& pal)
    {
        const auto h = hull;
        const float cx = h.getCentreX();

        // the dome: dark green glass, lit from inside, sitting on a collar
        const float domeBase = h.getY() + 10.0f, domeRx = 150.0f, domeRy = 52.0f;
        Path dome;
        dome.addCentredArc (cx, domeBase, domeRx, domeRy, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
        dome.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xff0d2a22).interpolatedWith (pal.accent, 0.12f * glow), cx, domeBase - domeRy, Colour (0xff020806), cx, domeBase, false));
        g.fillPath (dome);
        g.setColour (Colour (0xffcfe9e0).withAlpha (0.5f));
        g.strokePath (dome, PathStrokeType (1.6f));
        Path sheen;
        sheen.addCentredArc (cx, domeBase, domeRx - 14.0f, domeRy - 12.0f, 0.0f, -1.25f, -0.6f, true);
        g.setColour (Colours::white.withAlpha (0.16f));
        g.strokePath (sheen, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // the band: chrome, bright along the top, dark beneath
        Path band;
        band.addRoundedRectangle (h, h.getHeight() * 0.5f);
        ColourGradient chrome (Colour (0xff2c333b), cx, h.getY(), Colour (0xff0b0e12), cx, h.getBottom(), false);
        chrome.addColour (0.10, Colour (0xff9aa6b2));
        chrome.addColour (0.24, Colour (0xffdfe6ed));
        chrome.addColour (0.42, Colour (0xff6c7783));
        chrome.addColour (0.70, Colour (0xff2a3139));
        chrome.addColour (0.86, Colour (0xff59636e));
        g.setGradientFill (chrome);
        g.fillPath (band);
        g.setColour (Colours::black.withAlpha (0.85f));
        g.strokePath (band, PathStrokeType (1.4f));
        // the collar under the dome
        g.setGradientFill (ColourGradient (Colour (0xffe6ecf2), cx, domeBase - 4.0f, Colour (0xff59636e), cx, domeBase + 12.0f, false));
        g.fillEllipse (cx - domeRx - 12.0f, domeBase - 6.0f, (domeRx + 12.0f) * 2.0f, 16.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawEllipse (cx - domeRx - 12.0f, domeBase - 6.0f, (domeRx + 12.0f) * 2.0f, 16.0f, 1.0f);

        // the running lights along the rim: they chase while notes play and glow with the level
        const int lights = 44;
        const float lit = (float) (frame % 60) / 60.0f, y = h.getBottom() - 5.0f;
        for (int i = 0; i < lights; ++i)
        {
            const float u = ((float) i + 0.5f) / (float) lights;
            const float x = h.getX() + 30.0f + u * (h.getWidth() - 60.0f);
            float on = 0.25f;
            if (voices > 0)
            {
                const float dist = std::abs (u - lit);
                on = 0.35f + 0.65f * jmax (0.0f, 1.0f - jmin (dist, 1.0f - dist) * 8.0f) * (0.4f + 0.6f * glow);
            }
            const auto col = (i % 5 == 2) ? pal.accent : runningLight();
            g.setColour (col.withAlpha (0.25f * on));
            g.fillEllipse (x - 6.0f, y - 3.5f, 12.0f, 7.0f);
            g.setColour (col.withAlpha (0.35f + 0.65f * on));
            g.fillEllipse (x - 2.6f, y - 1.6f, 5.2f, 3.2f);
        }

        // the name, under the dome
        const auto nameBox = Rectangle<float> (cx - 180.0f, domeBase + 12.0f, 360.0f, 24.0f);
        g.setFont (spaced (21.0f, 0.55f).boldened());
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawText ("MAGPIPES", nameBox.translated (0.0f, 1.5f), Justification::centred);
        g.setColour (Colour (0xfff3f7fb));
        g.drawText ("MAGPIPES", nameBox, Justification::centred);
        g.setFont (spaced (8.5f, 0.3f));
        g.setColour (Colour (0xff0b1014).withAlpha (0.7f));
        g.drawText (String::fromUTF8 ("8 WAVETABLE OSCILLATORS  \xc2\xb7  BASS HOUSE  \xc2\xb7  NURAD READY"), Rectangle<float> (cx - 220.0f, domeBase + 36.0f, 440.0f, 11.0f), Justification::centred);

        // the output lamps and voice count on the right
        for (int i = 0; i < 8; ++i)
        {
            const bool onLamp = glow * 8.0f > (float) i + 0.3f;
            const float x = (float) getWidth() - 270.0f + (float) i * 12.0f, ly = 58.0f;
            g.setColour (Colours::black);
            g.fillEllipse (x - 1.0f, ly - 1.0f, 9.0f, 9.0f);
            g.setColour ((i < 6 ? pal.accent : runningLight()).withAlpha (onLamp ? 1.0f : 0.18f));
            g.fillEllipse (x + 0.5f, ly + 0.5f, 6.0f, 6.0f);
        }
        g.setColour (Colour (0xff0b1014).withAlpha (0.8f));
        g.setFont (spaced (9.5f, 0.2f));
        g.drawText (String (voices) + (voices == 1 ? " VOICE" : " VOICES"), Rectangle<float> ((float) getWidth() - 270.0f, 68.0f, 100.0f, 12.0f), Justification::centredLeft);
    }

    StarEditor& editor;
    StarProcessor& proc;
    DomeScope scope;
    MainScreen screen;
    std::vector<std::unique_ptr<Sheet>> pops;             // the eleven panels, then the MORE sheets (none today)
    Overlay overlay;
    Deck deck;
    Knob master;
    Stepper preset;
    TextButton saveButton, initButton, undoButton, redoButton;
    std::unique_ptr<TextButton> moreButton;                // only there when a MORE sheet is
    sleek::Keyboard keyboard;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
    Image stars;
    Rectangle<float> hull;
    float glow = 0.0f;
    int voices = 0, current = -1;
    int64 frame = 0;
};

// =====================================================================================================================================

const StringArray& StarEditor::pageNames()
{
    static const StringArray n = []
    {
        StringArray s;
        for (int i = 0; i < 11; ++i) s.add (Content::popInfo (i).name);
        return s;
    }();
    return n;
}

StarEditor::StarEditor (StarProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    proc.getPresetBroadcaster().addChangeListener (this);
    proc.getWavetableBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

StarEditor::~StarEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    proc.getWavetableBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void StarEditor::paint (Graphics& g)                  { g.fillAll (look.pal.bgBottom); }

void StarEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void StarEditor::timerCallback()                      { content->tick(); }
void StarEditor::changeListenerCallback (ChangeBroadcaster*)   { content->tick();  content->repaint(); }

void StarEditor::showPage (int page)                  { content->open (page); }
int StarEditor::currentPage() const                   { return content->page(); }
int StarEditor::pageCount() const                     { return content->pageCount(); }
StringArray StarEditor::pageParameters() const        { auto s = content->claimedIds();  s.removeDuplicates (false);  return s; }
StringArray StarEditor::moreParameters() const        { return content->moreIds(); }
void StarEditor::pretendUnclaimedForTests (const StringArray& ids)   { content->buildMore (ids); }
String StarEditor::shownPresetName() const            { return content->presetText(); }
StringArray StarEditor::controlledParameters() const  { return content->allIds(); }
int StarEditor::countControls() const                 { return content->allIds().size(); }
void StarEditor::selectModulator (int slot)           { content->open (MainScreen::popMods, slot); }
void StarEditor::selectPerformer (int perf)           { content->open (MainScreen::popPerform, perf); }
void StarEditor::selectOscillator (int osc)           { content->open (MainScreen::popOsc, osc); }
Rectangle<int> StarEditor::patchCell (int dst, int src) const   { return content->patchCell (dst, src); }
void StarEditor::drawStep (int step, float value)
{
    auto& pp = content->perform();
    if (auto* se = pp.panel (pp.selectedPerformer()).steps) se->setStep (step, value);
}
void StarEditor::refreshForTests()                    { content->tick(); }

} // namespace skweepy::star
