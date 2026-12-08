#include "BassEditor.h"

#include <complex>

#include "../BassProcessor.h"

using namespace juce;

namespace skweepy::bass
{
using wt::APVTS;
using wt::Knob;
using wt::Toggle;
using wt::Choice;
using wt::Panel;
using wt::layoutRow;
using wt::paramValue;
namespace kiwi = wt::kiwi;

namespace
{
    // each synth's colour: analog amber, wavetable green, FM sky blue
    Colour synthColour (int k)       { return k == analog ? kiwi::amber : k == wavetable ? kiwi::green : kiwi::sky; }

    struct Ticking
    {
        virtual ~Ticking() = default;
        virtual void tick() = 0;
    };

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

    // =============================================================================================================================
    // The filter's response, worked out from the same structures the engine runs (s normalised to the cutoff).
    double filterMagnitude (int type, double f, double fc, double res)
    {
        using C = std::complex<double>;
        const C s (0.0, f / fc), one (1.0, 0.0);
        const double k = 2.0 - 1.94 * res;                       // the state-variable filters' damping
        const double lk = 3.9 * res;                             // the ladder's feedback
        auto svfDen = [&] (double kk) { return s * s + kk * s + one; };
        C h;
        switch (type)
        {
            case 0:  h = (1.0 + 0.35 * lk) / (std::pow (one + s, 4) + lk); break;
            case 1:  h = (1.0 + 0.35 * lk) * (one + s) * (one + s) / (std::pow (one + s, 4) + lk); break;
            case 2:  h = one / svfDen (k) / svfDen (1.41); break;
            case 3:  h = one / svfDen (k); break;
            case 4:  h = s * s / svfDen (k) * s * s / svfDen (1.41); break;
            case 5:  h = s * s / svfDen (k); break;
            case 6:  h = k * s / svfDen (k); break;
            case 7:  h = k * s / svfDen (k) * s / svfDen (1.0); break;
            case 8:  h = (s * s + one) / svfDen (k); break;
            case 9:
            case 10:
            {
                const double g = (type == 9 ? 1.0 : -1.0) * (0.2 + 0.78 * res);
                const C z = std::exp (C (0.0, -MathConstants<double>::twoPi * f / fc));
                h = (1.0 - 0.5 * res) / (one - g * z);
                break;
            }
            default:                                             // vowel: three formants that move together with the cutoff
            {
                const double kv = 0.35 - 0.25 * res;
                static const double at[] { 1.0, 2.2, 3.5 }, gain[] { 1.0, 0.55, 0.3 };
                for (int i = 0; i < 3; ++i)
                {
                    const C si (0.0, f / (fc * at[i]));
                    h += gain[i] * kv * si / (si * si + kv * si + one);
                }
                break;
            }
        }
        return std::abs (h);
    }

    // =============================================================================================================================
    // The big square filter editor. Across: the cutoff (20 Hz - 20 kHz). Up: the resonance. The curve is the filter's response;
    // the bright line is where the cutoff is right now (envelope, breath, LFO and key tracking included) while a note plays.
    class FilterEditor final : public Component, public Ticking, public SettableTooltipClient
    {
    public:
        FilterEditor (APVTS& s, BassProcessor& p, int synth) : state (s), proc (p), k (synth), accent (synthColour (synth))
        {
            cut = state.getParameter (bid (k, "cut"));
            res = state.getParameter (bid (k, "res"));
            drive = state.getParameter (bid (k, "drive"));
            type = state.getParameter (bid (k, "ftype"));
            setTooltip ("Drag: cutoff (across) and resonance (up). Mouse wheel: filter drive. Double-click: reset.");
            setRepaintsOnMouseActivity (true);
        }

        void tick() override
        {
            const auto st = proc.getStatus();
            const float live = st.cutoff[(size_t) k];
            const std::array<float, 5> now { cut->getValue(), res->getValue(), drive->getValue(), type->getValue(), live };
            if (now != last) { last = now;  repaint(); }
        }

        void paint (Graphics& g) override
        {
            const auto b = plotArea();
            g.setColour (kiwi::bgDeep);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
            g.setColour (kiwi::outline);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);

