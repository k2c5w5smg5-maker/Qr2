#include "CelestialView.h"

#include "Being.h"
#include "CelestialControls.h"
#include "CelestialLookAndFeel.h"
#include "CelestialTopBar.h"
#include "../SampleEditor.h"
#include "../SoundDesignPage.h"
#include "../SkweepyEditor.h"
#include "../ScreenKeyboard.h"
#include "../ModWheel.h"
#include "../WaveEditor.h"

using namespace juce;

namespace skweepy::ui
{

using namespace celestial;

namespace
{
    // Everything is laid out in design units (1240 x 976); the editor scales the view.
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

        // the tongue: gems, the sample window, and its knobs either side of the window
        constexpr int eyeGemsY = 488, eyeWindowY = 532, eyeWindowH = 110, eyeWindowW = 372, eyeKnobsY = 543;

        // the angels: gems, the wave window, the knobs
        const int angelX[] = { 162, 1078 };
        constexpr int angelGemsY = 440, angelWaveY = 484, angelWaveH = 76, angelWaveW = 268, angelKnobsY = 563;

        // two rows of global controls, then the keyboard
        constexpr int rowA = 656, rowB = 772, captionH = 16;
        constexpr int faderW = 44, smallKnob = 52;
        constexpr int keysY = 888;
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
        std::unique_ptr<OrbSwitch> power;
        std::unique_ptr<WaveGems> gems;
        std::unique_ptr<OrbSwitch> fm;                   // the angels: subtractive or FM
        std::atomic<float>* fmParam = nullptr;
        int shownFm = -1;
        std::unique_ptr<WaveEditor> waveEditor;          // the angels
        std::unique_ptr<FilmKnob> level, pitch, fine;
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
          sampleEditor (context),
          root (context, art, id::sampleRoot, "Root", "Root: the note at which the recording plays at its own pitch. Loading a recording sets it "
                                                       "from the recording's pitch when it has one.", layout::knob),
          filterOn (context, art, id::filterOn, {}, "Filter on/off. Off lets the oscillators through untouched."),
          flangerOn (context, art, id::flangerOn, {}, "Flanger on/off: a sweeping, jet-like shimmer."),
          delayOn (context, art, id::delayOn, {}, "Delay on/off: echoes of what you play."),
          reverb (context, art, id::reverb, "Reverb", "Reverb amount: places the sound in a room.", layout::knob),
          master (context, art, id::gain, "Master", "Master volume of the whole instrument.", 58),
          keyboard (h.getKeyboardState()),
          modWheel (*h.getParameters().getParameter (id::modWheel), [&h] { return h.getStatus().modWheel; },
                    { Colour (0xff0b0a0e), Colour (0xff17141c), Colour (0xff4a3f2a), Colour (0xff070609), Colour (0xffe9c46a), Colour (0xffe9d9a8) })
    {
    }

    EditorHost& host;
    ArtLoader art;                                       // first in, last out: every control draws with it
    MacroHub hub;
    UiContext context;
    SpriteCache loopSprite;

    CelestialTopBar topBar;
    std::array<Osc, (size_t) numOscillators> oscs;
    SampleEditor sampleEditor;
    FilmKnob root;

    OrbSwitch filterOn;
    ComboBox filterType, glideMode;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> filterTypeAttachment, glideModeAttachment;
    std::vector<std::unique_ptr<FilmKnob>> filterKnobs, pitchKnobs, sharedKnobs, flangerKnobs, delayKnobs;
    std::vector<std::unique_ptr<GoldFader>> filterEnv, ampEnv;
    OrbSwitch flangerOn, delayOn;
    FilmKnob reverb, master;
    std::vector<std::unique_ptr<MacroKnob>> macros;

    CelestialKeyboard keyboard;
    TextButton keysDown, keysUp;
    ModWheel modWheel;

    std::vector<FilmKnob*> allKnobs;
    std::unique_ptr<SoundDesignPage> page;
    struct BoundMenu : ComboBox { std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> attachment; };
    std::vector<Caption> captions;

    std::atomic<float>* filterOnValue = nullptr;
    std::atomic<float>* flangerOnValue = nullptr;
    std::atomic<float>* delayOnValue = nullptr;
    int shownFilterOn = -1, shownFlangerOn = -1, shownDelayOn = -1;

