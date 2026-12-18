#include "EnvelopePanel.h"
#include "MapPanel.h"

using namespace juce;

namespace skweepy::ui
{

EnvelopePanel::EnvelopePanel (UiContext& c, int oscIndex, std::array<Component*, numEnvelopes> knobs)
    : context (c), osc (oscIndex), amountKnobs (knobs), library (c)
{
    auto& params = context.params;
    const String n (osc + 1);
    onParam = params.getRawParameterValue (oscParam (osc, "On"));

    envSelect.setTooltip ("Which of oscillator " + n + "'s four envelopes the grid shows. All four run on every note, "
                          "each moving what its menu says by its Amount.");
    envSelect.onChange = [this] { select (envSelect.getSelectedId() - 1); };
    setMapParam (envSelect, {});                          // MAP: it chooses what the grid shows, and is no parameter's
    addAndMakeVisible (envSelect);

    const auto& names = envTargetNames();
    for (int e = 0; e < numEnvelopes; ++e)
    {
        auto& menu = targets[(size_t) e];
        menu.addItemList (names, 1);
        if (osc != 0)
            menu.setItemEnabled (1 + (int) EnvTarget::position, false);   // only the tongue has a wavetable
        menu.setTooltip ("What envelope " + String (e + 1) + " moves: oscillator " + n + "'s filter Cutoff or Resonance, its Pitch "
                         "(up to two octaves), its Level, its Growl" + (osc == 0 ? String (", or the wavetable Position.") : String (".")));
        targetAttachments[(size_t) e] = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (params, envParam (osc, e, "Target"), menu);
        targetParams[(size_t) e] = params.getRawParameterValue (envParam (osc, e, "Target"));
        amountParams[(size_t) e] = params.getRawParameterValue (envParam (osc, e, "Amount"));
        addChildComponent (menu);
        if (auto* knob = amountKnobs[(size_t) e])
            addChildComponent (knob);
    }

    sync.setClickingTogglesState (false);
    sync.setTooltip ("Sync: the envelope's times are notes at the song's tempo (1/16, 1/8, a bar...) instead of seconds. "
                     "Loops then stay in time: stutters, gates, wobbles.");
    sync.onClick = [this]
    {
        grid.setSync (! grid.getShape().sync);
        sync.setToggleState (grid.getShape().sync, dontSendNotification);
    };
    makeUnfocusable (sync);
    addAndMakeVisible (sync);

    library.setButtonText ("LIBRARY");
    library.saveTitle = "Save this envelope";
    library.setTooltip ("Your envelope library: save this envelope under a name, load one into this envelope, or delete one. "
                        "Saved envelopes are shared by every oscillator and every project.");
    ShapeTool::Library lib;
    lib.noun = "envelope";
    lib.names = [this] { return context.host.getEnvelopeNames(); };
    lib.save = [this] (const String& name) { return context.host.saveEnvelope (name, grid.getShape()); };
    lib.load = [this] (const String& name)
    {
        EnvShape shape;
        if (! context.host.loadEnvelope (name, shape))
            return false;
        grid.setShape (shape);
        context.host.setEnvelope (osc, selected, grid.getShape());
        sync.setToggleState (grid.getShape().sync, dontSendNotification);
        return true;
    };
    lib.remove = [this] (const String& name) { return context.host.deleteEnvelope (name); };
    lib.folder = [this] { return context.host.getEnvelopeFolder(); };
    library.useLibrary (std::move (lib));
    addAndMakeVisible (library);

    grid.onChange = [this] (const EnvShape& shape)
    {
        context.host.setEnvelope (osc, selected, shape);
        sync.setToggleState (shape.sync, dontSendNotification);
    };
    addAndMakeVisible (grid);

    updateMenuTexts();
    select (0);
}

EnvelopePanel::~EnvelopePanel() = default;

void EnvelopePanel::setLook (const Look& l)
{
    look = l;
    grid.setLook (look.grid);
    grid.setColour (look.colours[(size_t) selected]);
}

String EnvelopePanel::targetName (int env) const
{
    const int t = jlimit (0, numEnvTargets - 1, roundToInt (targetParams[(size_t) env]->load()));
    return envTargetNames()[t];
}

void EnvelopePanel::updateMenuTexts()
{
    const int keep = selected + 1;
    envSelect.clear (dontSendNotification);
    for (int e = 0; e < numEnvelopes; ++e)
    {
        shownTargets[(size_t) e] = roundToInt (targetParams[(size_t) e]->load());
        envSelect.addItem ("Env " + String (e + 1) + "  " + targetName (e), e + 1);
    }
    envSelect.setSelectedId (keep, dontSendNotification);
}

void EnvelopePanel::select (int env)
{
    env = jlimit (0, numEnvelopes - 1, env);
    selected = env;
    envSelect.setSelectedId (env + 1, dontSendNotification);
    for (int e = 0; e < numEnvelopes; ++e)
    {
        targets[(size_t) e].setVisible (e == env);
        if (auto* knob = amountKnobs[(size_t) e])
            knob->setVisible (e == env);
    }
    grid.setShape (context.host.getEnvelope (osc, env));
    grid.setColour (look.colours[(size_t) env]);
    sync.setToggleState (grid.getShape().sync, dontSendNotification);
    refresh();
}

void EnvelopePanel::refresh()
{
    bool changed = false;
    for (int e = 0; e < numEnvelopes; ++e)
        changed = changed || shownTargets[(size_t) e] != roundToInt (targetParams[(size_t) e]->load());
    if (changed)
        updateMenuTexts();

    const bool oscOn = onParam->load() > 0.5f, targeted = targetName (selected) != "Off";
    const bool moving = targeted && std::abs (amountParams[(size_t) selected]->load()) > 1.0e-4f;
    grid.setDimmed (! (oscOn && moving));
    grid.setLabel (! oscOn ? String ("oscillator " + String (osc + 1) + " is off")
                           : ! targeted ? String ("Off: choose what it moves")
                           : ! moving ? String ("Amount is 0") : String());
    grid.setPlayPosition (context.host.getEnvelopePosition (osc, selected));
}

void EnvelopePanel::refreshFromHost()
{
    grid.setShape (context.host.getEnvelope (osc, selected));
    sync.setToggleState (grid.getShape().sync, dontSendNotification);
    updateMenuTexts();
}

void EnvelopePanel::resized()
{
    auto r = getLocalBounds();
    auto strip = r.removeFromTop (stripHeight);
    r.removeFromTop (4);

    envSelect.setBounds (strip.removeFromLeft (118));
    strip.removeFromLeft (4);
    for (auto& menu : targets)
        menu.setBounds (strip.withWidth (104));
    strip.removeFromLeft (108);
    library.setBounds (strip.removeFromRight (82));
    strip.removeFromRight (4);
    sync.setBounds (strip.removeFromRight (jmin (56, strip.getWidth())));

    auto knobArea = r.removeFromRight (knobColumn);
    for (auto* knob : amountKnobs)
        if (knob != nullptr)
            knob->setBounds (knobArea.withSizeKeepingCentre (knobColumn, jmin (knobArea.getHeight(), 96)));
    r.removeFromRight (4);
    grid.setBounds (r);
}

} // namespace skweepy::ui
