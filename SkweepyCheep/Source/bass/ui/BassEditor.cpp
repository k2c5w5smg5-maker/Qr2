#include "BassEditor.h"
#include "BassViews.h"
#include "../../ui/LoudnessPanel.h"
#include "KickRoomPanel.h"

using namespace juce;

namespace skweepy::bass
{
using namespace skweepy::bass::ui;

namespace
{
    // a small word written on a page, beside a control
    class Word final : public Component
    {
    public:
        explicit Word (const String& t) : text (t)             { setInterceptsMouseClicks (false, false); }
        void paint (Graphics& g) override
        {
            g.setColour (palOf (*this).label);
            g.setFont (labelFont (palOf (*this), 12.0f));
            g.drawFittedText (labelText (palOf (*this), text), getLocalBounds(), Justification::centredLeft, 1, 0.75f);
        }
    private:
        String text;
    };

    // ---- the core: which engine, which seed, how wide ----------------------------------------------------------------------------
    class CorePanel final : public Panel
    {
    public:
        explicit CorePanel (BassProcessor& p)
            : Panel ("CORE"), proc (p), engine (make<Stepper>()), seed (make<Stepper>()), dice (make<SignButton> (SignButton::die)),
              width (make<LineSlider> (p.apvts, "width", "width")), view (make<CoreView> (p))
        {
            engine.setTooltip ("The engine: the kind of bass this is. Each one sets up the three synths under the hood (ADVANCED shows them).");
            engine.onStep = [this] (int d) { stepEngine (d); };
            engine.onOpen = [this]
            {
                PopupMenu m;
                const auto names = engineRecipeNames();
                const int now = current();
                for (int i = 1; i < (int) names.size(); ++i) m.addItem (i, String (names[(size_t) i]), true, i == now);
                m.showMenuAsync (PopupMenu::Options().withTargetComponent (engine), [this] (int r) { if (r > 0) { proc.applyEngine (r);  refresh(); } });
            };
            seed.setTooltip ("The seed: 0 is the engine as it is. Every other number is one fixed variation of it. Click: back to 0.");
            seed.onStep = [this] (int d) { stepSeed (d); };
            seed.onOpen = [this] { setParamValue (proc.apvts, "seed", 0.0f);  refresh(); };
            dice.setTooltip ("A random seed");
            dice.onClick = [this] { setParamValue (proc.apvts, "seed", (float) (1 + Random::getSystemRandom().nextInt (999)));  refresh(); };
            width.setTooltip ("Stereo width: spreads the highs to the sides. The lows stay in the middle.");
            width.labelWidth = 44;
            refresh();
        }
        void stepEngine (int delta)
        {
            const int n = numEngineRecipes(), now = current();
            proc.applyEngine (now == 0 ? (delta > 0 ? 1 : n) : (now - 1 + delta + n) % n + 1);
            refresh();
        }
        void stepSeed (int delta)
        {
            setParamValue (proc.apvts, "seed", (float) ((roundToInt (paramValue (proc.apvts, "seed")) + delta + 1000) % 1000));
            refresh();
        }
        String engineText() const                           { return engine.getText(); }
        String seedText() const                             { return seed.getText(); }
        void tick() override                                { Panel::tick();  refresh(); }
        void resized() override
        {
            auto r = body();
            view.setBounds (r.removeFromRight (jmin (r.getHeight(), 124)));
            r.removeFromRight (10);
            r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 118));
            engine.setBounds (r.removeFromTop (30));
            r.removeFromTop (10);
            auto row = r.removeFromTop (30);
            dice.setBounds (row.removeFromRight (34));
            row.removeFromRight (4);
            seed.setBounds (row);
            r.removeFromTop (12);
            width.setBounds (r.removeFromTop (24));
        }
    private:
        int current() const                                 { return roundToInt (paramValue (proc.apvts, "core_engine")); }
        void refresh()
        {
            engine.setText (paramText (proc.apvts, "core_engine").toUpperCase());
            seed.setText ("SEED " + String (roundToInt (paramValue (proc.apvts, "seed"))).paddedLeft ('0', 3));
        }
        BassProcessor& proc;
        Stepper& engine;
        Stepper& seed;
        SignButton& dice;
        LineSlider& width;
        CoreView& view;
    };

    // ---- how long the two pitch envelopes last: as long as the key is held, or a set time --------------------------------------
    class HoldPanel final : public Panel
    {
    public:
        explicit HoldPanel (BassProcessor& p) : Panel ("PITCH"), mode (make<ParamButton> (p.apvts, "pitch_hold", "GATE", "HOLD")), time (make<Knob> (p.apvts, "pitch_hold_ms", "hold"))
        {
            mode.setTooltip ("GATE: the two pitch envelopes let go when the key does. HOLD: they stay for the set time, however short the note.");
            time.setTooltip ("How long the pitch envelopes stay when HOLD is on");
        }
        void resized() override
        {
            auto r = body();
            r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 128));
            mode.setBounds (r.removeFromTop (30));
            r.removeFromTop (14);
            time.setBounds (r.withSizeKeepingCentre (jmin (72, r.getWidth()), jmin (84, r.getHeight())));
        }
    private:
        ParamButton& mode;
        Knob& time;
    };

    // ---- the octave jump and the glide -----------------------------------------------------------------------------------------------
    class GlidePanel final : public Panel
    {
    public:
        explicit GlidePanel (BassProcessor& p)
            : Panel ("PITCH GLIDE"),
              octWord (make<Word> ("octave")), oct (make<Segmented> (p.apvts, "oct_shift", StringArray { "-1", "0", "+1" })),
              octRise (make<LineSlider> (p.apvts, "oct_rise", "rise")), octFall (make<LineSlider> (p.apvts, "oct_fall", "fall")),
              glideWord (make<Word> ("glide")), mode (make<Segmented> (p.apvts, "gmode", StringArray { "OFF", "ALWAYS", "LEGATO" })),
              rise (make<LineSlider> (p.apvts, "glide", "rise")), fall (make<LineSlider> (p.apvts, "glide_fall", "fall")),
              mix (make<LineSlider> (p.apvts, "glide_mix", "mix"))
        {
            oct.setTooltip ("Octave jump: moves the whole sound an octave down or up, over the two times beside it");
            mode.setTooltip ("Glide: off, on every note, or only when notes overlap (legato)");
            for (auto* s : { &octRise, &octFall, &rise, &fall }) s->labelWidth = 34;
            mix.labelWidth = 34;
            octRise.setTooltip ("How long the octave jump takes going up");
            octFall.setTooltip ("How long the octave jump takes going down");
            rise.setTooltip ("Glide time when the next note is higher");
            fall.setTooltip ("Glide time when the next note is lower");
            mix.setTooltip ("How much of the pitch glides: at 0 the note jumps, at 100 % it slides all the way");
        }
        void resized() override
        {
            auto r = body();
            r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 152));
            auto pair = [] (Rectangle<int> row, Component& a, Component& b)
            {
                a.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
                row.removeFromLeft (8);
                b.setBounds (row);
            };
            auto row = r.removeFromTop (28);
            octWord.setBounds (row.removeFromLeft (50));
            oct.setBounds (row);
            r.removeFromTop (5);
            pair (r.removeFromTop (22), octRise, octFall);
            r.removeFromTop (12);
            row = r.removeFromTop (28);
            glideWord.setBounds (row.removeFromLeft (50));
            mode.setBounds (row);
            r.removeFromTop (5);
            pair (r.removeFromTop (22), rise, fall);
            r.removeFromTop (5);
            mix.setBounds (r.removeFromTop (22));
        }
    private:
        Word& octWord;  Segmented& oct;  LineSlider& octRise;  LineSlider& octFall;
        Word& glideWord;  Segmented& mode;  LineSlider& rise;  LineSlider& fall;  LineSlider& mix;
    };

    // ---- the OSCILLATOR page ---------------------------------------------------------------------------------------------------------
    class OscPage final : public Sheet
    {
    public:
        OscPage (BassProcessor& p, std::array<EnvModule*, numEnvs>& modules)
            : core (make<CorePanel> (p)), impact (make<EnvModule> (p, (int) envPitchImpact, EnvModule::compact)), hold (make<HoldPanel> (p)),
              drop (make<EnvModule> (p, (int) envPitchDrop, EnvModule::compact)), glide (make<GlidePanel> (p))
        {
            auto& absolute = impact.make<ParamButton> (p.apvts, "pi_abs", "RELATIVE", "ABSOLUTE");
            absolute.setTooltip ("RELATIVE: the note starts this many semitones off and falls onto its pitch. ABSOLUTE: every note starts from the same pitch, whatever key is played.");
            impact.setExtra (absolute, 86);
            modules[(size_t) envPitchImpact] = &impact;
            modules[(size_t) envPitchDrop] = &drop;
            for (int e : { (int) envGain, (int) envMutate, (int) envColour, (int) envBottom })
            {
                auto& m = make<EnvModule> (p, e, EnvModule::wide);
                modules[(size_t) e] = &m;
                grid.push_back (&m);
            }
        }
        CorePanel& core;
        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop (200);
            const int gap = 8;
            core.setBounds (top.removeFromLeft (330));     top.removeFromLeft (gap);
            impact.setBounds (top.removeFromLeft (252));   top.removeFromLeft (gap);
            hold.setBounds (top.removeFromLeft (96));      top.removeFromLeft (gap);
            drop.setBounds (top.removeFromLeft (252));     top.removeFromLeft (gap);
            glide.setBounds (top);
            for (int row = 0; row < 2; ++row)
            {
                r.removeFromTop (gap);
                auto line = r.removeFromTop ((r.getHeight() - (row == 0 ? gap : 0)) / (2 - row));
                grid[(size_t) (row * 2)]->setBounds (line.removeFromLeft ((line.getWidth() - gap) / 2));
                line.removeFromLeft (gap);
                grid[(size_t) (row * 2 + 1)]->setBounds (line);
            }
        }
    private:
        EnvModule& impact;  HoldPanel& hold;  EnvModule& drop;  GlidePanel& glide;
        std::vector<EnvModule*> grid;
    };

    // ---- the FILTERS page ----------------------------------------------------------------------------------------------------------
    class CrossoverPanel final : public Panel
    {
    public:
        explicit CrossoverPanel (BassProcessor& p) : Panel ("CROSSOVER"), view (make<CrossoverView> (p))
        {
            auto add = [&] (const char* id, const char* name, const char* tip) { auto& k = make<Knob> (p.apvts, id, name);  k.setTooltip (tip);  knobs.push_back (&k); };
            add ("x_lratio", "low ratio", "Where the lows end, as a multiple of the note that is played");
            add ("x_lfreq", "low freq", "Where the lows end, as a fixed frequency");
            add ("x_mix", "ratio / fixed", "Which of the two is used: 0 follows the note (the ratios), 100 % stays at the fixed frequencies");
            add ("x_hfreq", "high freq", "Where the highs begin, as a fixed frequency");
            add ("x_hratio", "high ratio", "Where the highs begin, as a multiple of the note that is played");
            add ("band_res", "resonance", "The resonance of the band filter (FILTER IMPACT and FILTER BODY)");
        }
        void resized() override
        {
            auto r = body();
            auto ks = r.removeFromLeft (6 * 70);
            r.removeFromLeft (10);
            view.setBounds (r);
            ks = ks.withSizeKeepingCentre (ks.getWidth(), jmin (88, ks.getHeight()));
            for (auto* k : knobs) k->setBounds (ks.removeFromLeft (70).reduced (3, 0));
        }
    private:
        CrossoverView& view;
        std::vector<Knob*> knobs;
    };

    class ImpactPanel final : public Panel
    {
    public:
        explicit ImpactPanel (BassProcessor& p) : Panel ("IMPACT"), colour (make<Knob> (p.apvts, "imp_colour", "colour")), output (make<Knob> (p.apvts, "imp_out", "output"))
        {
            colour.setTooltip ("How much the three impact envelopes also brighten the tone at the start of the note");
            output.setTooltip ("The level of the high and low impact bursts");
        }
        void resized() override
        {
            auto r = body();
            r = r.withSizeKeepingCentre (jmin (r.getWidth(), 200), jmin (96, r.getHeight()));
            colour.setBounds (r.removeFromLeft (r.getWidth() / 2).reduced (6, 0));
            output.setBounds (r.reduced (6, 0));
        }
    private:
        Knob& colour;  Knob& output;
    };

    class FiltersPage final : public Sheet
    {
    public:
        FiltersPage (BassProcessor& p, std::array<EnvModule*, numEnvs>& modules) : crossover (make<CrossoverPanel> (p)), impact (make<ImpactPanel> (p))
        {
            for (int e : { (int) envFilterImpact, (int) envFilterBody, (int) envHighImpact, (int) envHighBody, (int) envLowImpact, (int) envLowBody })
            {
                auto& m = make<EnvModule> (p, e, EnvModule::side);
                modules[(size_t) e] = &m;
                grid.push_back (&m);
            }
        }
        void resized() override
        {
            auto r = getLocalBounds();
            const int gap = 8;
            auto top = r.removeFromTop (150);
            impact.setBounds (top.removeFromRight (240));
            top.removeFromRight (gap);
            crossover.setBounds (top);
            for (int row = 0; row < 3; ++row)
            {
                r.removeFromTop (gap);
                auto line = r.removeFromTop ((r.getHeight() - gap * (2 - row)) / (3 - row));
                grid[(size_t) (row * 2)]->setBounds (line.removeFromLeft ((line.getWidth() - gap) / 2));
                line.removeFromLeft (gap);
                grid[(size_t) (row * 2 + 1)]->setBounds (line);
            }
        }
    private:
        CrossoverPanel& crossover;  ImpactPanel& impact;
        std::vector<EnvModule*> grid;
    };

    // ---- under the hood: one of the three synths -----------------------------------------------------------------------------------
    class SynthPage final : public Sheet
    {
    public:
        SynthPage (BassProcessor& p, int k)
        {
            auto id = [k] (const char* w) { return bid (k, w); };
            auto edited = [&p] { p.markCustom(); };
            auto section = [&] (const String& name, int cols) -> Section& { auto& s = make<Section> (p, name, cols);  s.onEdit = edited;  return s; };

            auto& osc = section (k == analog ? "OSCILLATORS" : k == wavetable ? "WAVETABLE" : "OPERATORS", 6);
            osc.setTop (osc.make<WaveView> (p.apvts, k), 84);
            if (k == analog)
                osc.add (id ("shape"), "shape").add (id ("pw"), "pulse width").add (id ("w2"), "osc 2 wave").add (id ("mix2"), "osc 2 level").add (id ("semi2"), "osc 2 semi")
                   .add (id ("det2"), "osc 2 detune").add (id ("sub"), "sub").add (id ("subwave"), "sub wave").add (id ("suboct"), "sub octave").add (id ("noise"), "noise").add (id ("sweep"), "wave sweep");
            else if (k == wavetable)
                osc.add (id ("table"), "table", 3).add (id ("pos"), "position").add (id ("voices"), "voices").add (id ("detune"), "detune")
                   .add (id ("posenv"), "pos envelope").add (id ("posatt"), "pos attack").add (id ("posdec"), "pos decay").add (id ("sub"), "sub").add (id ("sweep"), "wave sweep");
            else
                osc.add (id ("algo"), "algorithm", 3).add (id ("cratio"), "carrier", 2).add (id ("fb"), "feedback").add (id ("r1"), "op 1 ratio").add (id ("i1"), "op 1 depth")
                   .add (id ("r2"), "op 2 ratio").add (id ("i2"), "op 2 depth").add (id ("sub"), "sub").add (id ("sweep"), "wave sweep")
                   .add (id ("ienv"), "depth env").add (id ("ia"), "attack").add (id ("id"), "decay").add (id ("is"), "sustain").add (id ("ir"), "release");
            auto& level = section ("LEVEL AND TUNING", 6);
            level.add (id ("on"), "ON").add (id ("level"), "level").add (id ("oct"), "octave").add (id ("semi"), "semitones").add (id ("fine"), "fine");
            auto& amp = section ("AMP ENVELOPE", 6);
            amp.add (id ("aa"), "attack").add (id ("ad"), "decay").add (id ("as"), "sustain").add (id ("ar"), "release");
            left = { &osc, &level, &amp };

            auto& filter = section ("FILTER", 6);
            auto& square = filter.make<FilterEditor> (p, k);
            square.onUser = edited;
            filter.setTop (square, 318);
            filter.add (id ("ftype"), "type", 2).add (id ("drive"), "drive").add (id ("fenv"), "envelope").add (id ("key"), "key track").add (id ("fbreath"), "breath")
                  .add (id ("fa"), "attack").add (id ("fd"), "decay").add (id ("fs"), "sustain").add (id ("fr"), "release");
            middle = { &filter };

            auto& lfo = section ("LFO", 6);
            lfo.add (id ("lshape"), "shape").add (id ("lsync"), "sync").add (id ("lrate"), "rate").add (id ("lretrig"), "RETRIG")
               .add (id ("lpitch"), "to pitch").add (id ("lcut"), "to cutoff").add (id ("ltimb"), "to wave").add (id ("lamp"), "to volume");
            auto& ring = section ("RING MODULATOR", 6);
            ring.add (id ("ron"), "ON").add (id ("rmode"), "mode").add (id ("rratio"), "ratio").add (id ("rhz"), "frequency").add (id ("rmix"), "mix");
            auto& dist = section ("DISTORTION", 6);
            dist.add (id ("don"), "ON").add (id ("dtype"), "type").add (id ("ddrive"), "drive").add (id ("dtone"), "tone").add (id ("dmix"), "mix");
            auto& flanger = section ("FLANGER", 6);
            flanger.add (id ("flon"), "ON").add (id ("flrate"), "rate").add (id ("fldepth"), "depth").add (id ("flfb"), "feedback").add (id ("flmix"), "mix");
            right = { &lfo, &ring, &dist, &flanger };
        }
        void resized() override
        {
            auto r = getLocalBounds();
            auto stack = [] (Rectangle<int> column, const std::vector<Section*>& sections)
            {
                int needed = 0;
                for (auto* s : sections) needed += s->heightNeeded();
                const int gap = sections.size() > 1 ? jlimit (6, 14, (column.getHeight() - needed) / ((int) sections.size() - 1)) : 0;
                for (auto* s : sections) { s->setBounds (column.removeFromTop (s->heightNeeded()));  column.removeFromTop (gap); }
            };
            stack (r.removeFromLeft (408), left);
            r.removeFromLeft (8);
            stack (r.removeFromRight (408), right);
            r.removeFromRight (8);
            stack (r, middle);
        }
    private:
        std::vector<Section*> left, middle, right;
    };

    // ---- under the hood: how it is played ------------------------------------------------------------------------------------------
    class PlayPage final : public Sheet
    {
    public:
        explicit PlayPage (BassProcessor& p)
        {
            auto section = [&] (const String& name, int cols) -> Section& { auto& s = make<Section> (p, name, cols, 86);  sections.push_back (&s);  return s; };
            section ("THE THREE SYNTHS", 6).add ("an_on", "ANALOG").add ("an_level", "analog level").add ("wt_on", "WAVETABLE").add ("wt_level", "wavetable level")
                                           .add ("fm_on", "FM").add ("fm_level", "fm level");
            section ("DYNAMICS", 6).add ("dyn", "follows").add ("breath_src", "breath from").add ("curve", "breath curve").add ("vel_sens", "velocity");
            section ("PITCH", 6).add ("octave", "octave").add ("bend", "bend range").add ("modvib", "mod vibrato").add ("gmode", "glide").add ("glide_mix", "glide mix");
            section ("WOBBLE", 6).add ("wob_rate", "rate").add ("wob_filter", "filter").add ("wob_morph", "morph").add ("wob_grit", "grit");
            section ("ENVELOPES AND OUTPUT", 6).add ("ev_sync", "SYNC").add ("band_res", "band resonance").add ("imp_colour", "impact colour").add ("imp_out", "impact output")
                                               .add ("width", "width").add ("master", "gain");
        }
        void resized() override
        {
            auto r = getLocalBounds();
            const int gap = 8, w = (r.getWidth() - gap) / 2;
            auto leftColumn = r.removeFromLeft (w);
            r.removeFromLeft (gap);
            for (size_t i = 0; i < sections.size(); ++i)
            {
                auto& column = i % 2 == 0 ? leftColumn : r;
                sections[i]->setBounds (column.removeFromTop (sections[i]->heightNeeded()));
                column.removeFromTop (gap);
            }
        }
    private:
        std::vector<Section*> sections;
    };

    int countIn (const Component& c)
    {
        int n = 0;
        for (auto* child : c.getChildren()) n += 1 + countIn (*child);
        return n;
    }
}

