#include "MacroTargetsPopup.h"
#include "MapPanel.h"

using namespace juce;

namespace skweepy::ui
{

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
        setMapParam (depth, {});                          // MAP: a macro's depth is no parameter, so it is never moved to find one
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
    g.setColour (Colour (0xff15121f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (Colour (0xffd9b86a));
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