            // the grid: frequencies across, decibels up
            g.setFont (kiwi::font (10.5f));
            for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
            {
                const float x = xFor (f);
                g.setColour (kiwi::outline.withAlpha (0.6f));
                g.drawVerticalLine ((int) x, b.getY(), b.getBottom());
                g.setColour (kiwi::textFaint);
                g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), Rectangle<float> (x - 20, b.getBottom() + 2, 40, 14), Justification::centred);
            }
            for (double db = -36.0; db <= 24.0; db += 12.0)
            {
                const float y = yForDb (db);
                g.setColour (std::abs (db) < 0.1 ? kiwi::outline.brighter (0.25f) : kiwi::outline.withAlpha (0.45f));
                g.drawHorizontalLine ((int) y, b.getX(), b.getRight());
                g.setColour (kiwi::textFaint);
                if (db < 20.0) g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (b.getX() + 3, y - 13, 30, 12), Justification::centredLeft);
            }

            const int t = currentType();
            const double fc = cutHz(), r = resValue();
            Path curve, fill;
            const int n = 240;
            for (int i = 0; i <= n; ++i)
            {
                const float x = b.getX() + b.getWidth() * (float) i / (float) n;
                const double f = 20.0 * std::pow (1000.0, (double) i / (double) n);
                const double db = 20.0 * std::log10 (std::max (1.0e-6, filterMagnitude (t, f, fc, r)));
                const float y = jlimit (b.getY(), b.getBottom(), yForDb (db));
                if (i == 0) { curve.startNewSubPath (x, y);  fill.startNewSubPath (x, b.getBottom());  }
                fill.lineTo (x, y);
                curve.lineTo (x, y);
            }
            fill.lineTo (b.getRight(), b.getBottom());
            fill.closeSubPath();
            g.setGradientFill (ColourGradient (accent.withAlpha (0.35f), 0, b.getY(), accent.withAlpha (0.03f), 0, b.getBottom(), false));
            g.fillPath (fill);
            g.setColour (accent);
            g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));

            // where the cutoff is now, while a note plays
            const float live = proc.getStatus().cutoff[(size_t) k];
            if (live > 0.0f)
            {
                const float x = xFor (live);
                g.setColour (Colours::white.withAlpha (0.75f));
                g.drawLine (x, b.getY(), x, b.getBottom(), 1.6f);
                g.setFont (kiwi::caps (9.0f));
                g.drawText ("NOW", Rectangle<float> (x + 3, b.getY() + 2, 40, 12), Justification::centredLeft);
            }

            // the handle: cutoff across, resonance up
            const auto h = handlePos();
            g.setColour (accent.withAlpha (isMouseOverOrDragging() ? 0.35f : 0.2f));
            g.fillEllipse (Rectangle<float> (30, 30).withCentre (h));
            g.setColour (accent);
            g.fillEllipse (Rectangle<float> (14, 14).withCentre (h));
            g.setColour (kiwi::bgDeep);
            g.fillEllipse (Rectangle<float> (5, 5).withCentre (h));

            // the read-outs
            g.setColour (kiwi::text);
            g.setFont (kiwi::caps (13.0f));
            g.drawText (String (filterTypeNames()[(size_t) t]).toUpperCase(), Rectangle<float> (b.getX() + 8, b.getY() + 6, 260, 16), Justification::centredLeft);
            g.setColour (kiwi::textDim);
            g.setFont (kiwi::font (12.0f));
            const String info = "Cutoff " + wt::paramText (state, bid (k, "cut")) + "   Res " + wt::paramText (state, bid (k, "res"))
                              + "   Drive " + wt::paramText (state, bid (k, "drive"));
            g.drawText (info, Rectangle<float> (b.getX() + 8, b.getY() + 22, b.getWidth() - 16, 14), Justification::centredLeft);
        }

        void mouseDown (const MouseEvent& e) override
        {
            cut->beginChangeGesture();  res->beginChangeGesture();
            dragging = true;
            setFrom (e.position);
        }
        void mouseDrag (const MouseEvent& e) override   { if (dragging) setFrom (e.position); }
        void mouseUp (const MouseEvent&) override
        {
            if (! dragging) return;
            dragging = false;
            cut->endChangeGesture();  res->endChangeGesture();
        }
        void mouseDoubleClick (const MouseEvent&) override
        {
            for (auto* p : { cut, res, drive })
            {
                p->beginChangeGesture();  p->setValueNotifyingHost (p->getDefaultValue());  p->endChangeGesture();
            }
        }
        void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
        {
            drive->beginChangeGesture();
            drive->setValueNotifyingHost (jlimit (0.0f, 1.0f, drive->getValue() + (w.deltaY + w.deltaX) * 0.25f));
            drive->endChangeGesture();
        }

    private:
        Rectangle<float> plotArea() const          { return getLocalBounds().toFloat().reduced (10.0f, 10.0f).withTrimmedBottom (14.0f); }
        float xFor (double f) const
        {
            const auto b = plotArea();
            return b.getX() + b.getWidth() * (float) (std::log (jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0));
        }
        float yForDb (double db) const
        {
            const auto b = plotArea();
            return b.getY() + b.getHeight() * (float) ((24.0 - db) / 60.0);
        }
        int currentType() const                    { return jlimit (0, 11, (int) std::lround (paramValue (state, bid (k, "ftype")))); }
        double cutHz() const                       { return paramValue (state, bid (k, "cut")); }
        double resValue() const                    { return paramValue (state, bid (k, "res")); }
        Point<float> handlePos() const
        {
            const auto b = plotArea().reduced (6.0f);
            return { xFor (cutHz()), b.getBottom() - b.getHeight() * (float) resValue() };
        }
        void setFrom (Point<float> p)
        {
            const auto b = plotArea();
            const auto inner = b.reduced (6.0f);
            const double f = 20.0 * std::pow (1000.0, (double) jlimit (0.0f, 1.0f, (p.x - b.getX()) / b.getWidth()));
            const float r = jlimit (0.0f, 1.0f, (inner.getBottom() - p.y) / inner.getHeight());
            cut->setValueNotifyingHost (cut->convertTo0to1 ((float) f));
            res->setValueNotifyingHost (res->convertTo0to1 (r));
        }

        APVTS& state;
        BassProcessor& proc;
        const int k;
        const Colour accent;
        RangedAudioParameter* cut = nullptr;
        RangedAudioParameter* res = nullptr;
        RangedAudioParameter* drive = nullptr;
        RangedAudioParameter* type = nullptr;
        std::array<float, 5> last {};
        bool dragging = false;
    };

    // =============================================================================================================================
    // One cycle of the synth's wave as it is set (dim), and where the filter envelope's Wave Sweep takes it at the envelope's top
    // (bright). For FM the depth envelope is taken as fully open.
    class WaveView final : public Component, public Ticking, public SettableTooltipClient
    {
    public:
        WaveView (APVTS& s, int synth) : state (s), k (synth), accent (synthColour (synth))
        {
            setTooltip ("The wave (dim) and where the filter envelope's Wave Sweep takes it (bright)");
            for (const char* id : { "shape", "pw", "sweep", "table", "pos", "algo", "cratio", "r1", "r2", "i1", "i2", "fb" })
                if (auto* p = state.getParameter (bid (k, id))) watched.push_back (p);
        }

        void tick() override
        {
            std::vector<float> now;
            for (auto* p : watched) now.push_back (p->getValue());
            if (now != last) { last = now;  repaint(); }
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (kiwi::bgDeep);
            g.fillRoundedRectangle (b, 6.0f);
            g.setColour (kiwi::outline.withAlpha (0.6f));
            g.drawHorizontalLine ((int) b.getCentreY(), b.getX() + 4, b.getRight() - 4);
            const float sweep = v ("sweep");
            drawCycle (g, 0.0f, accent.withAlpha (0.35f), 1.4f);
            if (std::abs (sweep) > 0.001f) drawCycle (g, sweep, accent, 2.0f);
            g.setColour (kiwi::textDim);
            g.setFont (kiwi::caps (9.0f));
            g.drawText (std::abs (sweep) > 0.001f ? "WAVE SWEEP " + wt::paramText (state, bid (k, "sweep")) : String ("WAVE SWEEP OFF"),
                        b.reduced (6, 3), Justification::topRight);
        }

    private:
        float v (const char* id) const   { return state.getParameter (bid (k, id)) != nullptr ? paramValue (state, bid (k, id)) : 0.0f; }

        float sample (float t, float timbre) const
        {
            const float pi2 = MathConstants<float>::twoPi;
            if (k == analog)
            {
                const float pw = jlimit (0.05f, 0.95f, v ("pw") + 0.3f * timbre);
                const float sp = jlimit (0.0f, 1.0f, v ("shape") + timbre) * 3.0f;
                const int seg = std::min (2, (int) sp);  const float fr = sp - (float) seg;
                auto w = [&] (int i)
                {
                    if (i == 0) return std::sin (pi2 * t);
                    if (i == 1) return t < 0.25f ? 4.0f * t : t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f;
                    if (i == 2) return 2.0f * t - 1.0f;
                    return (t < pw ? 1.0f : -1.0f) + 2.0f * pw - 1.0f;
                };
                return w (seg) * (1.0f - fr) + (seg < 3 ? w (seg + 1) : 0.0f) * fr;
            }
            if (k == wavetable)
            {
                const auto& table = wt::Library::get().table ((int) std::lround (v ("table")));
                const auto pick = table.pick (jlimit (0.0f, 1.0f, v ("pos") + timbre));
                return table.read (pick, wt::toPhase ((double) t), 0);
            }
            // FM, with the depth envelope fully open
            const float shape = std::max (0.0f, 1.0f + timbre);
            const float i1 = v ("i1") * 8.0f * shape, i2 = v ("i2") * 8.0f * shape;
            const float r1 = v ("r1"), r2 = v ("r2"), rc = carrierRatio ((int) std::lround (v ("cratio")));
            const float fb = v ("fb") * 1.5f;
            const float m2 = std::sin (pi2 * t * r2 + fb * std::sin (pi2 * t * r2));
            switch ((int) std::lround (v ("algo")))
            {
                case 0:  return std::sin (pi2 * t * rc + i1 * std::sin (pi2 * t * r1 + i2 * m2));
                case 1:  return std::sin (pi2 * t * rc + i1 * std::sin (pi2 * t * r1) + i2 * m2);
                case 2:  return 0.7f * (std::sin (pi2 * t * rc + i1 * std::sin (pi2 * t * r1)) + m2 * v ("i2"));
                default:
                {
                    const float m1 = std::sin (pi2 * t * r1 + fb * std::sin (pi2 * t * r1));
                    const float c0 = std::sin (pi2 * t * rc + i1 * m1);
                    return std::sin (pi2 * t * rc + i1 * m1 + i2 * 0.5f * c0);
                }
            }
        }

        void drawCycle (Graphics& g, float timbre, Colour c, float thickness)
        {
            const auto b = getLocalBounds().toFloat().reduced (6.0f, 8.0f);
            Path p;
            const int n = 160;
            std::vector<float> ys ((size_t) n + 1);
            float peak = 1.0e-3f;
            for (int i = 0; i <= n; ++i) { ys[(size_t) i] = sample ((float) i / (float) n, timbre);  peak = std::max (peak, std::abs (ys[(size_t) i])); }
            for (int i = 0; i <= n; ++i)
            {
                const float x = b.getX() + b.getWidth() * (float) i / (float) n;
                const float y = b.getCentreY() - b.getHeight() * 0.5f * ys[(size_t) i] / peak;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (c);
            g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
        }

        APVTS& state;
        const int k;
        const Colour accent;
        std::vector<RangedAudioParameter*> watched;
        std::vector<float> last;
    };

    // a live bar: the output level or the breath
    class Meter final : public Component, public Ticking, public SettableTooltipClient
    {
    public:
        Meter (BassProcessor& p, bool breathMeter) : proc (p), breath (breathMeter) {}
        void tick() override
        {
            const auto st = proc.getStatus();
            const float v = breath ? st.breath : jlimit (0.0f, 1.0f, std::sqrt (st.level) * 1.2f);
            shown = std::max (v, shown * 0.85f);
            if (std::abs (shown - drawn) > 0.004f) { drawn = shown;  repaint(); }
        }
        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (kiwi::bgDeep);
            g.fillRoundedRectangle (b, 3.0f);
            const auto bar = b.reduced (2.0f);
            g.setColour (breath ? kiwi::sky : kiwi::green);
            g.fillRoundedRectangle (bar.withTrimmedTop (bar.getHeight() * (1.0f - drawn)), 2.0f);
        }
    private:
        BassProcessor& proc;
        const bool breath;
        float shown = 0.0f, drawn = 0.0f;
    };
}

