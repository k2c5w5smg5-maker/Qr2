#include "SkweepyEditor.h"

#include "Controls.h"
#include "MacroPanel.h"
#include "OscillatorBank.h"
#include "PresetBar.h"
#include "Scope.h"
#include "ScreenKeyboard.h"
#include "ModWheel.h"
#include "TrailerScene.h"
#include "WaveEditor.h"
#include "celestial/CelestialView.h"
#include "SoundDesignPage.h"

using namespace juce;

namespace skweepy
{

using namespace ui;

namespace
{
    constexpr float minScale = 0.6f, maxScale = 2.0f;

    struct KnobInfo
    {
        const char* paramId;
        const char* name;
        const char* tooltip;
    };

    // A row of labelled knobs sharing the width evenly.
    class KnobStrip : public Component
    {
    public:
        KnobStrip (UiContext& c, std::initializer_list<KnobInfo> infos)
        {
            setInterceptsMouseClicks (false, true);

            for (const auto& info : infos)
            {
                auto knob = std::make_unique<ParamKnob> (c, info.paramId, info.name, info.tooltip);
                addAndMakeVisible (*knob);
                knobs.push_back (std::move (knob));
            }
        }

        void setDimmed (bool dimmed)
        {
            for (auto& knob : knobs)
                knob->setDimmed (dimmed);
        }

        void resized() override
        {
            const float w = (float) getWidth() / (float) jmax ((size_t) 1, knobs.size());

            for (size_t i = 0; i < knobs.size(); ++i)
            {
                const int x0 = roundToInt ((float) i * w), x1 = roundToInt ((float) (i + 1) * w);
                knobs[i]->setBounds (x0, 0, x1 - x0, getHeight());
            }
        }

    private:
        std::vector<std::unique_ptr<ParamKnob>> knobs;
    };

    //==============================================================================
    // The on-screen keyboard: ivory and bakelite, amber when pressed.
    class TrailerKeyboard : public ScreenKeyboard
    {
    public:
        explicit TrailerKeyboard (MidiKeyboardState& keyboardState)
            : ScreenKeyboard (keyboardState)
        {
            setColour (whiteNoteColourId, Colour (0xfff4efe4));
            setColour (keySeparatorLineColourId, Colour (0xff5e5a52));
            setColour (shadowColourId, Colours::black.withAlpha (0.45f));
            setColour (textLabelColourId, Colour (0xff4a4f55));
        }

        void drawWhiteNote (int note, Graphics& g, Rectangle<float> area, bool isDown, bool, Colour lineColour, Colour textColour) override
        {
            if (isDown)
            {
                g.setGradientFill (ColourGradient (Colour (0xffffd98a), 0.0f, area.getY(), Colour (0xffffa62b), 0.0f, area.getBottom(), false));
                g.fillRect (area);
            }
            else
            {
                g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.10f), 0.0f, area.getY(),
                                                   Colours::transparentBlack, 0.0f, area.getY() + area.getHeight() * 0.5f, false));
                g.fillRect (area);
                g.setColour (Colours::white.withAlpha (0.5f));
                g.fillRect (area.withTrimmedLeft (1.0f).withWidth (1.0f));
            }

            const auto text = getWhiteNoteText (note);

            if (text.isNotEmpty())
            {
                g.setColour (textColour);
                g.setFont (font (11.0f, true));
                g.drawText (text, area.withTrimmedBottom (3.0f), Justification::centredBottom, false);
            }

            g.setColour (lineColour);
            g.fillRect (area.withWidth (1.0f));

