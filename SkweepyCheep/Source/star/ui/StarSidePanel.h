// Magpipes: the side panel. It opens at the right of the window (the window grows from 1280 to 1560 wide at 100 %; the main
// area keeps every rectangle it had). Two tabs, and the six character knobs under both:
// - VARY: four variations of the sound you have. Amount says how far they move, Diversity how much they differ from each
//   other, and four switches say what may change (oscillators, filter, modulation, effects). Each variant button plays one
//   (one step of UNDO); ORIGINAL goes back; KEEP makes the sound as it stands the start of the next ones. A list says what
//   the variation that plays changes.
// - FROM AUDIO: four sounds made from a recording. Load a file (or drop one on the tab), choose up to 4 seconds of it on the
//   waveform, set Match to Imagine and Diversity, and MAKE SOUNDS. The work runs on the plug-in's own worker; the tab only
//   asks how far it is. Each variant button loads one of the four (one step of UNDO).
//   Use chooses what all of it works from: the whole part, its tone or its hits (StarHpss.h splits them). MAKE WAVETABLE
//   makes a wavetable from it (StarFromAudioTools.h) for the oscillator chosen beside it. The play button previews it
//   through the plug-in's own output (the processor adds it after the master), in every wrapper; the square stops it. The
//   small knob beside them is the preview's level (dB on top of the loudness target it is matched to).
// - CHARACTER: Complexity, Bloom, Wobble, Thin, Brightness and Haze, -100 to +100 % (StarMutate.h says what each one moves).
//   A double-click puts one back to the middle. RESET puts all six back and the sound with them; KEEP puts the knobs back
//   to the middle and keeps the sound as it is.
// The engine side is StarMutate.h, StarMatch.h and the processor's Vary and From Audio calls. This file only draws and asks.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <functional>
#include <memory>
#include <tuple>
#include <vector>

#include "StarUiBase.h"

namespace skweepy::star::gui
{
using namespace juce;

namespace side
{
    // where the editor keeps the panel: a plain property on the plug-in's state (saved with the project, not a parameter, so
    // nothing is marked changed and the host is not told). It holds the tab that shows while the panel is open; it is left out
    // while the panel is closed.
    inline const Identifier property { "magpipesSidePanel" };
    inline constexpr int width = 276;                      // the panel; the window grows by 280 (a 4 px gap first)
    inline String percent (float v)                        { return String (roundToInt (v * 100.0f)) + " %"; }
    inline String signedPercent (float v)                  { const int p = roundToInt (v * 100.0f);  return (p > 0 ? "+" : "") + String (p) + " %"; }
    inline String seconds (double s)                       { return String (s, 2) + " s"; }
}

// ---- the header's two signs for the panel: a spray of arrows (Vary) and a window with its right part filled (the panel) --------------
class SideGlyph final : public Button
{
public:
    enum Glyph { spray, panel };
    explicit SideGlyph (Glyph g) : Button ({}), glyph (g)  {}
    void paintButton (Graphics& g, bool highlighted, bool pressed) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, Colour(), highlighted, pressed);
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        const auto c = r.getCentre().translated (0.0f, -0.5f);
        const float u = jmin (r.getWidth(), r.getHeight()) * 0.16f;
        const auto ink = (getToggleState() ? pal.onInk : pal.ink).withMultipliedAlpha (isEnabled() ? 1.0f : 0.45f);
        g.setColour (ink);
        if (glyph == panel)
        {
            const auto box = Rectangle<float> (u * 5.2f, u * 3.8f).withCentre (c);
            g.drawRoundedRectangle (box, u * 0.5f, 1.3f);
            g.fillRoundedRectangle (box.withTrimmedLeft (box.getWidth() * 0.62f), u * 0.4f);
            return;
        }
        // three arrows fanning out from one corner, each a different length: what a variation does to a sound
        const float degrees[] = { 8.0f, 45.0f, 82.0f }, lengths[] = { 3.1f, 3.6f, 2.7f };
        const auto from = c.translated (-u * 1.5f, u * 1.4f);
        for (int i = 0; i < 3; ++i)
        {
            const float a = degreesToRadians (degrees[i]);
            const Point<float> dir (std::cos (a), -std::sin (a));
            const auto tip = from + dir * (u * lengths[i]);
            Path line;
            line.startNewSubPath (from);
            line.lineTo (tip - dir * (u * 0.4f));
            g.strokePath (line, PathStrokeType (1.2f, PathStrokeType::curved, PathStrokeType::rounded));
            const Point<float> side (-dir.y, dir.x);
            Path head;
            head.addTriangle (tip + dir * (u * 0.3f), tip - dir * (u * 0.5f) + side * (u * 0.5f), tip - dir * (u * 0.5f) - side * (u * 0.5f));
            g.fillPath (head);
        }
        g.fillEllipse (Rectangle<float> (u * 0.8f, u * 0.8f).withCentre (from));
    }
private:
    Glyph glyph;
};

// ---- a variant button: a square pill with one to four small rounds in it (lit while that one plays) --------------------------------------
class VariantButton final : public Button
{
public:
    explicit VariantButton (int which) : Button ("Variant " + String (which + 1)), k (which)  {}
    void paintButton (Graphics& g, bool highlighted, bool pressed) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        drawPill (g, pal, r, getToggleState(), highlighted && isEnabled(), pressed, isEnabled() ? 1.0f : 0.4f, 0, 12.0f);
        const auto c = r.getCentre().translated (0.0f, -2.0f);
        const float u = jmin (r.getWidth(), r.getHeight()) * 0.13f;
        static const Point<float> spots[4][4] = { { { 0.0f, 0.0f } },
                                                  { { -0.75f, 0.35f }, { 0.75f, -0.35f } },
                                                  { { 0.0f, -0.8f }, { -0.85f, 0.6f }, { 0.85f, 0.6f } },
                                                  { { -0.8f, -0.8f }, { 0.8f, -0.8f }, { -0.8f, 0.8f }, { 0.8f, 0.8f } } };
        const auto ink = (getToggleState() ? pal.onInk : pal.ink).withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f);
        for (int i = 0; i <= k && i < 4; ++i)
        {
            const float s = u * (k == 0 ? 2.2f : 1.25f);
            const auto at = c + spots[k][i] * (u * 1.25f);
            g.setColour (ink.withMultipliedAlpha (0.25f));
            g.fillEllipse (Rectangle<float> (s * 1.6f, s * 1.6f).withCentre (at));
            g.setColour (ink);
            g.fillEllipse (Rectangle<float> (s, s).withCentre (at));
        }
        g.setColour (ink.withMultipliedAlpha (0.8f));
        g.setFont (spaced (9.0f, 0.1f));
        g.drawText (String (k + 1), r.withTop (r.getBottom() - 14.0f), Justification::centred);
    }
    const int k;
};

// ---- a character knob: -1 to +1 with its light from the middle. Not a juce::Slider on purpose: it writes many parameters at once,
// so nothing that moves sliders to find out what they drive (the MAP) may ever move it. Drag up or right, double-click: middle. -----------
class CharacterDial final : public Component, public SettableTooltipClient
{
public:
    CharacterDial (int character, const String& name) : which (character), label (name)  { setTitle (name); }
    const int which;
    std::function<void (float)> onChange;

