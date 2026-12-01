#include "PresetBar.h"

using namespace juce;

namespace skweepy::ui
{

// The preset name behind a small window. Click for the preset menu.
class PresetBar::NameDisplay : public Button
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

    void paintButton (Graphics& g, bool, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        art::drawGlass (g, bounds, 8.0f, 3.0f);

        auto area = bounds.reduced (13.0f, 0.0f).translated (0.0f, down ? 0.8f : 0.0f);
        const auto arrowArea = area.removeFromRight (14.0f);

        Path arrow;
        arrow.startNewSubPath (arrowArea.getCentreX() - 4.5f, arrowArea.getCentreY() - 2.0f);
        arrow.lineTo (arrowArea.getCentreX(), arrowArea.getCentreY() + 2.8f);
        arrow.lineTo (arrowArea.getCentreX() + 4.5f, arrowArea.getCentreY() - 2.0f);
        g.setColour (palette::glassTextDim);
        g.strokePath (arrow, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));

        if (modified)
        {
            // amber dot + "edited": the sound differs from the saved preset
            const auto tag = area.removeFromRight (50.0f);
            g.setColour (palette::amber);
            g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ tag.getX() + 5.0f, tag.getCentreY() }));
            g.setFont (font (11.5f));
            g.drawText ("edited", tag.withTrimmedLeft (12.0f), Justification::centredLeft, false);
        }

        g.setColour (palette::glassText);
        g.setFont (font (15.0f, true));
        g.drawFittedText (presetName, area.toNearestInt(), Justification::centredLeft, 1, 0.75f);
    }

private:
    String presetName;
    bool modified = false;
};

//==============================================================================
// MIDI lamp, what is driving the dynamics, MPE lamp and the breath / level meter.
class PresetBar::StatusWindow : public Component,
                                public SettableTooltipClient
{
public:
    StatusWindow()
    {
        setTooltip ("Live status. MIDI lights when notes or controllers arrive. Below it: what is shaping the loudness right now "
                    "(your breath controller, or key velocity). MPE lights when an MPE controller is detected. The bar follows your breath.");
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
        const auto bounds = getLocalBounds().toFloat();
        art::drawGlass (g, bounds, 8.0f, 3.0f);

        const float line1 = bounds.getY() + 11.5f, line2 = bounds.getBottom() - 11.5f;
        float x = bounds.getX() + 12.0f;

        auto lamp = [&g] (Point<float> centre, Colour colour, bool on)
        {
            const auto r = Rectangle<float> (8.0f, 8.0f).withCentre (centre);

            if (on)
            {
                g.setColour (colour.withAlpha (0.3f));
                g.fillEllipse (r.expanded (3.0f));
            }

            g.setColour (on ? colour : colour.withMultipliedSaturation (0.4f).darker (1.6f));
            g.fillEllipse (r);
            g.setColour (Colours::white.withAlpha (on ? 0.6f : 0.15f));
            g.fillEllipse (r.reduced (2.2f).translated (-1.0f, -1.0f));
        };

        g.setFont (font (11.0f, true));

        lamp ({ x + 4.0f, line1 }, Colour (0xff5dff8f), shown.midiActive);
        g.setColour (shown.midiActive ? palette::glassText : palette::glassTextDim);
        g.drawText ("MIDI", Rectangle<float> (x + 13.0f, line1 - 7.0f, 30.0f, 14.0f), Justification::centredLeft, false);

        lamp ({ x + 54.0f, line1 }, palette::teal, shown.mpeActive);
        g.setColour (shown.mpeActive ? palette::glassText : palette::glassTextDim);
        g.drawText ("MPE", Rectangle<float> (x + 63.0f, line1 - 7.0f, 30.0f, 14.0f), Justification::centredLeft, false);

        // what is shaping the dynamics
        const String kind = shown.breathDriven ? "BREATH" : "KEYS";
        const String detail = shown.breathDriven ? (shown.breathSource.isNotEmpty() ? shown.breathSource : String ("controller")) : String ("velocity");
        const auto kindFont = font (11.5f, true).withExtraKerningFactor (0.06f);
        const float kindWidth = GlyphArrangement::getStringWidth (kindFont, kind);
        g.setFont (kindFont);
        g.setColour (shown.breathDriven ? palette::amber : palette::glassText);
        g.drawText (kind, Rectangle<float> (x, line2 - 7.0f, kindWidth + 2.0f, 14.0f), Justification::centredLeft, false);
        g.setFont (font (11.5f));
        g.setColour (palette::glassText);
        g.drawFittedText (detail, Rectangle<float> (x + kindWidth + 7.0f, line2 - 7.0f, 104.0f - kindWidth, 14.0f).toNearestInt(),
                          Justification::centredLeft, 1, 0.75f);

        // meter
        x = bounds.getX() + 124.0f;
        const auto meter = Rectangle<float>::leftTopRightBottom (x, line2 - 4.5f, bounds.getRight() - 12.0f, line2 + 4.5f);
        g.setFont (font (11.0f, true));
        g.setColour (palette::glassTextDim);
        g.drawText (shown.breathDriven ? "BREATH" : "LEVEL", Rectangle<float> (x, line1 - 7.0f, meter.getWidth(), 14.0f), Justification::centredLeft, false);

        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (meter, 3.0f);
        g.setColour (palette::glassTextDim.withAlpha (0.4f));
        g.drawRoundedRectangle (meter, 3.0f, 1.0f);

        const float level = (float) shownLevelSteps / 120.0f;

        if (level > 0.0f)
        {
            const auto fill = meter.reduced (1.5f).withWidth ((meter.getWidth() - 3.0f) * level);
            g.setGradientFill (ColourGradient (Colour (0xffff6f1a), meter.getX(), 0.0f, Colour (0xffffd45a), meter.getRight(), 0.0f, false));
            g.fillRoundedRectangle (fill, 2.0f);
        }
    }

private:
    EditorHost::Status shown;
    int shownLevelSteps = -1;
};