            if (note == getRangeEnd())
                g.fillRect (area.withLeft (area.getRight() - 1.0f));
        }

        void drawBlackNote (int, Graphics& g, Rectangle<float> area, bool isDown, bool, Colour) override
        {
            g.setColour (Colour (0xff0b0c0e));
            g.fillRoundedRectangle (area.withTop (area.getY() - 4.0f), 2.5f);

            const auto top = area.reduced (2.0f, 0.0f).withTrimmedBottom (isDown ? 2.0f : 5.0f);

            if (isDown)
                g.setGradientFill (ColourGradient (Colour (0xffb86a10), 0.0f, top.getY(), Colour (0xffffa62b), 0.0f, top.getBottom(), false));
            else
                g.setGradientFill (ColourGradient (Colour (0xff25282d), 0.0f, top.getY(), Colour (0xff4a5058), 0.0f, top.getBottom(), false));

            g.fillRoundedRectangle (top.withTop (top.getY() - 4.0f), 2.0f);
        }
    };

    //==============================================================================
    // Shown across the roofline while a macro is in map mode.
    class MapBanner : public Component
    {
    public:
        explicit MapBanner (MacroHub& hubToUse) : hub (hubToUse)
        {
            done.setButtonText ("Done");
            done.setTooltip ("Finish mapping (or press Esc).");
            done.getProperties().set (props::insetY, 5);
            done.onClick = [this] { hub.setMapMode (-1); };
            makeUnfocusable (done);
            addAndMakeVisible (done);
            setVisible (false);
        }

        void setMacro (int newMacro)
        {
            if (newMacro != macro)
            {
                macro = newMacro;
                repaint();
            }

            setVisible (macro >= 0);
        }

        void resized() override
        {
            done.setBounds (getWidth() - 96, (getHeight() - 40) / 2, 84, 40);
        }

        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            const auto colour = palette::macro (jmax (0, macro));

            g.setColour (Colours::black.withAlpha (0.3f));
            g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);
            g.setGradientFill (ColourGradient (colour.brighter (0.15f), 0.0f, r.getY(), colour.darker (0.25f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 9.0f);
            g.setColour (Colours::white.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 1.5f);

            const auto disc = Rectangle<float> (26.0f, 26.0f).withCentre ({ r.getX() + 28.0f, r.getCentreY() });
            g.setColour (Colours::white);
            g.fillEllipse (disc);
            g.setColour (colour.darker (0.2f));
            g.setFont (font (15.0f, true));
            g.drawText (String (macro + 1), disc, Justification::centred, false);

            auto text = r.withTrimmedLeft (52.0f).withTrimmedRight (108.0f);
            g.setColour (Colours::white);
            g.setFont (font (15.5f, true));
            const String headline = "Click a knob to map it to Macro " + String (macro + 1);
            const float headlineWidth = GlyphArrangement::getStringWidth (g.getCurrentFont(), headline) + 18.0f;
            g.drawText (headline, text.removeFromLeft (headlineWidth), Justification::centredLeft, false);
            g.setFont (font (14.0f));
            g.drawFittedText ("-   click a mapped knob (or its badge) to unmap   -   Esc or Done to finish",
                              text.toNearestInt(), Justification::centredLeft, 1, 0.8f);
        }

    private:
        MacroHub& hub;
        TextButton done;
        int macro = -1;
    };
}