    float getValue() const                                 { return value; }
    void setValue (float v, NotificationType n = sendNotificationSync)
    {
        v = jlimit (-1.0f, 1.0f, v);
        if (std::abs (v) < 0.005f) v = 0.0f;
        if (! (v < value) && ! (value < v)) return;
        value = v;
        repaint();
        if (n != dontSendNotification && onChange) onChange (value);
    }
    bool isDragging() const                                { return dragging; }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const bool hot = (isMouseOver() || dragging) && isEnabled();
        const auto disc = getLocalBounds().withTrimmedBottom (16).toFloat();
        const auto d = jmin (disc.getWidth(), disc.getHeight());
        sleek::dial (g, Rectangle<float> (d, d).withCentre (disc.getCentre()), (value + 1.0f) * 0.5f, MathConstants<float>::pi * 1.2f,
                     MathConstants<float>::pi * 2.8f, pal.tone, isEnabled(), hot, false, 0.5f);
        g.setColour (pal.label.withMultipliedAlpha (isEnabled() ? 1.0f : 0.45f));
        g.setFont (thin (12.0f));
        g.drawFittedText (hot ? side::signedPercent (value) : label, getLocalBounds().removeFromBottom (16).expanded (6, 0), Justification::centred, 1, 0.75f);
    }
    void mouseEnter (const MouseEvent&) override            { repaint(); }
    void mouseExit (const MouseEvent&) override             { repaint(); }
    void mouseDown (const MouseEvent&) override             { dragging = true;  from = value;  repaint(); }
    void mouseDrag (const MouseEvent& e) override
    {
        const auto d = e.getOffsetFromDragStart();
        setValue (from + (float) (d.x - d.y) / 160.0f);
    }
    void mouseUp (const MouseEvent&) override               { dragging = false;  repaint(); }
    void mouseDoubleClick (const MouseEvent&) override      { setValue (0.0f); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override   { setValue (value + (w.deltaY + w.deltaX) * 0.25f); }
private:
    String label;
    float value = 0.0f, from = 0.0f;
    bool dragging = false;
};

// ---- a plain slider of the panel's own (amount, diversity, match to imagine): it sets a number here, never a parameter --------------------
inline void setupPanelSlider (Slider& s, double initial, const String& tip)
{
    s.setSliderStyle (Slider::LinearHorizontal);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRange (0.0, 1.0, 0.0);
    s.setValue (initial, dontSendNotification);
    s.setDoubleClickReturnValue (true, initial);
    s.setTooltip (tip);
}

// =====================================================================================================================================
// VARY: variations of the sound you have
// =====================================================================================================================================
class VaryTab final : public Component
{
public:
    explicit VaryTab (StarProcessor& p) : proc (p)
    {
        setupPanelSlider (amount, 0.5, "How far each control moves in the variations");
        setupPanelSlider (diversity, 0.5, "How different the four are from each other (at 0 all four are the same)");
        for (auto* s : { &amount, &diversity }) { s->onValueChange = [this] { repaint(); };  addAndMakeVisible (s); }
        const char* names[] = { "OSC", "FILTER", "MOD", "FX" };
        const char* tips[] = { "The oscillators, the noise and the unison may change", "The filter and the inserts may change",
                               "The modulators and the matrix depths may change", "The effects may change" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = groups[(size_t) i];
            b.setButtonText (names[i]);
            b.setTooltip (tips[i]);
            b.setClickingTogglesState (true);
            b.setToggleState (true, dontSendNotification);
            b.setConnectedEdges ((i > 0 ? Button::ConnectedOnLeft : 0) | (i < 3 ? Button::ConnectedOnRight : 0));
            addAndMakeVisible (b);
        }
        make.setButtonText ("NEW VARIATIONS");
        make.setTooltip ("Four new sounds near the one you have. Nothing changes until you choose one");
        make.onClick = [this] { makeNew(); };
        addAndMakeVisible (make);
        for (int k = 0; k < mutate::numVariations; ++k)
        {
            auto* b = variant.add (new VariantButton (k));
            b->setTooltip ("Play variation " + String (k + 1) + " (UNDO takes it back)");
            b->onClick = [this, k] { proc.auditionVariation (k); };
            addAndMakeVisible (b);
        }
        original.setButtonText ("ORIGINAL");
        original.setTooltip ("Back to the sound the variations were made from");
        original.onClick = [this] { proc.auditionVariation (-1); };
        keep.setButtonText ("KEEP");
        keep.setTooltip ("Keep the sound as it is now: the next variations start from it");
        keep.onClick = [this] { proc.keepVariation(); };
        for (auto* b : { &original, &keep }) addAndMakeVisible (b);
        tick();
    }

    // which groups may change (mutate::Group bits)
    int groupBits() const
    {
        static const int bit[] = { mutate::gOsc, mutate::gFilter, mutate::gMod, mutate::gFx };
        int g = 0;
        for (int i = 0; i < 4; ++i) if (groups[(size_t) i].getToggleState()) g |= bit[i];
        return g;
    }
    // "New variations" with a new seed; seedForTests > 0 is used once in its place
    void makeNew()
    {
        if (groupBits() == 0) return;
        const auto seed = seedForTests != 0 ? seedForTests : (uint32) Random::getSystemRandom().nextInt() | 1u;
        seedForTests = 0;
        proc.makeVariations (seed, (float) amount.getValue(), (float) diversity.getValue(), groupBits());
        tick();
    }
    // the die on the header: four new variations of the sound as it stands, and the first one plays (one step of UNDO)
    void roll()
    {
        if (groupBits() == 0) for (auto& b : groups) b.setToggleState (true, dontSendNotification);
        makeNew();
        proc.auditionVariation (0);
        tick();
    }

    void tick()
    {
        const bool has = proc.hasVariations();
        const int now = has ? proc.getAuditioned() : -2;
        for (int k = 0; k < variant.size(); ++k)
        {
            variant[k]->setEnabled (has);
            variant[k]->setToggleState (has && now == k, dontSendNotification);
        }
        original.setEnabled (has);
        original.setToggleState (has && now == -1, dontSendNotification);
        keep.setEnabled (has);
        make.setEnabled (groupBits() != 0);
        const int rev = proc.getVaryRevision();
        if (rev != shownRevision || now != shownNow || has != shownHas)
        {
            shownRevision = rev;  shownNow = now;  shownHas = has;
            describe (has, now);
            repaint();
        }
    }

    juce::Slider amount, diversity;
    std::array<TextButton, 4> groups;
    TextButton make, original, keep;
    OwnedArray<VariantButton> variant;
    String status;                                         // what the tab says under the buttons
    StringArray changes;                                   // what the variation that plays changes, one line each
    uint32 seedForTests = 0;