//==============================================================================
PresetBar::PresetBar (UiContext& c)
    : context (c), presets (c.host.getPresets())
{
    auto setUp = [this] (TextButton& b, const String& text, const String& tip)
    {
        b.setButtonText (text);
        b.setTooltip (tip);
        b.getProperties().set (props::insetY, 4);
        makeUnfocusable (b);
        addAndMakeVisible (b);
    };

    setUp (previous, {}, "Previous preset.");
    setUp (next, {}, "Next preset.");
    previous.getProperties().set (props::glyph, "prev");
    next.getProperties().set (props::glyph, "next");
    setUp (saveButton, "Save", "Save the current sound. A factory preset is saved as a new preset of your own.");
    setUp (slotA, "A", "Compare slot A. A and B each hold a complete sound: switch between them to compare two versions.");
    setUp (slotB, "B", "Compare slot B. A and B each hold a complete sound: switch between them to compare two versions.");
    setUp (copyButton, "A > B", "Copy the sound you are hearing into the other compare slot.");

    previous.onClick = [this] { presets.loadAdjacentPreset (-1); refresh(); };
    next.onClick = [this] { presets.loadAdjacentPreset (1); refresh(); };
    saveButton.onClick = [this] { save(); };
    slotA.onClick = [this] { presets.setActiveSlot (0); refresh(); };
    slotB.onClick = [this] { presets.setActiveSlot (1); refresh(); };
    copyButton.onClick = [this] { presets.copyActiveSlotToOther(); refresh(); };

    nameDisplay = std::make_unique<NameDisplay>();
    nameDisplay->onClick = [this] { showMenu(); };
    addAndMakeVisible (*nameDisplay);

    status = std::make_unique<StatusWindow>();
    addAndMakeVisible (*status);

    refresh();
}

PresetBar::~PresetBar()
{
    messageBox.close();

    if (saveDialog != nullptr)
    {
        saveDialog->exitModalState (0);
        saveDialog->setLookAndFeel (nullptr);
    }
}

void PresetBar::refresh()
{
    nameDisplay->setContent (presets.getCurrentPresetName(), presets.isModified());

    const int slot = presets.getActiveSlot();
    slotA.setToggleState (slot == 0, dontSendNotification);
    slotB.setToggleState (slot == 1, dontSendNotification);
    copyButton.setButtonText (slot == 0 ? "A > B" : "B > A");
}

void PresetBar::setStatus (const EditorHost::Status& s)
{
    status->setStatus (s);
}