//==============================================================================
// Everything lives here in design coordinates; the editor scales this one component.
class SkweepyEditor::Content : public Component,
                               private ChangeListener
{
public:
    explicit Content (EditorHost& h)
        : host (h),
          hub (h, h.getParameters()),
          context { h, h.getParameters(), hub },
          layout (Layout::compute()),
          presetBar (context),
          macroPanel (context),
          oscillators (context),
          filterOn (context, id::filterOn, "FILTER", LampToggle::TextStyle::title,
                    "Filter on/off. Off lets the oscillators through untouched."),
          filterType (context, id::filterType, "TYPE",
                      "Filter type. Ladder 24 dB is the fat classic low-pass; Low-pass 12 dB is gentler; Band-pass, High-pass and Notch carve out other parts of the tone."),
          filterKnobs (context, { { id::cutoff, "Cutoff", "Filter cutoff. Breath, the filter envelope and key tracking push it up from here." },
                                  { id::resonance, "Reso", "Resonance: emphasis right at the cutoff. High settings whistle and sing." },
                                  { id::drive, "Drive", "Pushes the sound harder into the filter for a thicker, grittier tone." },
                                  { id::keyTrack, "Key Trk", "Key tracking: how much the cutoff follows the notes you play, so high notes stay bright." },
                                  { id::breathCutoff, "Breath", "How much blowing harder opens the filter." },
                                  { id::fltEnvAmount, "Env Amt", "How far the filter envelope opens the filter at the start of each note." } }),
          filterEnvView (h.getParameters(), id::fltAttack, id::fltDecay, id::fltSustain, id::fltRelease),
          filterEnvKnobs (context, { { id::fltAttack, "Attack", "Filter envelope attack: how quickly the filter opens when a note starts." },
                                     { id::fltDecay, "Decay", "Filter envelope decay: how quickly it falls back to the sustain level." },
                                     { id::fltSustain, "Sustain", "Filter envelope sustain: how open the filter stays while the note is held." },
                                     { id::fltRelease, "Release", "Filter envelope release: how quickly the filter closes after the note ends." } }),
          ampEnvView (h.getParameters(), id::ampAttack, id::ampDecay, id::ampSustain, id::ampRelease),
          ampEnvKnobs (context, { { id::ampAttack, "Attack", "Amp attack: how quickly a note fades in." },
                                  { id::ampDecay, "Decay", "Amp decay: how quickly the note falls to its sustain level." },
                                  { id::ampSustain, "Sustain", "Amp sustain: how loud a held note stays." },
                                  { id::ampRelease, "Release", "Amp release: how long the note rings on after you let go." } }),
          breathSource (context, id::breathSource, "SRC",
                        "Which controller is your breath. Auto listens for breath (CC2), expression (CC11), volume (CC7) or aftertouch and uses whichever you send."),
          dynamics (context, id::dynamics, "DYN",
                    "What sets the loudness: Breath, key Velocity, or Auto (breath as soon as a breath controller is heard, velocity otherwise)."),
          mpeMode (context, id::mpeMode, "MPE",
                   "MPE: per-note bend and pressure from MPE controllers. Auto switches it on when one is detected."),
          breathKnobs (context, { { id::breathCurve, "Curve", "Breath response. Below 1.00 the sound opens up with gentle breath; above 1.00 it needs more air." },
                                  { id::breathSmooth, "Smooth", "Smooths the breath signal. Higher is steadier, lower follows your breath faster." },
                                  { id::mpeBendRange, "MPE Bend", "Per-note pitch bend range for MPE controllers. 48 semitones is the MPE standard." } }),
          breathCurve (h.getParameters()),
          glideMode (context, id::glideMode, "GLIDE",
                     "When notes glide. Controller: only when your instrument asks for it (bite / CC5 + CC65). Legato: between overlapping notes. Always: every note."),
          pitchKnobs (context, { { id::glide, "Glide", "Glide time: how long the pitch takes to slide from one note to the next." },
                                 { id::bendRange, "Bend", "Pitch bend range, in semitones, for the bend sensor or wheel." },
                                 { id::vibRate, "Vib Rate", "Vibrato speed." },
                                 { id::vibDepth, "Vib Depth", "Vibrato depth at full mod wheel or lip sensor, in cents (100 ct = one semitone)." } }),
          flangerOn (context, id::flangerOn, "FLANGER", LampToggle::TextStyle::title, "Flanger on/off: a sweeping, jet-like shimmer."),
          flangerKnobs (context, { { id::flangerRate, "Rate", "How fast the flanger sweeps." },
                                   { id::flangerDepth, "Depth", "How wide the flanger sweeps." },
                                   { id::flangerFeedback, "Feedback", "Flanger feedback. Further from zero is more metallic; negative values sound hollow." },
                                   { id::flangerMix, "Mix", "Balance between the dry sound and the flanged sound." } }),
          delayOn (context, id::delayOn, "DELAY", LampToggle::TextStyle::title, "Delay on/off: echoes of what you play."),
          delayKnobs (context, { { id::delayTime, "Time", "Time between echoes." },
                                 { id::delayFeedback, "Feedback", "How many times the echo repeats." },
                                 { id::delayMix, "Mix", "How loud the echoes are against the dry sound." } }),
          reverb (context, id::reverb, "Reverb", "Reverb amount: places the sound in a room."),
          master (context, id::gain, "MASTER", "Master volume of the whole instrument."),
          scope (h),
          keyboard (h.getKeyboardState()),
          modWheel (*h.getParameters().getParameter (id::modWheel), [&h] { return h.getStatus().modWheel; },
                    { Colour (0xff15110d), Colour (0xff2b231c), Colour (0xff6a5644), Colour (0xff0e0b08), Colour (0xffffb347), Colour (0xffe8dcc0) }),
          banner (hub),
          targetsPopup (context)
    {
        setOpaque (true);
        setFocusContainerType (FocusContainerType::keyboardFocusContainer);
        setSize (design::width, design::height);

        filterType.getProperties().set (props::insetY, 3);
        glideMode.getProperties().set (props::insetY, 4);

        auto setUpOctaveButton = [this] (TextButton& b, const char* glyph, const char* tip, int direction)
        {
            b.getProperties().set (props::glyph, glyph);
            b.setTooltip (tip);
            b.onClick = [this, direction] { keyboard.shiftOctave (direction); };
            makeUnfocusable (b);
            addAndMakeVisible (b);
        };

        setUpOctaveButton (keysDown, "prev", "Slide the on-screen keyboard down an octave.", -1);
        setUpOctaveButton (keysUp, "next", "Slide the on-screen keyboard up an octave.", 1);

        for (auto* box : { &breathSource, &dynamics, &mpeMode })
            box->getProperties().set (props::insetY, 3);

        master.setChrome (true);
        filterEnvView.setTooltip ("The shape of the filter envelope set by the four knobs below.");
        ampEnvView.setTooltip ("The shape of the amp envelope set by the four knobs below.");

        for (auto* c : std::initializer_list<Component*> { &presetBar, &macroPanel, &oscillators,
                                                           &filterOn, &filterType, &filterKnobs, &filterEnvView, &filterEnvKnobs,
                                                           &ampEnvView, &ampEnvKnobs, &breathSource, &dynamics, &mpeMode, &breathKnobs, &breathCurve,
                                                           &glideMode, &pitchKnobs, &flangerOn, &flangerKnobs, &delayOn, &delayKnobs,
                                                           &reverb, &master, &scope, &belt, &keyboard, &modWheel })
            addAndMakeVisible (*c);

        // the title lights overlap the (inert) name line of the first knob, for a taller touch target
        flangerOn.toFront (false);
        delayOn.toFront (false);

        addChildComponent (banner);
        addChildComponent (targetsPopup);

        {   // the sound-design page (LFO, tone tools, FM operators), over the lower panels when asked for
            SoundDesignPage::Kit kit;
            kit.knob = [this] (const String& paramId, const String& name, const String& tip, int) -> std::unique_ptr<Component>
            {
                if (context.params.getParameter (paramId) == nullptr) return {};
                return std::make_unique<ParamKnob> (context, paramId, name, tip, ParamKnob::Style::nameAbove);
            };
            kit.toggle = [this] (const String& paramId, const String& name, const String& tip) -> std::unique_ptr<Component>
            {
                if (context.params.getParameter (paramId) == nullptr) return {};
                return std::make_unique<LampToggle> (context, paramId, name, LampToggle::TextStyle::label, tip);
            };
            kit.menu = [this] (const String& paramId, const String& tip) -> std::unique_ptr<Component>
            {
                if (context.params.getParameter (paramId) == nullptr) return {};
                return std::make_unique<ChoiceBox> (context, paramId, String(), tip);
            };
            kit.background = [] (Graphics& g, Rectangle<float> r)
            {
                r = r.reduced (1.0f);
                g.setGradientFill (ColourGradient (Colour (0xffe9edf0), r.getX(), r.getY(), Colour (0xffb9c1c8), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 10.0f);
                g.setColour (palette::ink.withAlpha (0.35f));
                g.drawRoundedRectangle (r, 10.0f, 1.5f);
            };
            kit.label = [] (Graphics& g, const String& text, Rectangle<float> r, bool heading)
            {
                g.setColour (heading ? palette::ink : palette::inkSoft);
                g.setFont (heading ? capsFont (12.0f) : Font (FontOptions (12.5f)));
                if (heading) g.drawText (text, r, Justification::centredLeft, false);
                else g.drawFittedText (text, r.toNearestInt(), Justification::topLeft, 6, 0.9f);
            };
            kit.knobHeight = [] (int size) { return size + 30; };
            page = std::make_unique<SoundDesignPage> (std::move (kit));
            addChildComponent (*page);
        }

        filterOnValue  = context.params.getRawParameterValue (id::filterOn);
        flangerOnValue = context.params.getRawParameterValue (id::flangerOn);
        delayOnValue   = context.params.getRawParameterValue (id::delayOn);

        macroPanel.onShowTargets = [this] (int macro) { showMacroTargets (macro); };
        hub.onChange = [this] { macroStateChanged(); };

        layoutChildren();
        hub.refresh();
        tick();

        host.getContentBroadcaster().addChangeListener (this);
    }

    ~Content() override
    {
        host.getContentBroadcaster().removeChangeListener (this);
        hub.onChange = nullptr;
    }

    //==============================================================================
    void tick()
    {
        const auto status = host.getStatus();
        presetBar.setStatus (status);
        belt.setLevel (status.level);
        breathCurve.refresh (status.breathDriven ? status.level : 0.0f);
        scope.refresh();

        hub.pollValues();
        oscillators.refresh (status);
        filterEnvView.refresh();
        ampEnvView.refresh();
        updateDimming();

        if (tickCount++ % 8 == 0)
            presetBar.refresh();
    }

    void enterMapMode (int macro)               { hub.setMapMode (macro); }
    void dropSample (int osc, const File& file) { oscillators.loadWaveFile (osc, file); }

    void showMacroTargets (int macro)
    {
        hub.setMapMode (-1);
        const auto chip = getLocalArea (&macroPanel, macroPanel.getChipBounds (macro));
        targetsPopup.open (macro, chip);
    }

    void paint (Graphics& g) override
    {
        const float scale = jlimit (0.25f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());

        if (sceneCache.isNull() || std::abs (scale - sceneCacheScale) > 0.001f)
            rebuildSceneCache (scale);

        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.drawImage (sceneCache, getLocalBounds().toFloat());
    }

    void mouseDown (const MouseEvent&) override
    {
        keyboard.grabKeyboardFocus();
    }

    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress::escapeKey)
        {
            if (targetsPopup.isOpen())
            {
                targetsPopup.close();
                return true;
            }

            if (hub.getMapMode() >= 0)
            {
                hub.setMapMode (-1);
                return true;
            }
        }

        return false;
    }

