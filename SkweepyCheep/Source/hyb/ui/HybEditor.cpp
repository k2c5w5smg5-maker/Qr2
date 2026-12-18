#include "HybEditor.h"

#include "../HybProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

using namespace juce;

namespace skweepy::hyb
{
using wt::APVTS;
using wt::BarSlider;
using wt::Choice;
using wt::Knob;
using wt::Panel;
using wt::Toggle;
using wt::layoutRow;
using wt::paramValue;
namespace kiwi = wt::kiwi;

namespace
{
    Colour slotColour (int slot)     { return slot == 0 ? kiwi::amber : kiwi::sky; }

    // one cycle of a sound at a place (0..1) along its cycles, as n points
    void readCycle (const Analysis& a, float pos01, float* out, int n)
    {
        if (a.empty() || a.cycles.empty()) { std::fill (out, out + n, 0.0f); return; }
        const int frame = jlimit (0, a.cycles.numFrames - 1, roundToInt (pos01 * (float) (a.cycles.numFrames - 1)));
        const float* d = a.cycles.data (frame, 0);
        for (int i = 0; i < n; ++i) out[i] = d[(size_t) i * (size_t) wt::frameSize / (size_t) n];
    }

    // ---- a sound, taken apart: its outline with the attack sample marked, its pitch curve and its amp curve ----------------
    class SoundView final : public Component, public SettableTooltipClient
    {
    public:
        SoundView (HybProcessor& p, int whichSlot) : proc (p), slot (whichSlot) {}

        void refresh()                { analysis = proc.getAnalysis (slot); repaint(); }
        void setDropHighlight (bool on)   { if (on != dropping) { dropping = on; repaint(); } }
        void tick()
        {
            const auto st = proc.getStatus();
            const float p = slot == 0 ? st.positionA : st.positionB;
            if (std::abs (p - cursor) > 0.002f) { cursor = p; repaint(); }
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const Colour c = slotColour (slot);
            g.setColour (kiwi::bgDeep);
            g.fillRoundedRectangle (b, 5.0f);
            const auto a = analysis;
            if (a == nullptr || a->empty() || a->overviewSeconds <= 0.0f)
            {
                g.setColour (kiwi::textDim);
                g.setFont (kiwi::font (13.0f));
                g.drawText ("Nothing here could be cut into cycles. Drop a single held note.", b, Justification::centred);
                return;
            }
            const auto area = b.reduced (6.0f, 16.0f);
            const float total = a->overviewSeconds;
            auto xAt = [&] (float seconds) { return area.getX() + area.getWidth() * jlimit (0.0f, 1.0f, seconds / total); };

            // the attack sample's stretch
            const float xAttack = xAt (a->attackSeconds);
            g.setColour (kiwi::coral.withAlpha (0.16f));
            g.fillRect (Rectangle<float> (area.getX(), b.getY() + 2, xAttack - area.getX(), b.getHeight() - 4));
            g.setColour (kiwi::coral.withAlpha (0.8f));
            g.fillRect (xAttack - 0.5f, b.getY() + 2, 1.0f, b.getHeight() - 4);

            // the outline
            Path top;
            const int cols = (int) a->overview.size();
            const float mid = area.getCentreY(), half = area.getHeight() * 0.5f;
            top.startNewSubPath (area.getX(), mid);
            for (int i = 0; i < cols; ++i) top.lineTo (area.getX() + area.getWidth() * (float) i / (float) (cols - 1), mid - half * a->overview[(size_t) i]);
            for (int i = cols; --i >= 0;) top.lineTo (area.getX() + area.getWidth() * (float) i / (float) (cols - 1), mid + half * a->overview[(size_t) i]);
            top.closeSubPath();
            g.setColour (c.withAlpha (0.22f));
            g.fillPath (top);

            // the amp curve and the pitch curve (cents around the sound's middle pitch)
            const int n = a->numCycles();
            float span = 20.0f;
            for (int i = 0; i < n; ++i) span = jmax (span, std::abs (1200.0f * std::log2 (jmax (1.0f, a->pitch[(size_t) i]) / a->basePitch)));
            span = jmin (span, 400.0f);
            Path amp, pitch;
            for (int i = 0; i < n; ++i)
            {
                const float x = xAt (a->attackSeconds + a->time[(size_t) i]);
                const float ya = area.getBottom() - area.getHeight() * a->amp[(size_t) i];
                const float cents = jlimit (-span, span, 1200.0f * std::log2 (jmax (1.0f, a->pitch[(size_t) i]) / a->basePitch));
                const float yp = mid - half * 0.9f * cents / span;
                if (i == 0) { amp.startNewSubPath (x, ya); pitch.startNewSubPath (x, yp); }
                else        { amp.lineTo (x, ya);          pitch.lineTo (x, yp); }
            }
            g.setColour (c);
            g.strokePath (amp, PathStrokeType (1.8f));
            g.setColour (kiwi::text.withAlpha (0.9f));
            g.strokePath (pitch, PathStrokeType (1.3f));

            if (cursor >= 0.0f)
            {
                g.setColour (kiwi::green);
                g.fillRect (xAt (a->attackSeconds + cursor * a->duration) - 0.75f, b.getY() + 2, 1.5f, b.getHeight() - 4);
            }

            g.setFont (kiwi::caps (9.0f));
            g.setColour (kiwi::coral);
            g.drawText ("ATTACK " + String (roundToInt (a->attackSeconds * 1000.0f)) + " MS", Rectangle<float> (area.getX() + 2, b.getY() + 3, 120, 11), Justification::centredLeft);
            g.setColour (c);
            g.drawText ("AMP CURVE", Rectangle<float> (b.getRight() - 210, b.getY() + 3, 70, 11), Justification::centredRight);
            g.setColour (kiwi::text);
            g.drawText ("PITCH CURVE  +/-" + String (roundToInt (span)) + " CENTS", Rectangle<float> (b.getRight() - 136, b.getY() + 3, 130, 11), Justification::centredRight);
            g.setColour (kiwi::textDim);
            g.drawText (String (n) + " CYCLES   " + (a->pitched ? String (a->basePitch, 1) + " HZ" : String ("NO STEADY PITCH")) + "   " + String (a->duration + a->attackSeconds, 2) + " S",
                        Rectangle<float> (area.getX() + 2, b.getBottom() - 14, 300, 11), Justification::centredLeft);

            if (dropping)
            {
                g.setColour (c);
                g.drawRoundedRectangle (b.reduced (1.5f), 5.0f, 3.0f);
            }
        }

