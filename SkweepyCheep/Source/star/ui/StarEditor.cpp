// Magpipes: the editor itself. The frame (the chrome band, the top row, the strip, the lower editor, the macros, the pattern keys
// and the keyboard), the card that holds one panel at a time over the dimmed screen, and what the check tool asks of it. The
// parts are in headers beside this file: StarUiBase.h (the page, the helpers, the pictures), StarPanels.h (the eleven panels),
// StarTopRow.h (the seven sections), StarNav.h (the strip), StarEditorHost.h (the lower editor), StarModCard.h (the modulator
// and tracker cards in it), StarMacroStrip.h (the macros and the pattern keys), StarMore.h (the MORE panel), StarKnob.h (the knobs
// with their modulation arcs: the frame keeps the routes they draw, the source that is armed, and is where a tab is dragged from),
// StarBrowser.h (the browse view: categories, the list of presets, stars, and your own presets).
#include "StarEditor.h"

#include "../StarProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

#include "StarUiBase.h"
#include "StarPanels.h"
#include "StarTopRow.h"
#include "StarNav.h"
#include "StarEditorHost.h"
#include "StarModCard.h"
#include "StarMacroStrip.h"
#include "StarMore.h"
#include "StarBrowser.h"

using namespace juce;

namespace skweepy::star
{
using namespace skweepy::bass::ui;
using namespace skweepy::star::gui;

namespace
{

// ---- the card: the window dims, and a card in the middle holds one part's controls; a click outside it or Esc closes it ---------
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
// the frame: the chrome band, the top row, the strip, the lower editor, the macros, the pattern keys and the keyboard
// =====================================================================================================================================

class StarEditor::Content final : public Component, public ArcHost, public DragAndDropContainer
{
public:
    // the pages, in the order the check tool and showPage() number them, with the size of the card each opens on
    enum { popOsc = 0, popPmNoise, popInserts, popFilter, popAmp, popRouting, popMods, popPerform, popMatrix, popFx, popVoice, numPops };
    struct PopInfo { const char* name;  int w, h; };
    static const PopInfo& popInfo (int i)
    {
        static const PopInfo info[] = { { "OSCILLATORS", 1080, 350 }, { "PHASE MODULATORS AND NOISE", 1000, 320 }, { "INSERTS", 1000, 320 }, { "FILTER", 1000, 270 },
                                        { "AMP ENVELOPE", 900, 340 }, { "ROUTING", 1120, 580 }, { "MODULATORS", 1240, 420 }, { "PERFORMERS AND TRACKERS", 1240, 460 },
                                        { "MODULATION MATRIX", 1240, 580 }, { "EFFECTS", 1100, 340 }, { "VOICES, UNISON AND NURAD", 1240, 320 } };
        return info[jlimit (0, numPops - 1, i)];
    }
    // the five pages that are tabs of the lower editor
    static bool inLowerEditor (int pop)                    { return pop == popRouting || pop == popMods || pop == popPerform || pop == popMatrix || pop == popVoice; }
    // the page a tab stands for
    static int pageOfTab (int tab)
    {
        if (tab == NavStrip::tabVoice) return popVoice;
        if (tab == NavStrip::tabRouting) return popRouting;
        if (tab == NavStrip::tabAmpEnv) return popAmp;
        if (tab < NavStrip::tabPerf1) return popMods;
        if (tab < NavStrip::tabRandom) return popPerform;
        if (tab == NavStrip::tabRandom) return popMods;                    // the random values are modulation sources too
        return popMatrix;
    }
    static constexpr int startTab = NavStrip::tabAmpEnv;  // the tab the lower editor shows as it opens

    // where each part of the frame lies (at 1280 x 900)
    static Rectangle<int> area (const String& name)
    {
        if (name == "header")       return { 0, 0, baseWidth, 44 };
        if (name == "top row")      return { 8, 48, 1264, 300 };
        if (name == "strip")        return { 8, 352, 1264, 68 };
        if (name == "lower editor") return { 8, 424, 1264, 300 };
        if (name == "macros")       return { 8, 728, 1264, 60 };
        if (name == "pattern keys") return { 8, 790, 1264, 24 };
        if (name == "keyboard")     return { 8, 818, 1264, 78 };
        if (name == "browse")       return { 8, 48, 1264, 676 };   // the browse view, over the top row, the strip and the lower editor
        return {};
    }