    void resized() override
    {
        const int x = 14, w = getWidth() - 28;
        amount.setBounds (x + 70, 32, w - 70 - 44, 24);
        diversity.setBounds (x + 70, 60, w - 70 - 44, 24);
        for (int i = 0; i < 4; ++i) groups[(size_t) i].setBounds (x + i * w / 4, 112, (i + 1) * w / 4 - i * w / 4, 24);
        make.setBounds (x, 148, w, 30);
        const int cell = (w - 3 * 8) / 4;
        for (int k = 0; k < variant.size(); ++k) variant[k]->setBounds (x + k * (cell + 8), 210, cell, cell);
        original.setBounds (x, 210 + cell + 10, (w - 8) / 2, 24);
        keep.setBounds (x + (w - 8) / 2 + 8, 210 + cell + 10, (w - 8) / 2, 24);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const int x = 14, w = getWidth() - 28;
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 12.5f));
        g.drawText ("VARIATIONS OF THIS SOUND", Rectangle<int> (x, 6, w, 20), Justification::centredLeft);
        g.setColour (pal.label);
        g.setFont (thin (12.5f));
        g.drawText ("Amount", Rectangle<int> (x, 32, 68, 24), Justification::centredLeft);
        g.drawText ("Diversity", Rectangle<int> (x, 60, 68, 24), Justification::centredLeft);
        g.drawText (side::percent ((float) amount.getValue()), Rectangle<int> (x + w - 42, 32, 42, 24), Justification::centredRight);
        g.drawText (side::percent ((float) diversity.getValue()), Rectangle<int> (x + w - 42, 60, 42, 24), Justification::centredRight);
        g.setColour (pal.label.withMultipliedAlpha (0.75f));
        g.setFont (spaced (9.0f, 0.12f));
        g.drawText ("WHAT MAY CHANGE", Rectangle<int> (x, 94, w, 16), Justification::centredLeft);
        g.setFont (thin (12.0f).italicised());
        g.drawText ("Choose a variation, then play", Rectangle<int> (x, 186, w, 18), Justification::centred);
        const int top = original.getBottom() + 12;
        g.setColour (pal.label);
        g.setFont (thin (12.5f));
        g.drawFittedText (status, Rectangle<int> (x, top, w, 34), Justification::topLeft, 2, 0.85f);
        if (! changes.isEmpty())
        {
            auto box = Rectangle<int> (x - 4, top + 40, w + 8, getHeight() - top - 46);
            sleek::card (g, box.toFloat(), 8.0f);
            g.setColour (pal.label.withMultipliedAlpha (0.75f));
            g.setFont (spaced (9.0f, 0.12f));
            g.drawText ("IT CHANGES", box.reduced (10, 0).removeFromTop (22), Justification::centredLeft);
            g.setFont (thin (12.0f));
            auto rows = box.reduced (10, 0).withTrimmedTop (22);
            const int rowH = 17, fit = jmax (0, rows.getHeight() / rowH);
            const int shown = changes.size() > fit ? fit - 1 : changes.size();     // the last row says how many more when they do not all fit
            if (shown < changes.size())
            {
                g.setColour (pal.label.withMultipliedAlpha (0.6f));
                g.drawText ("and " + String (changes.size() - shown) + " more", rows.withTrimmedTop (shown * rowH).withHeight (rowH), Justification::centredLeft);
            }
            for (int i = 0; i < shown; ++i)
            {
                const auto row = rows.removeFromTop (rowH);
                g.setColour (pal.label.withMultipliedAlpha (0.9f));
                g.drawFittedText (changes[i].upToFirstOccurrenceOf ("\t", false, false), row.withTrimmedRight (90), Justification::centredLeft, 1, 0.8f);
                g.setColour (pal.accent.withMultipliedAlpha (0.9f));
                g.drawFittedText (changes[i].fromFirstOccurrenceOf ("\t", false, false), row.withTrimmedLeft (row.getWidth() - 88), Justification::centredRight, 1, 0.8f);
            }
        }
    }

private:
    void describe (bool has, int now)
    {
        changes.clear();
        if (! has) { status = "NEW VARIATIONS makes four new sounds near this one. Nothing changes until you choose one.";  return; }
        if (now == -1) { status = "The original plays. Choose a variation to hear it.";  return; }
        if (now < 0) { status = "The sound has changed since. Choose a variation, or the original.";  return; }
        const auto list = proc.getVariation (now);
        status = "Variation " + String (now + 1) + " plays. It changes " + String ((int) list.size()) + (list.size() == 1 ? " control." : " controls.");
        for (const auto& [id, v] : list)
            if (auto* prm = proc.apvts.getParameter (id))
            {
                const auto unit = prm->getLabel().trim();
                changes.add (prm->getName (40) + "\t" + prm->getText (prm->convertTo0to1 (v), 16) + (unit.isNotEmpty() ? " " + unit : String()));
            }
    }

    StarProcessor& proc;
    int shownRevision = -1, shownNow = -3;
    bool shownHas = false;
};

// =====================================================================================================================================
// FROM AUDIO: a file, its waveform with the chosen part, and the four sounds made from it
// =====================================================================================================================================

// ---- the waveform: an overview of the whole file on top, and under it a closer view with the chosen part (at most 4 s) ------------------
// Drag an edge of the chosen part to move it, drag inside it to move the whole part; click outside it to move the part there, or
// drag outside it to make a new part.
// A click on the overview moves the chosen part (and the closer view) there.
class WaveRange final : public Component
{
public:
    static constexpr int bins = 256;                       // the columns each view is measured in
    static constexpr double viewSpan = 8.0;                // the closer view shows at most this many seconds
    static constexpr int overviewHeight = 18;

    WaveRange()                                            { formats.registerBasicFormats();  setTitle ("Waveform"); }