    private:
        HybProcessor& proc;
        const int slot;
        std::shared_ptr<const Analysis> analysis;
        float cursor = -1.0f;
        bool dropping = false;
    };

    // ---- the cycle being played: A's, B's and the hybrid made of them ---------------------------------------------------------
    // the cycles' blend being heard: the newest note's, or (no note) what a new note would start with
    float cycleMix (HybProcessor& p)
    {
        if (const auto st = p.getStatus(); st.cycles >= 0.0f) return st.cycles;
        const bool adv = paramValue (p.apvts, "blend_adv") > 0.5f;
        float m = paramValue (p.apvts, adv ? "cyc_mix" : "blend");
        if (paramValue (p.apvts, "mod_cyc") > 0.5f) m += paramValue (p.apvts, "xy_x");
        return jlimit (0.0f, 1.0f, m);
    }

    class CycleView final : public Component, public SettableTooltipClient
    {
    public:
        CycleView (HybProcessor& p) : proc (p) {}

        void refresh()                { a = proc.getAnalysis (0); b = proc.getAnalysis (1); key = -1.0f; tick(); }
        void tick()
        {
            const auto st = proc.getStatus();
            const float mix = cycleMix (proc), mode = paramValue (proc.apvts, "cyc_mode");
            const float k = mix * 31.0f + mode * 7.0f + jmax (0.0f, st.positionA) * 3.0f + jmax (0.0f, st.positionB) * 5.0f;
            if (std::abs (k - key) < 0.003f) return;
            key = k;
            posA = st.positionA < 0.0f ? 0.5f : st.positionA;
            posB = st.positionB < 0.0f ? 0.5f : st.positionB;
            repaint();
        }

        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (kiwi::bgDeep);
            g.fillRoundedRectangle (r, 5.0f);
            if (a == nullptr || b == nullptr) return;
            constexpr int n = 256;
            float ca[n], cb[n];
            readCycle (*a, posA, ca, n);
            readCycle (*b, posB, cb, n);
            const float mix = cycleMix (proc);
            const int mode = roundToInt (paramValue (proc.apvts, "cyc_mode"));

            // what plays: two cycles in a row, so "alternate" shows its pattern
            const auto area = r.reduced (8.0f, 16.0f);
            float peak = 0.2f;
            for (int i = 0; i < n; ++i) peak = jmax (peak, std::abs (ca[i]), std::abs (cb[i]));
            const int cyclesShown = mode == cycleAlternate ? 4 : 2;
            float cm[n];                                             // Morph: the one wave whose harmonics lie between the two
            if (mode == cycleMorph)
            {
                const int ia = jlimit (0, a->numCycles() - 1, roundToInt (posA * (float) (a->numCycles() - 1)));
                const int ib = jlimit (0, b->numCycles() - 1, roundToInt (posB * (float) (b->numCycles() - 1)));
                const float* la = a->logs (ia);  const float* lb = b->logs (ib);  const float* pa = a->phases (ia);  const float* pb = b->phases (ib);
                const float* ma = a->levels (ia);  const float* mb = b->levels (ib);
                for (int i = 0; i < n; ++i) cm[i] = 0.0f;
                for (int k = 0; k < 48; ++k)
                {
                    float turn = pb[k] - pa[k];
                    if (turn > MathConstants<float>::pi) turn -= MathConstants<float>::twoPi; else if (turn < -MathConstants<float>::pi) turn += MathConstants<float>::twoPi;
                    const float level = mix <= 0.0005f ? ma[k] : mix >= 0.9995f ? mb[k] : std::exp (la[k] + (lb[k] - la[k]) * mix), phase = pa[k] + turn * mix;
                    for (int i = 0; i < n; ++i) cm[i] += level * std::cos (MathConstants<float>::twoPi * (float) (k + 1) * (float) i / (float) n + phase);
                }
                for (int i = 0; i < n; ++i) peak = jmax (peak, std::abs (cm[i]));
            }
            const float mid = area.getCentreY(), half = area.getHeight() * 0.5f / peak;
            float acc = 0.0f;
            for (int cyc = 0; cyc < cyclesShown; ++cyc)
            {
                bool useB = false;
                if (mode == cycleAlternate) { acc += mix; if (acc >= 1.0f - 1.0e-4f) { acc -= 1.0f; useB = true; } }
                Path p;
                const float x0 = area.getX() + area.getWidth() * (float) cyc / (float) cyclesShown, w = area.getWidth() / (float) cyclesShown;
                const float split = 1.0f - mix;
                Colour colour = kiwi::green;
                for (int i = 0; i <= n; ++i)
                {
                    const float ph = (float) i / (float) n;
                    const float va = ca[i % n], vb = cb[i % n];
                    float v = va;
                    if (mode == cycleMorph) v = cm[i % n];
                    else if (mode == cycleBlend) v = va + (vb - va) * mix;
                    else if (mode == cycleAlternate) v = useB ? vb : va;
                    else v = ph < split ? va : vb;
                    const float x = x0 + w * ph, y = mid - half * v;
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                if (mode == cycleAlternate) colour = slotColour (useB ? 1 : 0);
                g.setColour (colour);
                g.strokePath (p, PathStrokeType (1.8f));
                if (mode == cycleSplice && mix > 0.01f && mix < 0.99f)
                {
                    g.setColour (kiwi::textFaint);
                    g.fillRect (x0 + w * split - 0.5f, area.getY(), 1.0f, area.getHeight());
                }
                if (cyc > 0) { g.setColour (kiwi::outline); g.fillRect (x0 - 0.5f, area.getY(), 1.0f, area.getHeight()); }
            }
            g.setFont (kiwi::caps (9.0f));
            g.setColour (kiwi::textDim);
            static const char* what[] = { "EVERY CYCLE IS A MIX OF A'S AND B'S", "WHOLE CYCLES, SOME FROM A, SOME FROM B", "EACH CYCLE: A'S FRONT, B'S BACK",
                                          "ONE NEW WAVE: EVERY HARMONIC BETWEEN A'S AND B'S" };
            g.drawText (what[jlimit (0, 3, mode)], Rectangle<float> (r.getX() + 8, r.getY() + 3, r.getWidth() - 16, 11), Justification::centredLeft);
        }

