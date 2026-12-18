#include "CelestialView.h"

#include "Being.h"
#include "AngelTouch.h"
#include "CelestialControls.h"
#include "CelestialLookAndFeel.h"
#include "CelestialTopBar.h"
#include "../MacroTargetsPopup.h"
#include "../Scope.h"
#include "../SoundDesignPage.h"
#include "../WavetableView.h"
#include "../SkweepyEditor.h"
#include "../ScreenKeyboard.h"
#include "../ModWheel.h"
#include "../WaveEditor.h"
#include "../EnvelopePanel.h"
#include "../MapPanel.h"

using namespace juce;

namespace skweepy::ui
{

using namespace celestial;

namespace
{
    // Everything is laid out in design units (1240 x 1118); the editor scales the view.
    namespace layout
    {
        struct Spot { float x, y, diameter, halo; };

        // the three beings: oscillator 1 (the tongue, in its golden ring) at the top, the angels either side;
        // the ring rises between the two capsules of the top bar
        const Spot spots[] = { { 620.0f, 250.0f, 500.0f, 281.0f },     // the tongue (art index "eye")
                               { 190.0f, 258.0f, 360.0f, 206.0f },     // ophan, oscillator 2
                               { 1050.0f, 258.0f, 360.0f, 206.0f } };  // seraph, oscillator 3

        const Rectangle<int> leftCapsule (10, 6, 464, 38), rightCapsule (766, 6, 384, 38);

        constexpr int knob = 56, knobW = 62, knobH = knob + 32;
        constexpr int gem = 42;                                       // the orb, then one gem per wave

        // the tongue: its orb, the square wavetable window, and two columns of knobs either side of it
        constexpr int eyeWindow = 236, eyeWindowY = 500, eyeKnobsY = 552;

        // the angels: orb and gems, the square wave window, a row of knobs under it
        const int angelX[] = { 162, 1078 };
        constexpr int angelGemsY = 440, angelWaveY = 488, angelWave = 200, angelKnobsY = 694;

        // each oscillator's envelope grid (under the oscillator: the left angel, the tongue, the right angel)
        constexpr int envY = 790, envW = 400, envH = 160;
        const int envX[] = { 420, 10, 830 };                          // by oscillator: the tongue in the middle

        // two rows of global controls, then the keyboard
        constexpr int rowA = 980, rowB = 1108, captionH = 16;
        constexpr int faderW = 44, smallKnob = 52, macroW = 76;
        constexpr int keysY = 1224;
    }

    struct KnobInfo
    {
        const char* paramId;
        const char* name;
        const char* tooltip;
    };

    // The on-screen keyboard: ivory keys, gold light when pressed, black lacquer with gold edges.
    class CelestialKeyboard : public ScreenKeyboard
    {
    public:
        explicit CelestialKeyboard (MidiKeyboardState& keyboardState) : ScreenKeyboard (keyboardState)
        {
            setColour (whiteNoteColourId, Colour (0xfff6eedd));
            setColour (keySeparatorLineColourId, Colour (0xff9a7a44));
            setColour (shadowColourId, Colours::black.withAlpha (0.35f));
            setColour (textLabelColourId, Colour (0xff8c6a33));
        }

        void drawWhiteNote (int note, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour lineColour, Colour textColour) override
        {
            if (isDown)
            {
                g.setGradientFill (ColourGradient (Colour (0xfffff3cf), 0.0f, area.getY(), Colour (0xffe2b452), 0.0f, area.getBottom(), false));
                g.fillRect (area);
                g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0.0f, area.getY(), Colours::white.withAlpha (0.5f), 0.0f, area.getBottom(), false));
                g.fillRect (area.withTop (area.getBottom() - 10.0f));
            }
            else
            {
                g.setGradientFill (ColourGradient (Colour (0xfffbf6ea), 0.0f, area.getY(), Colour (0xffe3d5b8), 0.0f, area.getBottom(), false));
                g.fillRect (area);

                if (isOver)
                {
                    g.setColour (colour::gold.withAlpha (0.18f));
                    g.fillRect (area);
                }

                g.setColour (Colours::white.withAlpha (0.65f));
                g.fillRect (area.withTrimmedLeft (1.0f).withWidth (1.0f));
            }

            const auto text = getWhiteNoteText (note);

            if (text.isNotEmpty())
            {
                g.setColour (textColour);
                g.setFont (serif (11.0f, true));
                g.drawText (text, area.withTrimmedBottom (4.0f), Justification::centredBottom, false);
            }

            g.setColour (lineColour.withAlpha (0.75f));
            g.fillRect (area.withWidth (1.0f));

            if (note == getRangeEnd())
                g.fillRect (area.withLeft (area.getRight() - 1.0f));
        }