    Content (StarEditor& ed, StarProcessor& p)
        : ArcHost (p), editor (ed), proc (p), scope (p), top (p), nav (p), macros (p), patterns (p), master (p.apvts, "master", ""),
          keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), loudness (*this, p.loudness, ufoPalette().accent),
          mapButton (*this, p.modMap, ufoPalette().accent)
    {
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
        host = std::make_unique<EditorHost> (p, *pops[popVoice], *pops[popRouting], perform(), *pops[popMatrix]);
        for (int i = 0; i < numPops; ++i)
            if (! inLowerEditor (i) || i == popMods) overlay.addChildComponent (*pops[(size_t) i]);   // the modulators' full panel opens from a card's "..."
        overlay.onClose = [this] { closeCard(); };

        // the frame
        for (Component* c : { (Component*) &top, (Component*) &nav, (Component*) host.get(), (Component*) &macros, (Component*) &patterns, (Component*) &keyboard })
            addAndMakeVisible (c);
        top.osc.onOpenOsc = [this] (int osc) { open (popOsc, osc); };
        top.pitch.onMore   = [this] { selectTab (NavStrip::tabVoice); };
        top.noise.onMore   = [this] { open (popPmNoise); };
        top.filter.onMore  = [this] { open (popFilter); };
        top.inserts.onMore = [this] { open (popInserts); };
        top.amp.onMore     = [this] { open (popAmp); };
        top.fx.onMore      = [this] { open (popFx); };
        nav.onPick = [this] (int tab) { selectTab (tab); };
        nav.onArm = [this] (int source) { arm (source);  nav.tick(); };
        motion().onPick  = [this] (int k) { nav.select (NavStrip::tabMod1 + k);  host->show (NavStrip::tabMod1 + k);  tabTouched = true; };   // the card stays open
        host->modCards().onMore = [this] (int slot) { if (slot == 0) open (popAmp); else openModulators (slot - 1); };
        perform().onPick = [this] (int k) { selectTab (NavStrip::tabPerf1 + k); };

        // the chrome band
        preset.arrowWidth = 26;
        preset.setTooltip ("Browse the presets: 300 for bass house, in twenty families, and yours");
        preset.prev.setTooltip ("Previous preset");
        preset.next.setTooltip ("Next preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { setView (view == viewBrowse ? viewEdit : viewBrowse); };
        const auto setup = [this] (TextButton& b, const char* text, const char* tip, std::function<void()> f)
        {
            b.setButtonText (text);  b.setTooltip (tip);  b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setup (browseButton, "BROWSE", "Find, star and load presets; save, rename and delete yours (click again to go back)",
               [this] { setView (view == viewBrowse ? viewEdit : viewBrowse); });
        setup (saveButton, "SAVE", "Save the setting as one of your presets", [this] { askToSave(); });
        setup (initButton, "INIT", "Start from a plain saw", [this] { proc.initPatch(); });
        setup (undoButton, "UNDO", "Take back the last change", [this] { proc.undoManager.undo(); });
        setup (redoButton, "REDO", "Put back what UNDO took back", [this] { proc.undoManager.redo(); });
        master.setTooltip ("Output level");
        keyboard.accent = palOf (ed).accent;
        keyboard.setAvailableRange (24, 96);
        keyboard.setScrollButtonsVisible (false);
        for (Component* c : { (Component*) &scope, (Component*) &preset, (Component*) &master })
            addAndMakeVisible (c);
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        assignBar.onStop = [this] { arm (0);  nav.tick(); };
        addChildComponent (assignBar);
        browser = std::make_unique<PresetBrowser> (p);
        addChildComponent (*browser);
        addChildComponent (overlay);
        buildMore();
        overlay.toFront (false);
        showStart();
        tick();
    }

    // ---- what is shown -------------------------------------------------------------------------------------------------------------
    // a page: on the card over the screen, or as a tab of the lower editor
    void open (int pop, int item = 0)
    {
        if (pop < 0 || pop >= (int) pops.size()) { overlay.hide();  showStart();  return; }
        if (inLowerEditor (pop))
        {
            int tab = NavStrip::tabVoice;
            if (pop == popRouting) tab = NavStrip::tabRouting;
            if (pop == popMatrix)  tab = NavStrip::tabMatrix;
            if (pop == popMods)    tab = NavStrip::tabMod1 + motion().selectedModulator();
            if (pop == popPerform) tab = perform().shownTracker() >= 0 ? NavStrip::tabTrack1 + perform().shownTracker() : NavStrip::tabPerf1 + perform().selectedPerformer();
            showTab (tab);
            current = pop;
            return;
        }
        if (pop == popOsc) { dynamic_cast<OscPopup&> (*pops[(size_t) pop]).select (item);  top.osc.put (item); }
        showOnCard (pop);
    }
    // every control of the eight modulators, on the card over the screen, with this one chosen
    void openModulators (int k)
    {
        motion().select (k);
        showOnCard (popMods);
    }
    // a page on the card over the screen
    void showOnCard (int pop)
    {
        if (view != viewEdit) setView (viewEdit);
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
        if (assignBar.isVisible()) assignBar.toFront (false);
        raiseMap();
        pops[(size_t) pop]->tick();
    }
    // a tab of the strip, as if it were clicked: the card closes and the lower editor shows that part
    void selectTab (int tab)
    {
        tab = jlimit (0, NavStrip::numTabs - 1, tab);
        showTab (tab);
        current = pageOfTab (tab);
    }
    // the views: EDIT (the top row, the strip and the lower editor) or BROWSE (the browse view in their place). The macros,
    // the pattern keys and the keyboard stay under both. There is no play view yet: asking for it gives EDIT.
    enum { viewPlay = StarEditor::viewPlay, viewEdit = StarEditor::viewEdit, viewBrowse = StarEditor::viewBrowse };
    void setView (int v)
    {
        v = v == viewBrowse ? viewBrowse : viewEdit;
        if (v == viewBrowse) overlay.hide();
        view = v;
        for (Component* c : { (Component*) &top, (Component*) &nav, (Component*) host.get() }) c->setVisible (v == viewEdit);
        browser->setVisible (v == viewBrowse);
        browseButton.setToggleState (v == viewBrowse, dontSendNotification);
        if (v == viewBrowse) browser->refreshAll();
    }
    int currentView() const                                { return view; }
    void selectModulator (int k)                           { motion().select (k);  selectTab (NavStrip::tabMod1 + jlimit (0, numMod - 1, k)); }
    void selectPerformer (int k)                           { perform().select (k);  selectTab (NavStrip::tabPerf1 + jlimit (0, numPerf - 1, k)); }
    // the card is closed (its close button, Esc, a click beside it): what the lower editor shows is the page now
    void closeCard()                                       { overlay.hide();  current = tabTouched ? pageOfTab (host->shownTab()) : -1; }
    // MAP works with a card open: the pill stays in reach above the dimmed screen, and the open MAP panel lies over the card, so a
    // modulator can be dragged onto a control on it.
    void raiseMap()
    {
        mapButton.toFront (false);
        if (auto* panel = mapButton.getPanel()) panel->toFront (false);
    }
    // a cell of the patch grid, in the editor's coordinates (for the check tool)
    Rectangle<int> patchCell (int dst, int src)
    {
        auto& grid = dynamic_cast<RoutingPanel&> (*pops[popRouting]).patch();
        return editor.getLocalArea (&grid, grid.cellBounds (dst, src));
    }
    int page() const                                       { return current; }
    int pageCount() const                                  { return (int) pops.size(); }
    StringArray sectionNames()                             { return top.names(); }
    int tabCount() const                                   { return nav.count(); }
    String tabName (int tab) const                         { return nav.tabName (tab); }
    int shownTab() const                                   { return host->shownTab(); }
    Component* shownTabPanel() const                       { return host->shownPanel(); }
    String tabCaption (int tab) const                      { return nav.tabCaption (tab); }
    Colour tabColour (int tab) const                       { return nav.tabColour (tab); }
    int shownModGroup() const                              { return NavStrip::isModTab (host->shownTab()) ? host->modCards().shownGroup() : -1; }
    ModCard& modCard (int slot)                            { return host->modCards().card (slot); }
    TrackCard& trackCard (int k)                           { return host->trackCards().card (k); }

    // MORE: a control for every parameter that the frame, the eleven pages and the two pills do not claim. Each fifty make a
    // sheet, shown as one more page on the card after the eleven, and a MORE button on the chrome band opens the first.
    // Today every parameter has its place: no sheet is made, and there is no button.
    // `disowned` is for the check tool: parameters to treat as if no page claimed them.
    void buildMore (const StringArray& disowned = {})
    {
        if (current >= numPops) { overlay.hide();  current = -1; }
        while ((int) pops.size() > numPops)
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
            sheet->onTurn = [this] (int to) { open (numPops + to); };
            overlay.addChildComponent (*sheet);
            pops.push_back (std::move (sheet));
        }
        if (sheets > 0)
        {
            moreButton = std::make_unique<TextButton> ("MORE");
            moreButton->setTooltip ("Controls that have no place of their own on the screen yet");
            moreButton->onClick = [this] { open (numPops); };
            addAndMakeVisible (*moreButton, getIndexOfChildComponent (&redoButton) + 1);   // beside REDO, and under the card
            placeMoreButton();
        }
    }
    StringArray moreIds() const
    {
        StringArray s;
        for (size_t i = (size_t) numPops; i < pops.size(); ++i) s.addArray (pops[i]->ids);
        return s;
    }
    MotionPage& motion()                                   { return dynamic_cast<MotionPage&> (*pops[popMods]); }
    PerformPage& perform()                                 { return dynamic_cast<PerformPage&> (*pops[popPerform]); }
    String presetText() const                              { return preset.getText(); }
    // what the frame, the eleven pages and the pills hold
    StringArray claimedIds()
    {
        StringArray s;
        s.addArray (top.ids());
        s.addArray (host->ids());
        s.addArray (macros.ids);
        s.addArray (patterns.ids);
        for (size_t i = 0; i < (size_t) numPops; ++i) s.addArray (pops[i]->ids);
        s.add ("master");
        for (const char* id : { "lufs_auto", "lufs_target", "lufs_speed", "lufs_boost", "lufs_trim", "lufs_limit", "lufs_ceiling" }) s.add (id);   // behind the LUFS pill
        return s;
    }
    // every parameter with a control: those, and what is on the MORE sheets
    StringArray allIds()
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
        top.tick();
        nav.tick();
        host->tick();
        macros.tick();
        patterns.tick();
        book.refresh();                                    // the routes the knobs draw, once a frame
        if (assignBar.isVisible() && armed <= 0 && Time::getMillisecondCounter() - saidAt > 5000) assignBar.show ({}, hue::plain(), false);
        if (current >= 0 && overlay.isVisible()) pops[(size_t) current]->tick();
        if (view == viewBrowse) browser->tick();
        const auto st = proc.getStatus();
        glow = glow * 0.8f + 0.2f * jlimit (0.0f, 1.0f, st.level * 3.0f);
        voices = st.voices;
        ++frame;
        scope.repaint();
        repaint (area ("header"));
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (pal.bgBottom);
        if (stars.isNull() || stars.getWidth() != getWidth()) makeStars();
        g.drawImageAt (stars, 0, 0);
        drawBand (g, pal);
    }