    private:
        HybProcessor& proc;
        std::shared_ptr<const Analysis> a, b;
        float key = -1.0f, posA = 0.5f, posB = 0.5f;
    };

    // ---- one "which sound?" row: the part's name, A, a slider, B -------------------------------------------------------------
    // For MAP the whole row is its slider's parameter: a modulator dropped on the name, on A or on B lands on it too.
    class SourceRow final : public Component
    {
    public:
        SourceRow (APVTS& s, const String& id, const String& partName) : slider (s, id, kiwi::green), part (partName), param (s.getParameter (id))
        {
            skweepy::ui::setMapParam (*this, id);
            addAndMakeVisible (slider);
            aButton.setButtonText ("A");  bButton.setButtonText ("B");
            aButton.setColour (TextButton::textColourOffId, slotColour (0));
            bButton.setColour (TextButton::textColourOffId, slotColour (1));
            aButton.setTooltip (part + " from sound A");  bButton.setTooltip (part + " from sound B");
            aButton.onClick = [this] { jump (0.0); };
            bButton.onClick = [this] { jump (1.0); };
            addAndMakeVisible (aButton);  addAndMakeVisible (bButton);
        }
        void paint (Graphics& g) override
        {
            g.setColour (kiwi::text);
            g.setFont (kiwi::caps (11.0f));
            g.drawText (part.toUpperCase(), getLocalBounds().removeFromLeft (92), Justification::centredLeft);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            r.removeFromLeft (92);
            aButton.setBounds (r.removeFromLeft (28));
            bButton.setBounds (r.removeFromRight (28));
            slider.setBounds (r.reduced (4, 2));
        }
        BarSlider slider;
    private:
        // A or B: all the way, as one gesture. A host records it as one move, and with the MAP panel open the click is seen as
        // a pick of this parameter (even when the slider is there already), so the panel can put the value back.
        void jump (double to)
        {
            if (param != nullptr) param->beginChangeGesture();
            slider.setValue (to, sendNotificationSync);
            if (param != nullptr) param->endChangeGesture();
        }
        String part;
        RangedAudioParameter* param = nullptr;
        TextButton aButton, bButton;
    };

    // ---- a part of the XY pad, for MAP. The pad drives two parameters, so while the MAP panel is open it is two targets, one
    // above the other: Movement (Y) and Timbre (X). Each axis' caption beside the pad is a target for its parameter too. A
    // modulator can be dropped on any of them, and a press picks that one parameter (it is held while the mouse is down; nothing
    // moves). With the panel closed the mouse goes straight through to the pad.
    class PadSpot final : public Component, public SettableTooltipClient
    {
    public:
        PadSpot (HybProcessor& p, const String& id, const String& what) : proc (p), param (p.apvts.getParameter (id))
        {
            skweepy::ui::setMapParam (*this, id);
            setTooltip ("MAP is open: click here to pick the pad's " + what + ", or drop a modulator here");
        }
        ~PadSpot() override                                  { letGo(); }
        bool hitTest (int, int) override                     { return proc.modMap.isPicking(); }
        void mouseDown (const MouseEvent&) override          { if (param != nullptr && ! held) { held = true;  param->beginChangeGesture(); } }
        void mouseUp (const MouseEvent&) override            { letGo(); }
    private:
        void letGo()                                         { if (held) { held = false;  param->endChangeGesture(); } }
        HybProcessor& proc;
        RangedAudioParameter* param = nullptr;
        bool held = false;
    };