        void drawBlackNote (int, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour) override
        {
            g.setColour (Colour (0xff0a0812));
            g.fillRoundedRectangle (area.withTop (area.getY() - 4.0f), 2.5f);

            const auto top = area.reduced (2.0f, 0.0f).withTrimmedBottom (isDown ? 2.0f : 5.0f);

            if (isDown)
                g.setGradientFill (ColourGradient (Colour (0xffb8862e), 0.0f, top.getY(), Colour (0xffffdf8a), 0.0f, top.getBottom(), false));
            else
                g.setGradientFill (ColourGradient (Colour (0xff1c1726), 0.0f, top.getY(), Colour (isOver ? 0xff4a3f52 : 0xff3a3242), 0.0f, top.getBottom(), false));

            g.fillRoundedRectangle (top.withTop (top.getY() - 4.0f), 2.0f);

            // a fine gold edge on the front of the key
            g.setColour (colour::gold.withAlpha (isDown ? 0.9f : 0.55f));
            g.fillRect (top.withTop (top.getBottom() - 1.2f).reduced (1.0f, 0.0f));
        }
    };

    // Across the top while a macro is being mapped: what to do, and Done.
    class MapBanner : public Component
    {
    public:
        MapBanner()
        {
            done.setButtonText ("Done");
            done.setTooltip ("Finish mapping this macro.");
            makeUnfocusable (done);
            addAndMakeVisible (done);
        }

        void setMacro (int m)
        {
            macro = m;
            repaint();
        }

        void resized() override
        {
            done.setBounds (getWidth() - 84, 6, 76, getHeight() - 12);
        }

        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            const auto c = palette::macro (jmax (0, macro));
            g.setColour (colour::night.withAlpha (0.92f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (c.withAlpha (0.35f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (c.brighter (0.4f));
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
            drawShadowedText (g, "Mapping Macro " + String (macro + 1) + ": click the knobs it should move (click again to unmap)",
                              r.withTrimmedLeft (20.0f).withTrimmedRight (92.0f), Justification::centredLeft, serif (15.0f, true), colour::ivory, 0.9f);
        }

        TextButton done;

    private:
        int macro = 0;
    };

    float smoothToward (float current, float target, float up, float down, float seconds)
    {
        return current + (target - current) * jmin (1.0f, (target > current ? up : down) * seconds);
    }
}

//==============================================================================
struct CelestialView::Parts
{
    // one oscillator: its being, orb, gems, window and knobs
    struct Osc
    {
        std::unique_ptr<Being> being;
        std::unique_ptr<AngelTouch> touch;               // its eyes, wings, rings, tongue... played by touch
        std::unique_ptr<OrbSwitch> power;
        std::unique_ptr<WaveGems> gems;                  // the angels
        std::unique_ptr<WaveEditor> waveEditor;          // the angels
        std::unique_ptr<FilmKnob> level, pitch, fine, spread;
        std::atomic<float>* onParam = nullptr;
        std::atomic<float>* waveParam = nullptr;
        std::atomic<float>* levelParam = nullptr;
        int shownWave = -1, shownOn = -1;
        EditorHost::WaveShape shownDrawn {};
    };

    struct Caption
    {
        String text;
        Rectangle<float> area;
    };

    explicit Parts (EditorHost& h)
        : host (h),
          hub (h, h.getParameters()),
          context { h, h.getParameters(), hub },
          topBar (context),
          table (context),
          filterOn (context, art, id::filterOn, {}, "Filter on/off. Off lets the oscillators through untouched."),
          flangerOn (context, art, id::flangerOn, {}, "Flanger on/off: a sweeping, jet-like shimmer."),
          delayOn (context, art, id::delayOn, {}, "Delay on/off: echoes of what you play."),
          reverb (context, art, id::reverb, "Reverb", "Reverb amount: places the sound in a room.", layout::knob),
          master (context, art, id::gain, "Master", "Master volume of the whole instrument.", 58),
          keyboard (h.getKeyboardState()),
          modWheel (*h.getParameters().getParameter (id::modWheel), [&h] { return h.getStatus().modWheel; },
                    { Colour (0xff0b0a0e), Colour (0xff17141c), Colour (0xff4a3f2a), Colour (0xff070609), Colour (0xffe9c46a), Colour (0xffe9d9a8) }),
          targetsPopup (context)
    {
    }

    EditorHost& host;
    ArtLoader art;                                       // first in, last out: every control draws with it
    MacroHub hub;
    UiContext context;

    CelestialTopBar topBar;
    std::array<Osc, (size_t) numOscillators> oscs;
    WavetableView table;                                 // the tongue's square window
    std::vector<std::unique_ptr<FilmKnob>> tableKnobs;   // Position, Voices

    OrbSwitch filterOn;
    ComboBox filterType, glideMode;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> filterTypeAttachment, glideModeAttachment;
    std::vector<std::unique_ptr<FilmKnob>> filterKnobs, pitchKnobs, sharedKnobs, flangerKnobs, delayKnobs;
    std::vector<std::unique_ptr<GoldFader>> ampEnv;
    std::vector<std::unique_ptr<FilmKnob>> envKnobs;                          // each envelope's Amount
    std::array<std::unique_ptr<EnvelopePanel>, (size_t) numOscillators> envPanels;
    OrbSwitch flangerOn, delayOn;
    FilmKnob reverb, master;
    std::vector<std::unique_ptr<MacroKnob>> macros;

    CelestialKeyboard keyboard;
    TextButton keysDown, keysUp;
    ModWheel modWheel;

    std::vector<FilmKnob*> allKnobs;
    std::unique_ptr<SoundDesignPage> page;
    Scope* scope = nullptr;                              // on the sound page
    BreathCurveView* breathCurve = nullptr;
    MacroTargetsPopup targetsPopup;
    MapBanner banner;                                    // while a macro is being mapped
    int shownMapMode = -2;
    struct BoundMenu : ComboBox { std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> attachment; };
    std::vector<Caption> captions;

    std::atomic<float>* filterOnValue = nullptr;
    std::atomic<float>* flangerOnValue = nullptr;
    std::atomic<float>* delayOnValue = nullptr;
    int shownFilterOn = -1, shownFlangerOn = -1, shownDelayOn = -1;

    int shownTable = -1;
    float shownPosition = -1.0f;

    float breath = 0.0f;
    double lastTick = 0.0;
    int tickCount = 0;
    bool ready = false, everPainted = false;
    float paintedScale = 0.0f, requestedScale = 0.0f, lastSeenScale = 0.0f;
    int scaleSettleTicks = 0;

    double worstTickMs = 0.0, firstPaintWaitMs = 0.0;
    // the beings' animation (see animate): what tick() decided they show, and the cadence
    std::array<Being::State, (size_t) numOscillators> states {};
    bool statesReady = false, halfRate = false;
    double lastAnimate = 0.0, lastVBlank = 0.0, frameCost = 0.0;

    // asks for the background and the beings' frames at this many pixels per design unit
    void requestArt (float scale);
};

//==============================================================================
CelestialView::CelestialView (EditorHost& h)
    : host (h),
      lookAndFeel (std::make_unique<CelestialLookAndFeel>()),
      parts (std::make_unique<Parts> (h))
{
    setOpaque (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    setLookAndFeel (lookAndFeel.get());

    auto& p = *parts;
    auto& params = h.getParameters();

    // ---- the beings, behind everything --------------------------------------------------------------
    const char* beingTips[] = { "Oscillator 1: the All-Tasting Tongue, a wavetable synth with up to four voices.",
                                "Oscillator 2: the Ophan, wheels within wheels.",
                                "Oscillator 3: the Seraph, six wings." };

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const auto& spot = layout::spots[i];
        o.being = std::make_unique<Being> (i, beingTips[i], spot.diameter, spot.halo);
        o.onParam = params.getRawParameterValue (oscParam (i, "On"));
        o.waveParam = i > 0 ? params.getRawParameterValue (oscParam (i, "Wave")) : nullptr;
        o.levelParam = params.getRawParameterValue (oscParam (i, "Level"));
        addAndMakeVisible (*o.being);
        o.touch = std::make_unique<AngelTouch> (p.context, i, spot.diameter);
        addAndMakeVisible (*o.touch);
    }

    // ---- the oscillators' own controls ----------------------------------------------------------------
    const auto windowLook = [] (Graphics& g, Rectangle<float> r) { drawGlass (g, r, 10.0f, 1.0f); };

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const String n (i + 1);

        o.power = std::make_unique<OrbSwitch> (p.context, p.art, oscParam (i, "On"), String(), "Oscillator " + n + " on/off.");
        o.level = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Level"), "Level", "Oscillator " + n + " volume in the mix.", layout::knob);
        o.pitch = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Semis"), "Pitch",
                                              "Oscillator " + n + " pitch offset in semitones. +12 is an octave up, +7 a fifth.", layout::knob);
        o.fine = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Detune"), "Fine",
                                             "Oscillator " + n + " fine tuning in cents. Detune two oscillators slightly against each other for a fatter sound.", layout::knob);
        o.spread = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Spread"), i == 0 ? "Detune" : "Spread",
                                               i == 0 ? String ("How far apart the wavetable voices are tuned, in cents: a little is chorus, a lot is a wide supersaw. "
                                                                "Needs two or more Voices.")
                                                      : "Gives oscillator " + n + " a detuned twin, in cents, for width.", layout::knob);

        for (auto* c : std::initializer_list<Component*> { o.power.get(), o.level.get(), o.pitch.get(), o.fine.get(), o.spread.get() })
            addAndMakeVisible (c);

        p.allKnobs.insert (p.allKnobs.end(), { o.level.get(), o.pitch.get(), o.fine.get(), o.spread.get() });

        if (i == 0)
            continue;

        // the angels: wave gems and the square wave window (with its shape tool)
        o.gems = std::make_unique<WaveGems> (p.context, i, std::vector<int> { wave::sine, wave::triangle, wave::saw, wave::square, wave::custom });
        setMapParam (*o.gems, oscParam (i, "Wave"));           // MAP: the row of gems is the oscillator's wave
        addAndMakeVisible (*o.gems);

        o.waveEditor = std::make_unique<WaveEditor> (p.context, i);
        WaveEditor::Look look;
        look.drawWindow = windowLook;
        look.traceColour = [i] (int w) { return waveColour (colourwayOf (i, w)).interpolatedWith (Colours::white, 0.15f); };
        look.text = colour::ivory;
        look.textDim = colour::gold.withSaturation (0.35f);
        look.accent = colour::goldLight;
        o.waveEditor->setLook (look);
        addAndMakeVisible (*o.waveEditor);
    }

    // ---- the tongue: the wavetable window and its knobs ---------------------------------------------------
    {
        WavetableView::Look look;
        look.drawWindow = windowLook;
        look.trace = waveColour (wave::wavetable).interpolatedWith (colour::goldLight, 0.35f);
        look.text = colour::ivory;
        look.textDim = colour::gold.withSaturation (0.35f);
        look.accent = colour::goldLight;
        look.font = [] (float height, bool bold) { return serif (height + 1.0f, bold); };
        p.table.setLook (look);
        setMapParam (p.table, id::osc1Position);                // MAP: dragging in the window moves Position
        setMapParam (p.table.getShapeTool(), {});               // (its library button is no parameter's)
        addAndMakeVisible (p.table);

        const KnobInfo infos[] = {
            { id::osc1Position, "Position", "Where in the wavetable oscillator 1 plays: from the first frame to the last. You can also drag in the window. "
                                            "Set one of its envelopes to Position to move through the table on every note." },
            { id::osc1Voices,   "Voices",   "How many voices oscillator 1 stacks: 1 to 4, spread apart by Detune." } };

        for (const auto& info : infos)
        {
            p.tableKnobs.push_back (std::make_unique<FilmKnob> (p.context, p.art, info.paramId, info.name, info.tooltip, layout::knob));
            p.allKnobs.push_back (p.tableKnobs.back().get());
            addAndMakeVisible (*p.tableKnobs.back());
        }
    }

    // ---- filter, envelopes, pitch, shared oscillator knobs, effects, macros, master -------------------------
    auto makeKnobs = [&p] (std::vector<std::unique_ptr<FilmKnob>>& into, std::initializer_list<KnobInfo> infos, int size)
    {
        for (const auto& info : infos)
        {
            into.push_back (std::make_unique<FilmKnob> (p.context, p.art, info.paramId, info.name, info.tooltip, size));
            p.allKnobs.push_back (into.back().get());
        }
    };

    makeKnobs (p.filterKnobs, { { id::cutoff, "Cutoff", "Filter cutoff. Breath, key tracking and each oscillator's Cutoff envelopes move it from here "
                                                         "(every oscillator has its own filter)." },
                                { id::resonance, "Reso", "Resonance: emphasis right at the cutoff. High settings whistle and sing." },
                                { id::drive, "Drive", "Pushes the sound harder into the filter for a thicker, grittier tone." },
                                { id::keyTrack, "Key Trk", "Key tracking: how much the cutoff follows the notes you play, so high notes stay bright." },
                                { id::breathCutoff, "Breath", "How much blowing harder opens the filter." } }, layout::knob);
    makeKnobs (p.pitchKnobs, { { id::glide, "Glide", "Glide time: how long the pitch takes to slide from one note to the next." },
                               { id::bendRange, "Bend", "Pitch bend range, in semitones, for the bend sensor or wheel." },
                               { id::vibRate, "Vib Rate", "Vibrato speed." },
                               { id::vibDepth, "Vib Depth", "Vibrato depth at full mod wheel or lip sensor, in cents (100 ct = one semitone)." } }, layout::knob);
    makeKnobs (p.sharedKnobs, { { id::pulseWidth, "Pulse W", "Pulse width of the Square wave. 50 % is a pure square; towards either end it gets thinner and more nasal." },
                                { id::noiseLevel, "Noise", "Mixes breathy noise in with the oscillators." },
                                { id::octave, "Octave", "Shifts the whole instrument up or down by octaves." } }, layout::knob);
    makeKnobs (p.flangerKnobs, { { id::flangerRate, "Rate", "How fast the flanger sweeps." },
                                 { id::flangerDepth, "Depth", "How wide the flanger sweeps." },
                                 { id::flangerFeedback, "Fdbk", "Flanger feedback. Further from zero is more metallic; negative values sound hollow." },
                                 { id::flangerMix, "Mix", "Balance between the dry sound and the flanged sound." } }, layout::knob);
    makeKnobs (p.delayKnobs, { { id::delayTime, "Time", "Time between echoes." },
                               { id::delayFeedback, "Fdbk", "How many times the echo repeats." },
                               { id::delayMix, "Mix", "How loud the echoes are against the dry sound." } }, layout::knob);
    p.allKnobs.push_back (&p.reverb);
    p.allKnobs.push_back (&p.master);

    auto makeFaders = [&p] (std::vector<std::unique_ptr<GoldFader>>& into, std::initializer_list<KnobInfo> infos)
    {
        for (const auto& info : infos)
            into.push_back (std::make_unique<GoldFader> (p.context, p.art, info.paramId, info.name, info.tooltip));
    };

    // each oscillator's four grid envelopes: the panel, and an Amount knob per envelope (it shows the chosen one's)
    for (int i = 0; i < numOscillators; ++i)
    {
        std::array<Component*, numEnvelopes> amounts {};
        for (int e = 0; e < numEnvelopes; ++e)
        {
            p.envKnobs.push_back (std::make_unique<FilmKnob> (p.context, p.art, envParam (i, e, "Amount"), "Amount",
                                                              "How far envelope " + String (e + 1) + " moves what its menu says, and which way "
                                                              "(negative: upside down). Cutoff: up to 6 octaves; Pitch: up to 2 octaves.", layout::knob));
            p.allKnobs.push_back (p.envKnobs.back().get());
            amounts[(size_t) e] = p.envKnobs.back().get();
        }
        p.envPanels[(size_t) i] = std::make_unique<EnvelopePanel> (p.context, i, amounts);
        EnvelopePanel::Look look;
        look.grid.drawWindow = windowLook;
        look.grid.font = [] (float height, bool bold) { return serif (height + 1.0f, bold); };
        look.grid.text = colour::ivory;
        look.grid.textDim = colour::gold.withSaturation (0.35f);
        look.grid.grid = colour::gold;
        look.colours = { colour::goldLight, Colour (0xff8fd3ff), Colour (0xfff2a0b6), Colour (0xff9fe3b0) };
        p.envPanels[(size_t) i]->setLook (look);
        addAndMakeVisible (*p.envPanels[(size_t) i]);
    }
    makeFaders (p.ampEnv, { { id::ampAttack, "Att", "Amp attack: how quickly a note fades in." },
                            { id::ampDecay, "Dec", "Amp decay: how quickly the note falls to its sustain level." },
                            { id::ampSustain, "Sus", "Amp sustain: how loud a held note stays." },
                            { id::ampRelease, "Rel", "Amp release: how long the note rings on after you let go." } });

    auto setUpChoice = [&params] (ComboBox& box, const String& paramId, const String& tooltip,
                                  std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& attachment)
    {
        if (auto* choice = dynamic_cast<AudioParameterChoice*> (params.getParameter (paramId)))
            box.addItemList (choice->choices, 1);

        box.setTooltip (tooltip);
        box.setJustificationType (Justification::centredLeft);
        makeUnfocusable (box);

        if (params.getParameter (paramId) != nullptr)
            attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (params, paramId, box);
    };

    setUpChoice (p.filterType, id::filterType,
                 "Filter type. Ladder 24 dB is the fat classic low-pass; Low-pass 12 dB is gentler; Band-pass, High-pass and Notch carve out other parts of the tone.",
                 p.filterTypeAttachment);
    setUpChoice (p.glideMode, id::glideMode,
                 "When notes glide. Controller: only when your instrument asks for it (bite / CC5 + CC65). Legato: between overlapping notes. Always: every note.",
                 p.glideModeAttachment);

    for (int i = 0; i < numMacros; ++i)
    {
        p.macros.push_back (std::make_unique<MacroKnob> (p.context, p.art, i, layout::smallKnob));
        p.macros.back()->onShowTargets = [this] (int macro, Rectangle<int> chip)
        {
            parts->context.macros.setMapMode (-1);
            parts->targetsPopup.open (macro, chip);
        };
    }

    for (auto& k : p.filterKnobs)   addAndMakeVisible (*k);
    for (auto& k : p.pitchKnobs)    addAndMakeVisible (*k);
    for (auto& k : p.sharedKnobs)   addAndMakeVisible (*k);
    for (auto& k : p.flangerKnobs)  addAndMakeVisible (*k);
    for (auto& k : p.delayKnobs)    addAndMakeVisible (*k);
    for (auto& f : p.ampEnv)        addAndMakeVisible (*f);
    for (auto& m : p.macros)        addAndMakeVisible (*m);

    for (auto* c : std::initializer_list<Component*> { &p.filterOn, &p.filterType, &p.glideMode, &p.flangerOn, &p.delayOn,
                                                       &p.reverb, &p.master, &p.keyboard, &p.modWheel })
        addAndMakeVisible (c);
    setMapParam (p.modWheel, id::modWheel);                     // MAP: the wheel is drawn by hand, so it names its parameter

    auto setUpOctaveButton = [this] (TextButton& b, const char* glyph, const char* tip, int direction)
    {
        b.getProperties().set (ui::props::glyph, glyph);
        b.setTooltip (tip);
        b.onClick = [this, direction] { parts->keyboard.shiftOctave (direction); };
        makeUnfocusable (b);
        addAndMakeVisible (b);
    };

    setUpOctaveButton (p.keysDown, "prev", "Slide the on-screen keyboard down an octave.", -1);
    setUpOctaveButton (p.keysUp, "next", "Slide the on-screen keyboard up an octave.", 1);

    addAndMakeVisible (p.topBar);

    p.filterOnValue = params.getRawParameterValue (id::filterOn);
    p.flangerOnValue = params.getRawParameterValue (id::flangerOn);
    p.delayOnValue = params.getRawParameterValue (id::delayOn);

    // ---- artwork: start decoding now, at the size we expect to be drawn at --------------------------------
    float guess = SkweepyEditor::openingScale (host);          // the same size the editor is about to open at
    if (const auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        guess *= (float) display->scale;

    // ---- the sound-design page: LFO, tone tools, FM operators (hidden until asked for) ------------------------
    {
        SoundDesignPage::Kit kit;
        kit.knob = [&p] (const String& paramId, const String& name, const String& tip, int size) -> std::unique_ptr<Component>
        {
            if (p.context.params.getParameter (paramId) == nullptr) return {};
            auto k = std::make_unique<FilmKnob> (p.context, p.art, paramId, name, tip, size);
            p.allKnobs.push_back (k.get());
            return k;
        };
        kit.toggle = [&p] (const String& paramId, const String& name, const String& tip) -> std::unique_ptr<Component>
        {
            if (p.context.params.getParameter (paramId) == nullptr) return {};
            return std::make_unique<OrbSwitch> (p.context, p.art, paramId, name, tip);
        };
        kit.menu = [&params] (const String& paramId, const String& tip) -> std::unique_ptr<Component>
        {
            auto* choice = dynamic_cast<AudioParameterChoice*> (params.getParameter (paramId));
            if (choice == nullptr) return {};
            auto box = std::make_unique<Parts::BoundMenu>();
            box->addItemList (choice->choices, 1);
            box->setTooltip (tip);
            box->setJustificationType (Justification::centredLeft);
            box->setWantsKeyboardFocus (false);
            box->attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (params, paramId, *box);
            return box;
        };
        kit.background = [] (Graphics& g, Rectangle<float> r)
        {
            g.setColour (colour::night.withAlpha (0.93f));
            g.fillRoundedRectangle (r.reduced (1.0f), 14.0f);
            drawGlass (g, r.reduced (1.0f), 14.0f, 1.0f);
        };
        kit.label = [] (Graphics& g, const String& text, Rectangle<float> r, bool heading)
        {
            g.setColour (heading ? colour::goldLight : colour::ivoryDim);
            g.setFont (heading ? caps (12.0f, 0.18f) : serif (12.5f));
            if (heading) g.drawText (text, r, Justification::centredLeft, false);
            else g.drawFittedText (text, r.toNearestInt(), Justification::topLeft, 6, 0.9f);
        };
        kit.knobHeight = [] (int size) { return FilmKnob::heightFor (size); };
        kit.display = [&p, &h] (const String& name) -> std::unique_ptr<Component>
        {
            if (name == "scope")
            {
                auto scope = std::make_unique<Scope> (h);
                p.scope = scope.get();
                return scope;
            }

            if (name == "breathCurve")
            {
                auto curve = std::make_unique<BreathCurveView> (h.getParameters());
                curve->setTooltip ("Breath response: across is how hard you blow, up is how far the sound opens. The dot is your breath now.");
                p.breathCurve = curve.get();
                return curve;
            }

            return {};
        };
        p.page = std::make_unique<SoundDesignPage> (std::move (kit));
        addChildComponent (*p.page);
    }

    // ---- macro mapping: the banner's Done, and the list of what a macro moves ----------------------------------
    p.banner.done.onClick = [this] { parts->context.macros.setMapMode (-1); };
    addChildComponent (p.banner);
    addChildComponent (p.targetsPopup);
    p.hub.onChange = [this] { mapModeChanged(); };

    p.ready = true;
    setSize (design::width, design::height);
    resized();
    p.art.requestSprites();
    p.requestArt (guess);

    host.getContentBroadcaster().addChangeListener (this);

    vblank = std::make_unique<VBlankAttachment> (this, [this] { animate (true); });
}