    // opens a file; false (and error) when it cannot be read or holds nothing
    bool load (const File& f)
    {
        clear();
        reader.reset (formats.createReaderFor (f));
        if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0 || reader->numChannels == 0)
        {
            reader.reset();
            error = f.existsAsFile() ? "This file can't be read here. Use WAV, AIFF, FLAC, MP3 or Ogg." : "That file is not there.";
            return false;
        }
        file = f;
        fileSeconds = (double) reader->lengthInSamples / reader->sampleRate;
        overview = measure (0.0, fileSeconds);
        float loudest = 0.0f;
        for (const auto& r : overview) loudest = jmax (loudest, std::abs (r.getStart()), std::abs (r.getEnd()));
        gain = jlimit (1.0f, 8.0f, 0.95f / jmax (1.0e-4f, loudest));   // a quiet file is drawn larger (at most 8 times)
        chosen = match::limitRange (0.0, match::maxSeconds, fileSeconds);
        follow (true);
        repaint();
        return true;
    }
    void clear()
    {
        reader.reset();
        file = File();
        fileSeconds = 0.0;
        gain = 1.0f;
        overview.clear();  detail.clear();
        chosen = {};
        viewStart = viewEnd = 0.0;
        playhead = -1.0;
        error.clear();
        repaint();
    }
    bool isLoaded() const                                  { return reader != nullptr; }

    // the chosen part, kept inside the file and at most match::maxSeconds long (keepEnd: when too long, the start gives way)
    void setRange (double start, double end, bool keepEnd = false)
    {
        if (! isLoaded()) return;
        const auto r = match::limitRange (start, end, fileSeconds, keepEnd);
        if (! (r.start < chosen.start || chosen.start < r.start || r.end < chosen.end || chosen.end < r.end)) return;
        chosen = r;
        follow (false);
        repaint();
        if (onChange) onChange();
    }
    match::Range range() const                             { return chosen; }
    double seconds() const                                 { return fileSeconds; }
    void setPlayhead (double s)                            { if (s < playhead || playhead < s) { playhead = s;  repaint(); } }

    File file;
    String error;
    std::function<void()> onChange;
    bool dropHover = false;                                // a file is held over the tab

    // where things are (for the check tool too)
    Rectangle<float> overviewArea() const                  { return getLocalBounds().toFloat().reduced (6.0f, 0.0f).withTrimmedTop (4.0f).withHeight ((float) overviewHeight); }
    Rectangle<float> detailArea() const                    { return getLocalBounds().toFloat().reduced (6.0f, 0.0f).withTrimmedTop ((float) overviewHeight + 10.0f).withTrimmedBottom (16.0f); }
    float xOf (double t) const                             { const auto a = detailArea();  return a.getX() + (float) ((t - viewStart) / jmax (1.0e-9, viewEnd - viewStart)) * a.getWidth(); }
    double timeAt (float x) const                          { const auto a = detailArea();  return viewStart + (double) ((x - a.getX()) / a.getWidth()) * (viewEnd - viewStart); }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        drawScreen (g, pal, getLocalBounds().toFloat(), 8.0f);
        if (! isLoaded())
        {
            g.setColour (pal.label.withMultipliedAlpha (dropHover ? 1.0f : 0.6f));
            g.setFont (thin (13.0f));
            g.drawFittedText (dropHover ? String ("Let go to load it") : String ("Drop an audio file here\n(WAV, AIFF, FLAC, MP3 or Ogg)"),
                              getLocalBounds().reduced (12), Justification::centred, 3);
            if (dropHover) { g.setColour (pal.accent);  g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 8.0f, 1.5f); }
            return;
        }
        // the overview: the whole file, with the closer view's window and the chosen part on it
        const auto o = overviewArea();
        drawPeaks (g, overview, o, pal.line.withAlpha (0.45f), 0.0, fileSeconds, {}, {}, gain);
        const auto ox = [&] (double t) { return o.getX() + (float) (t / jmax (1.0e-9, fileSeconds)) * o.getWidth(); };
        g.setColour (Colours::white.withAlpha (0.25f));
        g.drawRect (Rectangle<float> (ox (viewStart), o.getY(), jmax (2.0f, ox (viewEnd) - ox (viewStart)), o.getHeight()), 1.0f);
        g.setColour (pal.accent.withAlpha (0.35f));
        g.fillRect (Rectangle<float> (ox (chosen.start), o.getY(), jmax (1.5f, ox (chosen.end) - ox (chosen.start)), o.getHeight()));
        // the closer view
        const auto a = detailArea();
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (roundToInt (a.getCentreY()), a.getX(), a.getRight());
        const float x0 = xOf (chosen.start), x1 = xOf (chosen.end);
        g.setColour (pal.accent.withAlpha (0.13f));
        g.fillRect (Rectangle<float> (x0, a.getY(), jmax (1.0f, x1 - x0), a.getHeight()));
        drawPeaks (g, detail, a, pal.line.withAlpha (0.35f), viewStart, viewEnd, { chosen.start, chosen.end }, pal.line, gain);
        for (float x : { x0, x1 })                         // the two edges, with a grip at the top
        {
            g.setColour (pal.accent);
            g.fillRect (Rectangle<float> (x - 0.75f, a.getY(), 1.5f, a.getHeight()));
            g.fillRoundedRectangle (Rectangle<float> (7.0f, 12.0f).withCentre ({ x, a.getY() + 6.0f }), 2.0f);
        }
        if (playhead >= 0.0)
        {
            g.setColour (runningLight());
            g.fillRect (Rectangle<float> (xOf (playhead) - 0.75f, a.getY(), 1.5f, a.getHeight()));
        }
        // the closer view's times
        g.setColour (pal.label.withMultipliedAlpha (0.6f));
        g.setFont (thin (10.5f));
        const auto foot = Rectangle<float> (a.getX(), a.getBottom() + 1.0f, a.getWidth(), 14.0f);
        g.drawText (side::seconds (viewStart), foot, Justification::centredLeft);
        g.drawText (side::seconds (viewEnd), foot, Justification::centredRight);
        g.drawText ("part up to " + side::seconds (match::maxSeconds), foot, Justification::centred);
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (! isLoaded()) return;
        held = chosen;
        if (overviewArea().expanded (0.0f, 3.0f).contains (e.position))
        {
            grab = grabOverview;
            moveCentreTo (e.position.x);
            return;
        }
        const float x0 = xOf (chosen.start), x1 = xOf (chosen.end);
        if (std::abs (e.position.x - x0) <= 6.0f && std::abs (e.position.x - x0) <= std::abs (e.position.x - x1)) grab = grabStart;
        else if (std::abs (e.position.x - x1) <= 6.0f) grab = grabEnd;
        else if (e.position.x > x0 && e.position.x < x1) grab = grabMove;
        else
        {
            grab = grabNew;                                // a click moves the part here; a drag makes a new one from here
            pressedAt = jlimit (0.0, fileSeconds, timeAt (e.position.x));
        }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (! isLoaded()) return;
        const double t = jlimit (0.0, fileSeconds, timeAt (e.position.x));
        const double dt = timeAt (e.position.x) - timeAt (e.mouseDownPosition.x);
        switch (grab)
        {
            case grabStart:    setRange (t, held.end, true);  break;
            case grabEnd:      setRange (held.start, jmax (held.start, t), false);  break;
            case grabMove:
            {
                const double len = held.length(), s = jlimit (0.0, jmax (0.0, fileSeconds - len), held.start + dt);
                setRange (s, s + len);
                break;
            }
            case grabOverview: moveCentreTo (e.position.x);  break;
            case grabNew:
                if (e.getDistanceFromDragStart() > 3) setRange (jmin (pressedAt, t), jmax (pressedAt, t), t < pressedAt);
                break;
            case grabNone:     break;
        }
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (grab == grabNew && e.getDistanceFromDragStart() <= 3)
        {
            const double len = held.length(), s = jlimit (0.0, jmax (0.0, fileSeconds - len), pressedAt);
            setRange (s, s + len);
        }
        grab = grabNone;
        follow (false);
        repaint();
    }

private:
    enum Grab { grabNone, grabStart, grabEnd, grabMove, grabOverview, grabNew };

    // the loudest point in each of `bins` columns from a to b seconds. A short span is read whole; a long one (a long file's
    // overview) a few thousand samples per column, so even a long file opens at once.
    std::vector<Range<float>> measure (double a, double b) const
    {
        std::vector<Range<float>> out;
        if (reader == nullptr || ! (b > a)) return out;
        const auto rate = reader->sampleRate;
        const auto first = (int64) (a * rate), count = jmax ((int64) 1, (int64) ((b - a) * rate));
        const int channels = (int) jmin (2u, reader->numChannels);
        const int64 perBin = jmax ((int64) 1, count / bins), most = 4096;
        for (int i = 0; i < bins; ++i)
        {
            const int64 start = first + (int64) i * count / bins;
            Range<float> levels[2];
            reader->readMaxLevels (start, jmin (perBin, most), levels, channels);
            Range<float> both = levels[0];
            if (channels > 1) both = both.getUnionWith (levels[1]);
            out.push_back (both);
        }
        return out;
    }
    // the closer view: its window follows the chosen part (always, when `always`)
    void follow (bool always)
    {
        const double span = jmin (viewSpan, fileSeconds);
        const bool inside = chosen.start >= viewStart - 1.0e-9 && chosen.end <= viewEnd + 1.0e-9 && viewEnd > viewStart;
        if (! always && (inside || grab == grabStart || grab == grabEnd || grab == grabMove || grab == grabNew)) return;
        viewStart = jlimit (0.0, jmax (0.0, fileSeconds - span), (chosen.start + chosen.end) * 0.5 - span * 0.5);
        viewEnd = viewStart + span;
        detail = measure (viewStart, viewEnd);
    }
    void moveCentreTo (float x)
    {
        const auto o = overviewArea();
        const double t = (double) ((x - o.getX()) / o.getWidth()) * fileSeconds, len = held.length();
        const double s = jlimit (0.0, jmax (0.0, fileSeconds - len), t - len * 0.5);
        setRange (s, s + len);
        follow (false);
    }
    // the columns as bars about the middle; inside `lit` (a time span) they are drawn in the light
    static void drawPeaks (Graphics& g, const std::vector<Range<float>>& peaks, Rectangle<float> r, Colour c, double from, double to, Range<double> lit, Colour litColour, float gain)
    {
        if (peaks.empty()) return;
        const float mid = r.getCentreY(), half = r.getHeight() * 0.5f;
        const float colW = r.getWidth() / (float) peaks.size();
        for (size_t i = 0; i < peaks.size(); ++i)
        {
            const double t = from + ((double) i + 0.5) / (double) peaks.size() * (to - from);
            const bool on = ! lit.isEmpty() && t >= lit.getStart() && t <= lit.getEnd();
            const float hi = jlimit (0.0f, 1.0f, peaks[i].getEnd() * gain), lo = jlimit (-1.0f, 0.0f, peaks[i].getStart() * gain);
            g.setColour (on ? litColour : c);
            const float top = mid - hi * half, bottom = mid - lo * half;
            g.fillRect (r.getX() + (float) i * colW, top, jmax (1.0f, colW - 0.3f), jmax (1.0f, bottom - top));
        }
    }

    AudioFormatManager formats;
    std::unique_ptr<AudioFormatReader> reader;
    double fileSeconds = 0.0, viewStart = 0.0, viewEnd = 0.0, playhead = -1.0, pressedAt = 0.0;
    float gain = 1.0f;                                     // how much larger the waves are drawn than they are
    match::Range chosen, held;
    std::vector<Range<float>> overview, detail;
    Grab grab = grabNone;
};