// =================================================================================================================================
class BassEditor::Content final : public Component
{
public:
    Content (BassEditor& ed, BassProcessor& p)
        : editor (ed), proc (p), keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), levelMeter (p, false), breathMeter (p, true), exportTile (p),
          modDepth (p.apvts, "mod_depth", "depth"), modOffset (p.apvts, "mod_offset", "offset"), modSmooth (p.apvts, "mod_smooth", "smooth"), modContrast (p.apvts, "mod_contrast", "contrast"),
          sync (p.apvts, "ev_sync", "FREE", "SYNC"), bend (p.apvts, "bend", "bend"), velocity (p.apvts, "vel_sens", "velocity"), gain (p.apvts, "master", "gain"),
          loudness (*this, p.loudness, nightPalette().accent), kickRoom (*this, p.kickRoom, nightPalette().accent)
    {
        modules.fill (nullptr);
        addAndMakeVisible (loudness);
        addAndMakeVisible (kickRoom);
        pages[pageOscillator] = std::make_unique<OscPage> (p, modules);
        pages[pageFilters] = std::make_unique<FiltersPage> (p, modules);
        for (int k = 0; k < numEngines; ++k) pages[(size_t) (pageAnalog + k)] = std::make_unique<SynthPage> (p, k);
        pages[pagePlay] = std::make_unique<PlayPage> (p);
        for (auto& pg : pages) addChildComponent (*pg);

        static const char* tabNames[numPages] { "OSCILLATOR", "FILTERS", "ANALOG", "WAVETABLE", "FM", "PLAY" };
        for (int i = 0; i < numPages; ++i)
        {
            tabs[(size_t) i].setButtonText (tabNames[i]);
            tabs[(size_t) i].onClick = [this, i] { editor.showPage (i); };
            addChildComponent (tabs[(size_t) i]);
        }
        tabs[pageOscillator].setTooltip ("The core, the two pitch envelopes, the glide and the four core envelopes");
        tabs[pageFilters].setTooltip ("The crossover and the six envelopes that work on the three bands");
        advancedButton.setButtonText ("ADVANCED");
        advancedButton.setTooltip ("Under the hood: the three synths every engine is made of (Analog, Wavetable, FM) and the playing controls");
        advancedButton.onClick = [this] { editor.setAdvanced (! editor.isAdvanced()); };
        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset");
        preset.prev.setTooltip ("Previous preset");
        preset.next.setTooltip ("Next preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        saveButton.setButtonText ("SAVE");
        saveButton.setTooltip ("Save the sound as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        modDepth.setTooltip ("Depth: cuts every envelope into pieces and moves them up and down - more pieces the further it is turned");
        modOffset.setTooltip ("Offset: slides that pattern along the envelopes");
        modSmooth.setTooltip ("Smooth: rounds the corners of every envelope");
        modContrast.setTooltip ("Contrast: pushes the low parts lower and the high parts higher");
        sync.setTooltip ("SYNC: the envelopes last a note length at the song's tempo. FREE: their rate is in times a second.");
        bend.setTooltip ("Pitch bend range");
        velocity.setTooltip ("How much the key velocity changes the level");
        gain.setTooltip ("Output level");
        keyboard.setAvailableRange (24, 96);
        keyboard.setKeyWidth ((float) (baseWidth - 24) / 43.0f);
        keyboard.setScrollButtonsVisible (false);

        keyboard.accent = palOf (editor).accent;
        keyboard.flat = palOf (editor).flat;
        for (Component* c : { (Component*) &preset, (Component*) &saveButton, (Component*) &advancedButton, (Component*) &modDepth, (Component*) &modOffset,
                              (Component*) &modSmooth, (Component*) &modContrast, (Component*) &sync, (Component*) &bend, (Component*) &velocity, (Component*) &gain,
                              (Component*) &levelMeter, (Component*) &breathMeter, (Component*) &exportTile, (Component*) &keyboard })
            addAndMakeVisible (c);
        refreshPresetName();
    }

    void refreshPresetName()                               { preset.setText (proc.getCurrentPresetName() + (proc.isModified() ? " *" : "")); }
    String presetText() const                              { return preset.getText(); }

    void show (int page, bool advanced)
    {
        for (int i = 0; i < numPages; ++i)
        {
            pages[(size_t) i]->setVisible (i == page);
            tabs[(size_t) i].setVisible (i < pageAnalog || advanced);
            tabs[(size_t) i].setToggleState (i == page, dontSendNotification);
        }
        advancedButton.setToggleState (advanced, dontSendNotification);
        resized();
        repaint();
    }

    void tick()
    {
        refreshPresetName();
        levelMeter.tick();
        breathMeter.tick();
        for (auto& pg : pages) if (pg->isVisible()) pg->tick();
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        drawWindow (g, pal, getLocalBounds().toFloat());
        g.setColour (Colours::white);
        g.setFont (pal.flat ? flat::mono (25.0f, true).withExtraKerningFactor (0.22f) : spaced (27.0f, 0.24f));
        g.drawText ("BITTERN", 18, 10, 226, 48, Justification::centredLeft);
        drawCard (g, pal, modArea.toFloat());                                   // the modifiers' strip
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 15.0f));
        g.drawText ("MODIFIERS", modArea.reduced (14, 0).removeFromLeft (120), Justification::centredLeft);
        if (pal.flat)                                                           // rules: one under the name, one under the top
        {
            flat::rule (g, 12.0f, 60.0f, (float) modArea.getX() - 24.0f, pal.accent.withAlpha (0.45f));
            flat::rule (g, 12.0f, 143.0f, (float) getWidth() - 24.0f, pal.accent);
            return;
        }
        // a line of light under the top, fading out at both ends
        const float lx = 12.0f, lw = (float) getWidth() - 24.0f;
        ColourGradient light (pal.accent.withAlpha (0.0f), lx, 0.0f, pal.accent.withAlpha (0.0f), lx + lw, 0.0f, false);
        light.addColour (0.15, pal.accent);  light.addColour (0.85, pal.accent);
        g.setGradientFill (light);
        g.fillRect (lx, 142.5f, lw, 1.5f);
        ColourGradient halo (pal.accent.withAlpha (0.0f), lx, 0.0f, pal.accent.withAlpha (0.0f), lx + lw, 0.0f, false);
        halo.addColour (0.2, pal.accent.withAlpha (0.16f));  halo.addColour (0.8, pal.accent.withAlpha (0.16f));
        g.setGradientFill (halo);
        g.fillRect (lx, 140.0f, lw, 6.5f);
    }

    void resized() override
    {
        const int w = getWidth();
        preset.setBounds (246, 17, 340, 34);
        saveButton.setBounds (594, 17, 70, 34);
        loudness.setBounds (686, 20, 112, 28);
        kickRoom.setBounds (806, 20, 120, 28);
        exportTile.setBounds (w - 12 - 84, 12, 84, 46);
        breathMeter.setBounds (exportTile.getX() - 20, 12, 10, 46);
        levelMeter.setBounds (breathMeter.getX() - 14, 12, 10, 46);
        int x = levelMeter.getX() - 12;
        for (auto* k : { &gain, &velocity, &bend }) { x -= 62;  k->setBounds (x, 6, 60, 58); }

        x = 12;
        auto place = [&x] (Button& b, int width) { b.setBounds (x, 88, width, 34);  x += width + 5; };
        place (tabs[pageOscillator], 128);
        place (tabs[pageFilters], 96);
        x += 10;
        place (advancedButton, 108);
        x += 10;
        place (tabs[pageAnalog], 88);
        place (tabs[pageWavetable], 108);
        place (tabs[pageFm], 54);
        place (tabs[pagePlay], 64);

        modArea = { w - 12 - 506, 66, 506, 72 };
        auto m = modArea.reduced (10, 2);
        m.removeFromLeft (128);
        sync.setBounds (m.removeFromRight (72).withSizeKeepingCentre (72, 32));
        m.removeFromRight (8);
        const int kw = m.getWidth() / 4;
        for (auto* k : { &modDepth, &modOffset, &modSmooth, &modContrast }) k->setBounds (m.removeFromLeft (kw).reduced (4, 0));

        const Rectangle<int> pageArea (12, 152, w - 24, 608);
        for (auto& pg : pages) pg->setBounds (pageArea);
        keyboard.setBounds (12, 770, w - 24, 80);
    }

    EnvModule* module (int env)                            { return env >= 0 && env < numEnvs ? modules[(size_t) env] : nullptr; }
    OscPage& osc()                                         { return static_cast<OscPage&> (*pages[pageOscillator]); }
    int countOn (int page) const                           { return page >= 0 && page < numPages ? countIn (*pages[(size_t) page]) : 0; }