CelestialView::~CelestialView()
{
    vblank.reset();
    host.getContentBroadcaster().removeChangeListener (this);
    parts.reset();
    setLookAndFeel (nullptr);
}

//==============================================================================
namespace
{
    // the background's soft shading: pools of shade behind the controls so they read on the clouds
    ArtLoader::Decorator makeDecorator (std::vector<Rectangle<float>> pools)
    {
        return [pools] (Graphics& g)
        {
            const float w = (float) design::width, h = (float) design::height;

            // a gentle darkening towards the bottom, where the controls live
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, 560.0f, Colours::black.withAlpha (0.42f), 0.0f, 900.0f, false));
            g.fillRect (0.0f, 560.0f, w, h - 560.0f);

            for (const auto& r : pools)
            {
                const auto c = r.getCentre();
                ColourGradient pool (Colours::black.withAlpha (0.42f), c.x, c.y, Colours::black.withAlpha (0.0f),
                                     c.x + r.getWidth() * 0.5f, c.y, true);
                pool.addColour (0.55, Colours::black.withAlpha (0.28f));
                Graphics::ScopedSaveState state (g);
                g.setGradientFill (pool);
                g.addTransform (AffineTransform::scale (1.0f, r.getHeight() / r.getWidth(), c.x, c.y));
                g.fillEllipse (Rectangle<float> (r.getWidth(), r.getWidth()).withCentre (c));
            }