// ---- a small button with a square on it: stops the preview ---------------------------------------------------------------------------
class StopButton final : public Button
{
public:
    StopButton() : Button ("Stop")                         {}
    void paintButton (Graphics& g, bool highlighted, bool down) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, Colour(), highlighted, down);
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        const float u = jmin (r.getWidth(), r.getHeight()) * 0.34f;
        g.setColour (pal.ink.withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle (Rectangle<float> (u, u).withCentre (r.getCentre().translated (0.0f, -1.0f)), 1.5f);
    }
};

class FromAudioTab final : public Component, public FileDragAndDropTarget
{
public:
    explicit FromAudioTab (StarProcessor& p) : proc (p)
    {
        load.setButtonText ("LOAD AUDIO...");
        load.setTooltip ("Choose a recording: one note, a hit, a stab, a pad or a sung vowel (WAV, AIFF, FLAC, MP3 or Ogg)");
        load.onClick = [this] { choose(); };
        close.setButtonText (String::fromUTF8 ("\xc3\x97"));
        close.setTooltip ("Close the file");
        close.onClick = [this] { unload(); };
        wave.onChange = [this] { stopPreview();  repaint(); };
        play.setTooltip ("Play the chosen part (or its tone or hits, as Use says) through the plug-in's output");
        play.onClick = [this] { togglePreview(); };
        stop.setTooltip ("Stop the preview");
        stop.onClick = [this] { stopPreview(); };
        // the preview's level: 0 dB is matched to the loudness target; never past -1 dBFS (a juce::Slider: a setting here, not a parameter)
        level.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        level.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        level.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        level.setRange (StarProcessor::previewLevelMin, StarProcessor::previewLevelMax, 0.5);
        level.setDoubleClickReturnValue (true, 0.0);
        level.setMouseDragSensitivity (160);
        level.textFromValueFunction = [] (double v) { return (v > 0.0 ? "+" : "") + String (v, 1) + " dB"; };
        level.setValue (proc.getPreviewLevelDb(), dontSendNotification);
        level.onValueChange = [this] { proc.setPreviewLevelDb ((float) level.getValue());  levelTip();  repaint(); };
        levelTip();
        for (int i = 0; i < match::numParts; ++i) use.addItem (match::partName (i), i + 1);
        use.setSelectedId (1, dontSendNotification);
        use.setTooltip ("What MAKE SOUNDS, MAKE WAVETABLE and the play button work from: the whole part, only its tone (the steady harmonics), or only its hits (clicks, plucks, the attack's noise)");
        use.onChange = [this] { stopPreview();  repaint(); };
        for (int o = 0; o < numWt; ++o) oscPick.addItem ("Osc " + String (o + 1), o + 1);
        oscPick.setSelectedId (1, dontSendNotification);
        oscPick.setTooltip ("The oscillator the wavetable goes into (its Wavetable is set to User Wavetable)");
        makeTable.setButtonText ("MAKE WAVETABLE");
        makeTable.setTooltip ("Make a wavetable from the chosen part: one cycle at a time at the pitch it hears, spread over the part, so Position moves through the recording. "
                              "Detail says whether the sound around it is set up too (one step of UNDO)");
        makeTable.onClick = [this] { makeWavetable(); };
        detailPick.addItem (match::detailName (match::detailFull), match::detailFull + 1);
        detailPick.addItem (match::detailName (match::detailClean), match::detailClean + 1);
        detailPick.setSelectedId (match::detailFull + 1, dontSendNotification);
        detailPick.setTooltip ("Full: the wavetable and a whole sound around it (Position swept through the recording, its breath and click on a noise, "
                               "its vibrato and loudness shape), so it sounds like the recording. Clean: the wavetable alone, nothing else changes");
        keepTable.setToggleState (proc.getKeepWavetable(), dontSendNotification);
        keepTable.setTooltip ("On: a sound from MAKE SOUNDS keeps the wavetable you made from this recording on its oscillator (and its air). Off: it uses its own wavetable");
        keepTable.onClick = [this] { proc.setKeepWavetable (keepTable.getToggleState());  shownNow = -2;  tick(); };
        // AIR and LOW AIR: the Volume and Low Air of the noise that plays the made air (parameters, so they are saved and undone)
        for (auto* s : { &airVol, &airLow })
        {
            s->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            s->setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
            s->setDoubleClickReturnValue (true, 0.0);
            s->setMouseDragSensitivity (160);
            s->textFromValueFunction = [] (double v) { return v <= -47.95 ? String ("off") : (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; };
            s->onDragStart = [this, s] { if (auto* q = airParam (s)) q->beginChangeGesture(); };
            s->onDragEnd = [this, s] { if (auto* q = airParam (s)) q->endChangeGesture(); };
            s->onValueChange = [this, s]
            {
                if (auto* q = airParam (s))
                {
                    const bool drag = s->isMouseButtonDown();
                    if (! drag) q->beginChangeGesture();
                    q->setValueNotifyingHost (q->convertTo0to1 ((float) s->getValue()));
                    if (! drag) q->endChangeGesture();
                }
                repaint();
            };
        }
        airVol.setRange (-48.0, 12.0, 0.1);
        airLow.setRange (-24.0, 12.0, 0.1);
        airVol.setTooltip ("AIR: how loud the made air is (the Volume of the noise that plays it). 0 dB: as loud as in the recording");
        airLow.setTooltip ("LOW AIR: the made air under the lowest notes (up to twice the recording's pitch), down or up. 0 dB: as in the recording. "
                           "Only for the recording's own air (a noise of the type Recorded)");
        setupPanelSlider (imagine, 0.0, "Match: as close to the recording as it can get. Imagine: freer, with more variation on top");
        setupPanelSlider (diversity, 0.5, "How different the four sounds are from each other");
        for (auto* s : { &imagine, &diversity }) { s->onValueChange = [this] { repaint(); };  addAndMakeVisible (s); }
        make.setButtonText ("MAKE SOUNDS");
        make.setTooltip ("Make four sounds from the chosen part (a few seconds; you can keep playing)");
        make.onClick = [this] { makeOrCancel(); };
        for (int k = 0; k < match::numVariants; ++k)
        {
            auto* b = variant.add (new VariantButton (k));
            b->onClick = [this, k] { proc.auditionFromAudio (k); };
            addAndMakeVisible (b);
        }
        for (Component* c : { (Component*) &load, (Component*) &close, (Component*) &wave, (Component*) &make, (Component*) &play, (Component*) &stop, (Component*) &level,
                              (Component*) &use, (Component*) &oscPick, (Component*) &detailPick, (Component*) &makeTable, (Component*) &keepTable,
                              (Component*) &airVol, (Component*) &airLow })
            addAndMakeVisible (c);
        tick();
    }
    ~FromAudioTab() override                               { proc.stopPreview(); }

    // ---- the file ----
    bool loadFile (const File& f)
    {
        stopPreview();
        const bool ok = wave.load (f);
        if (ok) describe(); else message = wave.error;      // the last four sounds stay, and what was said about them
        resized();
        tick();
        return ok;
    }
    void unload()                                          { stopPreview();  wave.clear();  describe();  resized();  tick(); }
    static bool takes (const File& f)                      { return match::fileExtensions().contains (f.getFileExtension().trimCharactersAtStart (".").toLowerCase()); }
    bool isInterestedInFileDrag (const StringArray& files) override
    {
        for (const auto& f : files) if (takes (File (f))) return true;
        return false;
    }
    void fileDragEnter (const StringArray&, int, int) override   { wave.dropHover = true;  wave.repaint(); }
    void fileDragExit (const StringArray&) override         { wave.dropHover = false;  wave.repaint(); }
    void filesDropped (const StringArray& files, int, int) override
    {
        wave.dropHover = false;
        for (const auto& f : files) if (takes (File (f))) { loadFile (File (f));  return; }
        wave.repaint();
    }

    // ---- making the four sounds ----
    void makeOrCancel()
    {
        if (proc.isMakingFromAudio()) { proc.cancelFromAudio();  cancelAsked = true;  tick();  return; }
        if (! wave.isLoaded() || wave.range().length() < match::minSeconds) return;
        stopPreview();
        const auto seed = seedForTests != 0 ? seedForTests : (uint32) Random::getSystemRandom().nextInt() | 1u;
        seedForTests = 0;
        cancelAsked = false;
        proc.makeFromAudio (wave.file, wave.range().start, wave.range().end, { (float) imagine.getValue(), (float) diversity.getValue(), seed, usedPart() });
        tick();
    }

    // ---- the wavetable ----
    void makeWavetable()
    {
        if (! wave.isLoaded() || wave.range().length() < match::minSeconds || proc.isMakingWavetable()) return;
        proc.makeWavetableFromAudio (wave.file, wave.range().start, wave.range().end, oscPick.getSelectedId() - 1, usedPart(), usedDetail());
        tableSaid = "Making a wavetable...";
        tick();
    }
    int usedPart() const                                   { return jlimit (0, (int) match::numParts - 1, use.getSelectedId() - 1); }
    int usedDetail() const                                 { return jlimit (0, (int) match::numDetails - 1, detailPick.getSelectedId() - 1); }

    void tick()
    {
        proc.collectFromAudioTools();                      // a finished wavetable or preview is taken in here
        const bool making = proc.isMakingFromAudio();
        const int rev = proc.getFromAudioRevision();
        if (rev != shownRevision)
        {
            shownRevision = rev;
            result = proc.getFromAudioResult();
            cancelAsked = false;
            describe();
        }
        else if (wasMaking && ! making && cancelAsked)     // cancelled before the worker began: nothing new was made
        {
            message = "Cancelled.";
            cancelAsked = false;
        }
        wasMaking = making;
        const auto text = making ? String ("CANCEL") : String ("MAKE SOUNDS");
        if (make.getButtonText() != text) make.setButtonText (text);
        make.setEnabled (making || (wave.isLoaded() && wave.range().length() >= match::minSeconds));
        progress = making ? proc.getFromAudioProgress() : (result.ok ? 1.0f : 0.0f);
        const int now = result.ok ? proc.getFromAudioAuditioned() : -1;
        for (int k = 0; k < variant.size(); ++k)
        {
            variant[k]->setEnabled (result.ok);
            variant[k]->setToggleState (result.ok && now == k, dontSendNotification);
        }
        const int kept = proc.getKeptWavetableOsc();
        if (now != shownNow || kept != shownKept) { shownNow = now;  shownKept = kept;  caption = captionFor (now); }
        keepTable.setToggleState (proc.getKeepWavetable(), dontSendNotification);
        {   // the preview
            const bool playing = proc.isPreviewPlaying(), on = playing || proc.isPreviewPending();
            if (! level.isMouseButtonDown() && std::abs (level.getValue() - (double) proc.getPreviewLevelDb()) > 1.0e-6)
            {   // a project brought its own level
                level.setValue (proc.getPreviewLevelDb(), dontSendNotification);
                levelTip();
                repaint();
            }
            play.setToggleState (on, dontSendNotification);
            play.setEnabled (wave.isLoaded());
            stop.setEnabled (on);
            wave.setPlayhead (playing && wave.isLoaded() ? wave.range().start + proc.getPreviewSeconds() : -1.0);
            if (const auto why = proc.getPreviewMessage(); why != previewSaid) { previewSaid = why;  if (why.isNotEmpty()) message = why; }
        }
        {   // the wavetable
            const bool tableBusy = proc.isMakingWavetable();
            if (proc.getWavetableFromAudioRevision() != shownTableRevision)
            {
                shownTableRevision = proc.getWavetableFromAudioRevision();
                tableSaid = proc.getWavetableFromAudioMessage();
            }
            makeTable.setEnabled (! tableBusy && wave.isLoaded() && wave.range().length() >= match::minSeconds);
            const auto tableText = tableBusy ? String ("MAKING WAVETABLE...") : String ("MAKE WAVETABLE");
            if (makeTable.getButtonText() != tableText) makeTable.setButtonText (tableText);
        }
        {   // AIR and LOW AIR follow the noise that plays the made air
            airNoise = proc.getMadeAirNoise();
            const auto air = airNoise >= 0 ? proc.getUserAir (airNoise) : nullptr;
            const auto* type = airNoise >= 0 ? proc.apvts.getRawParameterValue (pid::noise (airNoise, "type")) : nullptr;
            const bool recorded = type != nullptr && roundToInt (type->load()) == ntRecorded && air != nullptr && air->hasLow();
            airVol.setEnabled (airNoise >= 0);
            airLow.setEnabled (recorded);
            for (auto* s : { &airVol, &airLow })
                if (! s->isMouseButtonDown())
                {
                    const auto* v = airNoise >= 0 ? proc.apvts.getRawParameterValue (pid::noise (airNoise, s == &airVol ? "vol" : "low")) : nullptr;
                    const double now = v != nullptr ? (double) v->load() : 0.0;
                    if (std::abs (s->getValue() - now) > 1.0e-6) s->setValue (now, dontSendNotification);
                }
        }
        auto nowShown = std::make_tuple (message, caption + "|" + tableSaid + "|" + String (airNoise) + String (airVol.getValue()) + String (airLow.getValue()),
                                         roundToInt (progress * 1000.0f), making, wave.isLoaded());   // drawn again only when it changed
        if (nowShown != lastShown) { lastShown = std::move (nowShown);  repaint(); }
    }

    WaveRange wave;
    TextButton load, close, make, makeTable;
    SignButton play { SignButton::right };
    StopButton stop;
    juce::Slider level;                                    // the preview's level, dB on top of the matched level (0: matched)
    juce::ComboBox use, oscPick;                           // Use: Whole / Tone / Hits; the oscillator a wavetable goes into
    juce::ComboBox detailPick;                             // MAKE WAVETABLE's Detail: Full (the default) or Clean
    juce::ToggleButton keepTable { "Keep my wavetable" };  // the made sounds keep the wavetable made from this recording (on by default)
    juce::Slider airVol, airLow;                           // AIR and LOW AIR: the made air's noise's Volume and Low Air (dB)
    int airNoise = -1;                                     // the noise they turn, or -1
    juce::RangedAudioParameter* airParam (juce::Slider* s) const
    {
        return airNoise >= 0 ? proc.apvts.getParameter (pid::noise (airNoise, s == &airVol ? "vol" : "low")) : nullptr;
    }
    juce::Slider imagine, diversity;
    OwnedArray<VariantButton> variant;
    String message, caption;                               // what the last job said; what the sound that plays is
    String tableSaid;                                      // what the last wavetable job said
    float progress = 0.0f;
    match::Result result;                                  // the last job's outcome, as shown
    uint32 seedForTests = 0;

    void resized() override
    {
        const int x = 14, w = getWidth() - 28;
        const bool loaded = wave.isLoaded();
        load.setVisible (! loaded);
        close.setVisible (loaded);
        load.setBounds (x, 8, 124, 26);
        close.setBounds (x + w - 26, 10, 24, 22);
        wave.setBounds (x - 4, 42, w + 8, 130);
        play.setBounds (x, 180, 26, 22);
        stop.setBounds (x + 30, 180, 26, 22);
        level.setBounds (x + 60, 178, 26, 26);
        use.setBounds (x + 40, 208, w - 40, 22);
        imagine.setBounds (x, 238, w, 22);
        diversity.setBounds (x, 280, w, 22);
        make.setBounds (x + 26, 324, w - 52, 28);
        const int cell = (w - 3 * 8) / 4;
        for (int k = 0; k < variant.size(); ++k) variant[k]->setBounds (x + k * (cell + 8), 404, cell, cell);
        keepTable.setBounds (x - 2, 501, w + 2, 20);
        oscPick.setBounds (x, 530, 66, 26);
        detailPick.setBounds (x + 70, 530, 66, 26);
        makeTable.setBounds (x + 140, 530, w - 140, 26);
        airVol.setBounds (x + 30, 560, 26, 26);
        airLow.setBounds (x + w / 2 + 50, 560, 26, 26);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const int x = 14, w = getWidth() - 28;
        // the file row
        if (wave.isLoaded())
        {
            sleek::card (g, Rectangle<float> ((float) x - 4.0f, 6.0f, (float) w + 8.0f, 30.0f), 8.0f);
            g.setColour (pal.title);
            g.setFont (thin (13.0f));
            g.drawFittedText (wave.file.getFileName(), Rectangle<int> (x + 6, 6, w - 100, 30), Justification::centredLeft, 1, 0.8f);
            g.setColour (pal.label.withMultipliedAlpha (0.8f));
            g.setFont (thin (12.0f));
            g.drawText (side::seconds (wave.seconds()), Rectangle<int> (x + w - 92, 6, 62, 30), Justification::centredRight);
        }
        else
        {
            g.setColour (pal.label.withMultipliedAlpha (0.7f));
            g.setFont (thin (12.0f).italicised());
            g.drawText ("or drop a file on the tab", Rectangle<int> (x + 130, 8, w - 130, 26), Justification::centredLeft);
        }
        // the level knob's value, then start, end and the longest part
        g.setColour (pal.label.withMultipliedAlpha (0.8f));
        g.setFont (thin (10.5f));
        g.drawText (level.getTextFromValue (level.getValue()).replace (" dB", ""), Rectangle<int> (x + 86, 180, 28, 22), Justification::centredLeft);
        const auto r = wave.range();
        const int tx = x + 114;
        g.setColour (pal.label.withMultipliedAlpha (0.65f));
        g.setFont (thin (11.5f));
        auto row = Rectangle<int> (tx, 180, x + w - tx, 22);
        const auto pair = [&] (const String& name, const String& value, int width)
        {
            auto cell = row.removeFromLeft (width);
            g.setColour (pal.label.withMultipliedAlpha (0.6f));
            g.drawText (name, cell.removeFromLeft (GlyphArrangement::getStringWidthInt (thin (11.5f), name) + 4), Justification::centredLeft);
            g.setColour (Colours::white.withAlpha (wave.isLoaded() ? 0.95f : 0.4f));
            g.drawText (value, cell, Justification::centredLeft);
        };
        pair ("Start", wave.isLoaded() ? side::seconds (r.start) : String ("-"), 62);
        pair ("End", wave.isLoaded() ? side::seconds (r.end) : String ("-"), row.getWidth());
        // Use, and the two sliders' words
        g.setColour (pal.label);
        g.setFont (thin (12.5f));
        g.drawText ("Use", Rectangle<int> (x, 208, 38, 22), Justification::centredLeft);
        g.drawText ("Match", Rectangle<int> (x, 260, 80, 16), Justification::centredLeft);
        g.drawText ("Imagine", Rectangle<int> (x + w - 80, 260, 80, 16), Justification::centredRight);
        g.drawText ("Variant diversity", Rectangle<int> (x, 302, w, 16), Justification::centred);
        // the work's progress, and what it said
        const auto bar = Rectangle<float> ((float) x, 360.0f, (float) w, 5.0f);
        g.setColour (Colours::white.withAlpha (0.1f));
        g.fillRoundedRectangle (bar, 2.5f);
        if (progress > 0.0f)
        {
            g.setColour (proc.isMakingFromAudio() ? runningLight() : pal.accent.withAlpha (0.8f));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, progress)), 2.5f);
        }
        g.setColour (pal.label);
        g.setFont (thin (12.5f));
        const auto said = proc.isMakingFromAudio() ? "Making sounds: " + side::percent (progress) : message;
        g.drawFittedText (said, Rectangle<int> (x, 368, w, 34), Justification::topLeft, 2, 0.85f);
        g.setColour (pal.label);
        g.setFont (thin (12.5f));
        const int below = variant.isEmpty() ? 484 : variant[0]->getBottom() + 6;
        g.drawFittedText (caption, Rectangle<int> (x, below, w, 34), Justification::topLeft, 2, 0.8f);
        // the wavetable: a line over it, and what the last one said
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine (525, (float) x, (float) (x + w));
        // AIR and LOW AIR: their names and values
        g.setFont (thin (11.5f));
        for (auto* s : { &airVol, &airLow })
        {
            const auto b = s->getBounds();
            g.setColour (pal.label.withMultipliedAlpha (s->isEnabled() ? 1.0f : 0.45f));
            g.drawText (s == &airVol ? "AIR" : "LOW AIR", Rectangle<int> (b.getX() - (s == &airVol ? 30 : 50), b.getY(), s == &airVol ? 28 : 48, b.getHeight()), Justification::centredRight);
            g.setColour (Colours::white.withAlpha (s->isEnabled() ? 0.9f : 0.35f));
            g.drawText (s->isEnabled() ? s->getTextFromValue (s->getValue()) : String ("-"), Rectangle<int> (b.getRight() + 4, b.getY(), 64, b.getHeight()), Justification::centredLeft);
        }
        g.setColour (pal.label);
        g.setFont (thin (11.5f));
        g.drawFittedText (tableSaid.isNotEmpty() ? tableSaid : String ("A wavetable from the chosen part goes into the oscillator you choose. Full builds a whole sound around it; Clean is the table alone."),
                          Rectangle<int> (x, 590, w, 28), Justification::topLeft, 2, 0.8f);
    }

