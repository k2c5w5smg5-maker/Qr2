#include "MacroPanel.h"

using namespace juce;

namespace skweepy::ui
{

// Shows how many knobs a macro moves; opens the list.
class MacroPanel::CountChip : public Button
{
public:
    explicit CountChip (int macroIndex) : Button ("Mapped knobs"), macro (macroIndex)
    {
        makeUnfocusable (*this);
    }

    void setCount (int newCount)
    {
        if (count != newCount)
        {
            count = newCount;
            repaint();
        }

        setTooltip ("Macro " + String (macro + 1) + (count == 0 ? " is not mapped to anything yet." : " moves " + String (count) + (count == 1 ? " knob." : " knobs."))
                    + " Click to see the list, set how far each knob moves, or unmap.");
    }

    void paintButton (Graphics& g, bool highlighted, bool down) override
    {
        const auto plate = getLocalBounds().toFloat().reduced (1.5f, 5.5f);
        art::PlateState s;
        s.down = down;
        s.over = highlighted;
        art::drawMetalPlate (g, plate, 5.0f, s);

        const auto disc = Rectangle<float> (19.0f, 19.0f).withCentre (plate.getCentre().translated (0.0f, down ? 0.8f : 0.0f));
        const auto colour = palette::macro (macro);

        if (count > 0)
        {
            g.setColour (colour);
            g.fillEllipse (disc);
            g.setColour (Colours::white);
        }
        else
        {
            g.setColour (palette::inkSoft.withAlpha (0.55f));
            g.drawEllipse (disc.reduced (0.75f), 1.5f);
            g.setColour (palette::inkSoft);
        }

        g.setFont (font (12.0f, true));
        g.drawText (String (count), disc, Justification::centred, false);
    }

private:
    const int macro;
    int count = -1;
};

// The names of the knobs a macro moves, engraved under it. Click to open the full list.
class MacroPanel::TargetList : public Button
{
public:
    TargetList (UiContext& c, int macroIndex) : Button ("Macro targets"), context (c), macro (macroIndex)
    {
        makeUnfocusable (*this);
        setTooltip ("What Macro " + String (macroIndex + 1) + " moves. Click to change how far each one moves, or to unmap it.");
    }

    void update()
    {
        StringArray fresh;
        for (const auto& target : context.macros.targetsOf (macro))
            if (auto* param = context.params.getParameter (target.paramId))
                fresh.add (param->getName (24));

        if (fresh != names)
        {
            names = fresh;
            repaint();
        }
    }

    void paintButton (Graphics& g, bool highlighted, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
        g.setColour (palette::ink.withAlpha (highlighted ? 0.10f : 0.06f));
        g.fillRoundedRectangle (r, 5.0f);

        r.reduce (4.0f, 4.0f);
        const float lineHeight = 15.0f;
        const int fits = jmax (1, (int) (r.getHeight() / lineHeight));
        g.setFont (font (11.0f));

        if (names.isEmpty())
        {
            g.setColour (palette::inkSoft.withAlpha (0.7f));
            g.drawFittedText ("nothing mapped", r.toNearestInt(), Justification::centredTop, 2, 0.9f);
            return;
        }

        const auto colour = palette::macro (macro);
        for (int i = 0; i < names.size() && i < fits; ++i)
        {
            auto line = r.removeFromTop (lineHeight);
            const bool more = i == fits - 1 && names.size() > fits;
            g.setColour (colour);
            g.fillEllipse (line.getX(), line.getCentreY() - 2.5f, 5.0f, 5.0f);
            g.setColour (palette::ink);
            g.drawFittedText (more ? "+ " + String (names.size() - i) + " more" : names[i],
                              line.withTrimmedLeft (9.0f).toNearestInt(), Justification::centredLeft, 1, 0.75f);
        }
    }

private:
    UiContext& context;
    const int macro;
    StringArray names;
};

struct MacroPanel::Column
{
    Column (UiContext& c, int index)
        : knob (c, macroParam (index), "MACRO " + String (index + 1),
                "Macro " + String (index + 1) + ". One knob that moves every knob mapped to it. Press Map below, then click the knobs it should control."),
          chip (index),
          targets (c, index)
    {
        const auto colour = palette::macro (index);
        knob.setAccent (colour);
        knob.setCapDot (colour, String (index + 1));

        map.setButtonText ("Map");
        map.setColour (TextButton::buttonOnColourId, colour);
        map.setTooltip ("Map Macro " + String (index + 1) + ": press, then click any knob to map it. Click a mapped knob again to unmap it. Press Done (or Esc) when finished.");
        map.getProperties().set (props::insetY, 4);
        makeUnfocusable (map);
    }