            // a soft vignette at the sides
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.3f), 0.0f, 0.0f, Colours::black.withAlpha (0.0f), 120.0f, 0.0f, false));
            g.fillRect (0.0f, 0.0f, 120.0f, h);
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.3f), w, 0.0f, Colours::black.withAlpha (0.0f), w - 120.0f, 0.0f, false));
            g.fillRect (w - 120.0f, 0.0f, 120.0f, h);
        };
    }
}

void CelestialView::Parts::requestArt (float s)
{
    std::vector<Rectangle<float>> pools;

    for (const auto& o : oscs)
    {
        pools.push_back (o.level->getBounds().getUnion (o.fine->getBounds()).toFloat().expanded (36.0f, 20.0f));
        pools.push_back ((o.gems != nullptr ? o.power->getBounds().getUnion (o.gems->getBounds()) : o.power->getBounds()).toFloat().expanded (40.0f, 16.0f));
    }

    pools.push_back (oscs[0].level->getBounds().getUnion (oscs[0].spread->getBounds()).toFloat().expanded (28.0f, 18.0f));
    for (auto& k : tableKnobs)
        pools.push_back (k->getBounds().toFloat().expanded (28.0f, 18.0f));
    pools.push_back (table.getBounds().toFloat().expanded (50.0f, 30.0f));

    for (const auto& o : oscs)
        if (o.waveEditor != nullptr)
            pools.push_back (o.waveEditor->getBounds().toFloat().expanded (44.0f, 30.0f));

    art.requestSky (jmin (s, 2.0f), makeDecorator (pools));

    for (int i = 0; i < numOscillators; ++i)
    {
        const int native = art.nativeCell (i);
        int cell = roundToInt (layout::spots[i].diameter * s);
        if (native > 0)
            cell = jmin (cell, native);
        art.requestBeing (i, cell);
    }

    requestedScale = s;
}