private:
    // drawn waves may have changed in the celestial view, which does not broadcast while drawing
    void visibilityChanged() override
    {
        if (isVisible())
            changeListenerCallback (nullptr);
    }

    void changeListenerCallback (ChangeBroadcaster*) override
    {
        hub.refresh();
        oscillators.refreshFromHost();
        presetBar.refresh();
    }

    void macroStateChanged()
    {
        macroPanel.refresh();
        banner.setMacro (hub.getMapMode());
        targetsPopup.refresh();
    }

    void updateDimming()
    {
        auto isOn = [] (const std::atomic<float>* v) { return v != nullptr && v->load() >= 0.5f ? 1 : 0; };

        if (const int on = isOn (filterOnValue); on != shownFilterOn)
        {
            shownFilterOn = on;
            filterKnobs.setDimmed (on == 0);
            filterType.setAlpha (on == 0 ? dimmedAlpha : 1.0f);
        }

        if (const int on = isOn (flangerOnValue); on != shownFlangerOn)
        {
            shownFlangerOn = on;
            flangerKnobs.setDimmed (on == 0);
        }

        if (const int on = isOn (delayOnValue); on != shownDelayOn)
        {
            shownDelayOn = on;
            delayKnobs.setDimmed (on == 0);
        }
    }

    void layoutChildren()
    {
        const auto& l = layout;

        presetBar.setBounds (l.presetBar);
        banner.setBounds (l.presetBar.expanded (2, 1));
        macroPanel.setBounds (l.macros);
        oscillators.setBounds (l.oscillators);

        // row 3: title line, a line of menus or a display, then the knobs
        const int subY = l.filter.getY() + 22, subH = 34, knobY = l.filter.getY() + 57, knobH = 68;

        filterOn.setBounds (l.filter.getX() + 4, l.filter.getY(), filterOn.getIdealWidth(), 25);
        filterType.setBounds (l.filter.getX() + 9, subY + 1, 180, subH);
        filterKnobs.setBounds (l.filter.getX() + 8, knobY, l.filter.getWidth() - 16, knobH);

        filterEnvView.setBounds (l.filterEnv.getX() + 9, subY + 2, l.filterEnv.getWidth() - 18, subH - 4);
        filterEnvKnobs.setBounds (l.filterEnv.getX() + 7, knobY, l.filterEnv.getWidth() - 14, knobH);
        ampEnvView.setBounds (l.ampEnv.getX() + 9, subY + 2, l.ampEnv.getWidth() - 18, subH - 4);
        ampEnvKnobs.setBounds (l.ampEnv.getX() + 7, knobY, l.ampEnv.getWidth() - 14, knobH);

        breathSource.setBounds (l.breath.getX() + 6, subY, 138, subH);
        dynamics.setBounds (l.breath.getX() + 147, subY, 104, subH);
        mpeMode.setBounds (l.breath.getX() + 254, subY, 92, subH);
        breathKnobs.setBounds (l.breath.getX() + 8, knobY, 186, knobH);
        breathCurve.setBounds (l.breath.getX() + 202, knobY + 3, l.breath.getWidth() - 212, knobH - 6);

        // row 4: title line, then the knobs
        const int row4Y = l.pitch.getY() + 22;
        glideMode.setBounds (l.pitch.getX() + 8, row4Y + 17, 142, 36);
        pitchKnobs.setBounds (l.pitch.getX() + 154, row4Y, l.pitch.getWidth() - 160, knobH);

        flangerOn.setBounds (l.flanger.getX() + 4, l.flanger.getY(), flangerOn.getIdealWidth(), 34);
        flangerKnobs.setBounds (l.flanger.getX() + 7, row4Y, l.flanger.getWidth() - 14, knobH);
        delayOn.setBounds (l.delay.getX() + 4, l.delay.getY(), delayOn.getIdealWidth(), 34);
        delayKnobs.setBounds (l.delay.getX() + 8, row4Y, l.delay.getWidth() - 16, knobH);

        // the door: master volume and reverb
        master.setBounds (l.door.getX() + 15, l.door.getY() + 30, l.door.getWidth() - 30, 126);
        reverb.setBounds (l.door.getX() + 56, l.door.getY() + 164, 66, 72);

        scope.setBounds (l.scopeWindow);

        const float beltY = (float) l.belt.getCentreY();
        const int beltLeft = roundToInt (scene::bodyLeftAt (beltY)) + 2, beltRight = roundToInt (scene::bodyRightAt (beltY)) - 2;
        belt.setBounds (beltLeft, l.belt.getY(), beltRight - beltLeft, l.belt.getHeight());

        // five octaves (C to C) between the two octave buttons
        const int octaveButtonWidth = 36;
        auto keys = l.keyboard;
        modWheel.setBounds (keys.removeFromLeft (30));
        keysDown.setBounds (keys.removeFromLeft (octaveButtonWidth));
        keysUp.setBounds (keys.removeFromRight (octaveButtonWidth));
        keyboard.setBounds (keys.reduced (2, 0));
        keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
        keyboard.setLowestVisibleKey (36);

        targetsPopup.setBounds (getLocalBounds());
        if (page != nullptr)
            page->setBounds (10, 445, SoundDesignPage::designWidth, SoundDesignPage::designHeight);
    }

    SceneSpec buildSceneSpec() const
    {
        SceneSpec spec;
        spec.layout = layout;

        auto plate = [&spec] (Rectangle<int> bounds, const char* title) -> SceneSpec::Plate&
        {
            SceneSpec::Plate p;
            p.bounds = bounds;
            p.title = title;
            spec.plates.push_back (p);
            return spec.plates.back();
        };

        auto& macros = plate (layout.macros, "MACROS");
        macros.cornerTL = 44.0f;
        macros.titleIndent = 36.0f;
        plate (layout.oscillators, "OSCILLATORS").cornerTR = 44.0f;
        plate (layout.filter, "");
        plate (layout.filterEnv, "FILTER ENVELOPE");
        plate (layout.ampEnv, "AMP ENVELOPE");
        plate (layout.breath, "BREATH & MIDI");
        plate (layout.pitch, "PITCH");
        plate (layout.flanger, "");
        plate (layout.delay, "");

        SceneSpec::Glass glass;
        glass.corner = 18.0f;
        glass.bounds = layout.scopeWindow;
        spec.windows.push_back (glass);

        spec.doorTitle = "OUTPUT";
        return spec;
    }

    void rebuildSceneCache (float scale)
    {
        const int w = jmax (1, roundToInt ((float) design::width * scale)), h = jmax (1, roundToInt ((float) design::height * scale));
        sceneCache = Image (Image::RGB, w, h, false);
        sceneCacheScale = scale;

        Graphics g (sceneCache);
        g.addTransform (AffineTransform::scale ((float) w / (float) design::width, (float) h / (float) design::height));
        scene::paint (g, buildSceneSpec());
    }

    EditorHost& host;
    MacroHub hub;
    UiContext context;
    const Layout layout;

    PresetBar presetBar;
    MacroPanel macroPanel;
    OscillatorBank oscillators;

    LampToggle filterOn;
    ChoiceBox filterType;
    KnobStrip filterKnobs;
    EnvelopeView filterEnvView;
    KnobStrip filterEnvKnobs;
    EnvelopeView ampEnvView;
    KnobStrip ampEnvKnobs;
    ChoiceBox breathSource, dynamics, mpeMode;
    KnobStrip breathKnobs;
    BreathCurveView breathCurve;

    ChoiceBox glideMode;
    KnobStrip pitchKnobs;
    LampToggle flangerOn;
    KnobStrip flangerKnobs;
    LampToggle delayOn;
    KnobStrip delayKnobs;
    ParamKnob reverb, master;

    Scope scope;
    std::unique_ptr<SoundDesignPage> page;