    ParamKnob knob;
    TextButton map;
    CountChip chip;
    TargetList targets;
};

MacroPanel::MacroPanel (UiContext& c) : context (c)
{
    for (int i = 0; i < numMacros; ++i)
    {
        auto column = std::make_unique<Column> (context, i);
        addAndMakeVisible (column->knob);
        addAndMakeVisible (column->map);
        addAndMakeVisible (column->chip);
        addAndMakeVisible (column->targets);

        column->map.onClick = [this, i] { context.macros.setMapMode (context.macros.getMapMode() == i ? -1 : i); };
        column->chip.onClick = [this, i] { if (onShowTargets != nullptr) onShowTargets (i); };
        column->targets.onClick = [this, i] { if (onShowTargets != nullptr) onShowTargets (i); };
        columns.push_back (std::move (column));
    }

    refresh();
}

MacroPanel::~MacroPanel() = default;

void MacroPanel::refresh()
{
    for (int i = 0; i < (int) columns.size(); ++i)
    {
        auto& column = *columns[(size_t) i];
        const bool mapping = context.macros.getMapMode() == i;
        column.map.setToggleState (mapping, dontSendNotification);
        column.map.setButtonText (mapping ? "Done" : "Map");
        column.chip.setCount (context.macros.countFor (i));
        column.targets.update();
    }
}

Rectangle<int> MacroPanel::getChipBounds (int macro) const
{
    return isPositiveAndBelow (macro, (int) columns.size()) ? columns[(size_t) macro]->chip.getBounds() : Rectangle<int>();
}

void MacroPanel::resized()
{
    const int columnWidth = (getWidth() - 16) / jmax (1, (int) columns.size());
    const int buttonsY = getHeight() - 48;
    const bool roomForList = buttonsY - 136 >= 40;           // a tall panel lists each macro's targets
    int x = 8;

    for (auto& column : columns)
    {
        column->knob.setBounds (x + 2, 27, columnWidth - 4, roomForList ? 104 : buttonsY - 36);
        column->targets.setVisible (roomForList);
        column->targets.setBounds (x, 134, columnWidth, buttonsY - 140);
        column->map.setBounds (x + 2, buttonsY, 46, 40);
        column->chip.setBounds (x + 48, buttonsY, columnWidth - 50, 40);
        x += columnWidth;
    }
}

//==============================================================================
struct MacroTargetsPopup::Row : public Component
{
    Row (UiContext& c, int macroIndex, const EditorHost::MacroMapping& mapping)
        : context (c), macro (macroIndex), paramId (mapping.paramId)
    {
        auto* param = context.params.getParameter (paramId);
        name.setText (param != nullptr ? param->getName (40) : paramId, dontSendNotification);
        name.setFont (font (13.5f, true));
        name.setColour (Label::textColourId, palette::glassText);
        name.setMinimumHorizontalScale (0.75f);
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);

        depth.setSliderStyle (Slider::LinearHorizontal);
        depth.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        depth.setRange (-1.0, 1.0, 0.01);
        depth.setDoubleClickReturnValue (true, 0.5);
        depth.setColour (Slider::trackColourId, palette::macro (macro));
        depth.setTooltip ("How far the macro moves this knob when it is turned all the way up. Left of centre moves the knob down instead.");
        depth.setValue (mapping.depth, dontSendNotification);
        depth.onValueChange = [this]
        {
            updatePercent();
            context.macros.setDepth (macro, paramId, (float) depth.getValue());
        };
        addAndMakeVisible (depth);

        percent.setFont (font (13.0f));
        percent.setColour (Label::textColourId, palette::glassText);
        percent.setJustificationType (Justification::centredRight);
        percent.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (percent);

        remove.getProperties().set (props::glyph, "close");
        remove.getProperties().set (props::insetY, 4);
        remove.setTooltip ("Unmap: the macro stops moving this knob.");
        remove.onClick = [this] { if (onRemove != nullptr) onRemove(); };
        makeUnfocusable (remove);
        addAndMakeVisible (remove);

        updatePercent();
    }

    void setDepthShown (float newDepth)
    {
        if (! depth.isMouseButtonDown())
            depth.setValue (newDepth, dontSendNotification);

        updatePercent();
    }

    void updatePercent()
    {
        const int p = roundToInt (depth.getValue() * 100.0);
        percent.setText ((p > 0 ? "+" : "") + String (p) + " %", dontSendNotification);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 0);
        remove.setBounds (r.removeFromRight (40).withSizeKeepingCentre (40, 40));
        r.removeFromRight (4);
        percent.setBounds (r.removeFromRight (52));
        name.setBounds (r.removeFromLeft (112));
        depth.setBounds (r.reduced (4, 4));
    }

    void paint (Graphics& g) override
    {
        g.setColour (palette::glassTextDim.withAlpha (0.22f));
        g.fillRect (12, 0, getWidth() - 24, 1);
    }

    UiContext& context;
    const int macro;
    const String paramId;
    Label name, percent;
    Slider depth;
    TextButton remove;
    std::function<void()> onRemove;
};