//==============================================================================
void CelestialView::setSoundPage (bool visible)
{
    if (parts != nullptr && parts->page != nullptr)
    {
        parts->page->setVisible (visible);
        if (visible) parts->page->toFront (false);
    }
}

bool CelestialView::isSoundPageVisible() const
{
    return parts != nullptr && parts->page != nullptr && parts->page->isVisible();
}

void CelestialView::resized()
{
    if (parts == nullptr || ! parts->ready)
        return;

    auto& p = *parts;
    p.captions.clear();

    p.topBar.setBounds (getLocalBounds().withHeight (52));
    if (p.page != nullptr)
        p.page->setBounds (10, layout::keysY - 8 - SoundDesignPage::designHeight, SoundDesignPage::designWidth, SoundDesignPage::designHeight);   // down to the keyboard
    p.targetsPopup.setBounds (getLocalBounds());
    p.banner.setBounds (design::width / 2 - 330, 58, 660, 40);
    p.topBar.setCapsules (layout::leftCapsule, layout::rightCapsule);

    // ---- beings and their own controls --------------------------------------------------------------
    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const auto& s = layout::spots[i];
        o.being->setBounds (Rectangle<float> (s.halo * 2.0f, s.halo * 2.0f).withCentre ({ s.x, s.y }).getSmallestIntegerContainer());
        o.touch->setBounds (o.being->getBounds());

        if (i == 0)
        {
            // the tongue: the square window under the ring, its orb at the window's upper left, knobs either side
            const auto window = Rectangle<int> (roundToInt (s.x) - layout::eyeWindow / 2, layout::eyeWindowY, layout::eyeWindow, layout::eyeWindow);
            p.table.setBounds (window);
            o.power->setBounds (window.getX() - 8 - layout::gem, window.getY() - 6, layout::gem, layout::gem);

            const int lx = window.getX() - 8 - 2 * layout::knobW, rx = window.getRight() + 8;
            const int y1 = layout::eyeKnobsY, y2 = layout::eyeKnobsY + layout::knobH + 4;
            o.level->setBounds (lx, y1, layout::knobW, layout::knobH);
            o.pitch->setBounds (lx + layout::knobW, y1, layout::knobW, layout::knobH);
            o.fine->setBounds (lx, y2, layout::knobW, layout::knobH);
            o.spread->setBounds (lx + layout::knobW, y2, layout::knobW, layout::knobH);
            p.tableKnobs[0]->setBounds (rx, y1, layout::knobW, layout::knobH);                    // Position
            p.tableKnobs[1]->setBounds (rx, y2, layout::knobW, layout::knobH);                    // Voices
            continue;
        }

        const int cx = layout::angelX[i - 1];
        const int numGems = 5;
        const int gx = cx - (layout::gem + 8 + numGems * layout::gem) / 2;
        o.power->setBounds (gx, layout::angelGemsY, layout::gem, layout::gem);
        o.gems->setBounds (gx + layout::gem + 8, layout::angelGemsY, numGems * layout::gem, layout::gem);
        o.waveEditor->setBounds (cx - layout::angelWave / 2, layout::angelWaveY, layout::angelWave, layout::angelWave);

        int x = cx - 2 * layout::knobW;
        for (auto* k : { o.level.get(), o.pitch.get(), o.fine.get(), o.spread.get() })
        {
            k->setBounds (x, layout::angelKnobsY, layout::knobW, layout::knobH);
            x += layout::knobW;
        }
    }

    // ---- the two rows of global controls ------------------------------------------------------------
    auto caption = [&p] (const String& text, Rectangle<int> area)
    {
        p.captions.push_back ({ text, area.toFloat() });
    };

    // ---- each oscillator's envelopes, under it ---------------------------------------------------------
    const char* romans[] = { "I", "II", "III" };
    for (int i = 0; i < numOscillators; ++i)
    {
        const auto area = Rectangle<int> (layout::envX[i], layout::envY, layout::envW, layout::envH + layout::captionH + 2);
        caption (String (romans[i]) + "  ENVELOPES", area.withHeight (layout::captionH));
        p.envPanels[(size_t) i]->setBounds (area.withTrimmedTop (layout::captionH + 2));
    }

    auto placeRow = [] (int y, int height, std::vector<std::pair<int, std::function<void (Rectangle<int>)>>> groups, int gap)
    {
        int total = gap * ((int) groups.size() - 1);
        for (const auto& grp : groups)
            total += grp.first;

        int x = (design::width - total) / 2;

        for (const auto& grp : groups)
        {
            grp.second (Rectangle<int> (x, y, grp.first, height));
            x += grp.first + gap;
        }
    };

    const int kw = 60, contentY = layout::captionH + 2;

    auto knobRow = [kw, contentY] (Rectangle<int> area, const std::vector<std::unique_ptr<FilmKnob>>& knobs)
    {
        int x = area.getX();
        for (auto& k : knobs)
        {
            k->setBounds (x, area.getY() + contentY + 2, kw, layout::knobH);
            x += kw;
        }
    };

    placeRow (layout::rowA, 110,
              { { 116 + 6 * kw, [&] (Rectangle<int> r)
                  {
                      caption ("FILTER", r.withHeight (layout::captionH));
                      p.filterOn.setBounds (r.getX() + 36, r.getY() + contentY + 4, 44, 44);
                      p.filterType.setBounds (r.getX() + 2, r.getY() + contentY + 54, 108, 32);
                      knobRow (r.withTrimmedLeft (116), p.filterKnobs);
                  } },
                { 4 * layout::faderW, [&] (Rectangle<int> r)
                  {
                      caption ("AMP ENV", r.withHeight (layout::captionH));
                      for (size_t i = 0; i < p.ampEnv.size(); ++i)
                          p.ampEnv[i]->setBounds (r.getX() + (int) i * layout::faderW, r.getY() + contentY, layout::faderW, 92);
                  } },
                { 4 * layout::macroW, [&] (Rectangle<int> r)
                  {
                      caption ("MACROS", r.withHeight (layout::captionH));
                      for (size_t i = 0; i < p.macros.size(); ++i)
                          p.macros[i]->setBounds (r.getX() + (int) i * layout::macroW, r.getY() + contentY, layout::macroW,
                                                  MacroKnob::heightFor (layout::smallKnob));
                  } } },
              16);

    placeRow (layout::rowB, 110,
              { { 116 + 4 * kw, [&] (Rectangle<int> r)
                  {
                      caption ("PITCH", r.withHeight (layout::captionH));
                      p.glideMode.setBounds (r.getX() + 2, r.getY() + contentY + 28, 108, 32);
                      knobRow (r.withTrimmedLeft (116), p.pitchKnobs);
                  } },
                { 3 * kw, [&] (Rectangle<int> r)
                  {
                      caption ("ALL OSCILLATORS", r.withHeight (layout::captionH));
                      knobRow (r, p.sharedKnobs);
                  } },
                { 48 + 4 * kw, [&] (Rectangle<int> r)
                  {
                      caption ("FLANGER", r.withHeight (layout::captionH));
                      p.flangerOn.setBounds (r.getX(), r.getY() + contentY + 22, 44, 44);
                      knobRow (r.withTrimmedLeft (48), p.flangerKnobs);
                  } },
                { 48 + 3 * kw, [&] (Rectangle<int> r)
                  {
                      caption ("DELAY", r.withHeight (layout::captionH));
                      p.delayOn.setBounds (r.getX(), r.getY() + contentY + 22, 44, 44);
                      knobRow (r.withTrimmedLeft (48), p.delayKnobs);
                  } },
                { kw, [&] (Rectangle<int> r)
                  {
                      p.reverb.setBounds (r.getX(), r.getY() + contentY + 2, kw, layout::knobH);
                  } } },
              24);

    // ---- master and the keyboard ---------------------------------------------------------------------
    p.master.setBounds (8, design::height - FilmKnob::heightFor (58) - 2, 100, FilmKnob::heightFor (58));

    auto keys = Rectangle<int> (114, layout::keysY, design::width - 114 - 6, design::height - layout::keysY - 2);
    p.modWheel.setBounds (keys.removeFromLeft (30));
    p.keysDown.setBounds (keys.removeFromLeft (32));
    p.keysUp.setBounds (keys.removeFromRight (32));
    p.keyboard.setBounds (keys.reduced (3, 0));
    p.keyboard.setKeyWidth ((float) p.keyboard.getWidth() / 36.0f);
    p.keyboard.setLowestVisibleKey (36);
}