public:
    void setSoundPage (bool visible)        { if (page != nullptr) { page->setVisible (visible); if (visible) page->toFront (false); } }

private:
    BeltMeter belt;
    TrailerKeyboard keyboard;
    TextButton keysDown, keysUp;
    ModWheel modWheel;
    MapBanner banner;
    MacroTargetsPopup targetsPopup;

    std::atomic<float>* filterOnValue = nullptr;
    std::atomic<float>* flangerOnValue = nullptr;
    std::atomic<float>* delayOnValue = nullptr;
    int shownFilterOn = -1, shownFlangerOn = -1, shownDelayOn = -1;
    int tickCount = 0;

    Image sceneCache;
    float sceneCacheScale = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Content)
};

// The small button in the top-right corner that swaps the two faces.
class SkweepyEditor::ViewSwitch : public Button
{
public:
    ViewSwitch() : Button ("View")
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void setShowing (int view)
    {
        showing = view;
        setTooltip (view == EditorHost::trailerView ? "Back to the celestial instrument."
                                                    : "Show the trailer: every control in plain sight, for setting up and troubleshooting.");
        repaint();
    }

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Colours::black.withAlpha (down ? 0.75f : (over ? 0.6f : 0.45f)));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (Colour (0xffffd98a).withAlpha (over ? 1.0f : 0.8f));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        g.setFont (capsFont (9.5f));
        g.drawText (showing == EditorHost::trailerView ? "CELESTIAL" : "TRAILER", r, Justification::centred, false);
    }

