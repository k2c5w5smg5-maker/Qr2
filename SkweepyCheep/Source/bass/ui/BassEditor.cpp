#include "BassEditor.h"
#include "BassViews.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"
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

    // MAP: a row of choices names its parameter, so a modulator can be dropped on it. With the MAP panel open a click on the choice
    // that is already lit picks the parameter too (that click changes nothing, so the panel would not see it otherwise).
    Segmented& mapped (Segmented& s, BassProcessor& p, const String& id)
    {
        skweepy::ui::setMapParam (s, id);
        s.onChange = [&p, id] { pickForMap (p, id); };
        return s;
    }
    // MAP: a line slider names its parameter too (the knobs are named all at once, when the window is made)
    LineSlider& mapped (LineSlider& s, const String& id)
    {
        skweepy::ui::setMapParam (s.slider, id);
        return s;
    }

    // ---- the core: which engine, which seed, how wide ----------------------------------------------------------------------------
    class CorePanel final : public Panel
    {
    public:
        explicit CorePanel (BassProcessor& p)
            : Panel ("CORE"), proc (p), engine (make<Stepper>()), seed (make<Stepper>()), dice (make<SignButton> (SignButton::die)),
              width (mapped (make<LineSlider> (p.apvts, "width", "width"), "width")), view (make<CoreView> (p))
        {
            engine.setTooltip ("The engine: the kind of bass this is. Each one sets up the wavetable synth under the hood (ADVANCED shows it).");
            // MAP: the engine, the seed and the die name their parameters. With the MAP panel open a click on the engine only picks
            // it: a new engine sets up the whole synth, which the panel could not put back.
            skweepy::ui::setMapParam (engine, "core_engine");
            skweepy::ui::setMapParam (seed, "seed");
            skweepy::ui::setMapParam (dice, "seed");
            engine.onStep = [this] (int d) { if (! pickForMap (proc, "core_engine")) stepEngine (d); };
            engine.onOpen = [this]
            {
                if (pickForMap (proc, "core_engine")) return;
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
              octWord (make<Word> ("octave")), oct (mapped (make<Segmented> (p.apvts, "oct_shift", StringArray { "-1", "0", "+1" }), p, "oct_shift")),
              octRise (mapped (make<LineSlider> (p.apvts, "oct_rise", "rise"), "oct_rise")), octFall (mapped (make<LineSlider> (p.apvts, "oct_fall", "fall"), "oct_fall")),
              glideWord (make<Word> ("glide")), mode (mapped (make<Segmented> (p.apvts, "gmode", StringArray { "OFF", "ALWAYS", "LEGATO" }), p, "gmode")),
              rise (mapped (make<LineSlider> (p.apvts, "glide", "rise"), "glide")), fall (mapped (make<LineSlider> (p.apvts, "glide_fall", "fall"), "glide_fall")),
              mix (mapped (make<LineSlider> (p.apvts, "glide_mix", "mix"), "glide_mix"))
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

    // ---- under the hood: the wavetable synth --------------------------------------------------------------------------------------
    class SynthPage final : public Sheet
    {
    public:
        SynthPage (BassProcessor& p, int k)
        {
            auto id = [k] (const char* w) { return bid (k, w); };
            auto edited = [&p] { if (! p.modMap.isPicking()) p.markCustom(); };       // (with the MAP panel open a touch is a pick, not an edit)
            auto section = [&] (const String& name, int cols) -> Section& { auto& s = make<Section> (p, name, cols);  s.onEdit = edited;  return s; };

            auto& osc = section ("WAVETABLE", 6);
            osc.setTop (osc.make<WaveView> (p.apvts, k), 84);
            osc.add (id ("table"), "table", 3).add (id ("pos"), "position").add (id ("voices"), "voices").add (id ("detune"), "detune")
               .add (id ("posenv"), "pos envelope").add (id ("posatt"), "pos attack").add (id ("posdec"), "pos decay").add (id ("sub"), "sub").add (id ("sweep"), "wave sweep");
            auto& level = section ("LEVEL AND TUNING", 6);
            level.add (id ("level"), "level").add (id ("oct"), "octave").add (id ("semi"), "semitones").add (id ("fine"), "fine");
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

    // ---- the STUTTER page: Woodpecker's beat repeater, after the synth ---------------------------------------------------------------
    // The picture: one refresh, left to right. Each block is one repeat (the first, outlined, is the live sound); blocks step up or
    // down with PITCH, narrow with ROLL, are cut short by GATE, and die away under the TAPE STOP. The line is where it is now.
    class StutterView final : public Component, public Ticking, public SettableTooltipClient
    {
    public:
        explicit StutterView (BassProcessor& p) : proc (p)
        {
            reader.attach (p.apvts);
            setTooltip ("One refresh, left to right: each block is one repeat. The first (outlined) is the live sound, the rest are the copy.");
        }
        void tick() override
        {
            const auto st = proc.getStatus();
            stut::Params q;  reader.read (q);
            const String now = stateText (st, q);
            const float at = st.stutEngaged ? st.stutCycle : -1.0f;
            if (differs (at, cursor, 0.002f) || now != shown || differs (st.bpm, bpm, 0.01f) || ! same (q)) { cursor = at;  shown = now;  bpm = st.bpm;  last = q;  repaint(); }
        }
        void paint (Graphics& g) override
        {
            const auto& pal = palOf (*this);
            const auto full = getLocalBounds().toFloat();
            drawScreen (g, pal, full, 9.0f);
            stut::Params q;  reader.read (q);                                       // as it is now (also before the first tick)
            const auto st = proc.getStatus();
            shown = stateText (st, q);
            auto area = full.reduced (16.0f, 10.0f);
            auto head = area.removeFromTop (20.0f);
            auto foot = area.removeFromBottom (20.0f);
            g.setFont (flat::caps (11.0f, 0.1f));
            g.setColour (q.on ? pal.line : pal.label.withAlpha (0.5f));
            g.drawText (shown, head, Justification::centredLeft);
            g.setColour (pal.label.withAlpha (0.8f));
            g.drawText (String (stut::stutterName (q.stutterDiv)) + " EVERY " + String (stut::refreshName (q.refreshDiv)).toUpperCase() + (q.trigger == 1 ? "  /  EACH NOTE" : "  /  ON THE BEAT"),
                        head, Justification::centredRight);
            // a grid: one line a beat
            const double spb = 60.0 / jmax (20.0, (double) st.bpm), cycle = stut::refreshBars (q.refreshDiv) * 4.0 * spb, base = stut::stutterBars (q.stutterDiv) * 4.0 * spb;
            auto xAt = [&] (double t) { return area.getX() + (float) (t / cycle) * area.getWidth(); };
            g.setColour (pal.displayGrid);
            for (double b = spb; b < cycle - 1.0e-6; b += spb) g.drawVerticalLine (roundToInt (xAt (b)), area.getY(), area.getBottom());
            const float alpha = q.on ? 1.0f : 0.35f;
            const float mid = area.getCentreY(), span = area.getHeight() * 0.5f;
            const float pitchRange = jmax (12.0f, std::abs (q.pitch));
            double t = 0.0;  int k = 0;
            while (t < cycle - 1.0e-6 && k < 512)
            {
                const double len = stut::repeatLength (q, base, cycle, t, k, 0.0015, cycle);
                const double end = jmin (cycle, t + len);
                const float u = (float) (t / cycle);
                const float semis = k == 0 ? 0.0f : q.pitch * u;                       // the repeats climb (or fall) across the refresh
                const float yOff = -semis / pitchRange * span * 0.45f;
                float h = span * (k == 0 ? 0.8f : 0.8f * (0.35f + 0.65f * q.depth));
                if (q.stop > 0.002f)                                                        // under the tape stop the blocks die away
                {
                    const float c = (float) ((t + 0.5 * (jmin (cycle, t + len) - t)) / cycle);
                    h *= 1.0f - 0.85f * jlimit (0.0f, 1.0f, (c - (1.0f - q.stop)) / q.stop);
                }
                const float x0 = xAt (t) + 1.0f, x1 = jmax (x0 + 1.0f, xAt (t + (end - t) * (1.0 - (k == 0 ? 0.0 : 0.85 * q.amt[(size_t) stut::modGate] * (q.modOn[(size_t) stut::modGate] ? 1.0 : 0.0))))) - 1.0f;
                Rectangle<float> block (x0, mid + yOff - h * 0.5f, x1 - x0, h);
                if (k == 0) { g.setColour (pal.line.withAlpha (0.9f * alpha));  g.drawRoundedRectangle (block, 2.5f, 1.4f); }
                else
                {
                    g.setColour (pal.accent.withAlpha ((0.45f + 0.45f * (1.0f - u * 0.5f)) * alpha));
                    g.fillRoundedRectangle (block, 2.5f);
                    if (q.reverse > 0.01f)                                                // a backwards mark, as strong as the chance
                    {
                        g.setColour (Colours::white.withAlpha (jlimit (0.15f, 0.9f, q.reverse) * alpha));
                        const float cx = block.getCentreX(), cy = block.getCentreY(), a = jmin (5.0f, block.getWidth() * 0.3f);
                        Path arrow;  arrow.addTriangle (cx - a, cy, cx + a, cy - a, cx + a, cy + a);
                        if (a > 1.5f) g.fillPath (arrow);
                    }
                }
                t = end;  ++k;
            }
            if (q.stop > 0.002f)                                                          // the tape stop: the last part slows to a halt
            {
                const float x0 = xAt (cycle * (1.0 - q.stop)), x1 = area.getRight();
                g.setColour (pal.line.withAlpha (0.6f * alpha));                          // the speed falling to a halt
                g.drawLine (x0, area.getY() + 6.0f, x1, mid, 1.2f);
                g.drawVerticalLine (roundToInt (x0), area.getY(), area.getBottom());
            }
            if (cursor >= 0.0f)
            {
                g.setColour (Colours::white);
                g.fillRect (area.getX() + cursor * area.getWidth() - 0.75f, area.getY(), 1.5f, area.getHeight());
            }
            g.setColour (pal.label.withAlpha (0.65f));
            g.setFont (flat::caps (10.0f, 0.08f));
            String moves;
            if (std::abs (q.roll) > 0.01f)  moves << (q.roll > 0.0f ? "ROLL FASTER  " : "ROLL SLOWER  ");
            if (std::abs (q.pitch) > 0.05f) moves << "PITCH " << (q.pitch > 0.0f ? "+" : "") << String (q.pitch, 1) << "  ";
            if (q.reverse > 0.01f) moves << "REVERSE " << roundToInt (q.reverse * 100.0f) << "%  ";
            if (q.stop > 0.01f) moves << "TAPE STOP  ";
            if (q.swing > 0.01f) moves << "SWING  ";
            if (q.freeze) moves << "FROZEN";
            g.drawText (moves.isEmpty() ? String ("PLAIN REPEATS") : moves.trim(), foot, Justification::centredLeft);
            drawScreenEdge (g, pal, full, 9.0f);
        }
    private:
        static String stateText (const BassProcessor::Status& st, const stut::Params& q)
        {
            if (! q.on) return "OFF";
            if (q.freeze) return "FROZEN";
            if (! st.stutEngaged) return q.trigger == 1 ? "WAITING FOR A NOTE" : "READY";
            return st.stutLive ? "LIVE" : "REPEAT " + String (st.stutIndex + 1);
        }
        bool same (const stut::Params& q) const
        {
            return q.on == last.on && q.trigger == last.trigger && q.stutterDiv == last.stutterDiv && q.refreshDiv == last.refreshDiv && q.freeze == last.freeze
                && ! differs (q.depth, last.depth) && ! differs (q.swing, last.swing) && ! differs (q.roll, last.roll) && ! differs (q.pitch, last.pitch)
                && ! differs (q.reverse, last.reverse) && ! differs (q.stop, last.stop) && ! differs (q.amt[(size_t) stut::modGate], last.amt[(size_t) stut::modGate]);
        }
        BassProcessor& proc;
        Stutter::Reader reader;
        stut::Params last;
        String shown { "OFF" };
        float cursor = -1.0f, bpm = 120.0f;
    };

    class StutterPage final : public Sheet
    {
    public:
        explicit StutterPage (BassProcessor& p)
            : main (make<Panel> ("STUTTER")), picture (make<Panel> ("PATTERN")), moves (make<Panel> ("MOVES")), sound (make<Panel> ("SOUND"))
        {
            on = &main.make<ParamButton> (p.apvts, "stut_on", "OFF", "ON");
            on->setTooltip ("Switches the stutter on and off, without a click. Off, it does nothing at all to the sound.");
            freeze = &main.make<ParamButton> (p.apvts, "stut_freeze", "FREEZE");
            freeze->setTooltip ("Stops grabbing: the piece it holds repeats until you let go");
            followWord = &main.make<Word> ("follows");
            follow = &mapped (main.make<Segmented> (p.apvts, "stut_follow", StringArray { "BEAT", "NOTE" }), p, "stut_follow");
            follow->setTooltip ("BEAT: the repeats lock to the song's bars. NOTE: they start again with every note, and only while it is held.");
            length = &main.make<Knob> (p.apvts, "stut_len", "stutter");
            length->setTooltip ("How long the repeated piece is: 1/64 up to 1 bar, at the song's tempo");
            refresh = &main.make<Knob> (p.apvts, "stut_refresh", "refresh");
            refresh->setTooltip ("How often a new piece is grabbed: 1/16 up to 4 bars");
            view = &picture.make<StutterView> (p);
            auto add = [&] (Panel& panel, std::vector<Knob*>& list, const char* id, const char* name, const char* tip)
            { auto& k = panel.make<Knob> (p.apvts, id, name);  k.setTooltip (tip);  list.push_back (&k); };
            add (moves, moveKnobs, "stut_roll", "roll", "Right: the repeats get faster across each refresh (each step halves them). Left: slower.");
            add (moves, moveKnobs, "stut_pitch", "pitch", "The repeats climb or fall, a step at a time, to this many semitones by the end of each refresh");
            add (moves, moveKnobs, "stut_reverse", "reverse", "The chance that a repeat plays backwards");
            add (moves, moveKnobs, "stut_stop", "tape stop", "The last part of each refresh slows to a halt, like a tape machine switched off");
            add (sound, soundKnobs, "stut_depth", "depth", "How much of each repeat is the copy against the live bass");
            add (sound, soundKnobs, "stut_swing", "swing", "Makes every second repeat late");
            add (sound, soundKnobs, "stut_gate", "gate", "Cuts the end off every repeat: further right, shorter and choppier");
            add (sound, soundKnobs, "stut_mix", "mix", "The stuttered bass against the plain bass");
        }
        void resized() override
        {
            auto r = getLocalBounds();
            const int gap = 8;
            auto top = r.removeFromTop (r.getHeight() * 3 / 5);
            main.setBounds (top.removeFromLeft (340));
            top.removeFromLeft (gap);
            picture.setBounds (top);
            r.removeFromTop (gap);
            moves.setBounds (r.removeFromLeft ((r.getWidth() - gap) / 2));
            r.removeFromLeft (gap);
            sound.setBounds (r);

            auto b = main.body();
            auto row = b.removeFromTop (32);
            on->setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
            row.removeFromLeft (8);
            freeze->setBounds (row);
            b.removeFromTop (12);
            row = b.removeFromTop (30);
            followWord->setBounds (row.removeFromLeft (70));
            follow->setBounds (row);
            b.removeFromTop (14);
            b = b.withSizeKeepingCentre (b.getWidth(), jmin (b.getHeight(), 150));
            length->setBounds (b.removeFromLeft (b.getWidth() / 2).reduced (12, 0));
            refresh->setBounds (b.reduced (12, 0));

            view->setBounds (picture.body());
            for (auto [panel, list] : { std::pair<Panel*, std::vector<Knob*>*> { &moves, &moveKnobs }, { &sound, &soundKnobs } })
            {
                auto k = panel->body();
                k = k.withSizeKeepingCentre (k.getWidth(), jmin (k.getHeight(), 110));
                const int w = k.getWidth() / (int) list->size();
                for (auto* knob : *list) knob->setBounds (k.removeFromLeft (w).reduced (14, 0));
            }
        }
    private:
        Panel& main;  Panel& picture;  Panel& moves;  Panel& sound;
        ParamButton* on = nullptr;  ParamButton* freeze = nullptr;  Word* followWord = nullptr;  Segmented* follow = nullptr;
        Knob* length = nullptr;  Knob* refresh = nullptr;  StutterView* view = nullptr;
        std::vector<Knob*> moveKnobs, soundKnobs;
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
          mapButton (*this, p.modMap, nightPalette().accent), loudness (*this, p.loudness, nightPalette().accent),
          kickRoom (*this, p.kickRoom, nightPalette().accent)
    {
        modules.fill (nullptr);
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        addAndMakeVisible (kickRoom);
        pages[pageOscillator] = std::make_unique<OscPage> (p, modules);
        pages[pageFilters] = std::make_unique<FiltersPage> (p, modules);
        pages[pageWavetable] = std::make_unique<SynthPage> (p, wavetable);
        pages[pagePlay] = std::make_unique<PlayPage> (p);
        pages[pageStutter] = std::make_unique<StutterPage> (p);
        for (auto& pg : pages) addChildComponent (*pg);

        static const char* tabNames[numPages] { "OSCILLATOR", "FILTERS", "WAVETABLE", "PLAY", "STUTTER" };
        for (int i = 0; i < numPages; ++i)
        {
            tabs[(size_t) i].setButtonText (tabNames[i]);
            tabs[(size_t) i].onClick = [this, i] { editor.showPage (i); };
            addChildComponent (tabs[(size_t) i]);
        }
        tabs[pageOscillator].setTooltip ("The core, the two pitch envelopes, the glide and the four core envelopes");
        tabs[pageFilters].setTooltip ("The crossover and the six envelopes that work on the three bands");
        tabs[pageStutter].setTooltip ("Woodpecker's stutter, built in: repeats a piece of the bass in time with the song");
        advancedButton.setButtonText ("ADVANCED");
        advancedButton.setTooltip ("Under the hood: the wavetable synth every engine is made of, and the playing controls");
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
        nameKnobsForMap (*this);                               // MAP: every knob, on every page, says which parameter it is
        refreshPresetName();
    }
    ~Content() override                                    { closing = true; }

    // The MAP card stays in front of the loudness and kick room cards, which open in the same place: its title bar can always be
    // reached, to drag it off the control the player wants.
    void childrenChanged() override
    {
        auto* card = closing ? nullptr : mapButton.getPanel();
        if (card == nullptr || card->getParentComponent() != this) return;
        for (int i = getIndexOfChildComponent (card) + 1; i < getNumChildComponents(); ++i)
            if (dynamic_cast<KickRoomPanel*> (getChildComponent (i)) != nullptr || dynamic_cast<skweepy::ui::LoudnessPanel*> (getChildComponent (i)) != nullptr)
            {
                card->toFront (false);
                return;
            }
    }

    void refreshPresetName()                               { preset.setText (proc.getCurrentPresetName() + (proc.isModified() ? " *" : "")); }
    String presetText() const                              { return preset.getText(); }

    void show (int page, bool advanced)
    {
        for (int i = 0; i < numPages; ++i)
        {
            pages[(size_t) i]->setVisible (i == page);
            tabs[(size_t) i].setVisible (! isHoodPage (i) || advanced);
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
        preset.setBounds (246, 17, 300, 34);
        saveButton.setBounds (554, 17, 70, 34);
        loudness.setBounds (640, 20, 112, 28);
        mapButton.setBounds (758, 20, 52, 28);
        kickRoom.setBounds (816, 20, 120, 28);
        exportTile.setBounds (w - 12 - 84, 12, 84, 46);
        breathMeter.setBounds (exportTile.getX() - 20, 12, 10, 46);
        levelMeter.setBounds (breathMeter.getX() - 14, 12, 10, 46);
        int x = levelMeter.getX() - 12;
        for (auto* k : { &gain, &velocity, &bend }) { x -= 62;  k->setBounds (x, 6, 60, 58); }

        x = 12;
        auto place = [&x] (Button& b, int width) { b.setBounds (x, 88, width, 34);  x += width + 5; };
        place (tabs[pageOscillator], 128);
        place (tabs[pageFilters], 96);
        place (tabs[pageStutter], 100);
        x += 10;
        place (advancedButton, 108);
        x += 10;
        place (tabs[pageWavetable], 108);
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
                if (res.failed()) proc.loudness.log.showError ("Bittern", res.getErrorMessage());
            }
        }), true);
    }

    BassEditor& editor;
    BassProcessor& proc;
    bool closing = false;                                       // the window is being taken down: the pills are no longer asked anything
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
    skweepy::ui::MapButton mapButton;                           // (before the other two pills: it is asked about when their cards close)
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
    if (isHoodPage (page)) advanced = true;
    proc.setUiValue ("page", page);
    proc.setUiValue ("advanced", advanced ? 1 : 0);
    content->show (page, advanced);
}

void BassEditor::setAdvanced (bool on)
{
    advanced = on;
    showPage (! on && isHoodPage (page) ? (int) pageOscillator : page);     // closing the hood: back to the first page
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
