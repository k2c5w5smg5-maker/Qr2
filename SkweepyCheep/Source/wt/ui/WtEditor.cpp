#include "WtEditor.h"

#include "../WtProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

using namespace juce;

namespace skweepy::wt
{

namespace
{
    using Anim = std::vector<Animated*>;

    // a Panel that owns its children: add() makes one, keeps it and shows it
    class Box : public Panel
    {
    public:
        using Panel::Panel;
        template <typename T, typename... Args>
        T& add (Args&&... args)
        {
            auto p = std::make_unique<T> (std::forward<Args> (args)...);
            T& r = *p;
            addAndMakeVisible (r);
            owned.push_back (std::move (p));
            return r;
        }
        // a power switch at the left of the title strip
        Toggle& power (APVTS& s, const String& id, Colour c)
        {
            auto& t = add<Toggle> (s, id, String(), "power", c);
            powerSwitch = &t;
            titleIndent = 24;
            return t;
        }
        void resized() override
        {
            if (powerSwitch != nullptr) powerSwitch->setBounds (headerArea().removeFromLeft (22).withSizeKeepingCentre (20, 20));
            if (layout) layout (bodyArea());
        }
        std::function<void (Rectangle<int>)> layout;

    private:
        std::vector<std::unique_ptr<Component>> owned;
        Toggle* powerSwitch = nullptr;
    };

    // a plain owner of children (a page)
    class Holder : public Component
    {
    public:
        template <typename T, typename... Args>
        T& add (Args&&... args)
        {
            auto p = std::make_unique<T> (std::forward<Args> (args)...);
            T& r = *p;
            addAndMakeVisible (r);
            owned.push_back (std::move (p));
            return r;
        }
        void resized() override  { if (layout) layout (getLocalBounds()); }
        std::function<void (Rectangle<int>)> layout;
    private:
        std::vector<std::unique_ptr<Component>> owned;
    };

    std::vector<Component*> comps (std::initializer_list<Component*> l)  { return l; }

    // knobs in rows of `perRow`, each row `h` high, from the top of the area; returns what is left
    Rectangle<int> knobGrid (Rectangle<int> area, const std::vector<Component*>& knobs, int perRow, int h, int gap = 4)
    {
        for (size_t i = 0; i < knobs.size(); i += (size_t) perRow)
        {
            std::vector<Component*> row;
            for (size_t j = i; j < std::min (knobs.size(), i + (size_t) perRow); ++j) row.push_back (knobs[j]);
            while ((int) row.size() < perRow) row.push_back (nullptr);
            layoutRow (area.removeFromTop (h), row, gap);
            area.removeFromTop (gap);
        }
        return area;
    }

    // a small row of numbered tab buttons (envelopes 1-4, LFOs 1-4)
    struct IndexTabs : public Component
    {
        IndexTabs (int count, Colour c, std::function<void (int)> onPick) : pick (std::move (onPick))
        {
            for (int i = 0; i < count; ++i)
            {
                auto* b = buttons.add (new TextButton (String (i + 1)));
                b->setClickingTogglesState (true);
                b->setRadioGroupId (4711);
                b->setColour (TextButton::buttonOnColourId, c.withAlpha (0.85f));
                b->onClick = [this, i] { if (buttons[i]->getToggleState()) pick (i); };
                addAndMakeVisible (b);
            }
            buttons[0]->setToggleState (true, dontSendNotification);
        }
        void resized() override
        {
            std::vector<Component*> v;
            for (auto* b : buttons) v.push_back (b);
            layoutRow (getLocalBounds(), v, 3);
        }
        OwnedArray<TextButton> buttons;
        std::function<void (int)> pick;
    };
}

// =================================================================================================================================
class WtEditor::Content : public Component
{
public:
    Content (WtEditor& e, WtProcessor& p) : editor (e), proc (p), state (p.apvts), keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard),
                                            loudness (*this, p.loudness, kiwi::green), mapButton (*this, p.modMap, kiwi::green)
    {
        buildHeader();
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        for (int i = 0; i < 4; ++i)
        {
            static const char* names[] = { "OSC", "MOD", "FX", "GLOBAL" };
            auto& b = tabs[(size_t) i];
            b.setButtonText (names[i]);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (1001);
            b.setColour (TextButton::buttonOnColourId, kiwi::green.withAlpha (0.9f));
            b.setColour (TextButton::textColourOnId, kiwi::bgDeep);
            b.onClick = [this, i] { if (tabs[(size_t) i].getToggleState()) editor.showPage (i); };
            addAndMakeVisible (b);
        }
        pages[0] = buildOscPage();
        pages[1] = buildModPage();
        pages[2] = buildFxPage();
        pages[3] = buildGlobalPage();
        for (auto& pg : pages) addChildComponent (*pg);
        keyboard.setAvailableRange (36, 127);                    // C1 up: with no scroll buttons JUCE always starts at the range's bottom
        keyboard.setKeyWidth (22.0f);
        keyboard.setScrollButtonsVisible (false);
        keyboard.accent = kiwi::green;
        keyboard.setWantsKeyboardFocus (false);
        addAndMakeVisible (keyboard);
        setSize (baseWidth, baseHeight);
    }