private:
    int showing = EditorHost::celestialView;
};

// The button beside it that opens the sound-design page (LFO, tone tools, FM operators) on either face.
class SkweepyEditor::PageSwitch : public Button
{
public:
    PageSwitch() : Button ("Sound design")
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setClickingTogglesState (true);
        setTooltip ("The LFO, Grit, Spread and the FM operators: open or close the sound-design page.");
    }

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        g.setColour (on ? Colour (0xffffd98a).withAlpha (0.9f) : Colours::black.withAlpha (down ? 0.75f : (over ? 0.6f : 0.45f)));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (Colour (0xffffd98a).withAlpha (over ? 1.0f : 0.8f));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        g.setColour (on ? Colours::black : Colour (0xffffd98a));
        g.setFont (capsFont (9.5f));
        g.drawText (on ? "CLOSE" : "FM  LFO", r, Justification::centred, false);
    }
};

struct SkweepyEditor::Impl
{
    explicit Impl (EditorHost& h) : content (h), celestial (h) {}

    TrailerLookAndFeel lookAndFeel;
    Content content;
    CelestialView celestial;
    ViewSwitch viewSwitch;
    PageSwitch pageSwitch;
    TooltipWindow tooltips { &content, 650 };
    TooltipWindow celestialTooltips { &celestial, 650 };
};