private:
    void choose()
    {
        StringArray patterns;
        for (const auto& e : match::fileExtensions()) patterns.add ("*." + e);
        chooser = std::make_unique<FileChooser> ("Choose a recording", wave.file.existsAsFile() ? wave.file : File(), patterns.joinIntoString (";"));
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [safe = Component::SafePointer<FromAudioTab> (this)] (const FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult().existsAsFile()) safe->loadFile (fc.getResult());
                              });
    }
public:
    // the play button: the chosen part (or its tone or hits) is read in the background and then plays through the plug-in's
    // own output, in the standalone app and in a host alike; pressed again (or the stop button), it stops
    void togglePreview()
    {
        if (! wave.isLoaded()) return;
        if (proc.isPreviewPlaying() || proc.isPreviewPending()) { stopPreview();  return; }
        proc.previewFromAudio (wave.file, wave.range().start, wave.range().end, usedPart());
        tick();
    }
    void levelTip()
    {
        level.setTooltip ("Preview level: " + level.getTextFromValue (level.getValue())
                          + ". At 0 dB the part plays as loud as the synth (or at the LUFS panel's target while the synth is quiet); with the synth it never passes the output ceiling. Saved with the project. Double-click for 0 dB");
    }
    void stopPreview()
    {
        proc.stopPreview();
        play.setToggleState (false, dontSendNotification);
        stop.setEnabled (false);
        wave.setPlayhead (-1.0);
    }