    // ---- the XY pad: X moves the timbre (cycles and attack) from A to B, Y the movement (pitch and amp curves). The ring is where
    // the newest note actually is, after time, velocity and note range have moved it.
    class XYPad final : public Component, public SettableTooltipClient
    {
    public:
        XYPad (HybProcessor& p, APVTS& s)
            : proc (p), ax (*s.getParameter ("xy_x"), [this] (float) { repaint(); }), ay (*s.getParameter ("xy_y"), [this] (float) { repaint(); }),
              px (s.getParameter ("xy_x")), py (s.getParameter ("xy_y"))
        {
            ax.sendInitialUpdate();  ay.sendInitialUpdate();
            setTooltip ("XY pad. Left to right: the timbre (cycles and attack) goes from A to B. Bottom to top: the movement (pitch and amp curves) goes from A to B. "
                        "The ring shows where the newest note is now. Double-click to go back to A.");
            for (auto* spot : { &movementHalf, &timbreHalf, &movementName, &timbreName }) addAndMakeVisible (*spot);
        }
        void tick()
        {
            const auto st = proc.getStatus();
            if (std::abs (st.timbre - liveX) > 0.002f || std::abs (st.movement - liveY) > 0.002f) { liveX = st.timbre; liveY = st.movement; repaint(); }
            if (proc.modMap.isPicking() != mapOpen) { mapOpen = ! mapOpen;  repaint(); }
        }
        void resized() override
        {
            const auto r = pad();
            movementHalf.setBounds (r.withBottom (r.getCentreY()));
            timbreHalf.setBounds (r.withTop (r.getCentreY()));
            movementName.setBounds (getLocalBounds().withRight (r.getX()).withY (r.getY()).withBottom (r.getBottom()));
            timbreName.setBounds (getLocalBounds().withTop (r.getBottom()).withX (r.getX()).withRight (r.getRight()));
        }
        void paint (Graphics& g) override
        {
            auto r = pad().toFloat();
            g.setColour (kiwi::bgDeep);  g.fillRoundedRectangle (r, 6.0f);
            ColourGradient wash (slotColour (0).withAlpha (0.16f), r.getX(), r.getBottom(), slotColour (1).withAlpha (0.16f), r.getRight(), r.getY(), false);
            g.setGradientFill (wash);  g.fillRoundedRectangle (r, 6.0f);
            g.setColour (kiwi::outline);
            for (int i = 1; i < 4; ++i)
            {
                g.drawVerticalLine (roundToInt (r.getX() + r.getWidth() * (float) i / 4.0f), r.getY() + 2, r.getBottom() - 2);
                g.drawHorizontalLine (roundToInt (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX() + 2, r.getRight() - 2);
            }
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
            g.setFont (kiwi::caps (11.0f));
            g.setColour (slotColour (0));  g.drawText ("A", r.reduced (6, 4), Justification::bottomLeft);
            g.setColour (slotColour (1));  g.drawText ("B", r.reduced (6, 4), Justification::topRight);
            g.setColour (kiwi::textDim);
            g.setFont (kiwi::caps (10.0f));
            const auto below = getLocalBounds().withTop ((int) r.getBottom() + 1).toFloat();
            g.drawText ("TIMBRE  >", below, Justification::centred);
            {
                Graphics::ScopedSaveState ss (g);
                g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, r.getX() - 8.0f, r.getCentreY()));
                g.drawText ("MOVEMENT  >", Rectangle<float> (r.getX() - 8.0f - r.getHeight() / 2, r.getCentreY() - 7.0f, r.getHeight(), 14.0f), Justification::centred);
            }
            if (proc.modMap.isPicking())                 // MAP is open: the pad is two targets, each with its name
            {
                const float mid = r.getCentreY();
                const Rectangle<float> halves[] = { r.withBottom (mid).reduced (3.0f, 2.5f), r.withTop (mid).reduced (3.0f, 2.5f) };
                static const char* names[] = { "MOVEMENT (Y)", "TIMBRE (X)" };
                for (int i = 0; i < 2; ++i)
                {
                    g.setColour (kiwi::bgDeep.withAlpha (0.55f));  g.fillRoundedRectangle (halves[i], 4.0f);
                    g.setColour (kiwi::amber.withAlpha (0.85f));   g.drawRoundedRectangle (halves[i], 4.0f, 1.2f);
                    g.setFont (kiwi::caps (10.0f));
                    g.setColour (kiwi::text);
                    g.drawText (names[i], halves[i], Justification::centred);
                }
            }
            if (liveX >= 0.0f)
            {
                g.setColour (kiwi::text.withAlpha (0.7f));
                g.drawEllipse (Rectangle<float> (16, 16).withCentre (toPoint (liveX, liveY)), 1.5f);
            }
            const auto dot = toPoint (px->getValue(), py->getValue());
            g.setColour (kiwi::green.withAlpha (0.25f));  g.fillEllipse (Rectangle<float> (22, 22).withCentre (dot));
            g.setColour (kiwi::green);  g.fillEllipse (Rectangle<float> (11, 11).withCentre (dot));
        }
        void mouseDown (const MouseEvent& e) override
        {
            if (proc.modMap.isPicking()) return;         // MAP is open: the pad is its targets, and a press between them moves nothing
            moving = true;
            ax.beginGesture();  ay.beginGesture();  moveTo (e.position);
        }
        void mouseDrag (const MouseEvent& e) override        { if (moving) moveTo (e.position); }
        void mouseUp (const MouseEvent&) override            { if (moving) { moving = false;  ax.endGesture();  ay.endGesture(); } }
        void mouseDoubleClick (const MouseEvent&) override   { ax.setValueAsCompleteGesture (0.0f);  ay.setValueAsCompleteGesture (0.0f); }
    private:
        Rectangle<int> pad() const                           { return getLocalBounds().withTrimmedLeft (16).withTrimmedBottom (14).reduced (1); }
        Point<float> toPoint (float x, float y) const
        {
            const auto r = pad().toFloat().reduced (7.0f);
            return { r.getX() + jlimit (0.0f, 1.0f, x) * r.getWidth(), r.getBottom() - jlimit (0.0f, 1.0f, y) * r.getHeight() };
        }
        void moveTo (Point<float> p)
        {
            const auto r = pad().toFloat().reduced (7.0f);
            ax.setValueAsPartOfGesture (jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth()));
            ay.setValueAsPartOfGesture (jlimit (0.0f, 1.0f, (r.getBottom() - p.y) / r.getHeight()));
        }
        HybProcessor& proc;
        ParameterAttachment ax, ay;
        RangedAudioParameter* px;
        RangedAudioParameter* py;
        PadSpot movementHalf { proc, "xy_y", "Movement (up and down)" }, timbreHalf { proc, "xy_x", "Timbre (left to right)" },
                movementName { proc, "xy_y", "Movement (up and down)" }, timbreName { proc, "xy_x", "Timbre (left to right)" };
        float liveX = -1.0f, liveY = -1.0f;
        bool mapOpen = false, moving = false;
    };

    // ---- a panel with words drawn over its controls (the captions of the Blend panel's groups). They are the panel's own, so a
    // card floating over the editor (loudness, MAP) covers them like everything else under it.
    class CaptionPanel final : public Panel
    {
    public:
        using Panel::Panel;
        std::function<void (Graphics&)> captions;
        void paintOverChildren (Graphics& g) override        { if (captions) captions (g); }
    };

    class Meter final : public Component, public SettableTooltipClient
    {
    public:
        explicit Meter (HybProcessor& p) : proc (p) {}
        void tick()
        {
            const float v = jlimit (0.0f, 1.0f, std::sqrt (proc.getStatus().level) * 1.2f);
            shown = std::max (v, shown * 0.85f);
            if (std::abs (shown - drawn) > 0.004f) { drawn = shown; repaint(); }
        }
        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (kiwi::bgDeep);
            g.fillRoundedRectangle (b, 3.0f);
            const auto bar = b.reduced (2.0f);
            g.setColour (kiwi::green);
            g.fillRoundedRectangle (bar.withTrimmedTop (bar.getHeight() * (1.0f - drawn)), 2.0f);
        }
    private:
        HybProcessor& proc;
        float shown = 0.0f, drawn = 0.0f;
    };
}