private:
    void presetMenu()
    {
        PopupMenu m, user;
        m.addItem (1, "Init", true, proc.getCurrentPresetName() == "Init");
        const auto& fp = proc.getFactoryPresets();
        StringArray tags;
        for (int i : proc.getPresetOrder()) tags.addIfNotAlreadyThere (String (fp[(size_t) i].tag));
        for (const auto& tag : tags)
        {
            PopupMenu group;
            for (int i : proc.getPresetOrder())
                if (String (fp[(size_t) i].tag) == tag) group.addItem (100 + i, String (fp[(size_t) i].name), true, proc.getCurrentPresetName() == String (fp[(size_t) i].name));
            m.addSubMenu (tag, group);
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
        auto* w = new AlertWindow ("Save preset", "Name your sound:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Bass") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Bittern", res.getErrorMessage());
            }
        }), true);
    }

    BassEditor& editor;
    BassProcessor& proc;
    std::array<EnvModule*, numEnvs> modules {};
    std::array<std::unique_ptr<Sheet>, numPages> pages;
    std::array<TextButton, numPages> tabs;
    TextButton advancedButton, saveButton;
    Stepper preset;
    sleek::Keyboard keyboard;
    Meter levelMeter, breathMeter;
    ExportTile exportTile;
    Knob modDepth, modOffset, modSmooth, modContrast;
    ParamButton sync;
    Knob bend, velocity, gain;
    skweepy::ui::LoudnessButton loudness;
    skweepy::bass::KickRoomButton kickRoom;
    Rectangle<int> modArea;
};