    void show (int index)
    {
        for (int i = 0; i < 4; ++i) pages[(size_t) i]->setVisible (i == index);
        tabs[(size_t) index].setToggleState (true, dontSendNotification);
    }

    void tick()
    {
        for (auto* a : animated)
            if (auto* c = dynamic_cast<Component*> (a); c == nullptr || c->isShowing()) a->tick();
        const auto st = proc.getStatus();
        const String v = String (st.voices) + (st.voices == 1 ? " voice" : " voices") + (st.bass ? " + bass" : "");
        if (voicesLabel.getText() != v) voicesLabel.setText (v, dontSendNotification);
        refreshPresetName();
        if (windStatus != nullptr)                              // on the GLOBAL page: which way of playing is on now
        {
            const String w = st.wind ? "Now: playing as a wind instrument" : "Now: playing as a keyboard";
            if (windStatus->getText() != w)
            {
                windStatus->setText (w, dontSendNotification);
                windStatus->setColour (Label::textColourId, st.wind ? kiwi::sky : kiwi::textDim);
            }
        }
        for (int k = 0; k < numOsc; ++k)                        // an oscillator playing a loaded wavetable shows its name
        {
            const bool user = (int) std::lround (paramValue (state, pid::osc (k, "table"))) == Library::userIndex();
            const String name = proc.getUserWavetableName (k);
            const String t = String ("OSC ") + (char) ('A' + k) + (user ? (name.isNotEmpty() ? "  \xc2\xb7  " + name.toUpperCase() : String ("  \xc2\xb7  (LOAD A TABLE)")) : String());
            if (oscPanels[(size_t) k] != nullptr && oscPanels[(size_t) k]->title != t) { oscPanels[(size_t) k]->title = t;  oscPanels[(size_t) k]->repaint(); }
        }
    }

    void refreshPresetName()
    {
        const String n = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (presetButton.getButtonText() != n) presetButton.setButtonText (n);
    }