    void resized() override
    {
        // the chrome band
        scope.setBounds (166, 8, 88, 26);
        browseButton.setBounds (262, 10, 72, 22);
        preset.setBounds (340, 9, 244, 24);
        int x = 594;
        for (auto [b, w] : { std::pair<TextButton*, int> { &saveButton, 58 }, { &initButton, 52 }, { &undoButton, 60 }, { &redoButton, 60 } })
        {
            b->setBounds (x, 10, w, 22);
            x += w + 5;
        }
        placeMoreButton();
        loudness.setBounds (1066, 10, 98, 22);
        mapButton.setBounds (1170, 10, 54, 22);                                   // the MAP pill, right beside the loudness pill
        master.setBounds (1228, 0, 46, 48);                                      // its name is left off: it would hang below the band
        // the frame
        top.setBounds (area ("top row"));
        nav.setBounds (area ("strip"));
        host->setBounds (area ("lower editor"));
        macros.setBounds (area ("macros"));
        patterns.setBounds (area ("pattern keys"));
        keyboard.setBounds (area ("keyboard"));
        browser->setBounds (area ("browse"));
        keyboard.setKeyWidth ((float) area ("keyboard").getWidth() / 43.0f);       // notes 24 to 96: 43 white keys
        assignBar.setBounds (area ("pattern keys").reduced (2, 0));
        overlay.setBounds (getLocalBounds());
        if (current >= 0 && overlay.isVisible()) { if (current == popMods) showOnCard (popMods); else open (current); }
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

    // ---- modulation on the knobs ----------------------------------------------------------------------------------------------------
    // the control on the screen as it is now that a source dropped on this parameter would land on (a knob or a fader), or null
    ArcControl* controlFor (const String& id)
    {
        std::vector<ArcControl*> all;
        collectArcs (*this, all);
        for (auto* c : all)
        {
            bool seen = c->paramId() == id;
            for (Component* q = c; seen && q != nullptr && q != this; q = q->getParentComponent()) seen = q->isVisible();
            if (seen) return c;
        }
        return nullptr;
    }
    // a source dropped on a parameter: on its control when one is on the screen (as the player would), else straight to the routes
    Outcome dropOn (int source, const String& id, float amount)
    {
        if (auto* c = controlFor (id)) return c->takeDrop (source, amount);
        return connect (source, id, amount);
    }
    void showMatrix() override                             { selectTab (NavStrip::tabMatrix); }

private:
    static void collectArcs (Component& in, std::vector<ArcControl*>& out)
    {
        for (auto* c : in.getChildren())
        {
            if (auto* a = dynamic_cast<ArcControl*> (c)) out.push_back (a);
            collectArcs (*c, out);
        }
    }
    // the words the frame shows over the pattern keys: while a source is armed, and for a few seconds after a drop
    void say (const String& text, bool lasting) override
    {
        ArcHost::say (text, lasting);
        saidAt = Time::getMillisecondCounter();
        assignBar.show (text, armed > 0 ? sourceColour (proc, armed) : hue::plain(), armed > 0);
        assignBar.toFront (false);                         // over the card too: a knob on a card can be connected while it is open
        raiseMap();
    }

    void showTab (int tab)
    {
        if (view != viewEdit) setView (viewEdit);
        overlay.hide();
        if (tab >= NavStrip::tabMod1 && tab < NavStrip::tabPerf1) motion().select (tab - NavStrip::tabMod1);
        nav.select (tab);
        host->show (tab);
        tabTouched = true;
    }
    // the lower editor as it opens
    void showStart()
    {
        nav.select (startTab);
        host->show (startTab);
        tabTouched = false;
        current = -1;
    }
    void placeMoreButton()                                 { if (moreButton != nullptr) moreButton->setBounds (redoButton.getRight() + 5, 10, 60, 22); }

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

    // the chrome band across the top: bright along its upper edge, dark beneath, running lights along its rim
    void drawBand (Graphics& g, const Palette& pal)
    {
        const auto h = Rectangle<float> (4.0f, 2.0f, (float) getWidth() - 8.0f, 40.0f);
        const float cx = h.getCentreX();
        Path band;
        band.addRoundedRectangle (h, h.getHeight() * 0.5f);
        ColourGradient chrome (Colour (0xff2c333b), cx, h.getY(), Colour (0xff0b0e12), cx, h.getBottom(), false);
        chrome.addColour (0.10, Colour (0xff9aa6b2));
        chrome.addColour (0.26, Colour (0xffdfe6ed));
        chrome.addColour (0.46, Colour (0xff6c7783));
        chrome.addColour (0.72, Colour (0xff2a3139));
        chrome.addColour (0.88, Colour (0xff59636e));
        g.setGradientFill (chrome);
        g.fillPath (band);
        g.setColour (Colours::black.withAlpha (0.85f));
        g.strokePath (band, PathStrokeType (1.4f));

        // the running lights along the rim: they chase while notes play and glow with the level
        const int lights = 64;
        const float lit = (float) (frame % 60) / 60.0f, y = h.getBottom() - 4.0f;
        for (int i = 0; i < lights; ++i)
        {
            const float u = ((float) i + 0.5f) / (float) lights;
            const float x = h.getX() + 26.0f + u * (h.getWidth() - 52.0f);
            float on = 0.25f;
            if (voices > 0)
            {
                const float dist = std::abs (u - lit);
                on = 0.35f + 0.65f * jmax (0.0f, 1.0f - jmin (dist, 1.0f - dist) * 8.0f) * (0.4f + 0.6f * glow);
            }
            const auto col = (i % 5 == 2) ? pal.accent : runningLight();
            g.setColour (col.withAlpha (0.25f * on));
            g.fillEllipse (x - 5.0f, y - 2.5f, 10.0f, 5.0f);
            g.setColour (col.withAlpha (0.35f + 0.65f * on));
            g.fillEllipse (x - 2.0f, y - 1.2f, 4.0f, 2.4f);
        }

        // the name, stamped into the chrome
        const auto nameBox = Rectangle<float> (22.0f, 8.0f, 136.0f, 24.0f);
        g.setFont (spaced (17.0f, 0.26f).boldened());
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawText ("MAGPIPES", nameBox.translated (0.0f, 1.5f), Justification::centredLeft);
        g.setColour (Colour (0xfff3f7fb));
        g.drawText ("MAGPIPES", nameBox, Justification::centredLeft);

        // the output lamps and the voice count, left of the pills
        for (int i = 0; i < 8; ++i)
        {
            const bool onLamp = glow * 8.0f > (float) i + 0.3f;
            const float x = 960.0f + (float) i * 11.0f, ly = 11.0f;
            g.setColour (Colours::black);
            g.fillEllipse (x - 1.0f, ly - 1.0f, 9.0f, 9.0f);
            g.setColour ((i < 6 ? pal.accent : runningLight()).withAlpha (onLamp ? 1.0f : 0.18f));
            g.fillEllipse (x + 0.5f, ly + 0.5f, 6.0f, 6.0f);
        }
        g.setColour (Colour (0xff0b1014).withAlpha (0.8f));
        g.setFont (spaced (9.5f, 0.2f));
        g.drawText (String (voices) + (voices == 1 ? " VOICE" : " VOICES"), Rectangle<float> (960.0f, 21.0f, 90.0f, 12.0f), Justification::centredLeft);
    }

    StarEditor& editor;
    StarProcessor& proc;
    DomeScope scope;
    TopRow top;
    NavStrip nav;
    std::vector<std::unique_ptr<Sheet>> pops;             // the eleven pages, then the MORE sheets (none today)
    std::unique_ptr<EditorHost> host;                      // holds five of the pages (it is made after them, and goes first)
    MacroStrip macros;
    PatternRow patterns;
    Overlay overlay;
    AssignBar assignBar;                                   // the words about modulation, over the pattern keys
    uint32 saidAt = 0;
    Knob master;
    Stepper preset;
    TextButton browseButton, saveButton, initButton, undoButton, redoButton;
    std::unique_ptr<PresetBrowser> browser;                // the browse view: hidden until BROWSE or the preset's name is clicked
    int view = viewEdit;
    std::unique_ptr<TextButton> moreButton;                // only there when a MORE sheet is
    sleek::Keyboard keyboard;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
    Image stars;
    float glow = 0.0f;
    int voices = 0, current = -1;
    bool tabTouched = false;                               // a tab has been chosen since the lower editor was last put back as it opens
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

// the frame is drawn at 1280 x 900 and scaled to the window by its height
void StarEditor::resized()
{
    const float s = (float) getHeight() / (float) baseHeight;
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
void StarEditor::selectModulator (int slot)           { content->selectModulator (slot); }
void StarEditor::selectPerformer (int perf)           { content->selectPerformer (perf); }
void StarEditor::selectOscillator (int osc)           { content->open (Content::popOsc, osc); }
Rectangle<int> StarEditor::patchCell (int dst, int src) const   { return content->patchCell (dst, src); }
void StarEditor::drawStep (int step, float value)
{
    auto& pp = content->perform();
    if (auto* se = pp.panel (pp.selectedPerformer()).steps) se->setStep (step, value);
}
void StarEditor::refreshForTests()                    { content->tick(); }

StringArray StarEditor::sectionNames() const          { return content->sectionNames(); }
int StarEditor::tabCount() const                      { return content->tabCount(); }
String StarEditor::tabName (int tab) const            { return content->tabName (tab); }
void StarEditor::selectTab (int tab)                  { content->selectTab (tab); }
int StarEditor::shownTab() const                      { return content->shownTab(); }
Component* StarEditor::shownTabPanel() const          { return content->shownTabPanel(); }
Rectangle<int> StarEditor::frameArea (const String& name) const   { return Content::area (name); }

String StarEditor::tabCaption (int tab) const          { return content->tabCaption (tab); }
Colour StarEditor::tabColour (int tab) const           { return content->tabColour (tab); }
int StarEditor::shownModGroup() const                 { return content->shownModGroup(); }
Component* StarEditor::modCard (int slot) const        { return isPositiveAndBelow (slot, 1 + numMod) ? &content->modCard (slot) : nullptr; }
int StarEditor::modCardFace (int slot) const          { return isPositiveAndBelow (slot, 1 + numMod) ? content->modCard (slot).face() : -1; }
Component* StarEditor::trackCard (int tracker) const   { return isPositiveAndBelow (tracker, (int) numTrack) ? &content->trackCard (tracker) : nullptr; }
bool StarEditor::dragCurvePoint (int slot, int point, float x, float y)
{
    if (! isPositiveAndBelow (slot, 1 + numMod)) return false;
    auto& curve = content->modCard (slot).envelope();
    for (auto* q = (Component*) &curve; q != nullptr && q != this; q = q->getParentComponent()) if (! q->isVisible()) return false;
    if (! curve.grab (point)) return false;
    const auto a = curve.plot();
    curve.dragTo ({ a.getX() + jlimit (0.0f, 1.0f, x) * a.getWidth(), a.getBottom() - jlimit (0.0f, 1.0f, y) * a.getHeight() });
    curve.letGo();
    return true;
}
bool StarEditor::dragTrackPoint (int tracker, int point, float y)
{
    if (! isPositiveAndBelow (tracker, (int) numTrack)) return false;
    auto& curve = content->trackCard (tracker).shape();
    for (auto* q = (Component*) &curve; q != nullptr && q != this; q = q->getParentComponent()) if (! q->isVisible()) return false;
    if (! curve.grab (point)) return false;
    const auto a = curve.plot();
    curve.dragTo (a.getBottom() - jlimit (0.0f, 1.0f, y) * a.getHeight());
    curve.letGo();
    return true;
}
int StarEditor::assign (int source, const String& paramId, float amount)   { return content->dropOn (source, paramId, amount).result; }
int StarEditor::assignmentsOn (const String& paramId) const   { return (int) gui::arcsOn (proc, paramId).size(); }
void StarEditor::armSource (int source)               { content->arm (jmax (0, source));  content->tick(); }
int StarEditor::armedSource() const                   { return content->armedSource(); }
bool StarEditor::clickControl (const String& paramId)
{
    auto* c = content->controlFor (paramId);
    if (c == nullptr) return false;
    c->mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, ModifierKeys(), MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
                            MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY, c, c, Time::getCurrentTime(), {},
                            Time::getCurrentTime(), 1, false));
    return true;
}
String StarEditor::assignMessage() const              { return content->message(); }
Component* StarEditor::controlFor (const String& paramId) const   { return content->controlFor (paramId); }
void StarEditor::setView (int view)                   { content->setView (view); }
int StarEditor::currentView() const                   { return content->currentView(); }

std::vector<float> StarEditor::modTrace (int slot) const
{
    if (! isPositiveAndBelow (slot - 1, (int) numMod)) return {};
    if (auto* t = content->modCard (slot).liveTrace()) return t->played();
    return {};
}

} // namespace skweepy::star