// =================================================================================================================================
BassEditor::BassEditor (BassProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    advanced = proc.getUiValue ("advanced", 0) != 0;
    showPage (proc.getUiValue ("page", 0));
    proc.getPresetBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

BassEditor::~BassEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void BassEditor::paint (Graphics& g)        { g.fillAll (look.pal.bgBottom); }

void BassEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void BassEditor::showPage (int index)
{
    page = jlimit (0, (int) numPages - 1, index);
    if (page >= pageAnalog) advanced = true;
    proc.setUiValue ("page", page);
    proc.setUiValue ("advanced", advanced ? 1 : 0);
    content->show (page, advanced);
}

void BassEditor::setAdvanced (bool on)
{
    advanced = on;
    showPage (! on && page >= pageAnalog ? (int) pageOscillator : page);     // closing the hood: back to the first page
}

void BassEditor::drawOnEnvelope (int env, const std::vector<Point<float>>& points)
{
    auto* m = content->module (env);
    if (m == nullptr || points.empty()) return;
    const bool wasWarp = m->display.warpMode;
    m->display.warpMode = false;
    m->display.beginStroke (points.front());
    for (size_t i = 1; i < points.size(); ++i) m->display.strokeTo (points[i]);
    m->display.warpMode = wasWarp;
}

void BassEditor::warpEnvelope (int env, Point<float> from, Point<float> to)
{
    auto* m = content->module (env);
    if (m == nullptr) return;
    const bool wasWarp = m->display.warpMode;
    m->display.warpMode = true;
    m->display.beginStroke (from);
    m->display.strokeTo (to);
    m->display.warpMode = wasWarp;
}

void BassEditor::moveLoopMarker (int env, bool end, float x)    { if (auto* m = content->module (env)) m->display.moveMarker (end, x); }
void BassEditor::stepShape (int env, int delta)                 { if (auto* m = content->module (env)) m->step (delta); }
void BassEditor::stepEngine (int delta)                         { content->osc().core.stepEngine (delta); }
void BassEditor::stepSeed (int delta)                           { content->osc().core.stepSeed (delta); }
String BassEditor::shownShapeName (int env) const               { auto* m = content->module (env);  return m != nullptr ? m->library.getText() : String(); }
String BassEditor::shownEngineName() const                      { return content->osc().core.engineText(); }
String BassEditor::shownSeed() const                            { return content->osc().core.seedText(); }
String BassEditor::shownPresetName() const                      { return content->presetText(); }
int BassEditor::countShowing (int pageIndex) const              { return content->countOn (pageIndex); }

void BassEditor::timerCallback()                                { content->tick(); }

void BassEditor::changeListenerCallback (ChangeBroadcaster*)
{
    content->refreshPresetName();
    content->repaint();
}

} // namespace skweepy::bass