    std::vector<float> samplePeaks;
    int peaksVersion = 0, shownPeaksVersion = -1;

    float breath = 0.0f, activity = 0.0f;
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
    const char* beingTips[] = { "Oscillator 1: the All-Tasting Tongue. It plays a wave, or a recording (drop one on it).",
                                "Oscillator 2: the Ophan, wheels within wheels.",
                                "Oscillator 3: the Seraph, six wings." };

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const auto& spot = layout::spots[i];
        o.being = std::make_unique<Being> (i, beingTips[i], spot.diameter, spot.halo);
        o.onParam = params.getRawParameterValue (oscParam (i, "On"));
        o.waveParam = params.getRawParameterValue (oscParam (i, "Wave"));
        o.levelParam = params.getRawParameterValue (oscParam (i, "Level"));
        addAndMakeVisible (*o.being);
    }

    p.oscs[0].being->onRecordingDropped = [this] (const File& file) { parts->sampleEditor.loadFile (file); };

    // ---- the oscillators' own controls ----------------------------------------------------------------
    const auto windowLook = [] (Graphics& g, Rectangle<float> r) { drawGlass (g, r, 10.0f, 1.0f); };

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const String n (i + 1);

        o.power = std::make_unique<OrbSwitch> (p.context, p.art, oscParam (i, "On"), String(), "Oscillator " + n + " on/off.");
        o.gems = std::make_unique<WaveGems> (p.context, i, i == 0 ? std::vector<int> { wave::sine, wave::triangle, wave::saw, wave::square, wave::custom, wave::sample }
                                                                  : std::vector<int> { wave::sine, wave::triangle, wave::saw, wave::square, wave::custom });
        if (i == 0)
            o.gems->setVisible (false);                  // the centre being is only a sampler: nothing to choose
        else
        {
            o.fm = std::make_unique<OrbSwitch> (p.context, p.art, oscParam (i, "Fm"), "FM",
                                                "Switch this angel between subtractive (the wave you pick or draw) and FM (its two operators, "
                                                + String (i == 1 ? "A and B" : "C and D") + "). You can switch while you play.");
            o.fmParam = params.getRawParameterValue (oscParam (i, "Fm"));
            addAndMakeVisible (*o.fm);
        }
        o.level = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Level"), "Level", "Oscillator " + n + " volume in the mix.", layout::knob);
        o.pitch = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Semis"), "Pitch",
                                              "Oscillator " + n + " pitch offset in semitones. +12 is an octave up, +7 a fifth.", layout::knob);
        o.fine = std::make_unique<FilmKnob> (p.context, p.art, oscParam (i, "Detune"), "Fine",
                                             "Oscillator " + n + " fine tuning in cents. Detune two oscillators slightly against each other for a fatter sound.", layout::knob);

        for (auto* c : std::initializer_list<Component*> { o.power.get(), o.gems.get(), o.level.get(), o.pitch.get(), o.fine.get() })
            addAndMakeVisible (c);

        // the angels' wave windows; oscillator 1's shows in place of the sample window while it plays its drawn wave
        {
            o.waveEditor = std::make_unique<WaveEditor> (p.context, i);
            WaveEditor::Look look;
            look.drawWindow = windowLook;
            look.traceColour = [i] (int w) { return waveColour (colourwayOf (i, w)).interpolatedWith (Colours::white, 0.15f); };
            look.text = colour::ivory;
            look.textDim = colour::gold.withSaturation (0.35f);
            look.accent = colour::goldLight;
            o.waveEditor->setLook (look);

            if (i == 0)
            {
                o.waveEditor->setRecordingsGoToSampler (true);
                addChildComponent (*o.waveEditor);
            }
            else
            {
                addAndMakeVisible (*o.waveEditor);
            }
        }

        p.allKnobs.insert (p.allKnobs.end(), { o.level.get(), o.pitch.get(), o.fine.get() });
    }

    // the tongue's Sample gem asks for a recording when there is none yet (the sampler would be silent)
    p.oscs[0].gems->onChoose = [this] (int w)
    {
        if (w == wave::sample && ! host.getSampleDisplay().isLoaded())
        {
            parts->sampleEditor.browse();
            return false;
        }

        return true;
    };

    {
        SampleEditor::Look look;
        look.drawWindow = windowLook;
        look.font = [] (float height, bool bold) { return serif (height + 1.0f, bold); };
        look.wave = colour::goldLight;
        look.text = colour::ivory;
        look.textDim = colour::gold.withSaturation (0.35f);
        look.accent = colour::goldLight;
        look.playhead = Colours::white;
        look.rootInside = false;
        look.loopWidth = 46;

        auto* art = &p.art;
        auto* sprite = &p.loopSprite;
        look.drawLoop = [art, sprite] (Graphics& g, Button& b, Rectangle<float> r)
        {
            const auto orb = Rectangle<float> (40.0f, 40.0f).withCentre ({ r.getCentreX(), r.getCentreY() - 8.0f });
            OrbSwitch::drawOrb (g, *art, *sprite, orb, b.getToggleState(), b.isOver());
            drawShadowedText (g, "LOOP", Rectangle<float> (r.getX(), orb.getBottom() - 2.0f, r.getWidth(), 14.0f), Justification::centred,
                              caps (9.5f, 0.1f), b.getToggleState() ? colour::goldLight : colour::gold.withAlpha (0.75f), 0.8f);
        };

        p.sampleEditor.setLook (look);
        addAndMakeVisible (p.sampleEditor);
        addAndMakeVisible (p.root);
        p.allKnobs.push_back (&p.root);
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

    makeKnobs (p.filterKnobs, { { id::cutoff, "Cutoff", "Filter cutoff. Breath, the filter envelope and key tracking push it up from here." },
                                { id::resonance, "Reso", "Resonance: emphasis right at the cutoff. High settings whistle and sing." },
                                { id::drive, "Drive", "Pushes the sound harder into the filter for a thicker, grittier tone." },
                                { id::keyTrack, "Key Trk", "Key tracking: how much the cutoff follows the notes you play, so high notes stay bright." },
                                { id::breathCutoff, "Breath", "How much blowing harder opens the filter." },
                                { id::fltEnvAmount, "Env Amt", "How far the filter envelope opens the filter at the start of each note." } }, layout::knob);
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

    makeFaders (p.filterEnv, { { id::fltAttack, "Att", "Filter envelope attack: how quickly the filter opens when a note starts." },
                               { id::fltDecay, "Dec", "Filter envelope decay: how quickly it falls back to the sustain level." },
                               { id::fltSustain, "Sus", "Filter envelope sustain: how open the filter stays while the note is held." },
                               { id::fltRelease, "Rel", "Filter envelope release: how quickly the filter closes after the note ends." } });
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
        p.macros.push_back (std::make_unique<MacroKnob> (p.context, p.art, i, layout::smallKnob));

    for (auto& k : p.filterKnobs)   addAndMakeVisible (*k);
    for (auto& k : p.pitchKnobs)    addAndMakeVisible (*k);
    for (auto& k : p.sharedKnobs)   addAndMakeVisible (*k);
    for (auto& k : p.flangerKnobs)  addAndMakeVisible (*k);
    for (auto& k : p.delayKnobs)    addAndMakeVisible (*k);
    for (auto& f : p.filterEnv)     addAndMakeVisible (*f);
    for (auto& f : p.ampEnv)        addAndMakeVisible (*f);
    for (auto& m : p.macros)        addAndMakeVisible (*m);

    for (auto* c : std::initializer_list<Component*> { &p.filterOn, &p.filterType, &p.glideMode, &p.flangerOn, &p.delayOn,
                                                       &p.reverb, &p.master, &p.keyboard, &p.modWheel })
        addAndMakeVisible (c);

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
        p.page = std::make_unique<SoundDesignPage> (std::move (kit));
        addChildComponent (*p.page);
    }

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
        pools.push_back (o.power->getBounds().getUnion (o.gems->getBounds()).toFloat().expanded (40.0f, 16.0f));
    }

    pools.push_back (oscs[0].level->getBounds().getUnion (oscs[0].pitch->getBounds()).toFloat().expanded (28.0f, 18.0f));
    pools.push_back (oscs[0].fine->getBounds().getUnion (root.getBounds()).toFloat().expanded (28.0f, 18.0f));
    pools.push_back (sampleEditor.getBounds().toFloat().expanded (60.0f, 34.0f));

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
        p.page->setBounds (10, 444, SoundDesignPage::designWidth, SoundDesignPage::designHeight + 10);   // down to the keyboard
    p.topBar.setCapsules (layout::leftCapsule, layout::rightCapsule);

    // ---- beings and their own controls --------------------------------------------------------------
    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const auto& s = layout::spots[i];
        o.being->setBounds (Rectangle<float> (s.halo * 2.0f, s.halo * 2.0f).withCentre ({ s.x, s.y }).getSmallestIntegerContainer());

        const int cx = i == 0 ? roundToInt (s.x) : layout::angelX[i - 1];
        const int gemsY = i == 0 ? layout::eyeGemsY : layout::angelGemsY;
        const int numGems = i == 0 ? 0 : 5;
        const int gx = cx - (layout::gem + 8 + numGems * layout::gem) / 2;
        o.power->setBounds (gx, gemsY, layout::gem, layout::gem);
        o.gems->setBounds (gx + layout::gem + 8, gemsY, numGems * layout::gem, layout::gem);
        if (o.fm != nullptr)                             // towards the centre: right of the left angel's gems, left of the right angel's orb
        {
            const int w = o.fm->getIdealWidth (layout::gem);
            o.fm->setBounds (i == 1 ? gx + layout::gem + 8 + numGems * layout::gem + 6 : gx - w - 36, gemsY, w, layout::gem);   // clear of the numeral
        }

        if (i == 0)
        {
            const auto window = Rectangle<int> (cx - layout::eyeWindowW / 2, layout::eyeWindowY, layout::eyeWindowW, layout::eyeWindowH);
            p.sampleEditor.setBounds (window);
            o.waveEditor->setBounds (window);

            const int y = layout::eyeKnobsY;
            o.level->setBounds (window.getX() - 6 - 2 * layout::knobW, y, layout::knobW, layout::knobH);
            o.pitch->setBounds (window.getX() - 6 - layout::knobW, y, layout::knobW, layout::knobH);
            o.fine->setBounds (window.getRight() + 6, y, layout::knobW, layout::knobH);
            p.root.setBounds (window.getRight() + 6 + layout::knobW, y, layout::knobW, layout::knobH);
        }
        else
        {
            o.waveEditor->setBounds (cx - layout::angelWaveW / 2, layout::angelWaveY, layout::angelWaveW, layout::angelWaveH);

            int x = cx - 3 * layout::knobW / 2;
            for (auto* k : { o.level.get(), o.pitch.get(), o.fine.get() })
            {
                k->setBounds (x, layout::angelKnobsY, layout::knobW, layout::knobH);
                x += layout::knobW;
            }
        }
    }

    // ---- the two rows of global controls ------------------------------------------------------------
    auto caption = [&p] (const String& text, Rectangle<int> area)
    {
        p.captions.push_back ({ text, area.toFloat() });
    };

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
                      caption ("FILTER ENV", r.withHeight (layout::captionH));
                      for (size_t i = 0; i < p.filterEnv.size(); ++i)
                          p.filterEnv[i]->setBounds (r.getX() + (int) i * layout::faderW, r.getY() + contentY, layout::faderW, 92);
                  } },
                { 4 * layout::faderW, [&] (Rectangle<int> r)
                  {
                      caption ("AMP ENV", r.withHeight (layout::captionH));
                      for (size_t i = 0; i < p.ampEnv.size(); ++i)
                          p.ampEnv[i]->setBounds (r.getX() + (int) i * layout::faderW, r.getY() + contentY, layout::faderW, 92);
                  } },
                { 4 * 64, [&] (Rectangle<int> r)
                  {
                      caption ("MACROS", r.withHeight (layout::captionH));
                      for (size_t i = 0; i < p.macros.size(); ++i)
                          p.macros[i]->setBounds (r.getX() + (int) i * 64, r.getY() + contentY, 64, 96);
                  } } },
              26);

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
        g.setGradientFill (ColourGradient (Colour (0xff141a3c), 0.0f, 0.0f, Colour (0xff5b4a6e), 0.0f, (float) getHeight(), false));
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
    p.activity = smoothToward (p.activity, status.samplePlayhead >= 0.0f ? 1.0f : 0.0f, 6.0f, 2.0f, seconds);

    for (int i = 0; i < numOscillators; ++i)
    {
        auto& o = p.oscs[(size_t) i];
        const bool on = o.onParam != nullptr && o.onParam->load() >= 0.5f;
        const int w = i == 0 ? (int) wave::sample : (o.waveParam != nullptr ? roundToInt (o.waveParam->load()) : 0);

        // the halo follows the wave (the drawn wave's mandala and the recording's outline follow their content)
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
        else if (w == wave::sample && p.peaksVersion != p.shownPeaksVersion)
        {
            newGeometry = true;
        }

        if (newGeometry)
        {
            if (w == wave::sample)
            {
                source.peaks = p.samplePeaks;           // copied only when the halo is rebuilt
                p.shownPeaksVersion = p.peaksVersion;
            }

            o.being->setGeometry (source, crossfade);
            o.shownWave = w;
        }

        Being::State state;
        state.on = on;
        state.wave = w;
        state.level = o.levelParam != nullptr ? o.levelParam->load() : 1.0f;
        state.breath = p.breath;
        state.fm = o.fmParam != nullptr && o.fmParam->load() >= 0.5f;
        state.activity = i == 0 && w == wave::sample ? p.activity : 0.0f;
        p.states[(size_t) i] = state;

        if (const int onNow = (on ? 1 : 0) + (state.fm ? 2 : 0); onNow != o.shownOn)
        {
            o.shownOn = onNow;
            for (auto* k : { o.level.get(), o.pitch.get(), o.fine.get() })
                k->setDimmed (! on);
            o.gems->setDimmed (! on || state.fm);

            if (i == 0)
                p.root.setDimmed (! on);
        }

        if (i == 0 && o.waveEditor != nullptr && o.waveEditor->isVisible() != (w == wave::custom))
        {
            // oscillator 1 playing its drawn wave shows that wave (to draw on) where the sample window is
            const bool drawn = false;                  // the centre being is only a sampler
            o.waveEditor->setVisible (drawn);
            p.sampleEditor.setVisible (! drawn);

            if (drawn)
                o.waveEditor->refreshFromHost();
            else
                p.sampleEditor.refreshFromHost();
        }

        if (o.waveEditor != nullptr)
            o.waveEditor->refresh();
    }

    p.statesReady = true;

    // without display refreshes (an off-screen preview, or a host that does not deliver them) the beings move here
    if (tickStart - p.lastVBlank > 100.0)
        animate (false);

    p.sampleEditor.refresh (status);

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

    // presets, A/B and macro mappings can change from the trailer view or the host
    if (p.tickCount++ % 8 == 0)
    {
        p.topBar.refresh();
        p.hub.refresh();

        for (auto& m : p.macros)
            m->refresh();

        const auto mappings = host.getMacroMappings();

        for (auto* k : p.allKnobs)
        {
            std::vector<int> marks;
            for (const auto& m : mappings)
                if (m.paramId == k->getParamId())
                    marks.push_back (m.macro);
            std::sort (marks.begin(), marks.end());
            k->setMacros (marks);
        }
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

    p.sampleEditor.refreshFromHost();

    auto peaks = host.getSampleDisplay().peaks;
    if (peaks != p.samplePeaks)
    {
        p.samplePeaks = std::move (peaks);
        ++p.peaksVersion;
    }

    p.topBar.refresh();
    p.hub.refresh();
    for (auto& m : p.macros)
        m->refresh();
}

void CelestialView::visibilityChanged()
{
    if (! isVisible() || parts == nullptr)
        return;

    // the trailer view may have changed drawn waves, the recording, presets or macro mappings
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

    if (osc == 0)
        p.sampleEditor.loadFile (file);
    else if (isPositiveAndBelow (osc, numOscillators) && p.oscs[(size_t) osc].waveEditor != nullptr)
        p.oscs[(size_t) osc].waveEditor->filesDropped (StringArray (file.getFullPathName()), 0, 0);

    changeListenerCallback (nullptr);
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