    void paint (Graphics& g) override
    {
        sleek::window (g, getLocalBounds().toFloat(), kiwi::green, Colour (0xff0d0f13), Colour (0xff040506));
        auto head = getLocalBounds().removeFromTop (headerH).toFloat();
        {   // a line of light under the top, fading out at both ends
            const auto light = kiwi::green;
            ColourGradient line (light.withAlpha (0.0f), head.getX(), 0.0f, light.withAlpha (0.0f), head.getRight(), 0.0f, false);
            line.addColour (0.2, light.withAlpha (0.8f));  line.addColour (0.8, light.withAlpha (0.8f));
            g.setGradientFill (line);
            g.fillRect (head.getX(), head.getBottom() - 1.0f, head.getWidth(), 1.2f);
        }

        // the logo: a kiwi fruit slice and the name
        const auto c = Point<float> (34.0f, head.getCentreY());
        g.setColour (kiwi::greenDark);  g.fillEllipse (Rectangle<float> (34, 34).withCentre (c));
        g.setColour (kiwi::green);      g.fillEllipse (Rectangle<float> (28, 28).withCentre (c));
        g.setColour (Colour (0xfff1f8e0)); g.fillEllipse (Rectangle<float> (9, 9).withCentre (c));
        g.setColour (kiwi::seed);
        for (int i = 0; i < 10; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / 10.0f;
            g.fillEllipse (Rectangle<float> (2.6f, 2.6f).withCentre (c + Point<float> (std::cos (a), std::sin (a)) * 8.5f));
        }
        g.setColour (kiwi::text);
        g.setFont (kiwi::font (25.0f, true).withExtraKerningFactor (0.12f));
        g.drawText ("KIWIBIRD", Rectangle<float> (58, head.getY(), 170, head.getHeight()), Justification::centredLeft);
        g.setColour (kiwi::textFaint);
        g.setFont (kiwi::caps (9.5f));
        g.drawText ("WAVETABLE SYNTH", Rectangle<float> (60, head.getCentreY() + 11, 170, 12), Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (headerH).reduced (10, 10);
        head.removeFromLeft (220);
        auto right = head.removeFromRight (420);
        meter.setBounds (right.removeFromRight (16).reduced (0, 1));
        right.removeFromRight (8);
        voicesLabel.setBounds (right.removeFromRight (92));
        right.removeFromRight (6);
        quality.setBounds (right.removeFromRight (120).withTrimmedTop (2));
        right.removeFromRight (10);
        master.setBounds (right.removeFromRight (64).withY (r.getY() - headerH + 2).withHeight (headerH - 4));
        right.removeFromRight (10);
        loudness.setBounds (right.removeFromRight (100).withSizeKeepingCentre (100, 28));
        auto pre = head.withSizeKeepingCentre (jmin (head.getWidth(), 420), 32);
        // the MAP pill, in the gap between the preset bar and the loudness pill
        mapButton.setBounds (Rectangle<int> (pre.getRight(), loudness.getY(), loudness.getX() - pre.getRight(), 28).withSizeKeepingCentre (52, 28));
        prevButton.setBounds (pre.removeFromLeft (32));
        nextButton.setBounds (pre.removeFromRight (32));
        pre.reduce (4, 0);
        saveButton.setBounds (pre.removeFromRight (58));
        pre.removeFromRight (4);
        presetButton.setBounds (pre);

        auto tabRow = r.removeFromTop (34).reduced (10, 4);
        std::vector<Component*> t;
        for (auto& b : tabs) t.push_back (&b);
        layoutRow (tabRow.removeFromLeft (440), t, 4);

        keyboard.setBounds (r.removeFromBottom (keyboardH).reduced (10, 4));
        for (auto& pg : pages) pg->setBounds (r.reduced (10, 4));
    }

private:
    static constexpr int headerH = 60, keyboardH = 74;

    // ---- header ----------------------------------------------------------------------------------------------------------
    void buildHeader()
    {
        prevButton.setButtonText ("<");  nextButton.setButtonText (">");
        prevButton.onClick = [this] { proc.loadAdjacentPreset (-1); };
        nextButton.onClick = [this] { proc.loadAdjacentPreset (1); };
        prevButton.setTooltip ("Previous preset");  nextButton.setTooltip ("Next preset");
        presetButton.setTooltip ("Choose a preset");
        presetButton.onClick = [this] { presetMenu(); };
        saveButton.setButtonText ("Save");
        saveButton.setTooltip ("Save the sound as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        voicesLabel.setFont (kiwi::font (12.0f));
        voicesLabel.setColour (Label::textColourId, kiwi::textDim);
        voicesLabel.setJustificationType (Justification::centredRight);
        for (Component* c : comps ({ &prevButton, &nextButton, &presetButton, &saveButton, &master, &quality, &voicesLabel, &meter })) addAndMakeVisible (c);
        animated.push_back (&meter);
        refreshPresetName();
    }

    void presetMenu()
    {
        PopupMenu m, factory, user;
        m.addItem (1, "Init");
        const auto& fp = proc.getFactoryPresets();
        for (int i = 0; i < (int) fp.size(); ++i)
        {
            if (i > 0 && i % 26 == 0) factory.addColumnBreak();
            factory.addItem (100 + i, String (fp[(size_t) i].name), true, proc.getCurrentPresetName() == String (fp[(size_t) i].name));
        }
        m.addSubMenu ("Factory", factory);
        const auto names = proc.getUserPresetNames();
        for (int i = 0; i < names.size(); ++i) user.addItem (1000 + i, names[i], true, proc.getCurrentPresetName() == names[i]);
        if (names.isEmpty()) user.addItem (-1, "(none saved yet)", false);
        m.addSubMenu ("Your presets", user);
        m.addSeparator();
        m.addItem (2, "Save as...");
        m.addItem (3, "Delete \"" + proc.getCurrentPresetName() + "\"", names.contains (proc.getCurrentPresetName()));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (presetButton), [this, names] (int r)
        {
            if (r == 1) proc.initPatch();
            else if (r == 2) askToSave();
            else if (r == 3) proc.deleteUserPreset (proc.getCurrentPresetName());
            else if (r >= 1000) proc.loadUserPreset (names[r - 1000]);
            else if (r >= 100) proc.loadFactoryPreset (r - 100);
        });
    }

    void askToSave()
    {
        auto* w = new AlertWindow ("Save preset", "Name your sound:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Sound") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Kiwibird", res.getErrorMessage());
            }
        }), true);
    }

    // ---- OSC page ----------------------------------------------------------------------------------------------------------
    Box& oscPanel (Holder& page, int k)
    {
        auto& b = page.add<Box> (String ("OSC ") + (char) ('A' + k), kiwi::green);
        oscPanels[(size_t) k] = &b;
        b.power (state, pid::osc (k, "on"), kiwi::green);
        auto& table = b.add<Choice> (state, pid::osc (k, "table"));
        auto& load = b.add<TextButton> ("Load...");
        load.setTooltip ("Load your own wavetable (.wav, .aif or .flac): a multi-frame table, or one cycle");
        load.onClick = [this, k] { loadTable (k); };
        auto& view = b.add<WavetableView> (proc, k);
        animated.push_back (&view);
        auto K = [&] (const char* id, const char* label) -> Component* { return &b.add<Knob> (state, pid::osc (k, id), label); };
        std::vector<Component*> row1 { K ("pos", "Position"), K ("level", "Level"), K ("pan", "Pan"), K ("oct", "Oct"), K ("semi", "Semi"), K ("fine", "Fine") };
        auto& w1 = b.add<Choice> (state, pid::osc (k, "w1"), "Warp 1");
        auto* w1a = K ("w1amt", "Amount");
        auto& w2 = b.add<Choice> (state, pid::osc (k, "w2"), "Warp 2");
        auto* w2a = K ("w2amt", "Amount");
        std::vector<Component*> row3 { K ("uni", "Unison"), K ("detune", "Detune"), K ("blend", "Blend"), K ("spread", "Spread"), K ("phase", "Phase"), K ("rand", "Random") };
        b.layout = [&table, &load, &view, row1, &w1, w1a, &w2, w2a, row3] (Rectangle<int> r)
        {
            auto top = r.removeFromTop (24);
            load.setBounds (top.removeFromRight (64));
            top.removeFromRight (4);
            table.setBounds (top);
            r.removeFromTop (4);
            view.setBounds (r.removeFromTop (84));
            r.removeFromTop (4);
            r = knobGrid (r, row1, 6, 52);
            auto warp = r.removeFromTop (46);
            const int q = warp.getWidth() / 2;
            auto a = warp.removeFromLeft (q - 4);  warp.removeFromLeft (8);
            w1a->setBounds (a.removeFromRight (46));  a.removeFromRight (2);  w1.setBounds (a.withTrimmedTop (4).withHeight (Choice::captionHeight + 24));
            w2a->setBounds (warp.removeFromRight (46));  warp.removeFromRight (2);  w2.setBounds (warp.withTrimmedTop (4).withHeight (Choice::captionHeight + 24));
            r.removeFromTop (4);
            knobGrid (r, row3, 6, 52);
        };
        return b;
    }

    void loadTable (int k)
    {
        chooser = std::make_unique<FileChooser> ("Load a wavetable into oscillator " + String::charToString ((juce_wchar) ('A' + k)),
                                                 lastFolder.isDirectory() ? lastFolder : File::getSpecialLocation (File::userHomeDirectory), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, k] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == File()) return;
            lastFolder = f.getParentDirectory();
            const auto res = proc.loadUserWavetable (k, f);
            if (res.failed()) proc.loudness.log.showError ("Kiwibird", res.getErrorMessage());
        });
    }

    Box& filterPanel (Holder& page, int f)
    {
        auto& b = page.add<Box> ("FILTER " + String (f + 1), kiwi::amber);
        b.power (state, pid::filt (f, "on"), kiwi::amber);
        auto& type = b.add<Choice> (state, pid::filt (f, "type"), String(), kiwi::amber);
        auto& view = b.add<FilterView> (state, f);
        animated.push_back (&view);
        auto K = [&] (const char* id, const char* label) -> Component* { return &b.add<Knob> (state, pid::filt (f, id), label, kiwi::amber); };
        std::vector<Component*> knobs { K ("cut", "Cutoff"), K ("res", "Reso"), K ("drive", "Drive"), K ("mix", "Mix"), K ("key", "Key") };
        std::vector<Component*> routes;
        for (auto [id, t] : { std::pair { "rA", "A" }, { "rB", "B" }, { "rC", "C" }, { "rN", "N" } })
            routes.push_back (&b.add<Toggle> (state, pid::filt (f, id), t, "pill", kiwi::amber));
        Component* serial = f == 1 ? &b.add<Toggle> (state, "filt_serial", "Serial", "pill", kiwi::amber) : nullptr;
        b.layout = [&type, &view, knobs, routes, serial] (Rectangle<int> r)
        {
            type.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            auto bottom = r.removeFromBottom (22);
            r.removeFromBottom (4);
            auto knobRow = r.removeFromBottom (52);
            view.setBounds (r);
            layoutRow (knobRow, knobs, 2);
            auto rr = routes;
            if (serial != nullptr) { serial->setBounds (bottom.removeFromRight (64));  bottom.removeFromRight (6); }
            layoutRow (bottom, rr, 4);
        };
        return b;
    }

    Box& envPanel (Holder& page)
    {
        auto& b = page.add<Box> ("ENVELOPES", kiwi::coral);
        auto& view = b.add<EnvView> (state);
        animated.push_back (&view);
        auto sets = std::make_shared<std::vector<std::vector<Component*>>>();
        for (int i = 0; i < numEnv; ++i)
        {
            std::vector<Component*> s;
            for (auto [id, t] : { std::pair { "del", "Delay" }, { "att", "Attack" }, { "hold", "Hold" }, { "dec", "Decay" }, { "sus", "Sustain" }, { "rel", "Release" } })
            {
                auto& kn = b.add<Knob> (state, pid::env (i, id), t, kiwi::coral);
                kn.setVisible (i == 0);
                s.push_back (&kn);
            }
            sets->push_back (s);
        }
        auto& tabsRow = b.add<IndexTabs> (numEnv, kiwi::coral, [sets, &view] (int i)
        {
            for (size_t j = 0; j < sets->size(); ++j) for (auto* c : (*sets)[j]) c->setVisible ((int) j == i);
            view.setIndex (i);
        });
        b.layout = [&b, &tabsRow, &view, sets] (Rectangle<int> r)
        {
            tabsRow.setBounds (b.headerArea().removeFromRight (120).reduced (0, 4));
            auto knobs = r.removeFromBottom (2 * 52 + 4);
            r.removeFromBottom (4);
            view.setBounds (r);
            for (auto& s : *sets) knobGrid (knobs, s, 3, 52);
        };
        return b;
    }

    Box& lfoPanel (Holder& page)
    {
        auto& b = page.add<Box> ("LFOS", kiwi::sky);
        auto& view = b.add<LfoView> (state);
        animated.push_back (&view);
        auto sets = std::make_shared<std::vector<std::vector<Component*>>>();
        for (int i = 0; i < numLfo; ++i)
        {
            std::vector<Component*> s;
            s.push_back (&b.add<Choice> (state, pid::lfo (i, "shape"), "Shape", kiwi::sky));
            s.push_back (&b.add<Choice> (state, pid::lfo (i, "sync"), "Sync", kiwi::sky));
            s.push_back (&b.add<Choice> (state, pid::lfo (i, "mode"), "Mode", kiwi::sky));
            for (auto [id, t] : { std::pair { "rate", "Rate" }, { "rise", "Rise" }, { "smooth", "Smooth" }, { "phase", "Phase" } })
                s.push_back (&b.add<Knob> (state, pid::lfo (i, id), t, kiwi::sky));
            s.push_back (&b.add<Toggle> (state, pid::lfo (i, "bip"), "Bipolar", "pill", kiwi::sky));
            for (auto* c : s) c->setVisible (i == 0);
            sets->push_back (s);
        }
        auto& tabsRow = b.add<IndexTabs> (numLfo, kiwi::sky, [sets, &view] (int i)
        {
            for (size_t j = 0; j < sets->size(); ++j) for (auto* c : (*sets)[j]) c->setVisible ((int) j == i);
            view.setIndex (i);
        });
        b.layout = [&b, &tabsRow, &view, sets] (Rectangle<int> r)
        {
            tabsRow.setBounds (b.headerArea().removeFromRight (120).reduced (0, 4));
            for (auto& s : *sets)
            {
                auto a = r;
                layoutRow (a.removeFromTop (Choice::captionHeight + 24), { s[0], s[1], s[2] }, 4);
                a.removeFromTop (4);
                auto bottom = a.removeFromBottom (52);
                s[7]->setBounds (bottom.removeFromRight (62).withSizeKeepingCentre (62, 22));
                layoutRow (bottom, { s[3], s[4], s[5], s[6] }, 2);
                a.removeFromBottom (4);
                view.setBounds (a);
            }
        };
        return b;
    }

    std::unique_ptr<Component> buildOscPage()
    {
        auto page = std::make_unique<Holder>();
        auto& pg = *page;
        Box* osc[3] = { &oscPanel (pg, 0), &oscPanel (pg, 1), &oscPanel (pg, 2) };

        auto& noise = pg.add<Box> ("NOISE", kiwi::textDim);
        noise.power (state, "noise_on", kiwi::green);
        auto& nType = noise.add<Choice> (state, "noise_type");
        auto& nLevel = noise.add<Knob> (state, "noise_level", "Level");
        auto& nPan = noise.add<Knob> (state, "noise_pan", "Pan");
        noise.layout = [&] (Rectangle<int> r)
        {
            nType.setBounds (r.removeFromLeft (r.getWidth() / 3).withSizeKeepingCentre (r.getWidth() / 3, 24));
            r.removeFromLeft (6);
            layoutRow (r, { &nLevel, &nPan }, 4);
        };

        auto& bass = pg.add<Box> ("BASS OSCILLATOR (MONO)", kiwi::green);
        bass.power (state, "bass_on", kiwi::green);
        auto& bShape = bass.add<Choice> (state, "bass_shape", "Shape");
        auto& bPrio = bass.add<Choice> (state, "bass_prio", "Follows");
        std::vector<Component*> bk;
        for (auto [id, t] : { std::pair { "bass_oct", "Oct" }, { "bass_level", "Level" }, { "bass_glide", "Glide" }, { "bass_drive", "Drive" },
                              { "bass_tone", "Tone" }, { "bass_minhz", "Lowest" }, { "bass_att", "Attack" }, { "bass_rel", "Release" } })
            bk.push_back (&bass.add<Knob> (state, id, t));
        bass.layout = [&bShape, &bPrio, bk] (Rectangle<int> r)
        {
            layoutRow (r.removeFromTop (Choice::captionHeight + 24), { &bShape, &bPrio }, 6);
            r.removeFromTop (6);
            knobGrid (r, bk, 4, 52);
        };

        Box* filt[2] = { &filterPanel (pg, 0), &filterPanel (pg, 1) };
        auto& env = envPanel (pg);
        auto& lfo = lfoPanel (pg);

        auto& mac = pg.add<Box> ("MACROS", kiwi::violet);
        std::vector<Component*> mk;
        for (int i = 0; i < numMacro; ++i) mk.push_back (&mac.add<Knob> (state, pid::macro (i), "Macro " + String (i + 1), kiwi::violet));
        mac.layout = [mk] (Rectangle<int> r) { knobGrid (r.withSizeKeepingCentre (r.getWidth(), 2 * 62 + 8), mk, 2, 62, 8); };

        pg.layout = [osc, &noise, &bass, filt, &env, &lfo, &mac] (Rectangle<int> r)
        {
            const int gap = 8;
            auto top = r.removeFromTop (330);
            r.removeFromTop (gap);
            auto side = top.removeFromRight (296);
            top.removeFromRight (gap);
            layoutRow (top, { osc[0], osc[1], osc[2] }, gap);
            noise.setBounds (side.removeFromTop (100));
            side.removeFromTop (gap);
            bass.setBounds (side);
            auto macro = r.removeFromRight (150);
            r.removeFromRight (gap);
            mac.setBounds (macro);
            layoutRow (r, { filt[0], filt[1], &env, &lfo }, gap);
        };
        return page;
    }

    // ---- MOD page ----------------------------------------------------------------------------------------------------------
    std::unique_ptr<Component> buildModPage()
    {
        auto page = std::make_unique<Holder>();
        auto& pg = *page;
        auto& box = pg.add<Box> ("MODULATION MATRIX", kiwi::violet);
        struct Row { Label* num; Component *src, *dst, *amt, *bip, *aux; };
        auto rows = std::make_shared<std::vector<Row>>();
        for (int s = 0; s < numSlots; ++s)
        {
            Row row;
            row.num = &box.add<Label> (String(), String (s + 1));
            row.num->setFont (kiwi::font (11.0f, true));
            row.num->setColour (Label::textColourId, kiwi::textFaint);
            row.num->setJustificationType (Justification::centredRight);
            row.src = &box.add<Choice> (state, pid::slot (s, "src"), String(), kiwi::violet);
            row.dst = &box.add<Choice> (state, pid::slot (s, "dst"), String(), kiwi::violet);
            row.amt = &box.add<BarSlider> (state, pid::slot (s, "amt"), kiwi::violet);
            row.bip = &box.add<Toggle> (state, pid::slot (s, "bip"), "+/-", "pill", kiwi::violet);
            row.aux = &box.add<Choice> (state, pid::slot (s, "aux"), String(), kiwi::violet);
            rows->push_back (row);
        }
        std::vector<Label*> heads;
        for (int c = 0; c < 2; ++c)
            for (auto* t : { "Source", "Destination", "Amount", "", "Scaled by" })
            {
                auto& l = box.add<Label> (String(), t);
                l.setFont (kiwi::caps (10.5f));
                l.setColour (Label::textColourId, kiwi::textDim);
                heads.push_back (&l);
            }
        box.layout = [rows, heads] (Rectangle<int> r)
        {
            const int gap = 24, colW = (r.getWidth() - gap) / 2, rowH = 30;
            for (int c = 0; c < 2; ++c)
            {
                auto col = r.withX (r.getX() + c * (colW + gap)).withWidth (colW);
                auto head = col.removeFromTop (18);
                head.removeFromLeft (26);
                const int w[] = { 130, 160, 0, 44, 120 };
                int left = head.getWidth() - (w[0] + w[1] + w[3] + w[4] + 16);
                const int widths[] = { w[0], w[1], left, w[3], w[4] };
                for (int i = 0; i < 5; ++i) { heads[(size_t) (c * 5 + i)]->setBounds (head.removeFromLeft (widths[i])); head.removeFromLeft (4); }
                col.removeFromTop (4);
                for (int s = c * (numSlots / 2); s < (c + 1) * (numSlots / 2); ++s)
                {
                    auto& row = (*rows)[(size_t) s];
                    auto rr = col.removeFromTop (rowH).reduced (0, 3);
                    row.num->setBounds (rr.removeFromLeft (22));
                    rr.removeFromLeft (4);
                    row.src->setBounds (rr.removeFromLeft (widths[0]));  rr.removeFromLeft (4);
                    row.dst->setBounds (rr.removeFromLeft (widths[1]));  rr.removeFromLeft (4);
                    row.amt->setBounds (rr.removeFromLeft (widths[2]));  rr.removeFromLeft (4);
                    row.bip->setBounds (rr.removeFromLeft (widths[3]));  rr.removeFromLeft (4);
                    row.aux->setBounds (rr.removeFromLeft (widths[4]));
                }
            }
        };
        auto& help = pg.add<Label> (String(), "Each slot: a source moves a destination by the amount (drag the bar; double-click resets). "
                                              "+/- makes a one-way source (an envelope, a macro, velocity) swing both ways. "
                                              "\"Scaled by\" multiplies the slot by a second source, e.g. LFO 1 to Osc A Position, scaled by the mod wheel.");
        help.setFont (kiwi::font (12.0f));
        help.setColour (Label::textColourId, kiwi::textDim);
        help.setJustificationType (Justification::topLeft);
        pg.layout = [&box, &help] (Rectangle<int> r)
        {
            help.setBounds (r.removeFromBottom (40).reduced (4, 2));
            r.removeFromBottom (6);
            box.setBounds (r);
        };
        return page;
    }

    // ---- FX page -----------------------------------------------------------------------------------------------------------
    struct FxSpec { const char* title; const char* onId; const char* choiceId; int view; std::vector<std::pair<const char*, const char*>> knobs; const char* toggleId; const char* toggleText; const char* about = nullptr; };

    std::unique_ptr<Component> buildFxPage()
    {
        auto page = std::make_unique<Holder>();
        auto& pg = *page;
        const std::vector<FxSpec> specs {
            { "DISTORTION", "dist_on", "dist_type", 1, { { "dist_drive", "Drive" }, { "dist_tone", "Tone" }, { "dist_mix", "Mix" } }, nullptr, nullptr },
            { "CHORUS", "chorus_on", nullptr, 0, { { "chorus_rate", "Rate" }, { "chorus_depth", "Depth" }, { "chorus_delay", "Delay" }, { "chorus_mix", "Mix" } }, nullptr, nullptr,
              "Three delayed copies swaying around the dry sound, left and right apart: wide and lush." },
            { "PHASER", "phaser_on", nullptr, 0, { { "phaser_rate", "Rate" }, { "phaser_depth", "Depth" }, { "phaser_freq", "Freq" }, { "phaser_fb", "Feedback" }, { "phaser_mix", "Mix" } }, nullptr, nullptr,
              "Six all-pass stages sweep notches up and down the spectrum. Feedback sharpens them." },
            { "FLANGER", "flanger_on", nullptr, 0, { { "flanger_rate", "Rate" }, { "flanger_depth", "Depth" }, { "flanger_fb", "Feedback" }, { "flanger_mix", "Mix" } }, nullptr, nullptr,
              "A very short swept delay: the jet-plane comb. Negative feedback makes it hollow." },
            { "EQ", "eq_on", nullptr, 2, { { "eq_low", "Low" }, { "eq_lowf", "Low Hz" }, { "eq_mid", "Mid" }, { "eq_midf", "Mid Hz" }, { "eq_midq", "Width" }, { "eq_high", "High" }, { "eq_highf", "High Hz" } }, nullptr, nullptr },
            { "COMPRESSOR", "comp_on", nullptr, 3, { { "comp_thresh", "Thresh" }, { "comp_ratio", "Ratio" }, { "comp_attack", "Attack" }, { "comp_release", "Release" }, { "comp_gain", "Makeup" } }, "comp_mb", "Multiband" },
            { "DELAY", "delay_on", "delay_sync", 0, { { "delay_time", "Time" }, { "delay_fb", "Feedback" }, { "delay_mix", "Mix" } }, nullptr, nullptr,
              "Echoes bounce left and right. Sync follows the song's tempo; Off uses Time in ms." },
            { "REVERB", nullptr, nullptr, 0, { { "reverb", "Amount" }, { "reverb_size", "Size" }, { "reverb_damp", "Damping" }, { "reverb_width", "Width" } }, nullptr, nullptr,
              "Always last in the chain. Amount 0 turns it off." },
        };
        std::vector<Component*> boxes;
        for (const auto& sp : specs)
        {
            auto& b = pg.add<Box> (sp.title, kiwi::amber);
            if (sp.onId != nullptr) b.power (state, sp.onId, kiwi::amber);
            Component* choice = sp.choiceId != nullptr ? &b.add<Choice> (state, sp.choiceId, String (sp.choiceId) == "delay_sync" ? "Sync" : "Type", kiwi::amber) : nullptr;
            Component* view = nullptr;
            if (sp.view == 1) view = &b.add<DistView> (state);
            if (sp.view == 2) view = &b.add<EqView> (state);
            if (sp.view == 3) view = &b.add<CompView> (state);
            if (auto* a = dynamic_cast<Animated*> (view)) animated.push_back (a);
            std::vector<Component*> knobs;
            for (auto [id, t] : sp.knobs) knobs.push_back (&b.add<Knob> (state, id, t, kiwi::amber));
            Component* toggle = sp.toggleId != nullptr ? &b.add<Toggle> (state, sp.toggleId, sp.toggleText, "pill", kiwi::amber) : nullptr;
            Label* about = nullptr;
            if (sp.about != nullptr)
            {
                about = &b.add<Label> (String(), sp.about);
                about->setFont (kiwi::font (12.5f));
                about->setColour (Label::textColourId, kiwi::textDim);
                about->setJustificationType (Justification::centred);
            }
            b.layout = [choice, view, knobs, toggle, about] (Rectangle<int> r)
            {
                if (about != nullptr)                                      // no picture: a line about the effect, the knobs in the middle
                {
                    if (choice != nullptr) { choice->setBounds (r.removeFromTop (Choice::captionHeight + 24));  r.removeFromTop (6); }
                    const int perRow = knobs.size() > 4 ? 3 : (int) knobs.size();
                    const int rowsN = ((int) knobs.size() + perRow - 1) / perRow;
                    const int kh = rowsN * 60 + (rowsN - 1) * 6;
                    about->setBounds (r.removeFromTop ((r.getHeight() - kh) / 2).reduced (6, 4));
                    knobGrid (r.removeFromTop (kh), knobs, perRow, 60, 6);
                    return;
                }
                if (choice != nullptr) { choice->setBounds (r.removeFromTop (Choice::captionHeight + 24));  r.removeFromTop (6); }
                if (toggle != nullptr) { toggle->setBounds (r.removeFromBottom (22).withSizeKeepingCentre (110, 22));  r.removeFromBottom (4); }
                const int perRow = knobs.size() > 4 ? 4 : (int) knobs.size();
                const int rowsN = ((int) knobs.size() + perRow - 1) / perRow;
                auto kArea = r.removeFromBottom (rowsN * 56 + (rowsN - 1) * 4);
                knobGrid (kArea, knobs, perRow, 56);
                if (view != nullptr) { r.removeFromBottom (6);  view->setBounds (r); }
            };
            boxes.push_back (&b);
        }
        auto& note = pg.add<Label> (String(), "Signal flows left to right, top row then bottom row. An effect that is off costs nothing.");
        note.setFont (kiwi::font (12.0f));
        note.setColour (Label::textColourId, kiwi::textDim);
        pg.layout = [boxes, &note] (Rectangle<int> r)
        {
            note.setBounds (r.removeFromBottom (22));
            r.removeFromBottom (4);
            auto top = r.removeFromTop ((r.getHeight() - 8) / 2);
            r.removeFromTop (8);
            layoutRow (top, { boxes[0], boxes[1], boxes[2], boxes[3] }, 8);
            layoutRow (r, { boxes[4], boxes[5], boxes[6], boxes[7] }, 8);
        };
        return page;
    }

    // ---- GLOBAL page --------------------------------------------------------------------------------------------------------
    std::unique_ptr<Component> buildGlobalPage()
    {
        auto page = std::make_unique<Holder>();
        auto& pg = *page;
        auto& voice = pg.add<Box> ("VOICING", kiwi::green);
        std::vector<Component*> vc { &voice.add<Choice> (state, "vmode", "Voice mode"), &voice.add<Choice> (state, "gmode", "Glide"), &voice.add<Choice> (state, "quality", "Quality") };
        std::vector<Component*> vk;
        for (auto [id, t] : { std::pair { "voices", "Voices" }, { "glide", "Glide time" }, { "vel", "Velocity" }, { "bend", "Bend range" }, { "tune", "Tune" }, { "modwheel", "Mod wheel" } })
            vk.push_back (&voice.add<Knob> (state, id, t));
        voice.layout = [vc, vk] (Rectangle<int> r)
        {
            layoutRow (r.removeFromTop (Choice::captionHeight + 24), vc, 10);
            r.removeFromTop (14);
            knobGrid (r.removeFromTop (64), vk, 6, 64, 8);
        };
        // a wind controller (NuRAD, EWI): the one setting, how far the breath opens the filters, and which way of playing is on
        auto& wind = pg.add<Box> ("WIND CONTROLLER (NURAD, EWI)", kiwi::sky);
        auto& windMode = wind.add<Choice> (state, "wind", "Wind controller", kiwi::sky);
        auto& windBright = wind.add<Knob> (state, "wind_bright", "Breath bright", kiwi::sky);
        windStatus = &wind.add<Label> (String(), "Now: playing as a keyboard");
        windStatus->setFont (kiwi::font (12.0f));
        windStatus->setColour (Label::textColourId, kiwi::textDim);
        auto& windText = wind.add<Label> (String(),
            "Plug in a NuRAD or an EWI and play: there is nothing to set up. Auto finds the breath by itself and then plays one legato line. "
            "The breath is the loudness, and it opens the low-pass filters as far as Breath bright says. A tongued note starts the note; "
            "a slur changes the pitch with no new attack. Biting glides the slurs, the lip sensor adds vibrato, and the bass oscillator follows the line. "
            "With no breath data Kiwibird plays as a keyboard.\n"
            "Off: never follow the breath.  On: always wait for it (silent until you blow).");
        windText.setFont (kiwi::font (13.0f));
        windText.setColour (Label::textColourId, kiwi::text);
        windText.setJustificationType (Justification::topLeft);
        wind.layout = [this, &windMode, &windBright, &windText] (Rectangle<int> r)
        {
            auto left = r.removeFromLeft (230);
            windMode.setBounds (left.removeFromTop (Choice::captionHeight + 24));
            left.removeFromTop (8);
            windStatus->setBounds (left.removeFromTop (20));
            r.removeFromLeft (14);
            windBright.setBounds (r.removeFromLeft (84).withSizeKeepingCentre (84, 64));
            r.removeFromLeft (14);
            windText.setBounds (r.reduced (4, 0));
        };
        auto& about = pg.add<Box> ("ABOUT KIWIBIRD", kiwi::textDim);
        auto& text = about.add<Label> (String(),
            "Three wavetable oscillators (Load... puts your own .wav in one), noise, and a mono bass oscillator that follows one note of what you play "
            "(the last or the lowest) to keep the low end tight.\n\n"
            "Quality: Normal (1x) is right for almost everything. High (2x) runs the voices at twice the sample rate, for hard warps and screaming filters "
            "at high notes, at about twice the CPU. It stays as you set it when presets change.\n\n"
            "Double-click a knob to reset it. Hover a control for its full name. The full guide is docs/WAVETABLE.md.");
        text.setFont (kiwi::font (13.0f));
        text.setColour (Label::textColourId, kiwi::text);
        text.setJustificationType (Justification::topLeft);
        about.layout = [&text] (Rectangle<int> r) { text.setBounds (r.reduced (4)); };
        pg.layout = [&voice, &wind, &about] (Rectangle<int> r)
        {
            voice.setBounds (r.removeFromTop (160));
            r.removeFromTop (8);
            wind.setBounds (r.removeFromTop (130));
            r.removeFromTop (8);
            about.setBounds (r.removeFromTop (190));
        };
        return page;
    }

    WtEditor& editor;
    WtProcessor& proc;
    APVTS& state;
    TextButton prevButton, nextButton, presetButton, saveButton;
    Knob master { state, "master", "Master" };
    Choice quality { state, "quality" };
    Label voicesLabel;
    LevelMeter meter { proc };
    std::array<TextButton, 4> tabs;
    std::array<std::unique_ptr<Component>, 4> pages;
    std::array<Panel*, numOsc> oscPanels {};
    Label* windStatus = nullptr;
    sleek::Keyboard keyboard;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
    std::vector<Animated*> animated;
    std::unique_ptr<FileChooser> chooser;
    File lastFolder;
};

// =================================================================================================================================
WtEditor::WtEditor (WtProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    showPage (0);
    proc.getPresetBroadcaster().addChangeListener (this);
    proc.getWavetableBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

WtEditor::~WtEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    proc.getWavetableBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void WtEditor::paint (Graphics& g)        { g.fillAll (kiwi::bg); }

void WtEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void WtEditor::showPage (int index)
{
    page = jlimit (0, 3, index);
    content->show (page);
}

void WtEditor::timerCallback()                                { content->tick(); }
void WtEditor::changeListenerCallback (ChangeBroadcaster*)    { content->refreshPresetName();  content->repaint(); }

} // namespace skweepy::wt