void PresetBar::resized()
{
    const int h = getHeight();
    nameplate = { 10, (h - 30) / 2, 184, 30 };

    const int y = (h - 40) / 2;
    previous.setBounds (202, y, 40, 40);
    next.setBounds (244, y, 40, 40);
    nameDisplay->setBounds (290, (h - 34) / 2, 236, 34);
    saveButton.setBounds (532, y, 60, 40);
    slotA.setBounds (602, y, 40, 40);
    slotB.setBounds (644, y, 40, 40);
    copyButton.setBounds (688, y, 56, 40);
    status->setBounds (754, (h - 36) / 2, 224, 36);
}

void PresetBar::paint (Graphics& g)
{
    // enamel nameplate
    const auto r = nameplate.toFloat();
    g.setColour (Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 7.0f);
    art::fillChrome (g, r, 7.0f);

    const auto enamel = r.reduced (2.5f);
    g.setGradientFill (ColourGradient (Colour (0xff1d4f66), 0.0f, enamel.getY(), Colour (0xff0e2a39), 0.0f, enamel.getBottom(), false));
    g.fillRoundedRectangle (enamel, 4.5f);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillRoundedRectangle (enamel.withHeight (enamel.getHeight() * 0.45f).reduced (1.0f), 4.0f);

    g.setFont (font (15.0f, true).withExtraKerningFactor (0.14f));
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawText ("SKWEEPY CHEEP", enamel.translated (0.0f, 1.0f), Justification::centred, false);
    g.setColour (Colour (0xfffaf3df));
    g.drawText ("SKWEEPY CHEEP", enamel, Justification::centred, false);
}

//==============================================================================
bool PresetBar::currentIsUserPreset() const
{
    const auto name = presets.getCurrentPresetName();
    return name.isNotEmpty() && ! presets.getFactoryPresetNames().contains (name) && presets.userPresetExists (name);
}

void PresetBar::showMenu()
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
                        [safe = SafePointer<PresetBar> (this), user] (int result)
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

void PresetBar::save()
{
    // Init and factory presets cannot be overwritten: saving them makes a preset of your own
    if (currentIsUserPreset())
        saveUnder (presets.getCurrentPresetName());
    else
        saveAs();
}

void PresetBar::saveAs()
{
    const auto current = presets.getCurrentPresetName();
    const auto suggestion = currentIsUserPreset() ? current : (current.isEmpty() || current == "Init" ? String ("My Sound") : "My " + current);

    saveDialog = std::make_unique<AlertWindow> ("Save preset", "Name your sound:", MessageBoxIconType::NoIcon, getTopLevelComponent());
    saveDialog->setLookAndFeel (&getLookAndFeel());
    saveDialog->addTextEditor ("name", suggestion);
    saveDialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    saveDialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    saveDialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<PresetBar> (this)] (int result)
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
                                                             .withParentComponent (safe->getTopLevelComponent()),   // themed, inside the plug-in window
                                                         [safe, name] (int answer)
                                                         {
                                                             if (safe != nullptr && answer == 1)
                                                                 safe->saveUnder (name);
                                                         });
    }), false);
}

void PresetBar::saveUnder (const String& name)
{
    const auto result = presets.saveUserPreset (name);

    if (result.failed())
        showMessage ("Could not save", result.getErrorMessage());

    refresh();
}

void PresetBar::confirmDelete()
{
    const auto name = presets.getCurrentPresetName();

    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon,
                                                                                       "Delete preset?",
                                                                                       "Delete your preset \"" + name + "\"? This cannot be undone.",
                                                                                       "Delete", "Cancel", getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               [safe = SafePointer<PresetBar> (this), name] (int answer)
                                               {
                                                   if (safe == nullptr || answer != 1)
                                                       return;

                                                   if (! safe->presets.deleteUserPreset (name))
                                                       safe->showMessage ("Could not delete", "The preset file for \"" + name + "\" could not be removed.");

                                                   safe->refresh();
                                               });
}

void PresetBar::showMessage (const String& title, const String& text)
{
    messageBox = AlertWindow::showScopedAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::WarningIcon, title, text, "OK",
                                                                                 getTopLevelComponent())
                                                   .withParentComponent (getTopLevelComponent()),
                                               nullptr);
}

} // namespace skweepy::ui