// =================================================================================================================================
class HybEditor::Content : public Component
{
public:
    Content (HybProcessor& p) : proc (p), state (p.apvts), keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard),
                                loudness (*this, p.loudness, kiwi::amber), mapButton (*this, p.modMap, kiwi::amber)
    {
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        // header
        prevButton.setButtonText ("<");  nextButton.setButtonText (">");
        prevButton.onClick = [this] { proc.loadAdjacentPreset (-1); };
        nextButton.onClick = [this] { proc.loadAdjacentPreset (1); };
        prevButton.setTooltip ("Previous preset");  nextButton.setTooltip ("Next preset");
        presetButton.setTooltip ("Choose a preset");
        presetButton.onClick = [this] { presetMenu(); };
        saveButton.setButtonText ("Save");
        saveButton.setTooltip ("Save the hybrid (with its two sounds) as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        level.setTooltip ("Output level");
        // MAP: these buttons open a menu or a dialog, they are no parameter's. A modulator dragged over them finds nothing.
        for (auto* b : { &prevButton, &nextButton, &presetButton, &saveButton }) skweepy::ui::setMapParam (*b, {});
        for (Component* c : { (Component*) &prevButton, (Component*) &nextButton, (Component*) &presetButton, (Component*) &saveButton, (Component*) &master, (Component*) &level })
            addAndMakeVisible (c);

        // the two sounds
        for (int k = 0; k < 2; ++k)
        {
            auto& s = sounds[(size_t) k];
            s.panel = std::make_unique<Panel> (k == 0 ? "SOUND A" : "SOUND B", slotColour (k));
            s.view = std::make_unique<SoundView> (proc, k);
            s.view->setTooltip ("The sound taken apart: the attack sample (shaded), then the cycles' amp curve and pitch curve. Drop an audio file here to use it.");
            s.pick.setTooltip ("Choose one of the built-in sounds");
            s.pick.onClick = [this, k] { soundMenu (k); };
            s.load.setButtonText ("Load file...");
            s.load.setTooltip ("Load a recording of one held note (WAV, AIFF, FLAC, OGG, MP3; up to 8 seconds are used)");
            s.load.onClick = [this, k] { chooseFile (k); };
            skweepy::ui::setMapParam (s.pick, {});        // MAP: a menu of sounds and a file dialog, no parameter's
            skweepy::ui::setMapParam (s.load, {});
            addAndMakeVisible (*s.panel);
            s.panel->addAndMakeVisible (*s.view);
            s.panel->addAndMakeVisible (s.pick);
            s.panel->addAndMakeVisible (s.load);
        }

        // Blend
        addAndMakeVisible (blendPanel);
        blendPanel.captions = [this] (Graphics& g) { paintBlendCaptions (g); };
        blendRow.slider.setTooltip ("Blend: one control from sound A to sound B for every part at once (cycles, pitch curve, amp curve, attack)");
        for (Component* c : { (Component*) &blendRow, (Component*) &advanced, (Component*) &xy, (Component*) &timeAmt, (Component*) &timeLen, (Component*) &timeCurve,
                              (Component*) &velAmt, (Component*) &keyAmt, (Component*) &keyLo, (Component*) &keyHi,
                              (Component*) &toCyc, (Component*) &toPitch, (Component*) &toAmp, (Component*) &toAtk })
            blendPanel.addAndMakeVisible (c);
        advanced.setTooltip ("Advanced: set each part's own A-to-B blend in the panel below instead of one Blend for all. The moves (time, velocity, note range, XY) still apply.");
        timeAmt.slider.setTooltip ("Blend over Time: how far each note travels while it is held (right: towards B, left: back towards A)");
        timeLen.slider.setTooltip ("How long the trip over time takes");
        timeCurve.slider.setTooltip ("The shape of the trip: early moves quickly then settles, late waits then moves");
        velAmt.slider.setTooltip ("Blend over Velocity: harder notes go further towards B (left: towards A)");
        keyAmt.slider.setTooltip ("Blend over Note Range: from the low note to the high note the blend moves this far towards B");
        keyLo.slider.setTooltip ("Note Range: the bottom note (sound A side)");
        keyHi.slider.setTooltip ("Note Range: the top note (sound B side)");
        for (auto* t : { &toCyc, &toPitch, &toAmp, &toAtk }) t->setTooltip ("Which parts the moves (time, velocity, note range and the XY pad) reach");
        advAttach = std::make_unique<ParameterAttachment> (*state.getParameter ("blend_adv"), [this] (float v) { showAdvanced (v > 0.5f); });
        advAttach->sendInitialUpdate();

        // the hybrid
        addAndMakeVisible (hybrid);
        static const char* tipsText[] = {
            "Whose cycles (the waveform, and how it changes through the note) are played",
            "Whose pitch curve (glides, drift, vibrato) the note follows",
            "Whose amp curve (swell, decay, tremolo) shapes the loudness",
            "Whose attack sample starts the note" };
        int i = 0;
        for (auto* row : { &cyclesRow, &pitchRow, &ampRow, &attackRow })
        {
            row->slider.setTooltip (tipsText[i++]);
            hybrid.addAndMakeVisible (*row);
        }
        cycleView.setTooltip ("The cycle being played. Morph makes one new wave between the two sounds; Layer plays both waves at once; Alternate plays whole cycles from one or the other; Splice joins A's front to B's back.");
        hybrid.addAndMakeVisible (cycleMode);
        hybrid.addAndMakeVisible (cycleView);

        addAndMakeVisible (curves);
        for (auto* k : { &pitchAmt, &ampAmt, &atkLevel, &atkTrack }) curves.addAndMakeVisible (*k);
        addAndMakeVisible (play);
        for (Component* c : { (Component*) &speed, (Component*) &loopStart, (Component*) &loopMode, (Component*) &fadeIn, (Component*) &release, (Component*) &glide,
                              (Component*) &monoFrame, (Component*) &bend, (Component*) &vibrato, (Component*) &breath, (Component*) &bright })
            play.addAndMakeVisible (c);
        breath.box.setTooltip ("Wind controller (NuRAD, EWI). Auto: it plays as one breath-led line as soon as its breath is found; a keyboard plays as always. "
                               "Off: breath is ignored. On: breath is expected, so nothing sounds until it comes.");
        bright.slider.setTooltip ("Breath Brightness: with a wind controller, how much a softer breath darkens the tone (0 %: not at all). A keyboard is not changed.");
        // Mono sits in a frame of its own, like the knobs beside it. For MAP a modulator dropped just beside the switch still
        // finds it, and one dropped on the empty panel finds nothing.
        monoFrame.addAndMakeVisible (mono);
        mono.setTooltip ("One note at a time; held notes slide (Glide) without a new attack");

        keyboard.setAvailableRange (24, 96);
        keyboard.setKeyWidth (25.0f);
        keyboard.setScrollButtonsVisible (false);
        keyboard.accent = kiwi::amber;
        keyboard.setWantsKeyboardFocus (false);
        addAndMakeVisible (keyboard);
        setSize (baseWidth, baseHeight);
        refreshSounds();
        refreshPresetName();
    }

    void tick()
    {
        level.tick();
        for (auto& s : sounds) if (s.view->isShowing()) s.view->tick();
        if (cycleView.isShowing()) cycleView.tick();
        if (xy.isShowing()) xy.tick();
        refreshPresetName();
    }

    void refreshSounds()
    {
        for (int k = 0; k < 2; ++k)
        {
            sounds[(size_t) k].view->refresh();
            sounds[(size_t) k].pick.setButtonText (proc.getSoundName (k) + (proc.isAnalysing (k) ? "   (analysing...)" : ""));
            const auto err = proc.getLastError (k);       // a file analysed in the background that could not be used
            if (err.isNotEmpty() && err != shownError[(size_t) k])
                proc.loudness.log.showError ("Mockingbird", err + " The sound before it stays.");
            shownError[(size_t) k] = err;
        }
        cycleView.refresh();
    }

    void refreshPresetName()
    {
        const String n = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (presetButton.getButtonText() != n) presetButton.setButtonText (n);
    }

    int slotAt (Point<int> p) const          // which sound a dropped file lands on (-1: neither)
    {
        for (int k = 0; k < 2; ++k)
            if (sounds[(size_t) k].panel->getBounds().contains (p)) return k;
        return -1;
    }
    void highlightDrop (int slot)             { for (int k = 0; k < 2; ++k) sounds[(size_t) k].view->setDropHighlight (k == slot); }

    void load (int slot, const File& f)
    {
        const auto res = proc.loadFile (slot, f);
        if (res.failed())
        {
            shownError[(size_t) jlimit (0, 1, slot)] = res.getErrorMessage();
            proc.loudness.log.showError ("Mockingbird", res.getErrorMessage());
        }
    }

    void paint (Graphics& g) override
    {
        sleek::window (g, getLocalBounds().toFloat(), kiwi::amber, Colour (0xff0d0f13), Colour (0xff040506));
        auto head = getLocalBounds().removeFromTop (headerH).toFloat();
        {   // a line of light under the top, fading out at both ends
            const auto light = kiwi::amber;
            ColourGradient line (light.withAlpha (0.0f), head.getX(), 0.0f, light.withAlpha (0.0f), head.getRight(), 0.0f, false);
            line.addColour (0.2, light.withAlpha (0.8f));  line.addColour (0.8, light.withAlpha (0.8f));
            g.setGradientFill (line);
            g.fillRect (head.getX(), head.getBottom() - 1.0f, head.getWidth(), 1.2f);
        }

        // the logo: two overlapping discs (the two sounds) with a small bird's bill, and the name
        const auto c = Point<float> (34.0f, head.getCentreY());
        g.setColour (kiwi::amber);  g.fillEllipse (Rectangle<float> (26, 26).withCentre (c.translated (-5, 0)));
        g.setColour (kiwi::sky.withAlpha (0.85f));  g.fillEllipse (Rectangle<float> (26, 26).withCentre (c.translated (7, 0)));
        Path bill;
        bill.addTriangle (c.x + 18, c.y - 4, c.x + 18, c.y + 3, c.x + 28, c.y);
        g.setColour (kiwi::text);  g.fillPath (bill);
        g.setColour (kiwi::seed);  g.fillEllipse (Rectangle<float> (4, 4).withCentre (c.translated (11, -3)));
        g.setColour (kiwi::text);
        g.setFont (kiwi::font (25.0f, true).withExtraKerningFactor (0.1f));
        g.drawText ("MOCKINGBIRD", Rectangle<float> (72, head.getY(), 230, head.getHeight()), Justification::centredLeft);
        g.setColour (kiwi::textFaint);
        g.setFont (kiwi::caps (9.5f));
        g.drawText ("TWO SOUNDS, CUT INTO CYCLES, MADE INTO ONE", Rectangle<float> (74, head.getCentreY() + 11, 280, 12), Justification::centredLeft);
    }

    void resized() override
    {
        constexpr int gap = 8;
        auto r = getLocalBounds();
        auto head = r.removeFromTop (headerH).reduced (10, 8);
        head.removeFromLeft (350);
        auto right = head.removeFromRight (110);
        level.setBounds (right.removeFromRight (12).reduced (0, 2));
        right.removeFromRight (8);
        master.setBounds (right.removeFromRight (64).withY (2).withHeight (headerH - 4));
        loudness.setBounds (head.removeFromRight (104).withSizeKeepingCentre (100, 28));
        head.removeFromRight (6);
        mapButton.setBounds (head.removeFromRight (52).withSizeKeepingCentre (52, 28));       // MAP, right beside the loudness pill
        head.removeFromRight (10);
        auto pre = head.withSizeKeepingCentre (jmin (head.getWidth(), 400), 32);
        prevButton.setBounds (pre.removeFromLeft (32));
        nextButton.setBounds (pre.removeFromRight (32));
        pre.reduce (4, 0);
        saveButton.setBounds (pre.removeFromRight (58));
        pre.removeFromRight (4);
        presetButton.setBounds (pre);

        keyboard.setBounds (r.removeFromBottom (keyboardH).reduced (10, 4));
        r.reduce (10, 6);

        auto top = r.removeFromTop (230);
        for (int k = 0; k < 2; ++k)
        {
            auto& s = sounds[(size_t) k];
            auto b = k == 0 ? top.removeFromLeft ((top.getWidth() - gap) / 2) : top.withTrimmedLeft (gap);
            s.panel->setBounds (b);
            auto body = s.panel->bodyArea();
            auto bar = body.removeFromTop (26);
            s.load.setBounds (bar.removeFromRight (96));
            bar.removeFromRight (6);
            s.pick.setBounds (bar);
            body.removeFromTop (6);
            s.view->setBounds (body);
        }
        r.removeFromTop (gap);

        blendPanel.setBounds (r.removeFromTop (blendH));
        {
            auto body = blendPanel.bodyArea();
            auto left = body.removeFromLeft (370);
            blendRow.setBounds (left.removeFromTop (36).reduced (0, 2));
            left.removeFromTop (8);
            auto advRow = left.removeFromTop (26);
            advanced.setBounds (advRow.removeFromLeft (120));
            left.removeFromTop (10);
            auto targets = left.removeFromTop (26).withTrimmedLeft (92);
            const int tw = targets.getWidth() / 4;
            for (auto* t : { &toCyc, &toPitch, &toAmp, &toAtk }) t->setBounds (targets.removeFromLeft (tw).reduced (2, 0));
            body.removeFromLeft (16);
            xy.setBounds (body.removeFromLeft (150).withSizeKeepingCentre (150, jmin (body.getHeight(), 136)));
            body.removeFromLeft (14);
            knobArea = body;
            auto k = body.withTrimmedTop (18);
            k = k.withSizeKeepingCentre (k.getWidth(), jmin (k.getHeight(), 92));
            const int kw = k.getWidth() / 7;
            auto timeR = k.removeFromLeft (kw * 3), velR = k.removeFromLeft (kw), keyR = k;
            layoutRow (timeR, { &timeAmt, &timeLen, &timeCurve }, 4);
            layoutRow (velR, { &velAmt }, 4);
            layoutRow (keyR, { &keyAmt, &keyLo, &keyHi }, 4);
            groupLabels = { timeR.withY (body.getY()).withHeight (16), velR.withY (body.getY()).withHeight (16), keyR.withY (body.getY()).withHeight (16) };
        }
        r.removeFromTop (gap);

        auto bottom = r;
        auto rightCol = bottom.removeFromRight (430);
        bottom.removeFromRight (gap);
        hybrid.setBounds (bottom);
        {
            auto body = hybrid.bodyArea();
            auto rows = body.removeFromLeft (330);
            body.removeFromLeft (10);
            const int h = jmin (34, (rows.getHeight() - 50) / 4);
            for (auto* row : { &cyclesRow, &pitchRow, &ampRow, &attackRow })
            {
                row->setBounds (rows.removeFromTop (h).reduced (0, 3));
                rows.removeFromTop (4);
            }
            cycleMode.setBounds (rows.removeFromBottom (44).withTrimmedLeft (92).withWidth (180));
            cycleView.setBounds (body);
        }
        curves.setBounds (rightCol.removeFromTop (104));
        layoutRow (curves.bodyArea().withSizeKeepingCentre (curves.bodyArea().getWidth(), 60), { &pitchAmt, &ampAmt, &atkLevel, &atkTrack }, 4);
        rightCol.removeFromTop (gap);
        play.setBounds (rightCol);
        {
            auto body = play.bodyArea();
            const int h = (body.getHeight() - 8) / 2;
            layoutRow (body.removeFromTop (h).withSizeKeepingCentre (body.getWidth(), jmin (h, 60)), { &speed, &loopStart, &loopMode, &fadeIn, &release }, 4);
            body.removeFromTop (8);
            auto row2 = body.withSizeKeepingCentre (body.getWidth(), jmin (h, 60));
            layoutRow (row2, { &glide, &monoFrame, &bend, &vibrato, &breath, &bright }, 4);
            mono.setBounds (monoFrame.getLocalBounds().withSizeKeepingCentre (jmin (monoFrame.getWidth(), 70), 24));
        }
    }

private:
    static constexpr int headerH = 60, keyboardH = 76, blendH = 152;

    // the captions over the three groups of Blend knobs, and the label of the target switches (drawn by the Blend panel, in its
    // own coordinates)
    void paintBlendCaptions (Graphics& g)
    {
        g.setFont (kiwi::caps (10.0f));
        g.setColour (kiwi::textDim);
        static const char* names[] = { "OVER TIME", "VELOCITY", "NOTE RANGE" };
        for (size_t i = 0; i < groupLabels.size(); ++i)
        {
            const auto b = groupLabels[i];
            g.drawText (names[i], b, Justification::centred);
            g.setColour (kiwi::outline);
            g.fillRect (b.getX() + 6, b.getBottom(), b.getWidth() - 12, 1);
            g.setColour (kiwi::textDim);
        }
        const auto t = toCyc.getBounds();
        g.drawText ("MOVES REACH", Rectangle<int> (blendPanel.bodyArea().getX(), t.getY(), 90, t.getHeight()), Justification::centredLeft);
        const auto a = advanced.getBounds();
        g.setFont (kiwi::font (11.5f));
        g.drawText (advancedOn ? "each part set on its own below" : "one blend for every part", Rectangle<int> (a.getRight() + 10, a.getY(), 240, a.getHeight()), Justification::centredLeft);
    }

    void showAdvanced (bool on)
    {
        advancedOn = on;
        for (auto* row : { &cyclesRow, &pitchRow, &ampRow, &attackRow }) { row->setEnabled (on);  row->setAlpha (on ? 1.0f : 0.35f); }
        blendRow.setEnabled (! on);  blendRow.setAlpha (on ? 0.35f : 1.0f);
        repaint();
    }

    void soundMenu (int slot)
    {
        PopupMenu m;
        const auto names = builtInNames();
        for (int i = 0; i < (int) names.size(); ++i) m.addItem (1 + i, String (names[(size_t) i]), true, proc.getBuiltInIndex (slot) == i);
        m.addSeparator();
        m.addItem (100, "Load a file...");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (sounds[(size_t) slot].pick), [this, slot] (int r)
        {
            if (r == 100) chooseFile (slot);
            else if (r > 0) proc.setBuiltIn (slot, r - 1);
        });
    }

    void chooseFile (int slot)
    {
        chooser = std::make_unique<FileChooser> (String ("Choose a sound for ") + (slot == 0 ? "A" : "B"), File(), HybProcessor::fileWildcard());
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, slot] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) load (slot, f);
        });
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
        auto* w = new AlertWindow ("Save preset", "Name your hybrid:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Hybrid") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Mockingbird", res.getErrorMessage());
            }
        }), true);
    }

    struct SoundUi
    {
        std::unique_ptr<Panel> panel;
        std::unique_ptr<SoundView> view;
        TextButton pick, load;
    };

    HybProcessor& proc;
    APVTS& state;
    TextButton prevButton, nextButton, presetButton, saveButton;
    Knob master { state, "master", "Volume" };
    Meter level { proc };
    std::array<SoundUi, 2> sounds;

    CaptionPanel blendPanel { "BLEND: FROM SOUND A TO SOUND B", kiwi::sky };
    SourceRow blendRow { state, "blend", "Blend" };
    Toggle advanced { state, "blend_adv", "Advanced", "pill", kiwi::sky };
    XYPad xy { proc, state };
    Knob timeAmt { state, "time_amt", "Amount", kiwi::sky }, timeLen { state, "time_len", "Time", kiwi::sky }, timeCurve { state, "time_curve", "Curve", kiwi::sky },
         velAmt { state, "vel_amt", "Amount", kiwi::sky }, keyAmt { state, "key_amt", "Amount", kiwi::sky }, keyLo { state, "key_lo", "Low", kiwi::sky },
         keyHi { state, "key_hi", "High", kiwi::sky };
    Toggle toCyc { state, "mod_cyc", "Cycles", "pill", kiwi::sky }, toPitch { state, "mod_pitch", "Pitch", "pill", kiwi::sky },
           toAmp { state, "mod_amp", "Amp", "pill", kiwi::sky }, toAtk { state, "mod_atk", "Attack", "pill", kiwi::sky };
    std::unique_ptr<ParameterAttachment> advAttach;
    bool advancedOn = false;
    Rectangle<int> knobArea;
    std::array<Rectangle<int>, 3> groupLabels;
    std::array<String, 2> shownError;

    Panel hybrid { "ADVANCED: WHICH SOUND DOES EACH PART COME FROM?", kiwi::green };
    SourceRow cyclesRow { state, "cyc_mix", "Cycles" }, pitchRow { state, "pitch_mix", "Pitch curve" }, ampRow { state, "amp_mix", "Amp curve" }, attackRow { state, "atk_mix", "Attack" };
    Choice cycleMode { state, "cyc_mode", "Cycle hybrid", kiwi::green };
    CycleView cycleView { proc };

    Panel curves { "CURVES AND ATTACK", kiwi::violet };
    Knob pitchAmt { state, "pitch_amt", "Pitch Amt", kiwi::violet }, ampAmt { state, "amp_amt", "Amp Amt", kiwi::violet },
         atkLevel { state, "atk_level", "Atk Level", kiwi::violet }, atkTrack { state, "atk_track", "Atk Key", kiwi::violet };

    Panel play { "PLAY", kiwi::coral };
    Knob speed { state, "speed", "Speed", kiwi::coral }, loopStart { state, "loop_start", "Loop From", kiwi::coral }, fadeIn { state, "fade_in", "Fade In", kiwi::coral },
         release { state, "release", "Release", kiwi::coral }, glide { state, "glide", "Glide", kiwi::coral }, bend { state, "bend", "Bend", kiwi::coral },
         vibrato { state, "vibrato", "Vibrato", kiwi::coral }, bright { state, "breath_bright", "Bright", kiwi::coral };
    Choice loopMode { state, "loop_mode", "Loop", kiwi::coral }, breath { state, "breath", "Breath", kiwi::coral };
    Toggle mono { state, "mono", "Mono", "pill", kiwi::coral };
    Component monoFrame;

    sleek::Keyboard keyboard;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
    std::unique_ptr<FileChooser> chooser;
};