//==============================================================================
void CelestialView::paint (Graphics& g)
{
    auto& p = *parts;
    const float scale = jlimit (0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    p.paintedScale = scale;

    if (! p.everPainted)
    {
        // the very first paint waits a moment for the artwork (decoded on background threads since the view was made);
        // what is not ready yet arrives through tick(). Drawn into an image off screen (a snapshot), it waits for all
        // of it, at the scale it is really drawn at.
        p.everPainted = true;
        const bool onScreen = getPeer() != nullptr;

        if (! onScreen)
            p.requestArt (scale);

        const auto start = Time::getMillisecondCounterHiRes();
        p.art.waitForPending (onScreen ? 150 : 5000);
        p.firstPaintWaitMs = Time::getMillisecondCounterHiRes() - start;

        if (p.art.collect())
            for (auto& o : p.oscs)
                o.being->adoptFrames (p.art.frames (o.being->getArtIndex()));
    }

    const auto& sky = p.art.sky();

    if (sky.image.isValid())
    {
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (sky.image, getLocalBounds().toFloat());
    }
    else
    {
        g.setGradientFill (ColourGradient (Colour (0xff0a0d22), 0.0f, 0.0f, Colour (0xff04040a), 0.0f, (float) getHeight(), false));
        g.fillAll();
    }

    // engraved captions with fine gold rules
    for (const auto& c : p.captions)
        if (g.clipRegionIntersects (c.area.getSmallestIntegerContainer()))
            drawCaption (g, c.text, c.area, Justification::centred, 12.0f, true);

    // the oscillators' numbers beside their orbs
    const char* numerals[] = { "I", "II", "III" };

    for (int i = 0; i < numOscillators; ++i)
    {
        const auto orb = p.oscs[(size_t) i].power->getBounds().toFloat();
        const auto area = Rectangle<float> (orb.getX() - 34.0f, orb.getY(), 32.0f, orb.getHeight());

        if (g.clipRegionIntersects (area.getSmallestIntegerContainer()))
            drawShadowedText (g, numerals[i], area, Justification::centredRight, serif (19.0f, true), colour::goldLight, 0.9f);
    }

    // a gold rail above the keyboard
    const auto rail = Rectangle<float> (110.0f, (float) layout::keysY - 5.0f, (float) design::width - 114.0f, 3.0f);

    if (g.clipRegionIntersects (rail.getSmallestIntegerContainer().expanded (1)))
    {
        g.setGradientFill (ColourGradient (colour::goldDeep, rail.getX(), 0.0f, colour::goldDeep, rail.getRight(), 0.0f, false));
        g.fillRect (rail);
        g.setColour (colour::goldLight.withAlpha (0.8f));
        g.fillRect (rail.withHeight (1.0f));
    }
}

//==============================================================================
void CelestialView::tick()
{
    auto& p = *parts;
    const auto tickStart = Time::getMillisecondCounterHiRes();
    const double dt = p.lastTick > 0.0 ? (tickStart - p.lastTick) / 1000.0 : 1.0 / 30.0;
    p.lastTick = tickStart;
    const float seconds = (float) jlimit (0.0, 0.25, dt);

    for (auto& o : p.oscs)
        o.touch->tick();

    // finished artwork (a resize, or the first load)
    if (p.art.collect())
    {
        for (auto& o : p.oscs)
            o.being->adoptFrames (p.art.frames (o.being->getArtIndex()));

        repaint();
    }

    // a new size must hold still for a few ticks (the end of a resize) before the artwork is rebuilt for it;
    // until then the current artwork is drawn scaled
    if (std::abs (p.paintedScale - p.lastSeenScale) > 0.001f)
    {
        p.lastSeenScale = p.paintedScale;
        p.scaleSettleTicks = 0;
    }
    else if (p.everPainted && std::abs (p.paintedScale - p.requestedScale) > 0.01f && ++p.scaleSettleTicks >= 6)
    {
        p.requestArt (p.paintedScale);
        p.scaleSettleTicks = 0;
    }

    const auto status = host.getStatus();
    p.topBar.setStatus (status);
    p.breath = smoothToward (p.breath, jlimit (0.0f, 1.0f, status.level), 10.0f, 3.0f, seconds);

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const bool on = o.onParam != nullptr && o.onParam->load() >= 0.5f;
        const int w = i == 0 ? (int) wave::wavetable : (o.waveParam != nullptr ? roundToInt (o.waveParam->load()) : 0);

        // the halo follows the wave (the drawn wave's mandala and the tongue's frame follow their content)
        bool newGeometry = w != o.shownWave;
        bool crossfade = o.shownWave >= 0;

        geometry::Source source;
        source.wave = w;

        if (w == wave::custom)
        {
            source.drawn = host.getCustomWave (i);

            if (source.drawn != o.shownDrawn)
            {
                newGeometry = true;
                crossfade = crossfade && w != o.shownWave;     // drawing reshapes the mandala at once
                o.shownDrawn = source.drawn;
            }
        }
        else if (w == wave::wavetable)
        {
            p.table.refresh();
            const int table = roundToInt (p.context.params.getRawParameterValue (id::osc1Table)->load());
            const float position = p.context.params.getRawParameterValue (id::osc1Position)->load();

            if (table != p.shownTable || std::abs (position - p.shownPosition) > 0.02f)
            {
                newGeometry = true;
                crossfade = crossfade || p.shownTable >= 0;
                p.shownTable = table;
                p.shownPosition = position;
            }

            if (newGeometry)
                for (auto v : p.table.currentFrame())
                    source.peaks.push_back (jlimit (0.0f, 1.0f, std::abs (v)));
        }

        if (newGeometry)
        {
            o.being->setGeometry (source, crossfade);
            o.shownWave = w;
        }

        Being::State state;
        state.on = on;
        state.wave = w;
        state.level = o.levelParam != nullptr ? o.levelParam->load() : 1.0f;
        state.breath = p.breath;
        p.states[(size_t) i] = state;

        if (const int onNow = on ? 1 : 0; onNow != o.shownOn)
        {
            o.shownOn = onNow;
            for (auto* k : { o.level.get(), o.pitch.get(), o.fine.get(), o.spread.get() })
                k->setDimmed (! on);

            if (o.gems != nullptr)
                o.gems->setDimmed (! on);

            if (i == 0)
                for (auto& k : p.tableKnobs)
                    k->setDimmed (! on);
        }

        if (o.waveEditor != nullptr)
            o.waveEditor->refresh();
    }
    for (auto& panel : p.envPanels)
        panel->refresh();

    p.statesReady = true;

    // without display refreshes (an off-screen preview, or a host that does not deliver them) the beings move here
    if (tickStart - p.lastVBlank > 100.0)
        animate (false);

    if (p.page != nullptr && p.page->isVisible())
    {
        if (p.scope != nullptr)
            p.scope->refresh();
        if (p.breathCurve != nullptr)
            p.breathCurve->refresh (status.level);
    }

    auto isOn = [] (const std::atomic<float>* v) { return v != nullptr && v->load() >= 0.5f ? 1 : 0; };

    if (const int on = isOn (p.filterOnValue); on != p.shownFilterOn)
    {
        p.shownFilterOn = on;
        for (auto& k : p.filterKnobs)
            k->setDimmed (on == 0);
        p.filterType.setAlpha (on == 0 ? 0.5f : 1.0f);
    }

    if (const int on = isOn (p.flangerOnValue); on != p.shownFlangerOn)
    {
        p.shownFlangerOn = on;
        for (auto& k : p.flangerKnobs)
            k->setDimmed (on == 0);
    }

    if (const int on = isOn (p.delayOnValue); on != p.shownDelayOn)
    {
        p.shownDelayOn = on;
        for (auto& k : p.delayKnobs)
            k->setDimmed (on == 0);
    }

    // presets, A/B and macro mappings can change from the host
    if (p.tickCount++ % 8 == 0)
    {
        p.topBar.refresh();
        p.hub.refresh();                                 // its onChange updates the knobs' macro marks (mapModeChanged)
    }

    p.worstTickMs = jmax (p.worstTickMs, Time::getMillisecondCounterHiRes() - tickStart);
}