// =================================================================================================================================
class BassEditor::Content : public Component
{
public:
    Content (BassEditor& e, BassProcessor& p) : editor (e), proc (p), state (p.apvts), keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard)
    {
        buildHeader();
        buildPlayStrip();
        for (int k = 0; k < numEngines; ++k)
        {
            pages[(size_t) k] = buildPage (k);
            addChildComponent (*pages[(size_t) k]);
        }
        keyboard.setAvailableRange (24, 96);
        keyboard.setKeyWidth (28.0f);
        keyboard.setScrollButtonsVisible (false);
        keyboard.setWantsKeyboardFocus (false);
        addAndMakeVisible (keyboard);
        setSize (baseWidth, baseHeight);
    }

    void show (int index)
    {
        for (int i = 0; i < numEngines; ++i) pages[(size_t) i]->setVisible (i == index);
        tabs[(size_t) index].setToggleState (true, dontSendNotification);
    }

    void tick()
    {
        for (auto* t : ticking)
            if (auto* c = dynamic_cast<Component*> (t); c == nullptr || c->isShowing()) t->tick();
        const auto st = proc.getStatus();
        const String b = st.breathFound ? String ("BREATH FOUND") : String ("NO BREATH YET");
        if (breathLabel.getText() != b) breathLabel.setText (b, dontSendNotification);
        refreshPresetName();
    }

    void refreshPresetName()
    {
        const String n = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (presetButton.getButtonText() != n) presetButton.setButtonText (n);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (kiwi::bg);
        auto head = getLocalBounds().removeFromTop (headerH).toFloat();
        g.setGradientFill (ColourGradient (kiwi::panelHi, 0, 0, kiwi::bg, 0, head.getBottom(), false));
        g.fillRect (head);
        g.setColour (kiwi::outline);
        g.fillRect (head.getX(), head.getBottom() - 1, head.getWidth(), 1.0f);

        // the logo: a bittern's head and long bill on a reed-brown disc, and the name
        const auto c = Point<float> (34.0f, head.getCentreY());
        g.setColour (Colour (0xff7a5a32));  g.fillEllipse (Rectangle<float> (36, 36).withCentre (c));
        g.setColour (kiwi::amber);          g.fillEllipse (Rectangle<float> (18, 18).withCentre (c.translated (-3, 0)));
        Path bill;
        bill.addTriangle (c.x + 4, c.y - 3, c.x + 4, c.y + 3, c.x + 17, c.y + 1);
        g.fillPath (bill);
        g.setColour (kiwi::seed);           g.fillEllipse (Rectangle<float> (4, 4).withCentre (c.translated (0, -2)));
        g.setColour (kiwi::text);
        g.setFont (kiwi::font (25.0f, true).withExtraKerningFactor (0.12f));
        g.drawText ("BITTERN", Rectangle<float> (60, head.getY(), 170, head.getHeight()), Justification::centredLeft);
        g.setColour (kiwi::textFaint);
        g.setFont (kiwi::caps (9.5f));
        g.drawText ("MONO BASS FOR WIND CONTROLLERS", Rectangle<float> (62, head.getCentreY() + 11, 220, 12), Justification::centredLeft);

        // the strip under the tabs
        g.setColour (kiwi::panel);
        g.fillRect (getLocalBounds().withTrimmedTop (headerH).removeFromTop (stripH).toFloat());

        // the wobble: four big knobs for all three synths, and the swing itself drawn beside them
        auto wobArea = getLocalBounds().withTrimmedTop (headerH + stripH).removeFromTop (wobbleH).reduced (10, 4).toFloat();
        g.setColour (kiwi::panel);
        g.fillRoundedRectangle (wobArea, 5.0f);
        g.setColour (kiwi::green);
        g.setFont (kiwi::caps (12.0f));
        g.drawText ("WOBBLE", wobArea.withWidth (90.0f).translated (14.0f, 0.0f), Justification::centredLeft);
        g.setColour (kiwi::textFaint);
        g.setFont (kiwi::caps (9.5f));
        g.drawText ("IN TIME WITH THE SONG, ON ALL THREE SYNTHS", wobArea.withTrimmedLeft (wobArea.getWidth() - 330.0f).withTrimmedRight (14.0f), Justification::centredRight);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (headerH).reduced (10, 8);
        head.removeFromLeft (250);
        auto right = head.removeFromRight (330);
        levelMeter.setBounds (right.removeFromRight (12).reduced (0, 2));
        right.removeFromRight (4);
        breathMeter.setBounds (right.removeFromRight (12).reduced (0, 2));
        right.removeFromRight (8);
        breathLabel.setBounds (right.removeFromRight (110));
        right.removeFromRight (8);
        master.setBounds (right.removeFromRight (64).withY (2).withHeight (headerH - 4));
        right.removeFromRight (4);
        octave.setBounds (right.removeFromRight (64).withY (2).withHeight (headerH - 4));
        auto pre = head.withSizeKeepingCentre (jmin (head.getWidth(), 400), 32);
        prevButton.setBounds (pre.removeFromLeft (32));
        nextButton.setBounds (pre.removeFromRight (32));
        pre.reduce (4, 0);
        saveButton.setBounds (pre.removeFromRight (58));
        pre.removeFromRight (4);
        presetButton.setBounds (pre);

        auto strip = r.removeFromTop (stripH).reduced (10, 4);
        auto tabArea = strip.removeFromLeft (480);
        for (int k = 0; k < numEngines; ++k)
        {
            auto t = tabArea.removeFromLeft (156).withSizeKeepingCentre (156, 34);
            powers[(size_t) k]->setBounds (t.removeFromLeft (26).withSizeKeepingCentre (22, 22));
            tabs[(size_t) k].setBounds (t.withTrimmedRight (6));
        }
        strip.removeFromLeft (10);
        std::vector<Component*> play;
        for (auto& c : playControls) play.push_back (c.get());
        layoutRow (strip, play, 6);

        auto wobRow = r.removeFromTop (wobbleH).reduced (10, 4);
        wobRow.removeFromLeft (110);
        for (auto* k : { &wobRate, &wobFilter, &wobMorph, &wobGrit })
        {
            k->setBounds (wobRow.removeFromLeft (120).reduced (4, 2));
            wobRow.removeFromLeft (30);
        }

        keyboard.setBounds (r.removeFromBottom (keyboardH).reduced (10, 4));
        for (auto& pg : pages) pg->setBounds (r.reduced (10, 6));
    }