MacroTargetsPopup::MacroTargetsPopup (UiContext& c) : context (c)
{
    closeButton.setButtonText ("Close");
    closeButton.getProperties().set (props::insetY, 5);
    closeButton.onClick = [this] { close(); };
    makeUnfocusable (closeButton);
    addAndMakeVisible (closeButton);
    setVisible (false);
}

MacroTargetsPopup::~MacroTargetsPopup() = default;

void MacroTargetsPopup::open (int macroIndex, Rectangle<int> anchorArea)
{
    macro = macroIndex;
    anchor = anchorArea;
    rebuild();
    setVisible (true);
    toFront (false);
}

void MacroTargetsPopup::close()
{
    setVisible (false);
    rows.clear();
}

void MacroTargetsPopup::refresh()
{
    if (! isVisible())
        return;

    const auto targets = context.macros.targetsOf (macro);
    bool same = targets.size() == rows.size();

    for (size_t i = 0; same && i < rows.size(); ++i)
        same = rows[i]->paramId == targets[i].paramId;

    if (! same)
    {
        rebuild();
        return;
    }

    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setDepthShown (targets[i].depth);
}

void MacroTargetsPopup::rebuild()
{
    rows.clear();

    for (const auto& target : context.macros.targetsOf (macro))
    {
        auto row = std::make_unique<Row> (context, macro, target);

        // unmapping rebuilds this list, so do it after the button's click has finished
        // (the SafePointer is made out here: MSVC misreads `this` inside a nested lambda's init-capture)
        row->onRemove = [safe = SafePointer<MacroTargetsPopup> (this), paramId = target.paramId]
        {
            MessageManager::callAsync ([safe, paramId]
            {
                if (safe != nullptr)
                    safe->context.macros.removeMapping (safe->macro, paramId);
            });
        };

        addAndMakeVisible (*row);
        rows.push_back (std::move (row));
    }

    layoutPanel();
    repaint();
}

void MacroTargetsPopup::layoutPanel()
{
    const int headerHeight = 46, rowHeight = 46;
    const int w = 372;
    const int h = headerHeight + (rows.empty() ? 62 : (int) rows.size() * rowHeight + 8);

    panel = Rectangle<int> (anchor.getCentreX() - 60, anchor.getBottom() + 6, w, h)
                .constrainedWithin (getLocalBounds().reduced (8));

    closeButton.setBounds (panel.getRight() - 76, panel.getY() + 3, 68, 40);

    int y = panel.getY() + headerHeight;

    for (auto& row : rows)
    {
        row->setBounds (panel.getX(), y, panel.getWidth(), rowHeight);
        y += rowHeight;
    }
}

void MacroTargetsPopup::resized()
{
    layoutPanel();
}

void MacroTargetsPopup::mouseDown (const MouseEvent& e)
{
    if (! panel.contains (e.getPosition()))
        close();
}

void MacroTargetsPopup::paint (Graphics& g)
{
    g.fillAll (Colours::black.withAlpha (0.22f));

    const auto r = panel.toFloat();
    const auto colour = palette::macro (macro);

    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.expanded (2.0f).translated (0.0f, 4.0f), 11.0f);
    g.setColour (Colour (0xff18222b));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (Colour (0xffb9c3cb));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.2f);

    const auto disc = Rectangle<float> (22.0f, 22.0f).withCentre ({ r.getX() + 25.0f, r.getY() + 23.0f });
    g.setColour (colour);
    g.fillEllipse (disc);
    g.setColour (Colours::white);
    g.setFont (font (13.0f, true));
    g.drawText (String (macro + 1), disc, Justification::centred, false);

    g.setColour (palette::glassText);
    g.setFont (font (14.5f, true));
    g.drawText ("Macro " + String (macro + 1) + " moves", Rectangle<float> (r.getX() + 44.0f, r.getY(), r.getWidth() - 130.0f, 46.0f),
                Justification::centredLeft, false);

    if (rows.empty())
    {
        g.setColour (palette::glassTextDim);
        g.setFont (font (13.0f));
        g.drawFittedText ("Nothing yet. Press Map under this macro, then click the knobs it should move.",
                          panel.withTrimmedTop (44).reduced (16, 6), Justification::centredLeft, 2, 0.9f);
    }
}

} // namespace skweepy::ui