//==============================================================================
SkweepyEditor::SkweepyEditor (AudioProcessor& p, EditorHost& h)
    : AudioProcessorEditor (p), host (h)
{
    impl = std::make_unique<Impl> (host);
    setLookAndFeel (&impl->lookAndFeel);
    impl->tooltips.setLookAndFeel (&impl->lookAndFeel);   // the celestial tooltips follow the celestial view's own look
    setOpaque (true);
    addChildComponent (impl->content);
    addChildComponent (impl->celestial);
    addAndMakeVisible (impl->viewSwitch);
    addAndMakeVisible (impl->pageSwitch);
    impl->pageSwitch.onClick = [this]
    {
        const bool open = impl->pageSwitch.getToggleState();
        impl->content.setSoundPage (open);
        impl->celestial.setSoundPage (open);
    };
    impl->viewSwitch.onClick = [this]
    {
        showView (host.getEditorView() == EditorHost::trailerView ? EditorHost::celestialView : EditorHost::trailerView);
    };
    showView (host.getEditorView());

    setResizable (true, true);
    setResizeLimits (roundToInt ((float) design::width * minScale), roundToInt ((float) design::height * minScale),
                     roundToInt ((float) design::width * maxScale), roundToInt ((float) design::height * maxScale));

    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) design::width / (double) design::height);

    const float scale = openingScale (host);
    setSize (roundToInt ((float) design::width * scale), roundToInt ((float) design::height * scale));

    ready = true;
    startTimerHz (30);
}