private:
    static constexpr int headerH = 60, stripH = 56, wobbleH = 84, keyboardH = 76;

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
        breathLabel.setText ("NO BREATH YET", dontSendNotification);
        breathLabel.setFont (kiwi::caps (10.0f));
        breathLabel.setColour (Label::textColourId, kiwi::textDim);
        breathLabel.setJustificationType (Justification::centredRight);
        breathLabel.setTooltip ("Whether breath (or expression) has come in from your wind controller");
        breathMeter.setTooltip ("Breath");  levelMeter.setTooltip ("Output level");
        for (Component* c : { (Component*) &prevButton, (Component*) &nextButton, (Component*) &presetButton, (Component*) &saveButton,
                              (Component*) &master, (Component*) &octave, (Component*) &breathLabel, (Component*) &breathMeter, (Component*) &levelMeter })
            addAndMakeVisible (c);
        ticking.push_back (&breathMeter);
        ticking.push_back (&levelMeter);
        refreshPresetName();
    }

    void buildPlayStrip()
    {
        for (int k = 0; k < numEngines; ++k)
        {
            auto& b = tabs[(size_t) k];
            b.setButtonText (String (engineName (k)).toUpperCase());
            b.setClickingTogglesState (true);
            b.setRadioGroupId (2001);
            b.setColour (TextButton::buttonOnColourId, synthColour (k).withAlpha (0.9f));
            b.setColour (TextButton::textColourOnId, kiwi::bgDeep);
            b.setTooltip (String ("The ") + engineName (k) + " bass synth");
            b.onClick = [this, k] { if (tabs[(size_t) k].getToggleState()) editor.showPage (k); };
            addAndMakeVisible (b);
            powers[(size_t) k] = std::make_unique<Toggle> (state, bid (k, "on"), String(), "power", synthColour (k));
            powers[(size_t) k]->setTooltip (String ("Play the ") + engineName (k) + " synth (more than one can play at once)");
            addAndMakeVisible (*powers[(size_t) k]);
        }
        auto knob = [this] (const char* id, const char* label) { playControls.push_back (std::make_unique<Knob> (state, id, label, kiwi::coral)); };
        auto menu = [this] (const char* id, const char* caption) { playControls.push_back (std::make_unique<Choice> (state, id, caption, kiwi::coral)); };
        knob ("glide", "Glide");
        menu ("gmode", "Glide");
        menu ("dyn", "Dynamics");
        menu ("breath_src", "Breath In");
        knob ("curve", "Curve");
        knob ("bend", "Bend");
        knob ("modvib", "Vibrato");
        for (auto& c : playControls) addAndMakeVisible (*c);
        for (auto* k : { &wobRate, &wobFilter, &wobMorph, &wobGrit }) addAndMakeVisible (*k);
    }

    void presetMenu()
    {
        PopupMenu m, factory, user;
        m.addItem (1, "Init");
        const auto& fp = proc.getFactoryPresets();
        for (int i = 0; i < (int) fp.size(); ++i)
            factory.addItem (100 + i, String (fp[(size_t) i].name), true, proc.getCurrentPresetName() == String (fp[(size_t) i].name));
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

    // ---- a synth page ------------------------------------------------------------------------------------------------------
    std::unique_ptr<Component> buildPage (int k)
    {
        auto page = std::make_unique<Holder>();
        const Colour c = synthColour (k);
        auto id = [k] (const char* w) { return bid (k, w); };

        // the oscillators
        static const char* oscTitles[] = { "ANALOG OSCILLATORS", "WAVETABLE OSCILLATOR", "FM OPERATORS" };
        auto& osc = page->add<Box> (oscTitles[k], c);
        auto& wave = osc.add<WaveView> (state, k);
        ticking.push_back (&wave);
        auto K = [&] (Box& b, const char* w, const char* label) -> Component* { return &b.add<Knob> (state, id (w), label, c); };
        auto M = [&] (Box& b, const char* w, const char* caption) -> Component* { return &b.add<Choice> (state, id (w), caption, c); };
        if (k == analog)
        {
            auto row1 = std::vector<Component*> { K (osc, "shape", "Shape"), K (osc, "sweep", "Wave Sweep"), K (osc, "pw", "Width"), K (osc, "noise", "Noise") };
            auto row2 = std::vector<Component*> { M (osc, "w2", "Osc 2"), K (osc, "mix2", "Osc 2 Lvl"), K (osc, "semi2", "Semis"), K (osc, "det2", "Detune") };
            auto row3 = std::vector<Component*> { K (osc, "sub", "Sub"), M (osc, "subwave", "Sub Wave"), M (osc, "suboct", "Sub Oct"), nullptr };
            osc.layout = [&wave, row1, row2, row3, k] (Rectangle<int> r)
            {
                wave.setBounds (r.removeFromTop (r.getHeight() - (k == analog ? 8 + 3 * 68 : 8 + 44 + 8 + 2 * 68)));
                r.removeFromTop (8);
                r = knobGrid (r, row1, 4, 62, 6);
                r = knobGrid (r, row2, 4, 62, 6);
                knobGrid (r, row3, 4, 62, 6);
            };
        }
        else if (k == wavetable)
        {
            auto* table = M (osc, "table", "Table");
            auto row1 = std::vector<Component*> { K (osc, "pos", "Position"), K (osc, "sweep", "Wave Sweep"), K (osc, "posenv", "Pos Env"), K (osc, "sub", "Sub") };
            auto row2 = std::vector<Component*> { K (osc, "posatt", "Pos Att"), K (osc, "posdec", "Pos Dec"), K (osc, "voices", "Voices"), K (osc, "detune", "Detune") };
            osc.layout = [&wave, table, row1, row2, k] (Rectangle<int> r)
            {
                wave.setBounds (r.removeFromTop (r.getHeight() - (k == analog ? 8 + 3 * 68 : 8 + 44 + 8 + 2 * 68)));
                r.removeFromTop (8);
                table->setBounds (r.removeFromTop (44));
                r.removeFromTop (8);
                r = knobGrid (r, row1, 4, 62, 6);
                knobGrid (r, row2, 4, 62, 6);
            };
        }
        else
        {
            auto menus = std::vector<Component*> { M (osc, "algo", "Algorithm"), M (osc, "cratio", "Carrier") };
            auto row1 = std::vector<Component*> { K (osc, "r1", "Op 1 Ratio"), K (osc, "i1", "Op 1 Depth"), K (osc, "r2", "Op 2 Ratio"), K (osc, "i2", "Op 2 Depth") };
            auto row2 = std::vector<Component*> { K (osc, "fb", "Feedback"), K (osc, "sweep", "Wave Sweep"), K (osc, "sub", "Sub"), K (osc, "ienv", "Depth Env") };
            auto row3 = std::vector<Component*> { K (osc, "ia", "Attack"), K (osc, "id", "Decay"), K (osc, "is", "Sustain"), K (osc, "ir", "Release") };
            osc.layout = [&wave, menus, row1, row2, row3] (Rectangle<int> r)
            {
                wave.setBounds (r.removeFromTop (r.getHeight() - (42 + 6 + 3 * 62)));
                r.removeFromTop (6);
                layoutRow (r.removeFromTop (42), menus, 8);
                r.removeFromTop (6);
                r = knobGrid (r, row1, 4, 58, 4);
                r = knobGrid (r, row2, 4, 58, 4);
                knobGrid (r, row3, 4, 58, 4);
            };
        }

        auto& tune = page->add<Box> ("LEVEL & TUNING", c);
        auto tuneKnobs = std::vector<Component*> { K (tune, "level", "Level"), K (tune, "oct", "Octave"), K (tune, "semi", "Semis"), K (tune, "fine", "Fine") };
        tune.layout = [tuneKnobs] (Rectangle<int> r) { knobGrid (r.withSizeKeepingCentre (r.getWidth(), 62), tuneKnobs, 4, 62, 6); };

        auto& amp = page->add<Box> ("AMP ENVELOPE", c);
        auto ampKnobs = std::vector<Component*> { K (amp, "aa", "Attack"), K (amp, "ad", "Decay"), K (amp, "as", "Sustain"), K (amp, "ar", "Release") };
        amp.layout = [ampKnobs] (Rectangle<int> r) { knobGrid (r.withSizeKeepingCentre (r.getWidth(), 62), ampKnobs, 4, 62, 6); };

        // the filter, with its big square editor
        auto& filter = page->add<Box> ("FILTER", c);
        auto& editorSquare = filter.add<FilterEditor> (state, proc, k);
        ticking.push_back (&editorSquare);
        auto* ftype = M (filter, "ftype", "Filter Type");
        auto row1 = std::vector<Component*> { K (filter, "drive", "Drive"), K (filter, "fenv", "Env Amount"), K (filter, "key", "Key Track"), K (filter, "fbreath", "Breath") };
        auto row2 = std::vector<Component*> { K (filter, "fa", "Attack"), K (filter, "fd", "Decay"), K (filter, "fs", "Sustain"), K (filter, "fr", "Release"),
                                              K (filter, "sweep", "Wave Sweep") };
        filter.layout = [&editorSquare, ftype, row1, row2] (Rectangle<int> r)
        {
            const int controlsH = 58 + 6 + 58 + 8;
            const int side = std::min (r.getWidth(), r.getHeight() - controlsH - 6);
            editorSquare.setBounds (r.removeFromTop (side).withSizeKeepingCentre (side, side));
            r.removeFromTop (6);
            auto top = r.removeFromTop (58);
            ftype->setBounds (top.removeFromLeft (150).withSizeKeepingCentre (150, 44));
            top.removeFromLeft (8);
            layoutRow (top, row1, 4);
            r.removeFromTop (6);
            layoutRow (r.removeFromTop (58), row2, 4);
        };

        // the effects
        auto& lfo = page->add<Box> ("LFO", c);
        auto lfoMenus = std::vector<Component*> { M (lfo, "lshape", "Shape"), M (lfo, "lsync", "Sync") };
        auto& retrig = lfo.add<Toggle> (state, id ("lretrig"), "Retrigger", "pill", c);
        auto lfoKnobs = std::vector<Component*> { K (lfo, "lrate", "Rate"), K (lfo, "lpitch", "Pitch"), K (lfo, "lcut", "Cutoff"), K (lfo, "ltimb", "Wave"), K (lfo, "lamp", "Volume") };
        lfo.layout = [lfoMenus, &retrig, lfoKnobs] (Rectangle<int> r)
        {
            auto top = r.removeFromTop (44);
            retrig.setBounds (top.removeFromRight (88).withSizeKeepingCentre (88, 24).translated (0, 6));
            top.removeFromRight (8);
            layoutRow (top, lfoMenus, 8);
            r.removeFromTop (6);
            layoutRow (r.removeFromTop (60), lfoKnobs, 4);
        };

        auto& ring = page->add<Box> ("RING MOD", c);
        ring.power (state, id ("ron"), c);
        auto* rmode = M (ring, "rmode", "Mode");
        auto ringKnobs = std::vector<Component*> { K (ring, "rratio", "Ratio"), K (ring, "rhz", "Freq"), K (ring, "rmix", "Mix") };
        ring.layout = [rmode, ringKnobs] (Rectangle<int> r)
        {
            r = r.withSizeKeepingCentre (r.getWidth(), 60);
            rmode->setBounds (r.removeFromLeft (120).withSizeKeepingCentre (120, 44));
            r.removeFromLeft (8);
            layoutRow (r, ringKnobs, 4);
        };

        auto& dist = page->add<Box> ("DISTORTION", c);
        dist.power (state, id ("don"), c);
        auto* dtype = M (dist, "dtype", "Type");
        auto distKnobs = std::vector<Component*> { K (dist, "ddrive", "Drive"), K (dist, "dtone", "Tone"), K (dist, "dmix", "Mix") };
        dist.layout = [dtype, distKnobs] (Rectangle<int> r)
        {
            r = r.withSizeKeepingCentre (r.getWidth(), 60);
            dtype->setBounds (r.removeFromLeft (120).withSizeKeepingCentre (120, 44));
            r.removeFromLeft (8);
            layoutRow (r, distKnobs, 4);
        };

        auto& flanger = page->add<Box> ("FLANGER", c);
        flanger.power (state, id ("flon"), c);
        auto flKnobs = std::vector<Component*> { K (flanger, "flrate", "Rate"), K (flanger, "fldepth", "Depth"), K (flanger, "flfb", "Feedback"), K (flanger, "flmix", "Mix") };
        flanger.layout = [flKnobs] (Rectangle<int> r) { layoutRow (r.withSizeKeepingCentre (r.getWidth(), 60), flKnobs, 4); };

        page->layout = [&osc, &tune, &amp, &filter, &lfo, &ring, &dist, &flanger] (Rectangle<int> r)
        {
            constexpr int gap = 8;
            auto left = r.removeFromLeft (330);
            r.removeFromLeft (gap);
            auto right = r.removeFromRight (390);
            r.removeFromRight (gap);
            filter.setBounds (r);

            amp.setBounds (left.removeFromBottom (108));
            left.removeFromBottom (gap);
            tune.setBounds (left.removeFromBottom (108));
            left.removeFromBottom (gap);
            osc.setBounds (left);

            const int h = (right.getHeight() - 3 * gap - 150) / 3;
            lfo.setBounds (right.removeFromTop (150));
            for (Box* b : { &ring, &dist, &flanger })
            {
                right.removeFromTop (gap);
                b->setBounds (right.removeFromTop (h));
            }
        };
        return page;
    }

    BassEditor& editor;
    BassProcessor& proc;
    APVTS& state;
    TextButton prevButton, nextButton, presetButton, saveButton;
    Knob master { state, "master", "Master" };
    Knob octave { state, "octave", "Octave" };
    Knob wobRate { state, "wob_rate", "Rate", kiwi::green }, wobFilter { state, "wob_filter", "Filter", kiwi::green },
         wobMorph { state, "wob_morph", "Morph", kiwi::green }, wobGrit { state, "wob_grit", "Grit", kiwi::green };
    Label breathLabel;
    Meter breathMeter { proc, true }, levelMeter { proc, false };
    std::array<TextButton, numEngines> tabs;
    std::array<std::unique_ptr<Toggle>, numEngines> powers;
    std::vector<std::unique_ptr<Component>> playControls;
    std::array<std::unique_ptr<Component>, numEngines> pages;
    MidiKeyboardComponent keyboard;
    std::vector<Ticking*> ticking;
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
    // open on the first synth that plays
    int first = 0;
    for (int k = numEngines - 1; k >= 0; --k)
        if (paramValue (p.apvts, bid (k, "on")) > 0.5f) first = k;
    showPage (first);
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

void BassEditor::paint (Graphics& g)        { g.fillAll (kiwi::bg); }

void BassEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void BassEditor::showPage (int index)
{
    page = jlimit (0, numEngines - 1, index);
    content->show (page);
}

void BassEditor::timerCallback()                                { content->tick(); }

void BassEditor::changeListenerCallback (ChangeBroadcaster*)
{
    content->refreshPresetName();
    content->repaint();
    // a preset that switches the shown synth off: show one that plays
    if (paramValue (proc.apvts, bid (page, "on")) < 0.5f)
        for (int k = 0; k < numEngines; ++k)
            if (paramValue (proc.apvts, bid (k, "on")) > 0.5f) { showPage (k);  break; }
}

} // namespace skweepy::bass