void CelestialView::animate (bool fromVBlank)
{
    auto& p = *parts;
    const auto now = Time::getMillisecondCounterHiRes();

    if (fromVBlank)
        p.lastVBlank = now;

    if (! p.statesReady)
        return;

    // a steady cadence: every refresh up to 60 Hz, or a steady 30 Hz when a frame costs too much
    // (decided on the cost per drawn frame, with some hysteresis, so it does not flip back and forth)
    const double sinceLast = p.lastAnimate > 0.0 ? now - p.lastAnimate : 1000.0 / 60.0;

    if (fromVBlank && sinceLast < (p.halfRate ? 29.0 : 12.5))
        return;

    p.lastAnimate = now;
    const double seconds = jlimit (0.0, 0.25, sinceLast / 1000.0);

    double cost = 0.0;
    for (auto& o : p.oscs)
        cost += o.being->takeCostMs();

    p.frameCost += (cost - p.frameCost) * 0.15;

    if (! p.halfRate && p.frameCost > 9.0)
        p.halfRate = true;
    else if (p.halfRate && p.frameCost < 5.0)
        p.halfRate = false;

    for (size_t i = 0; i < p.oscs.size(); ++i)
        p.oscs[i].being->advance (p.states[i], seconds);
}

void CelestialView::changeListenerCallback (ChangeBroadcaster*)
{
    auto& p = *parts;

    for (auto& o : p.oscs)
        if (o.waveEditor != nullptr)
            o.waveEditor->refreshFromHost();
    for (auto& panel : p.envPanels)
        panel->refreshFromHost();

    p.topBar.refresh();
    p.hub.refresh();
}