// =================================================================================================================================
HybEditor::HybEditor (HybProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    proc.getPresetBroadcaster().addChangeListener (this);
    proc.getSoundBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

HybEditor::~HybEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    proc.getSoundBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void HybEditor::paint (Graphics& g)        { g.fillAll (kiwi::bg); }

void HybEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void HybEditor::timerCallback()            { content->tick(); }

void HybEditor::changeListenerCallback (ChangeBroadcaster*)
{
    content->refreshSounds();
    content->refreshPresetName();
}

bool HybEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (const auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) return true;
    return false;
}

void HybEditor::fileDragMove (const StringArray&, int x, int y)
{
    content->highlightDrop (content->slotAt (content->getLocalPoint (this, Point<int> (x, y))));
}

void HybEditor::fileDragExit (const StringArray&)    { content->highlightDrop (-1); }

void HybEditor::filesDropped (const StringArray& files, int x, int y)
{
    content->highlightDrop (-1);
    int slot = content->slotAt (content->getLocalPoint (this, Point<int> (x, y)));
    if (slot < 0) slot = 0;
    // one file: the sound it was dropped on. Two: A and B.
    int used = 0;
    for (const auto& f : files)
    {
        if (! File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) continue;
        content->load (files.size() > 1 ? used : slot, File (f));
        if (++used >= (files.size() > 1 ? 2 : 1)) break;
    }
}

} // namespace skweepy::hyb