SkweepyEditor::~SkweepyEditor()
{
    stopTimer();
    impl->tooltips.setLookAndFeel (nullptr);
    impl->celestialTooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
    impl.reset();
}

void SkweepyEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0c0f12));
}

void SkweepyEditor::resized()
{
    if (impl == nullptr)
        return;

    // keep the design aspect ratio whatever size the host gives us
    const float scale = jmin ((float) getWidth() / (float) design::width, (float) getHeight() / (float) design::height);
    const auto transform = AffineTransform::scale (scale)
                               .translated (((float) getWidth() - (float) design::width * scale) * 0.5f,
                                            ((float) getHeight() - (float) design::height * scale) * 0.5f);

    for (auto* view : { static_cast<Component*> (&impl->content), static_cast<Component*> (&impl->celestial) })
    {
        view->setTransform (AffineTransform());
        view->setBounds (0, 0, design::width, design::height);
        view->setTransform (transform);
    }

    // the view switch sits in the top-right corner of the design, over either face
    impl->viewSwitch.setTransform (AffineTransform());
    impl->viewSwitch.setBounds (design::width - 78, 4, 72, 22);
    impl->viewSwitch.setTransform (transform);
    impl->pageSwitch.setTransform (AffineTransform());
    impl->pageSwitch.setBounds (design::width - 78 - 78, 4, 72, 22);
    impl->pageSwitch.setTransform (transform);

    if (ready)
        host.setEditorScale (jlimit (minScale, maxScale, scale));
}

void SkweepyEditor::showView (int view)
{
    view = view == EditorHost::trailerView ? EditorHost::trailerView : EditorHost::celestialView;
    host.setEditorView (view);
    impl->content.setVisible (view == EditorHost::trailerView);
    impl->celestial.setVisible (view == EditorHost::celestialView);
    impl->viewSwitch.setShowing (view);
    impl->viewSwitch.toFront (false);
}

float SkweepyEditor::openingScale (EditorHost& h)
{
    float scale = jlimit (minScale, maxScale, h.getEditorScale());

    // never open taller or wider than the screen (laptops); the user can still enlarge it
    if (const auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const float fits = jmin ((float) area.getHeight() * 0.9f / (float) design::height,
                                 (float) area.getWidth() * 0.95f / (float) design::width);
        if (fits > 0.0f)
            scale = jlimit (minScale, maxScale, jmin (scale, fits));
    }

    // what resized() will see once the size is rounded to whole pixels
    const int w = roundToInt ((float) design::width * scale), hgt = roundToInt ((float) design::height * scale);
    return jmin ((float) w / (float) design::width, (float) hgt / (float) design::height);
}

void SkweepyEditor::timerCallback()
{
    if (isShowing())                // nothing to animate while minimised or hidden by the host
        tick();
}

void SkweepyEditor::tick()
{
    if (impl->content.isVisible())
        impl->content.tick();
    else
        impl->celestial.tick();
}

void SkweepyEditor::previewOpenSoundPage()
{
    impl->pageSwitch.setToggleState (true, sendNotification);
}

void SkweepyEditor::previewShowView (int view)            { showView (view); }

String SkweepyEditor::previewMeasurements() const
{
    const auto m = impl->celestial.measure();
    return "celestial art " + String ((double) m.artBytes / 1.0e6, 1) + " MB + recoloured frames " + String ((double) m.frameBytes / 1.0e6, 1)
         + " MB; worst blend+tint " + String (m.worstCompositeMs, 2) + " ms; worst tick " + String (m.worstTickMs, 2)
         + " ms; first paint waited " + String (m.firstPaintWaitMs, 1) + " ms";
}
void SkweepyEditor::previewRefresh()                      { tick(); }   // the preview's editor is never on screen
void SkweepyEditor::previewEnterMapMode (int macro)       { impl->content.enterMapMode (macro); }
void SkweepyEditor::previewShowMacroTargets (int macro)   { impl->content.showMacroTargets (macro); }
void SkweepyEditor::previewDropSample (int osc, const File& file)
{
    if (impl->content.isVisible())
        impl->content.dropSample (osc, file);
    else
        impl->celestial.dropRecording (osc, file);
}

} // namespace skweepy