void CelestialView::visibilityChanged()
{
    if (! isVisible() || parts == nullptr)
        return;

    // drawn waves, presets or macro mappings may have changed while hidden
    changeListenerCallback (nullptr);
    tick();

    for (auto& o : parts->oscs)
        o.being->settle();

    if (isShowing())
        parts->keyboard.grabKeyboardFocus();
}

void CelestialView::mouseDown (const MouseEvent&)
{
    parts->keyboard.grabKeyboardFocus();
}

void CelestialView::dropRecording (int osc, const File& file)
{
    auto& p = *parts;

    if (isPositiveAndBelow (osc, numOscillators) && p.oscs[(size_t) osc].waveEditor != nullptr)
        p.oscs[(size_t) osc].waveEditor->filesDropped (StringArray (file.getFullPathName()), 0, 0);

    changeListenerCallback (nullptr);
}

void CelestialView::mapModeChanged()
{
    auto& p = *parts;
    const int mode = p.hub.getMapMode();
    const auto mappings = host.getMacroMappings();

    for (auto* k : p.allKnobs)
    {
        std::vector<int> marks;
        for (const auto& m : mappings)
            if (m.paramId == k->getParamId())
                marks.push_back (m.macro);
        std::sort (marks.begin(), marks.end());
        k->setMacros (marks);
        k->setMapMode (mode, mode >= 0 && host.canMapToMacro (k->getParamId()));
    }

    for (auto& m : p.macros)
        m->refresh();

    p.targetsPopup.refresh();

    if (mode != p.shownMapMode)
    {
        p.shownMapMode = mode;
        p.banner.setMacro (mode);
        p.banner.setVisible (mode >= 0);
        if (mode >= 0)
            p.banner.toFront (false);
    }
}

void CelestialView::showMacroTargets (int macro)
{
    auto& p = *parts;
    if (isPositiveAndBelow (macro, (int) p.macros.size()))
        p.targetsPopup.open (macro, p.macros[(size_t) macro]->getBounds().withTrimmedTop (FilmKnob::heightFor (layout::smallKnob)));
}

int CelestialView::angelPartAt (int osc, Point<float> point) const
{
    if (! isPositiveAndBelow (osc, numOscillators))
        return -1;
    const auto& t = *parts->oscs[(size_t) osc].touch;
    return t.partAt (point - t.getPosition().toFloat());
}

void CelestialView::touchAngel (int osc, int part, float up, float across)
{
    if (isPositiveAndBelow (osc, numOscillators))
        parts->oscs[(size_t) osc].touch->touch (part, up, across);
}

void CelestialView::tapAngel (int osc, int part)
{
    if (isPositiveAndBelow (osc, numOscillators))
        parts->oscs[(size_t) osc].touch->tap (part);
}

void CelestialView::resetAngel (int osc, int part)
{
    if (isPositiveAndBelow (osc, numOscillators))
        parts->oscs[(size_t) osc].touch->reset (part);
}

void CelestialView::showAngelPart (int osc, int part, bool pressed)
{
    if (isPositiveAndBelow (osc, numOscillators))
        parts->oscs[(size_t) osc].touch->showPart (part, pressed);
}

void CelestialView::enterMapMode (int macro)
{
    parts->hub.setMapMode (macro);
}

CelestialView::Measurements CelestialView::measure() const
{
    Measurements m;
    const auto& p = *parts;
    m.artBytes = p.art.bytesInUse();

    for (const auto& o : p.oscs)
    {
        m.frameBytes += o.being->bytesInUse();
        m.worstCompositeMs = jmax (m.worstCompositeMs, o.being->getWorstCompositeMs());
    }

    m.worstTickMs = p.worstTickMs;
    m.firstPaintWaitMs = p.firstPaintWaitMs;
    return m;
}

} // namespace skweepy::ui