private:
    void describe()
    {
        if (! result.ok) { message = result.message;  caption.clear();  shownNow = -2;  return; }
        StringArray near;
        for (size_t i = 0; i < result.nearest.size() && near.size() < 3; ++i)
            if (isPositiveAndBelow (result.nearest[i].preset, (int) proc.getFactoryPresets().size())) near.add (proc.getFactoryPresets()[(size_t) result.nearest[i].preset].name);
        message = result.message + (near.isEmpty() ? String() : " Nearest: " + near.joinIntoString (", ") + ".");
        for (int k = 0; k < variant.size(); ++k)
        {
            const auto& v = result.variant[(size_t) k];
            variant[k]->setTooltip ("Sound " + String (k + 1) + ", from " + v.presetName + ". Play " + match::noteName (v.playNote) + " to hear it at the recording's pitch (UNDO takes it back)");
        }
        shownNow = -2;
    }
    String captionFor (int k) const
    {
        if (! result.ok) return {};
        if (k < 0) return "Four sounds from " + result.fileName + ". Choose one to load it.";
        const auto& v = result.variant[(size_t) k];
        const int kept = proc.getKeptWavetableOsc();
        return "Sound " + String (k + 1) + " plays, made from " + v.presetName + (kept >= 0 ? ", with your wavetable in Osc " + String (kept + 1) : String()) + "."
               + (result.note >= 0 ? " Play " + match::noteName (v.playNote) + " to hear it at the recording's pitch." : String());
    }

    StarProcessor& proc;
    std::unique_ptr<FileChooser> chooser;
    int shownRevision = -1, shownNow = -2, shownTableRevision = -1, shownKept = -2;
    String previewSaid;
    bool wasMaking = false, cancelAsked = false;
    std::tuple<String, String, int, bool, bool> lastShown;
};

