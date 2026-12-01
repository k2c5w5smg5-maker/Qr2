#include "CelestialTopBar.h"
#include "CelestialLookAndFeel.h"

using namespace juce;

#include <map>
namespace dbgprof { inline std::map<std::string, double>& table() { static std::map<std::string, double> t; return t; }
struct Scope { const char* n; double s; Scope (const char* name) : n (name), s (juce::Time::getMillisecondCounterHiRes()) {} ~Scope() { table()[n] += juce::Time::getMillisecondCounterHiRes() - s; } };
struct Dump { ~Dump() { for (auto& kv : table()) std::cerr << kv.first << " " << kv.second << " ms\n"; } }; inline Dump dumper; }


namespace skweepy::ui::celestial
{

// The preset name. Click for the preset menu.
class CelestialTopBar::NameDisplay : public Button
{
public:
    NameDisplay() : Button ("Preset")
    {
        setTooltip ("The current preset. Click to choose another, save, or delete.");
        makeUnfocusable (*this);
    }

    void setContent (const String& newName, bool nowModified)
    {
        if (newName != presetName || nowModified != modified)
        {
            presetName = newName;
            modified = nowModified;
            repaint();
        }
    }

    void paintButton (Graphics& g, bool highlighted, bool down) override
    {
        dbgprof::Scope sc ("topbar name");
        auto r = getLocalBounds().toFloat().reduced (1.0f, 4.0f);

        g.setColour (Colours::black.withAlpha (down ? 0.5f : 0.32f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (colour::gold.withAlpha (highlighted ? 0.8f : 0.38f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

        auto area = r.reduced (10.0f, 0.0f).translated (0.0f, down ? 0.6f : 0.0f);
        const auto arrowArea = area.removeFromRight (12.0f);

        Path arrow;
        arrow.startNewSubPath (arrowArea.getCentreX() - 4.0f, arrowArea.getCentreY() - 1.8f);
        arrow.lineTo (arrowArea.getCentreX(), arrowArea.getCentreY() + 2.4f);
        arrow.lineTo (arrowArea.getCentreX() + 4.0f, arrowArea.getCentreY() - 1.8f);
        g.setColour (colour::gold);
        g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));

        if (modified)
        {
            const auto tag = area.removeFromRight (48.0f);
            drawSparkle (g, { tag.getX() + 5.0f, tag.getCentreY() }, 4.0f, colour::goldLight);
            g.setColour (colour::gold);
            g.setFont (serif (12.0f).italicised());
            g.drawText ("edited", tag.withTrimmedLeft (11.0f), Justification::centredLeft, false);
        }

        g.setColour (colour::ivory);
        g.setFont (serif (16.0f, true));
        g.drawFittedText (presetName, area.toNearestInt(), Justification::centredLeft, 1, 0.75f);
    }

private:
    String presetName;
    bool modified = false;
};

//==============================================================================
// MIDI lamp, what drives the dynamics, and the breath / level meter.
class CelestialTopBar::StatusDisplay : public Component,
                                       public SettableTooltipClient
{
public:
    StatusDisplay()
    {
        setTooltip ("Live status. MIDI glows when notes or controllers arrive; MPE when an MPE controller is detected. "
                    "The gold bar follows your breath (or the loudness of the keys).");
    }

    void setStatus (const EditorHost::Status& s)
    {
        const int levelSteps = roundToInt (jlimit (0.0f, 1.0f, s.level) * 120.0f);

        if (levelSteps != shownLevelSteps || s.breathDriven != shown.breathDriven || s.breathSource != shown.breathSource
             || s.mpeActive != shown.mpeActive || s.midiActive != shown.midiActive)
        {
            shown = s;
            shownLevelSteps = levelSteps;
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float cy = r.getCentreY();

        auto lamp = [&g] (Point<float> c, bool on)
        {
            const auto dot = Rectangle<float> (8.0f, 8.0f).withCentre (c);

            if (on)
            {
                g.setGradientFill (ColourGradient (colour::goldLight.withAlpha (0.7f), c.x, c.y, colour::goldLight.withAlpha (0.0f), c.x + 9.0f, c.y, true));
                g.fillEllipse (dot.expanded (5.0f));
            }

            g.setColour (on ? colour::goldLight : colour::goldDark.brighter (0.2f));
            g.fillEllipse (dot);
            g.setColour (colour::gold.withAlpha (on ? 1.0f : 0.6f));
            g.drawEllipse (dot, 0.8f);
        };

        // MIDI and MPE lamps, stacked
        lamp ({ r.getX() + 6.0f, cy - 7.0f }, shown.midiActive);
        lamp ({ r.getX() + 6.0f, cy + 7.0f }, shown.mpeActive);
        g.setFont (caps (9.5f, 0.1f));
        g.setColour (shown.midiActive ? colour::goldLight : colour::gold.withAlpha (0.6f));
        g.drawText ("MIDI", Rectangle<float> (r.getX() + 14.0f, cy - 13.0f, 40.0f, 12.0f), Justification::centredLeft, false);
        g.setColour (shown.mpeActive ? colour::goldLight : colour::gold.withAlpha (0.6f));
        g.drawText ("MPE", Rectangle<float> (r.getX() + 14.0f, cy + 1.0f, 40.0f, 12.0f), Justification::centredLeft, false);

        // the meter: what drives the dynamics above, a gold bar below
        const float x = r.getX() + 54.0f;
        const auto meter = Rectangle<float>::leftTopRightBottom (x, cy + 3.0f, r.getRight() - 4.0f, cy + 9.0f);
        const String kind = shown.breathDriven ? "BREATH" : "KEYS";
        const String detail = shown.breathDriven ? (shown.breathSource.isNotEmpty() ? shown.breathSource : String ("controller")) : String ("velocity");

        g.setFont (caps (9.5f, 0.1f));
        g.setColour (shown.breathDriven ? colour::goldLight : colour::gold);
        const float kindWidth = GlyphArrangement::getStringWidth (g.getCurrentFont(), kind) + 2.0f;
        g.drawText (kind, Rectangle<float> (x, cy - 13.0f, kindWidth, 12.0f), Justification::centredLeft, false);
        g.setFont (serif (11.5f).italicised());
        g.setColour (colour::ivory.withAlpha (0.85f));
        g.drawText (detail, Rectangle<float> (x + kindWidth + 5.0f, cy - 13.5f, meter.getRight() - x - kindWidth - 5.0f, 13.0f),
                    Justification::centredLeft, false);

        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (meter, 3.0f);
        g.setColour (colour::goldDeep.withAlpha (0.7f));
        g.drawRoundedRectangle (meter, 3.0f, 0.8f);

        const float level = (float) shownLevelSteps / 120.0f;

        if (level > 0.0f)
        {
            const auto fill = meter.reduced (1.2f).withWidth ((meter.getWidth() - 2.4f) * level);
            g.setGradientFill (ColourGradient (colour::goldDeep, meter.getX(), 0.0f, colour::goldLight, meter.getRight(), 0.0f, false));
            g.fillRoundedRectangle (fill, 2.0f);
            g.setColour (Colours::white.withAlpha (0.9f));
            g.fillRect (fill.withLeft (jmax (fill.getX(), fill.getRight() - 1.5f)));
        }
    }

private:
    EditorHost::Status shown;
    int shownLevelSteps = -1;
};

//==============================================================================
CelestialTopBar::CelestialTopBar (UiContext& c)
    : presets (c.host.getPresets())
{
    setInterceptsMouseClicks (false, true);

    auto setUp = [this] (TextButton& b, const String& text, const String& tip)
    {
        b.setButtonText (text);
        b.setTooltip (tip);
        b.getProperties().set (ui::props::insetY, 5);
        makeUnfocusable (b);
        addAndMakeVisible (b);
    };

    setUp (previous, {}, "Previous preset.");
    setUp (next, {}, "Next preset.");
    previous.getProperties().set (ui::props::glyph, "prev");
    next.getProperties().set (ui::props::glyph, "next");
    previous.getProperties().set (props::round, true);
    next.getProperties().set (props::round, true);
    setUp (saveButton, "Save", "Save the current sound. A factory preset is saved as a new preset of your own.");
    setUp (slotA, "A", "Compare slot A. A and B each hold a complete sound: switch between them to compare two versions.");
    setUp (slotB, "B", "Compare slot B. A and B each hold a complete sound: switch between them to compare two versions.");
    setUp (copyButton, "A > B", "Copy the sound you are hearing into the other compare slot.");
    slotA.getProperties().set (props::round, true);
    slotB.getProperties().set (props::round, true);

    previous.onClick = [this] { presets.loadAdjacentPreset (-1); refresh(); };
    next.onClick = [this] { presets.loadAdjacentPreset (1); refresh(); };
    saveButton.onClick = [this] { save(); };
    slotA.onClick = [this] { presets.setActiveSlot (0); refresh(); };
    slotB.onClick = [this] { presets.setActiveSlot (1); refresh(); };
    copyButton.onClick = [this] { presets.copyActiveSlotToOther(); refresh(); };

    nameDisplay = std::make_unique<NameDisplay>();
    nameDisplay->onClick = [this] { showMenu(); };
    addAndMakeVisible (*nameDisplay);

    status = std::make_unique<StatusDisplay>();
    addAndMakeVisible (*status);

    refresh();
}

CelestialTopBar::~CelestialTopBar()
{
    messageBox.close();

    if (saveDialog != nullptr)
    {
        saveDialog->exitModalState (0);
        saveDialog->setLookAndFeel (nullptr);
    }
}

void CelestialTopBar::setCapsules (Rectangle<int> left, Rectangle<int> right)
{
    leftCapsule = left;
    rightCapsule = right;
    resized();
    repaint();
}

void CelestialTopBar::refresh()
{
    nameDisplay->setContent (presets.getCurrentPresetName(), presets.isModified());

    const int slot = presets.getActiveSlot();
    slotA.setToggleState (slot == 0, dontSendNotification);
    slotB.setToggleState (slot == 1, dontSendNotification);
    copyButton.setButtonText (slot == 0 ? "A > B" : "B > A");
}

void CelestialTopBar::setStatus (const EditorHost::Status& s)
{
    status->setStatus (s);
}

bool CelestialTopBar::hitTest (int x, int y)
{
    return leftCapsule.contains (x, y) || rightCapsule.contains (x, y);
}

void CelestialTopBar::resized()
{
    {
        auto r = leftCapsule.reduced (8, 0);
        r.removeFromLeft (128);                             // the name of the instrument
        previous.setBounds (r.removeFromLeft (40));
        next.setBounds (r.removeFromLeft (40));
        r.removeFromLeft (4);
        saveButton.setBounds (r.removeFromRight (60));
        r.removeFromRight (6);
        nameDisplay->setBounds (r);
    }

    {
        auto r = rightCapsule.reduced (8, 0);
        slotA.setBounds (r.removeFromLeft (40));
        slotB.setBounds (r.removeFromLeft (40));
        r.removeFromLeft (2);
        copyButton.setBounds (r.removeFromLeft (58));
        r.removeFromLeft (10);
        status->setBounds (r.reduced (0, 4));
    }
}

void CelestialTopBar::paint (Graphics& g)
{
    dbgprof::Scope sc ("topbar paint");
    for (const auto& capsule : { leftCapsule, rightCapsule })
        if (! capsule.isEmpty() && g.clipRegionIntersects (capsule))
            drawGlass (g, capsule.toFloat(), (float) capsule.getHeight() * 0.5f, 0.92f);

    if (! leftCapsule.isEmpty() && g.clipRegionIntersects (leftCapsule))
    {
        // the instrument's name, engraved at the start of the bar
        const auto nameArea = leftCapsule.toFloat().withTrimmedLeft (16.0f).withWidth (122.0f);
        drawSparkle (g, { nameArea.getX() + 2.0f, nameArea.getCentreY() }, 5.5f, colour::goldLight);
        drawShadowedText (g, "Skweepy Cheep", nameArea.withTrimmedLeft (11.0f), Justification::centredLeft,
                          serif (18.0f, true).italicised(), colour::goldLight, 0.8f);
    }

    if (! rightCapsule.isEmpty() && g.clipRegionIntersects (rightCapsule))
    {
        const float x = (float) status->getX() - 6.0f;
        g.setColour (colour::gold.withAlpha (0.3f));
        g.fillRect (x, (float) rightCapsule.getY() + 8.0f, 1.0f, (float) rightCapsule.getHeight() - 16.0f);
    }
}

//==============================================================================
bool CelestialTopBar::currentIsUserPreset() const
{
    const auto name = presets.getCurrentPresetName();
    return name.isNotEmpty() && ! presets.getFactoryPresetNames().contains (name) && presets.userPresetExists (name);
}

void CelestialTopBar::showMenu()
{
    enum { initId = 1, saveId, saveAsId, deleteId, folderId, factoryBase = 1000, userBase = 5000 };

    const auto current = presets.getCurrentPresetName();
    const auto factory = presets.getFactoryPresetNames();
    const auto user = presets.getUserPresetNames();
    const bool isUser = currentIsUserPreset();

    PopupMenu factoryMenu, userMenu, menu;

    for (int i = 0; i < factory.size(); ++i)
        factoryMenu.addItem (factoryBase + i, factory[i], true, ! isUser && factory[i] == current);

    for (int i = 0; i < user.size(); ++i)
        userMenu.addItem (userBase + i, user[i], true, isUser && user[i] == current);

    if (user.isEmpty())
        userMenu.addItem (-1, "(none saved yet)", false, false);

    menu.addItem (initId, "Init (sine)", true, current == "Init");
    menu.addSubMenu ("Factory", factoryMenu, factory.size() > 0);
    menu.addSubMenu ("User", userMenu);
    menu.addSeparator();
    menu.addItem (saveId, "Save");
    menu.addItem (saveAsId, "Save As...");

    if (isUser)
        menu.addItem (deleteId, "Delete \"" + current + "\"");

    menu.addItem (folderId, "Show preset folder");
    menu.setLookAndFeel (&getLookAndFeel());

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (nameDisplay.get()).withMinimumWidth (nameDisplay->getWidth()),
                        [safe = SafePointer<CelestialTopBar> (this), user] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            auto& p = safe->presets;

                            if (result == initId)                p.initPatch();
                            else if (result == saveId)           safe->save();
                            else if (result == saveAsId)         safe->saveAs();
                            else if (result == deleteId)         safe->confirmDelete();
                            else if (result == folderId)         p.revealUserPresetFolder();
                            else if (result >= userBase)         p.loadUserPreset (user[result - userBase]);
                            else if (result >= factoryBase)      p.loadFactoryPreset (result - factoryBase);

                            safe->refresh();
                        });
}

void CelestialTopBar::save()
{
    // Init and factory presets cannot be overwritten: saving them makes a preset of your own
    if (currentIsUserPreset())
        saveUnder (presets.getCurrentPresetName());
    else
        saveAs();
}

void CelestialTopBar::saveAs()
{
    const auto current = presets.getCurrentPresetName();
    const auto suggestion = currentIsUserPreset() ? current : (current.isEmpty() || current == "Init" ? String ("My Sound") : "My " + current);

    saveDialog = std::make_unique<AlertWindow> ("Save preset", "Name your sound:", MessageBoxIconType::NoIcon, getTopLevelComponent());
    saveDialog->setLookAndFeel (&getLookAndFeel());
    saveDialog->addTextEditor ("name", suggestion);
    saveDialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    saveDialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    // the SafePointer is made out here, not in the nested lambda's capture (MSVC)
    auto safe = SafePointer<CelestialTopBar> (this);

    saveDialog->enterModalState (true, ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr || safe->saveDialog == nullptr)
            return;

        const auto name = File::createLegalFileName (safe->saveDialog->getTextEditorContents ("name").trim());
        safe->saveDialog->setVisible (false);

        if (result != 1 || name.isEmpty())
            return;

        if (! safe->presets.userPresetExists (name))
        {
            safe->saveUnder (name);
            return;
        }

        safe->messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::QuestionIcon,
                                                                                                 "Replace preset?",
                                                                                                 "You already have a preset called \"" + name + "\". Replace it?",
                                                                                                 "Replace", "Cancel", safe->getTopLevelComponent())
                                                             .withParentComponent (safe->getTopLevelComponent()),
                                                         [safe, name] (int answer)
                                                         {
                                                             if (safe != nullptr && answer == 1)
                                                                 safe->saveUnder (name);
                                                         });
    }), false);
}

void CelestialTopBar::saveUnder (const String& name)
{
    const auto result = presets.saveUserPreset (name);

    if (result.failed())
        showMessage ("Could not save", result.getErrorMessage());

    refresh();
}

void CelestialTopBar::confirmDelete()
{
    const auto name = presets.getCurrentPresetName();

    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon,
                                                                                       "Delete preset?",
                                                                                       "Delete your preset \"" + name + "\"? This cannot be undone.",
                                                                                       "Delete", "Cancel", getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               [safe = SafePointer<CelestialTopBar> (this), name] (int answer)
                                               {
                                                   if (safe == nullptr || answer != 1)
                                                       return;

                                                   if (! safe->presets.deleteUserPreset (name))
                                                       safe->showMessage ("Could not delete", "The preset file for \"" + name + "\" could not be removed.");

                                                   safe->refresh();
                                               });
}

void CelestialTopBar::showMessage (const String& title, const String& text)
{
    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::WarningIcon, title, text, "OK",
                                                                                 getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               nullptr);
}

} // namespace skweepy::ui::celestial