// =====================================================================================================================================
// CHARACTER: six knobs under both tabs
// =====================================================================================================================================
class CharacterSection final : public Component
{
public:
    explicit CharacterSection (StarProcessor& p) : proc (p)
    {
        // laid out as two rows of three: Complexity, Bloom, Wobble over Thin, Brightness, Haze
        const int order[] = { mutate::chComplexity, mutate::chBloom, mutate::chWobble, mutate::chThin, mutate::chBrightness, mutate::chHaze };
        const char* tips[] = { "More oscillators, deeper phase modulation and matrix (down: simpler)", "Slower attack, longer release, bigger reverb (down: shorter)",
                               "LFOs move the wavetable position and the cutoff more (down: less)", "A low cut, less unison and quieter subs (down: fuller and rounder)",
                               "The cutoff and the oscillators' own filters open (down: darker)", "Noise and reverb come in (down: they go away)" };
        for (int i = 0; i < mutate::numCharacters; ++i)
        {
            auto* d = dials.add (new CharacterDial (order[i], mutate::characterName (order[i])));
            d->setTooltip (String (mutate::characterName (order[i])) + ": " + tips[i] + ". Double-click: back to the middle");
            d->onChange = [this, which = order[i]] (float v) { proc.setCharacter (which, v); };
            addAndMakeVisible (d);
        }
        reset.setButtonText ("RESET");
        reset.setTooltip ("All six back to the middle, and the sound back to where they started from");
        reset.onClick = [this] { resetAll(); };
        keep.setButtonText ("KEEP");
        keep.setTooltip ("Keep the sound as it is and put the six knobs back to the middle");
        keep.onClick = [this] { proc.resetCharacter();  tick(); };
        for (auto* b : { &reset, &keep }) addAndMakeVisible (b);
    }
    CharacterDial* dial (int character) const
    {
        for (auto* d : dials) if (d->which == character) return d;
        return nullptr;
    }
    void resetAll()
    {
        for (auto* d : dials) if (std::abs (proc.getCharacter (d->which)) > 0.0f) proc.setCharacter (d->which, 0.0f);
        proc.resetCharacter();
        tick();
    }
    void tick()
    {
        bool any = false;
        for (auto* d : dials)
        {
            if (! d->isDragging()) d->setValue (proc.getCharacter (d->which), dontSendNotification);
            any = any || std::abs (d->getValue()) > 0.0f;
        }
        reset.setEnabled (any);
        keep.setEnabled (any);
    }
    void resized() override
    {
        const int x = 12, cellW = (getWidth() - 24) / 3;
        keep.setBounds (getWidth() - 12 - 52, 4, 52, 20);
        reset.setBounds (getWidth() - 12 - 52 - 56, 4, 52, 20);
        for (int i = 0; i < dials.size(); ++i) dials[i]->setBounds (x + (i % 3) * cellW + (cellW - 72) / 2, 32 + (i / 3) * 96, 72, 88);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 12.5f));
        g.drawText ("CHARACTER", Rectangle<int> (14, 4, 120, 20), Justification::centredLeft);
    }
    OwnedArray<CharacterDial> dials;
    TextButton reset, keep;
private:
    StarProcessor& proc;
};

// =====================================================================================================================================
// the panel: two tabs over the character knobs
// =====================================================================================================================================
class SidePanel final : public Component
{
public:
    enum Tab { tabVary = 0, tabFromAudio, numTabs };
    explicit SidePanel (StarProcessor& p) : vary (p), audio (p), character (p)
    {
        setTitle ("Side panel");
        const char* names[] = { "VARY", "FROM AUDIO" };
        const char* tips[] = { "Variations of the sound you have", "Sounds made from a recording" };
        for (int i = 0; i < numTabs; ++i)
        {
            auto& b = tabs[(size_t) i];
            b.setButtonText (names[i]);
            b.setTooltip (tips[i]);
            b.setConnectedEdges (i == 0 ? Button::ConnectedOnRight : Button::ConnectedOnLeft);
            b.onClick = [this, i] { showTab (i); };
            addAndMakeVisible (b);
        }
        for (Component* c : { (Component*) &vary, (Component*) &audio, (Component*) &character }) addAndMakeVisible (c);
        showTab (tabVary);
    }
    void showTab (int t)
    {
        tab = jlimit (0, numTabs - 1, t);
        for (int i = 0; i < numTabs; ++i) tabs[(size_t) i].setToggleState (i == tab, dontSendNotification);
        vary.setVisible (tab == tabVary);
        audio.setVisible (tab == tabFromAudio);
        if (onTab) onTab (tab);
    }
    int shownTab() const                                   { return tab; }
    void tick()
    {
        vary.tick();
        audio.tick();
        character.tick();
    }
    // where the parts lie, in the panel's own coordinates
    static Rectangle<int> tabsArea()                       { return { 12, 10, side::width - 24, 24 }; }
    static Rectangle<int> bodyArea()                       { return { 0, 44, side::width, 618 }; }
    static Rectangle<int> characterArea()                  { return { 0, 666, side::width, 226 }; }
    void resized() override
    {
        const auto t = tabsArea();
        tabs[0].setBounds (t.withWidth (t.getWidth() / 2));
        tabs[1].setBounds (t.withTrimmedLeft (t.getWidth() / 2));
        vary.setBounds (bodyArea());
        audio.setBounds (bodyArea());
        character.setBounds (characterArea());
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        g.setGradientFill (ColourGradient (pal.bgTop.brighter (0.05f), 0.0f, 0.0f, pal.bgBottom, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r.withTrimmedTop (2.0f).withTrimmedBottom (2.0f), 10.0f);
        g.setColour (pal.accent.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f, 2.5f), 10.0f, 1.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine (characterArea().getY() - 4, 12.0f, r.getRight() - 12.0f);
    }
    std::function<void (int)> onTab;
    std::array<TextButton, numTabs> tabs;
    VaryTab vary;
    FromAudioTab audio;
    CharacterSection character;
private:
    int tab = tabVary;
};

} // namespace skweepy::star::gui
