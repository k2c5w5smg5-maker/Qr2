#include "SongEditor.h"

#include <thread>

#include "../SongProcessor.h"
#include "../SongFile.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

using namespace juce;
using namespace skweepy::bass::ui;

namespace skweepy::song
{

namespace
{
    // lays a row of components into a rectangle, each given the same width (or a share)
    template <typename... C>
    void row (Rectangle<int> r, int gap, C&... cs)
    {
        Component* list[] = { &cs... };
        const int n = (int) (sizeof...(cs));
        const int w = (r.getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i) list[i]->setBounds (r.removeFromLeft (w)), r.removeFromLeft (gap);
    }
    String noteWithCents (float note)
    {
        const int n = (int) std::lround (note);
        const int cents = (int) std::lround ((note - (float) n) * 100.0f);
        return midiNoteName (n) + "  " + (cents >= 0 ? "+" : "") + String (cents) + " c";
    }

    // ---- MAP ---------------------------------------------------------------------------------------------------------------------
    // Every knob inside a component names its parameter, so a modulator dropped on it finds its target with nothing moved.
    void nameKnobsForMap (Component& in)
    {
        for (auto* c : in.getChildren())
        {
            if (auto* k = dynamic_cast<Knob*> (c)) skweepy::ui::setMapParam (k->slider, k->paramId());
            nameKnobsForMap (*c);
        }
    }
    // A control that is no parameter's (it opens something, starts something or shows a page): MAP leaves it alone.
    void noMapParam (Component& control)   { skweepy::ui::setMapParam (control, {}); }

    // Laid over a switch, a menu or the row of modes. While the MAP panel is open a click on it picks the control's parameter and
    // changes nothing (the parameter is held while the mouse is down), and a modulator can be dropped on it. With the panel closed
    // the mouse goes straight through to the control under it.
    class MapSpot final : public Component
    {
    public:
        MapSpot (SongProcessor& p, Component& control, const String& id) : proc (p), param (p.apvts.getParameter (id))
        {
            skweepy::ui::setMapParam (*this, id);
            skweepy::ui::setMapParam (control, id);                // the control names its parameter too: it is never moved to find it
            setAlwaysOnTop (true);                                 // (a menu makes its text again when the look changes: the spot stays over it)
            setAccessible (false);                                 // (a screen reader reads the control, not the spot)
            control.addAndMakeVisible (*this);
            setBounds (control.getLocalBounds());
        }
        ~MapSpot() override                                    { letGo(); }
        bool hitTest (int, int) override                       { return proc.modMap.isPicking(); }
        void parentSizeChanged() override                      { if (auto* c = getParentComponent()) setBounds (c->getLocalBounds()); }
        void mouseDown (const MouseEvent&) override            { if (param != nullptr && ! held) { held = true;  param->beginChangeGesture(); } }
        void mouseUp (const MouseEvent&) override              { letGo(); }
    private:
        void letGo()                                           { if (held) { held = false;  param->endChangeGesture(); } }
        SongProcessor& proc;
        RangedAudioParameter* param = nullptr;
        bool held = false;
    };
}

// ---- the pitch roll: what it hears and what it plays ---------------------------------------------------------------------------
class PitchRoll final : public Component
{
public:
    explicit PitchRoll (SongProcessor& p) : proc (p) {}

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 12.0f);
        auto inner = r.reduced (10.0f, 8.0f);
        auto keys = inner.removeFromLeft (46.0f);
        inner.removeFromLeft (6.0f);
        const auto& e = proc.getEngine();
        const auto& st = proc.status();
        const auto& prm = e.params();

        // the range shown: around what is being sung, at least two octaves
        const float lo = std::floor (shownLow), hi = lo + span;
        auto yOf = [&] (float note) { return jmap (note, lo, hi, inner.getBottom(), inner.getY()); };
        const float rowH = inner.getHeight() / span;

        // rows: the key's notes lit, the others dark
        const uint16_t mask = scaleInfo (prm.scale).mask;
        for (int n = (int) lo; n < (int) hi; ++n)
        {
            const bool inKey = ((mask >> (((n - prm.root) % 12 + 12) % 12)) & 1) != 0;
            const bool black = std::string ("010100101010")[(size_t) (n % 12)] == '1';
            const float y = yOf ((float) n + 0.5f);
            g.setColour (inKey ? pal.accent.withAlpha (n % 12 == prm.root ? 0.12f : 0.05f) : Colours::transparentBlack);
            g.fillRect (inner.getX(), y, inner.getWidth(), rowH);
            const auto key = Rectangle<float> (keys.getX(), y, keys.getWidth(), rowH).reduced (0.0f, 0.5f);
            g.setColour (black ? Colour (0xff1a1f2c) : Colour (0xffe9ecf2));
            g.fillRoundedRectangle (key, 2.0f);
            if (inKey) { g.setColour (pal.accent.withAlpha (0.9f));  g.fillRect (key.withWidth (5.0f)); }
            if (n % 12 == 0 && rowH > 6.0f)
            {
                g.setColour (Colour (0xff10162a));
                g.setFont (thin (jmin (11.0f, rowH)));
                g.drawText (midiNoteName (n), key.withTrimmedLeft (8.0f), Justification::centredLeft);
            }
        }
        // the notes being played light their keys
        const int held = st.held.load();
        if (held >= 0)
            for (int i = 0; i < st.chordSize.load(); ++i)
            {
                const int n = st.chord[(size_t) i].load();
                if (n < lo || n >= hi) continue;
                g.setColour (n == held ? pal.accent : pal.accent.withAlpha (0.55f));
                g.fillRoundedRectangle (Rectangle<float> (keys.getX(), yOf ((float) n + 0.5f), keys.getWidth(), rowH).reduced (1.0f, 1.0f), 2.0f);
            }

        // the trace: newest on the right
        const int w = st.traceWrite.load (std::memory_order_relaxed);
        const int count = (int) jmin ((float) Engine::traceSize - 1.0f, inner.getWidth() * 0.9f);
        const float dx = inner.getWidth() / (float) count;
        // played notes as bars
        for (int i = 0; i < count; ++i)
        {
            const auto& t = st.trace[(size_t) ((w - count + i + Engine::traceSize) % Engine::traceSize)];
            if (t.held < 0 || t.held < lo || t.held >= hi) continue;
            g.setColour (pal.accent.withAlpha (0.35f));
            g.fillRect (inner.getX() + i * dx, yOf ((float) t.held + 0.5f), dx + 0.6f, rowH);
        }
        // what is heard, as a line (gaps where there is no pitch)
        Path line;
        bool drawing = false;
        for (int i = 0; i < count; ++i)
        {
            const auto& t = st.trace[(size_t) ((w - count + i + Engine::traceSize) % Engine::traceSize)];
            const float noteShown = t.note + 12.0f * (float) prm.octave + (float) prm.transpose;
            if (t.note <= 0.0f || noteShown < lo || noteShown > hi) { drawing = false;  continue; }
            const Point<float> pt (inner.getX() + i * dx, yOf (noteShown));
            if (! drawing) line.startNewSubPath (pt); else line.lineTo (pt);
            drawing = true;
        }
        drawStroke (g, pal, line, pal.line, 1.8f);
        // loudness along the bottom
        Path level;
        level.startNewSubPath (inner.getX(), inner.getBottom());
        for (int i = 0; i < count; i += 2)
        {
            const auto& t = st.trace[(size_t) ((w - count + i + Engine::traceSize) % Engine::traceSize)];
            level.lineTo (inner.getX() + i * dx, inner.getBottom() - jlimit (0.0f, 1.0f, (t.levelDb + 70.0f) / 70.0f) * 26.0f);
        }
        level.lineTo (inner.getRight(), inner.getBottom());
        level.closeSubPath();
        g.setColour (pal.accent.withAlpha (0.12f));
        g.fillPath (level);
        drawScreenEdge (g, pal, r, 12.0f);
    }

    void tick()
    {
        // follow the singer slowly, so the picture does not jump
        const auto& st = proc.status();
        const auto& prm = proc.getEngine().params();
        const float n = st.note.load();
        if (n > 0.0f)
        {
            const float shown = n + 12.0f * (float) prm.octave + (float) prm.transpose;
            const float want = jlimit (12.0f, 120.0f - span, shown - span * 0.5f);
            shownLow += 0.08f * (want - shownLow);
        }
        repaint();
    }

private:
    SongProcessor& proc;
    float shownLow = 42.0f, span = 30.0f;
};

// ---- a pad on the triggers page ------------------------------------------------------------------------------------------------
class PadCard final : public Group
{
public:
    PadCard (SongProcessor& p, int index) : Group (padNames()[index]), proc (p), pad (index),
        on (p.apvts, padParam (index, "on"), "OFF", "ON"), note (p.apvts, padParam (index, "note"), "Note"), onSpot (p, on, padParam (index, "on"))
    {
        titleHeight = 26;  titleSize = 13.5f;
        noMapParam (train);  noMapParam (clear);               // MAP: they teach the pad a sound, they are no parameter's
        train.setButtonText ("TRAIN");
        train.setTooltip ("Make the sound five times: this pad learns it (and keeps it in the setup)");
        train.onClick = [this] { if (proc.status().trainingPad.load() == pad) proc.stopTraining(); else proc.trainPad (pad); };
        clear.setButtonText ("CLEAR");
        clear.setTooltip (pad < 3 ? "Forget what this pad learned (it goes back to its built-in sound)" : "Forget what this pad learned");
        clear.onClick = [this] { proc.clearPad (pad); };
        for (Component* c : { (Component*) &on, (Component*) &note, (Component*) &train, (Component*) &clear }) addAndMakeVisible (c);
    }
    void resized() override
    {
        auto b = body();
        auto top = b.removeFromTop (28);
        on.setBounds (top.removeFromRight (54));
        auto bottom = b.removeFromBottom (28);
        row (bottom, 6, train, clear);
        note.setBounds (b.reduced (0, 2).withSizeKeepingCentre (jmin (b.getWidth(), 80), b.getHeight() - 4));
    }
    void paint (Graphics& g) override
    {
        Group::paint (g);
        const auto& pal = palOf (*this);
        auto b = body();
        auto top = b.removeFromTop (28);
        top.removeFromRight (58);
        g.setColour (pal.label);
        g.setFont (thin (12.0f));
        g.drawFittedText (stateText(), top, Justification::centredLeft, 1, 0.8f);
        if (flash > 0.01f)
        {
            g.setColour (pal.accent.withAlpha (0.55f * flash));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 12.0f, 3.0f);
        }
    }
    String stateText() const
    {
        const auto& st = proc.status();
        if (st.trainingPad.load() == pad) return "Listening: " + String (st.trainingLeft.load()) + " more";
        if (proc.padTrained (pad)) return "Trained: " + String ((int) proc.getEngine().pad (pad).examples.size()) + " sounds";
        if (proc.padReady (pad)) return "Built in";
        return "Not trained";
    }
    void tick (int lastPad, bool hit)
    {
        flash *= 0.8f;
        if (hit && lastPad == pad) flash = 1.0f;
        train.setButtonText (proc.status().trainingPad.load() == pad ? "STOP" : "TRAIN");
        train.setToggleState (proc.status().trainingPad.load() == pad, dontSendNotification);
        repaint();
    }
    SongProcessor& proc;
    int pad;
    ParamButton on;
    Knob note;
    TextButton train, clear;
    MapSpot onSpot;                                            // MAP: a click on ON / OFF picks it, a modulator can be dropped on it
    float flash = 0.0f;
};

// ---- a controller slot ---------------------------------------------------------------------------------------------------------
class CcCard final : public Group
{
public:
    CcCard (SongProcessor& p, int index) : Group ("Controller " + String (index + 1)), proc (p), slot (index),
        on (p.apvts, ccParam (index, "on"), "OFF", "ON"), source (p.apvts, ccParam (index, "src"), "From"),
        number (p.apvts, ccParam (index, "num"), "CC"), lo (p.apvts, ccParam (index, "lo"), "Low"), hi (p.apvts, ccParam (index, "hi"), "High"),
        smooth (p.apvts, ccParam (index, "smooth"), "Smooth"), curve (p.apvts, ccParam (index, "curve"), "Curve"),
        onSpot (p, on, ccParam (index, "on")), sourceSpot (p, source.box, ccParam (index, "src"))
    {
        titleHeight = 26;  titleSize = 13.5f;
        for (Component* c : { (Component*) &on, (Component*) &source, (Component*) &number, (Component*) &lo, (Component*) &hi, (Component*) &smooth, (Component*) &curve })
            addAndMakeVisible (c);
    }
    void resized() override
    {
        auto b = body();
        auto top = b.removeFromTop (44);
        on.setBounds (top.removeFromRight (54).withSizeKeepingCentre (54, 26).translated (0, -8));
        top.removeFromRight (6);
        source.setBounds (top);
        b.removeFromBottom (18);     // the meter
        auto r1 = b.removeFromTop (b.getHeight() / 2);
        row (r1, 4, number, curve);
        row (b, 4, lo, hi, smooth);
    }
    void paint (Graphics& g) override
    {
        Group::paint (g);
        const auto& pal = palOf (*this);
        const auto m = body().removeFromBottom (12).toFloat();
        drawMeter (g, pal, m, proc.status().ccValue[(size_t) slot].load(), pal.accent);
    }
    SongProcessor& proc;
    int slot;
    ParamButton on;
    Choice source;
    Knob number, lo, hi, smooth, curve;
    MapSpot onSpot, sourceSpot;                                // MAP: the switch and the menu are picked by a click, and take a drop
};

// ---- a recording turned into MIDI: open or drop a voice memo, see its notes, save or drag the MIDI out --------------------------
class RecordingPanel final : public Component, private Timer
{
public:
    explicit RecordingPanel (SongProcessor& p) : proc (p)
    {
        for (auto* b : { &saveMidi, &dragMidi, &again, &close }) addAndMakeVisible (b);
        saveMidi.setButtonText ("SAVE MIDI...");
        saveMidi.setTooltip ("Write the notes as a MIDI file");
        saveMidi.onClick = [this] { askToSave(); };
        dragMidi.setButtonText ("DRAG MIDI OUT");
        dragMidi.setTooltip ("Press here and drag onto a track in your DAW");
        dragMidi.onStateChange = [this] { if (dragMidi.isDown() && ! dragging && result.ok() && ! result.notes.empty()) startDrag(); };
        again.setButtonText ("LISTEN AGAIN");
        again.setTooltip ("Read the recording again with the Play page's settings as they are now (key, scale, range, tracking)");
        again.onClick = [this] { if (file.existsAsFile()) open (file); };
        close.setButtonText ("CLOSE");
        close.onClick = [this] { setVisible (false); };
        addAndMakeVisible (grid);
        grid.addItemList ({ "As sung", "1/8", "1/16", "1/8 triplets", "1/32" }, 1);
        grid.setSelectedId (1, dontSendNotification);
        grid.setTooltip ("Line the notes up to a grid at the tempo (in the MIDI file only)");
        addAndMakeVisible (tempo);
        tempo.setSliderStyle (Slider::LinearHorizontal);
        tempo.setTextBoxStyle (Slider::TextBoxRight, false, 84, 24);
        tempo.setRange (40.0, 220.0, 0.5);
        tempo.setNumDecimalPlacesToDisplay (1);
        tempo.setTextValueSuffix (" BPM");
        tempo.setValue (proc.songTempo(), dontSendNotification);
        tempo.setTooltip ("The tempo the MIDI file is written at: the song's tempo when the host gives one");
        // MAP: nothing here is a parameter (the grid and the tempo are for the MIDI file only), so a modulator finds nothing to hold on to
        for (Component* c : { (Component*) this, (Component*) &saveMidi, (Component*) &dragMidi, (Component*) &again, (Component*) &close, (Component*) &grid, (Component*) &tempo })
            noMapParam (*c);
    }
    ~RecordingPanel() override { cancel.store (true);  if (worker.joinable()) worker.join(); }

    // starts listening to a file (on its own thread); the panel shows the progress and then the notes
    void open (const File& f)
    {
        cancel.store (true);
        if (worker.joinable()) worker.join();
        cancel.store (false);
        file = f;  busy = true;  progress.store (0.0f);  result = {};
        tempo.setValue (proc.songTempo(), dontSendNotification);
        setVisible (true);
        const auto params = proc.currentParams();
        worker = std::thread ([this, f, params]
        {
            double rate = 0.0;  String err;
            auto mono = readRecording (f, rate, err);
            FileResult r;
            if (mono.empty()) r.error = err;
            else r = transcribe (mono, rate, params, &progress, &cancel);
            r.source = f.getFileNameWithoutExtension();
            const ScopedLock sl (lock);
            pending = std::move (r);  hasPending = true;
        });
        startTimerHz (20);
        repaint();
    }
    // the same, waiting for the answer (for the check tool)
    void openAndWait (const File& f)
    {
        open (f);
        if (worker.joinable()) worker.join();
        timerCallback();
    }
    const FileResult& current() const   { return result; }
    double midiTempo() const            { return tempo.getValue(); }
    double gridBeats() const
    {
        switch (grid.getSelectedId()) { case 2: return 0.5; case 3: return 0.25; case 4: return 1.0 / 3.0; case 5: return 0.125; default: return 0.0; }
    }
    void setGridForTests (int id)       { grid.setSelectedId (id, dontSendNotification); }
    bool writeTo (const File& out) const { return writeMidiFile (result, out, midiTempo(), gridBeats(), proc.currentParams().noteChannel); }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 12.0f);
        auto inner = r.reduced (14.0f, 10.0f);
        auto head = inner.removeFromTop (26.0f);
        g.setColour (pal.title);
        g.setFont (strong (16.0f));
        g.drawText ("FROM A RECORDING" + (file != File() ? "  -  " + file.getFileName() : String()), head, Justification::centredLeft);
        g.setFont (thin (13.0f));
        g.setColour (pal.label);
        String info;
        if (busy) info = "Listening... " + String (roundToInt (progress.load() * 100.0f)) + " %";
        else if (! result.ok()) info = result.error;
        else info = String ((int) result.notes.size()) + " notes from " + String (result.seconds, 1) + " s   |   sung " + String (roundToInt (std::abs (result.tuningCents))) + " cents "
                    + (result.tuningCents >= 0.0f ? "sharp" : "flat") + " of A = 440, corrected   |   key and scale from the Play page";
        auto infoRow = inner.removeFromTop (20.0f);
        g.drawText (info, infoRow, Justification::centredLeft);
        inner.removeFromTop (6.0f);
        inner.removeFromBottom (44.0f);
        notesArea = inner;
        // the notes, as a little piano roll
        g.setColour (pal.display.brighter (0.05f));
        g.fillRoundedRectangle (inner, 6.0f);
        if (! busy && result.ok() && ! result.notes.empty())
        {
            int lo = 127, hi = 0;
            for (const auto& n : result.notes) { lo = jmin (lo, n.note);  hi = jmax (hi, n.note); }
            lo -= 2;  hi += 2;
            const double end = jmax (1.0, result.notes.back().start + result.notes.back().length);
            const float rowH = inner.getHeight() / (float) (hi - lo + 1);
            for (int k = lo; k <= hi; ++k)
                if (std::string ("010100101010")[(size_t) (((k % 12) + 12) % 12)] == '1')
                {
                    g.setColour (Colours::black.withAlpha (0.18f));
                    g.fillRect (inner.getX(), inner.getBottom() - (float) (k - lo + 1) * rowH, inner.getWidth(), rowH);
                }
            for (const auto& n : result.notes)
            {
                const float x = inner.getX() + (float) (n.start / end) * inner.getWidth(), w = jmax (2.0f, (float) (n.length / end) * inner.getWidth());
                const float y = inner.getBottom() - (float) (n.note - lo + 1) * rowH;
                g.setColour (pal.accent.withAlpha (0.45f + 0.55f * (float) n.velocity / 127.0f));
                g.fillRoundedRectangle (x, y + 1.0f, w, jmax (2.0f, rowH - 2.0f), 2.0f);
            }
            g.setColour (pal.label);
            g.setFont (thin (11.0f));
            g.drawText (fileNoteName (hi - 2), inner.reduced (4.0f).removeFromTop (14.0f), Justification::topLeft);
            g.drawText (fileNoteName (lo + 2), inner.reduced (4.0f).removeFromBottom (14.0f), Justification::bottomLeft);
        }
        else if (busy)
        {
            g.setColour (pal.accent.withAlpha (0.7f));
            g.fillRoundedRectangle (inner.withWidth (inner.getWidth() * progress.load()).withHeight (4.0f).withY (inner.getCentreY() - 2.0f), 2.0f);
        }
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (14, 10).removeFromBottom (36);
        close.setBounds (b.removeFromRight (90));  b.removeFromRight (8);
        again.setBounds (b.removeFromRight (150));  b.removeFromRight (8);
        dragMidi.setBounds (b.removeFromRight (170));  b.removeFromRight (8);
        saveMidi.setBounds (b.removeFromRight (140));  b.removeFromRight (16);
        tempo.setBounds (b.removeFromLeft (250));  b.removeFromLeft (8);
        grid.setBounds (b.removeFromLeft (150));
    }

private:
    void timerCallback() override
    {
        bool got = false;
        {
            const ScopedLock sl (lock);
            if (hasPending) { result = std::move (pending);  hasPending = false;  got = true; }
        }
        if (got) { busy = false;  stopTimer(); }
        saveMidi.setEnabled (! busy && result.ok());
        dragMidi.setEnabled (! busy && result.ok());
        repaint();
    }
    File tempMidi() const
    {
        return File::getSpecialLocation (File::tempDirectory).getChildFile ("Songbird").getChildFile (File::createLegalFileName (result.source.isNotEmpty() ? result.source : String ("Recording")) + ".mid");
    }
    void startDrag()
    {
        auto f = tempMidi();
        f.getParentDirectory().createDirectory();
        if (! writeTo (f)) return;
        dragging = true;
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void askToSave()
    {
        chooser = std::make_unique<FileChooser> ("Save the notes as MIDI", file.getSiblingFile (file.getFileNameWithoutExtension() + ".mid"), "*.mid");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& fc)
        {
            auto out = fc.getResult();
            if (out == File()) return;
            if (! writeTo (out.withFileExtension ("mid")))
                proc.loudness.log.showError ("Songbird", "Could not write " + out.getFullPathName());
        });
    }

    SongProcessor& proc;
    TextButton saveMidi, dragMidi, again, close;
    ComboBox grid;
    Slider tempo;
    File file;
    FileResult result, pending;
    bool busy = false, hasPending = false, dragging = false;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> cancel { false };
    std::thread worker;
    CriticalSection lock;
    Rectangle<float> notesArea;
    std::unique_ptr<FileChooser> chooser;
};

// ---- the window's content (built at 1240 x 820 and scaled) ---------------------------------------------------------------------
class SongEditor::Content final : public Component, public FileDragAndDropTarget
{
public:
    Content (SongEditor& e, SongProcessor& p) : editor (e), proc (p), roll (p),
        mode (p.apvts, "mode", modeNames()),
        // play
        key (p.apvts, "root", "Key"), scale (p.apvts, "scale", "Scale"), stick (p.apvts, "stickiness", "Stickiness"), octave (p.apvts, "octave", "Octave"),
        transpose (p.apvts, "transpose", "Transpose"), speed (p.apvts, "note_on_ms", "Note Speed"), release (p.apvts, "release_ms", "Release"),
        tracking (p.apvts, "tracking", "Tracking"), velSens (p.apvts, "vel_sens", "Vel Follows"), fixedVel (p.apvts, "fixed_vel", "Velocity"),
        legato (p.apvts, "legato", "LEGATO"), accents (p.apvts, "accents", "ACCENTS"), low (p.apvts, "low_note", "Lowest"), high (p.apvts, "high_note", "Highest"),
        threshold (p.apvts, "threshold_db", "Threshold"), input (p.apvts, "input_db", "Input"),
        // chords and bend
        chord (p.apvts, "chord", "Chords"), voicing (p.apvts, "voicing", "Voicing"), chordOct (p.apvts, "chord_octave", "Chord Octave"),
        chordBass (p.apvts, "chord_bass", "BASS NOTE"), bendOn (p.apvts, "bend_on", "BEND OFF", "BEND ON"), bendRange (p.apvts, "bend_range", "Range"),
        bendAmount (p.apvts, "bend_amount", "Amount"), bendSmooth (p.apvts, "bend_smooth", "Smoothing"),
        // triggers
        trigSens (p.apvts, "trig_sens", "Sensitivity"), trigSpeed (p.apvts, "trig_speed", "Speed"), trigCh (p.apvts, "trig_ch", "Channel"),
        // sound and setup
        sound (p.apvts, "sound", "Built-in Sound"), soundDb (p.apvts, "sound_db", "Level"), follow (p.apvts, "follow", "FOLLOWS LOUDNESS"),
        drums (p.apvts, "drums", "DRUMS OFF", "DRUMS ON"), drumsDb (p.apvts, "drums_db", "Drums"), dry (p.apvts, "dry_db", "Dry Voice"),
        noteCh (p.apvts, "note_ch", "Note Ch"), trigCh2 (p.apvts, "trig_ch", "Trigger Ch"),
        loudness (*this, p.loudness, canaryPalette().accent), mapButton (*this, p.modMap, canaryPalette().accent)
    {
        addAndMakeVisible (loudness);
        addAndMakeVisible (mapButton);
        for (int i = 0; i < pageNames().size(); ++i)
        {
            auto* t = tabs.add (new TextButton (pageNames()[i]));
            t->setClickingTogglesState (false);
            t->setConnectedEdges ((i > 0 ? Button::ConnectedOnLeft : 0) | (i < pageNames().size() - 1 ? Button::ConnectedOnRight : 0));
            t->onClick = [this, i] { show (i); };
            addAndMakeVisible (t);
        }
        for (int i = 0; i < 5; ++i) addChildComponent (pages.add (new Component()));

        addAndMakeVisible (roll);
        addAndMakeVisible (mode);
        mode.setTooltip ("Pitch: notes from what you sing.  Triggers: beatbox sounds hit pads.  Both: hum and beatbox at once");
        addAndMakeVisible (preset);
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        for (auto* b : { &saveButton, &initButton, &calibrate, &panic, &findKey, &openRecording })
            addAndMakeVisible (b);
        openRecording.setButtonText ("OPEN RECORDING...");
        openRecording.setTooltip ("Turn a recording into MIDI: a voice memo (M4A), WAV, AIFF, FLAC or MP3. You can also drop one anywhere on Songbird");
        openRecording.onClick = [this] { chooseRecording(); };
        addChildComponent (recording);
        saveButton.setButtonText ("SAVE");  saveButton.onClick = [this] { askToSave(); };
        initButton.setButtonText ("INIT");  initButton.onClick = [this] { proc.initPatch(); };
        calibrate.setButtonText ("CALIBRATE");
        calibrate.setTooltip ("Stay quiet for two seconds: the threshold is set just above your room's noise");
        calibrate.onClick = [this] { proc.calibrate(); };
        panic.setButtonText ("PANIC");
        panic.setTooltip ("Every note off");
        panic.onClick = [this] { proc.panic(); };
        findKey.setButtonText ("FIND KEY");
        findKey.setTooltip ("Sing or play for about eight seconds: the key and scale are set from what you played");
        findKey.onClick = [this] { if (proc.keyState() == 1) proc.cancelFindKey(); else proc.findKey(); };

        // play
        auto& play = *pages[0];
        for (Component* c : { (Component*) &gKey, (Component*) &gNotes, (Component*) &gRange }) play.addAndMakeVisible (c);
        for (Component* c : { (Component*) &key, (Component*) &scale, (Component*) &stick, (Component*) &octave, (Component*) &transpose }) gKey.addAndMakeVisible (c);
        gKey.addAndMakeVisible (findKey);
        for (Component* c : { (Component*) &speed, (Component*) &release, (Component*) &tracking, (Component*) &velSens, (Component*) &fixedVel, (Component*) &legato,
                              (Component*) &accents }) gNotes.addAndMakeVisible (c);
        for (Component* c : { (Component*) &low, (Component*) &high, (Component*) &threshold, (Component*) &input }) gRange.addAndMakeVisible (c);
        gRange.addAndMakeVisible (calibrate);
        stick.setTooltip ("How far past the half-way point between two notes you have to go before the note changes");
        tracking.setTooltip ("Loose: follows breathy and rough sounds.  Strict: only clear, steady tones make notes");
        speed.setTooltip ("How long a pitch must hold before it becomes a note (shorter: quicker, but more stray notes)");
        accents.setTooltip ("A new push of breath on the same note plays it again");
        legato.setTooltip ("Overlap the old and new notes (for synths that glide)");

        // chords and bend
        auto& chords = *pages[1];
        for (Component* c : { (Component*) &gChords, (Component*) &gBend }) chords.addAndMakeVisible (c);
        for (Component* c : { (Component*) &chord, (Component*) &voicing, (Component*) &chordOct, (Component*) &chordBass }) gChords.addAndMakeVisible (c);
        for (Component* c : { (Component*) &bendOn, (Component*) &bendRange, (Component*) &bendAmount, (Component*) &bendSmooth }) gBend.addAndMakeVisible (c);
        bendRange.setTooltip ("Set this to the same range as the synth you play");

        // triggers
        auto& trig = *pages[2];
        for (int i = 0; i < numPads; ++i) trig.addAndMakeVisible (padCards.add (new PadCard (p, i)));
        trig.addAndMakeVisible (gTrig);
        for (Component* c : { (Component*) &trigSens, (Component*) &trigSpeed, (Component*) &trigCh }) gTrig.addAndMakeVisible (c);
        trigSpeed.box.setTooltip ("Fast: about 11 ms, Normal: 21 ms, Careful: 43 ms (more time to tell the sounds apart)");

        // controllers
        auto& ccs = *pages[3];
        for (int i = 0; i < numCc; ++i) ccs.addAndMakeVisible (ccCards.add (new CcCard (p, i)));

        // sound and setup
        auto& setup = *pages[4];
        for (Component* c : { (Component*) &gSound, (Component*) &gMidi }) setup.addAndMakeVisible (c);
        for (Component* c : { (Component*) &sound, (Component*) &soundDb, (Component*) &follow, (Component*) &drums, (Component*) &drumsDb, (Component*) &dry })
            gSound.addAndMakeVisible (c);
        for (Component* c : { (Component*) &noteCh, (Component*) &trigCh2, (Component*) &midiInfo }) gMidi.addAndMakeVisible (c);
        midiInfo.setFont (thin (13.0f));
        midiInfo.setJustificationType (Justification::topLeft);
        midiInfo.setColour (Label::textColourId, Colour (0xd8ffffff));
        dry.setTooltip ("Your own voice in the output (keep it off when the microphone is in the same room as the speakers)");

        // MAP: every control names its parameter. The knobs do it themselves; the switches, the menus and the row of modes each get
        // a spot laid over them, so that with the MAP panel open a click picks the control and changes nothing.
        nameKnobsForMap (*this);
        const auto spot = [this] (Component& control, const char* id) { mapSpots.add (new MapSpot (proc, control, id)); };
        spot (mode, "mode");
        spot (key.box, "root");            spot (scale.box, "scale");        spot (legato, "legato");          spot (accents, "accents");
        spot (chord.box, "chord");         spot (voicing.box, "voicing");    spot (chordBass, "chord_bass");   spot (bendOn, "bend_on");
        spot (trigSpeed.box, "trig_speed");
        spot (sound.box, "sound");         spot (follow, "follow");          spot (drums, "drums");
        // the buttons that do something (setups, pages, calibrating, finding the key, a recording) are no parameter's
        for (Component* c : { (Component*) &preset, (Component*) &saveButton, (Component*) &initButton, (Component*) &calibrate, (Component*) &panic,
                              (Component*) &findKey, (Component*) &openRecording })
            noMapParam (*c);
        for (auto* t : tabs) noMapParam (*t);

        show (0);
    }
    ~Content() override   { closing = true; }

    // The MAP card stays in front of the loudness card: a modulator can be dragged from it onto the loudness settings, and its
    // title bar can always be reached to move it out of the way.
    void childrenChanged() override
    {
        auto* card = closing ? nullptr : mapButton.getPanel();
        if (card == nullptr || card->getParentComponent() != this) return;
        for (int i = getIndexOfChildComponent (card) + 1; i < getNumChildComponents(); ++i)
            if (dynamic_cast<skweepy::ui::LoudnessPanel*> (getChildComponent (i)) != nullptr) { card->toFront (false);  return; }
    }

    static StringArray names()   { return { "PLAY", "CHORDS & BEND", "TRIGGERS", "CONTROLLERS", "SOUND & SETUP" }; }

    void show (int page)
    {
        current = page;
        for (int i = 0; i < pages.size(); ++i) pages[i]->setVisible (i == page);
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == page, dontSendNotification);
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        drawWindow (g, pal, getLocalBounds().toFloat());
        // the name, with a little bird's song of three notes
        g.setColour (pal.title);
        g.setFont (spaced (30.0f, 0.32f).boldened());
        const String name ("SONGBIRD");
        g.drawText (name, Rectangle<int> (24, 14, 260, 34), Justification::centredLeft);
        const float nameEnd = 24.0f + GlyphArrangement::getStringWidth (g.getCurrentFont(), name);
        g.setColour (pal.label.withAlpha (0.7f));
        g.setFont (spaced (10.5f, 0.3f));
        g.drawText (String::fromUTF8 ("SKWEEPY  \xc2\xb7  VOICE TO MIDI"), Rectangle<int> (26, 48, 260, 14), Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            const float x = nameEnd + 10.0f + i * 14.0f, y = 26.0f - (float) (i == 1 ? 6 : i * 2);
            g.setColour (pal.accent.withAlpha (0.9f - 0.2f * i));
            g.fillEllipse (x, y, 8.0f, 6.0f);
            g.drawLine (x + 7.5f, y + 3.0f, x + 7.5f, y - 12.0f, 1.4f);
        }
        // the input meter, with the threshold marked
        const auto m = meterArea.toFloat();
        const float level = jlimit (0.0f, 1.0f, (proc.status().levelDb.load() + 80.0f) / 80.0f);
        drawMeter (g, pal, m, level, proc.status().gate.load() ? pal.accent : pal.accent.withAlpha (0.45f));
        const float thr = jlimit (0.0f, 1.0f, (proc.getEngine().params().thresholdDb + 80.0f) / 80.0f);
        g.setColour (songCoral());
        g.fillRect (m.getX() + m.getWidth() * thr - 1.0f, m.getY() - 3.0f, 2.0f, m.getHeight() + 6.0f);
        g.setColour (pal.label);
        g.setFont (thin (11.0f));
        g.drawText ("INPUT", meterArea.translated (0, -15).withHeight (14), Justification::centredLeft);
        g.drawText (statusLine, meterArea.translated (0, 13).withHeight (14).withWidth (380), Justification::centredLeft);
        // the big readout beside the roll
        auto read = readout.toFloat();
        drawCard (g, pal, read);
        g.setColour (pal.label);
        g.setFont (spaced (11.0f, 0.2f));
        g.drawText ("HEARING", read.removeFromTop (34.0f).reduced (14.0f, 0.0f), Justification::bottomLeft);
        g.setColour (pal.title);
        g.setFont (thin (30.0f).boldened());
        g.drawText (noteText, read.removeFromTop (42.0f).reduced (14.0f, 0.0f), Justification::centredLeft);
        g.setColour (pal.label);
        g.setFont (spaced (11.0f, 0.2f));
        g.drawText ("PLAYING", read.removeFromTop (28.0f).reduced (14.0f, 0.0f), Justification::bottomLeft);
        g.setColour (pal.accent);
        g.setFont (thin (24.0f).boldened());
        g.drawText (playText, read.removeFromTop (34.0f).reduced (14.0f, 0.0f), Justification::centredLeft);
        g.setColour (pal.label.withAlpha (0.8f));
        g.setFont (thin (12.5f));
        g.drawFittedText (chordText, read.removeFromTop (36.0f).reduced (14.0f, 0.0f).toNearestInt(), Justification::topLeft, 2, 0.8f);
        g.setFont (spaced (11.0f, 0.2f));
        g.setColour (pal.label);
        g.drawText ("KEY", read.removeFromTop (24.0f).reduced (14.0f, 0.0f), Justification::bottomLeft);
        g.setColour (pal.title);
        g.setFont (thin (17.0f));
        g.drawFittedText (keyText, read.removeFromTop (44.0f).reduced (14.0f, 0.0f).toNearestInt(), Justification::topLeft, 2, 0.8f);
        // the bend
        const float bend = proc.status().bend.load();
        auto bb = read.removeFromBottom (30.0f).reduced (14.0f, 8.0f);
        g.setColour (Colour (0x30ffffff));
        g.fillRoundedRectangle (bb, 3.0f);
        g.setColour (pal.accent);
        const float cx = bb.getCentreX();
        g.fillRect (Rectangle<float> (jmin (cx, cx + bend * bb.getWidth() * 0.5f), bb.getY(), std::abs (bend) * bb.getWidth() * 0.5f + 1.5f, bb.getHeight()));
        g.setColour (pal.label);
        g.setFont (thin (10.5f));
        g.drawText ("BEND", bb.translated (0.0f, -13.0f), Justification::centredLeft);
    }

    void resized() override
    {
        // header
        preset.setBounds (300, 18, 290, 32);
        saveButton.setBounds (598, 18, 64, 32);
        initButton.setBounds (668, 18, 58, 32);
        mode.setBounds (742, 18, 330, 32);
        panic.setBounds (1088, 18, 128, 32);
        meterArea = { 300, 70, 420, 10 };
        mapButton.setBounds (742, 60, 52, 28);              // MAP: modulators onto any control
        loudness.setBounds (802, 60, 130, 28);              // Songbird's own sound and the dry voice: how loud they come out
        openRecording.setBounds (944, 58, 272, 32);
        recording.setBounds (24, 104, 1192, 300);           // over the roll while it is open
        // the roll and the readout
        roll.setBounds (24, 104, 960, 300);
        readout = { 996, 104, 220, 300 };
        // tabs and pages
        auto t = Rectangle<int> (24, 418, 1192, 34);
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds (t.removeFromLeft (t.getWidth() / (tabs.size() - i)));
        const auto pageArea = Rectangle<int> (24, 462, 1192, 336);
        for (auto* pg : pages) pg->setBounds (pageArea);

        const int H = pageArea.getHeight();
        // play
        gKey.setBounds (0, 0, 420, H);
        gNotes.setBounds (432, 0, 420, H);
        gRange.setBounds (864, 0, 328, H);
        {
            auto b = gKey.body();
            auto r1 = b.removeFromTop (64);
            row (r1, 8, key, scale);
            b.removeFromTop (8);
            findKey.setBounds (b.removeFromTop (32).withSizeKeepingCentre (200, 32));
            b.removeFromTop (12);
            row (b.removeFromTop (110), 8, stick, octave, transpose);
        }
        {
            auto b = gNotes.body();
            row (b.removeFromTop (110), 6, speed, release, tracking);
            b.removeFromTop (6);
            row (b.removeFromTop (110), 6, velSens, fixedVel);
            b.removeFromTop (8);
            row (b.removeFromTop (32), 8, legato, accents);
        }
        {
            auto b = gRange.body();
            row (b.removeFromTop (110), 6, low, high);
            b.removeFromTop (6);
            row (b.removeFromTop (110), 6, threshold, input);
            b.removeFromTop (8);
            calibrate.setBounds (b.removeFromTop (32).withSizeKeepingCentre (200, 32));
        }
        // chords and bend
        gChords.setBounds (0, 0, 640, H);
        gBend.setBounds (652, 0, 540, H);
        {
            auto b = gChords.body();
            row (b.removeFromTop (64), 10, chord, voicing);
            b.removeFromTop (16);
            auto r = b.removeFromTop (120);
            chordOct.setBounds (r.removeFromLeft (150));
            r.removeFromLeft (20);
            chordBass.setBounds (r.withSizeKeepingCentre (180, 32));
        }
        {
            auto b = gBend.body();
            bendOn.setBounds (b.removeFromTop (34).withSizeKeepingCentre (200, 32));
            b.removeFromTop (16);
            row (b.removeFromTop (120), 10, bendRange, bendAmount, bendSmooth);
        }
        // triggers: two rows of four pads, settings on the right
        {
            const int gw = 220, cw = (1192 - gw - 12 - 3 * 10) / 4, ch = (H - 10) / 2;
            for (int i = 0; i < numPads; ++i) padCards[i]->setBounds ((i % 4) * (cw + 10), (i / 4) * (ch + 10), cw, ch);
            gTrig.setBounds (1192 - gw, 0, gw, H);
            auto b = gTrig.body();
            trigSens.setBounds (b.removeFromTop (110));
            b.removeFromTop (6);
            trigSpeed.setBounds (b.removeFromTop (60));
            b.removeFromTop (6);
            trigCh.setBounds (b.removeFromTop (110));
        }
        // controllers
        {
            const int cw = (1192 - 3 * 12) / 4;
            for (int i = 0; i < numCc; ++i) ccCards[i]->setBounds (i * (cw + 12), 0, cw, H);
        }
        // sound and setup
        gSound.setBounds (0, 0, 640, H);
        gMidi.setBounds (652, 0, 540, H);
        {
            auto b = gSound.body();
            auto r1 = b.removeFromTop (110);
            sound.setBounds (r1.removeFromLeft (200).withSizeKeepingCentre (200, 64));
            r1.removeFromLeft (10);
            row (r1, 8, soundDb, dry);
            b.removeFromTop (10);
            auto r2 = b.removeFromTop (110);
            const auto left = r2.removeFromLeft (200);          // the two switches one over the other, the drums' level beside them
            follow.setBounds (left.getX(), left.getY() + 10, 200, 32);
            drums.setBounds (left.getX(), left.getY() + 60, 200, 32);
            r2.removeFromLeft (10);
            drumsDb.setBounds (r2.removeFromLeft (130));
        }
        {
            auto b = gMidi.body();
            row (b.removeFromTop (110), 10, noteCh, trigCh2);
            b.removeFromTop (8);
            midiInfo.setBounds (b);
        }
    }

    void tick()
    {
        roll.tick();
        const auto& st = proc.status();
        const auto& prm = proc.getEngine().params();
        const float n = st.note.load();
        noteText = n > 0.0f ? noteWithCents (n) : String (String::fromUTF8 ("\xe2\x80\x94"));
        const int h = st.held.load();
        playText = h >= 0 ? midiNoteName (h) : String (String::fromUTF8 ("\xe2\x80\x94"));
        chordText = {};
        if (h >= 0 && st.chordSize.load() > 1)
        {
            StringArray s;
            for (int i = 0; i < st.chordSize.load(); ++i) s.add (midiNoteName (st.chord[(size_t) i].load()));
            chordText = s.joinIntoString (" ");
        }
        keyText = String (noteName (prm.root)) + " " + scaleInfo (prm.scale).name;
        if (proc.keyState() == 1) keyText = "Listening " + String (roundToInt (proc.keyProgress() * 100.0f)) + " %";
        findKey.setButtonText (proc.keyState() == 1 ? "STOP LISTENING" : "FIND KEY");
        findKey.setToggleState (proc.keyState() == 1, dontSendNotification);
        calibrate.setButtonText (proc.calibrationState() == 1 ? "QUIET PLEASE..." : "CALIBRATE");
        calibrate.setToggleState (proc.calibrationState() == 1, dontSendNotification);
        statusLine = "About " + String (proc.latencyMs()) + " ms from sound to note   |   MIDI to: " + proc.midiOutName();
        if (proc.keyState() == 2 && proc.keyResult().isNotEmpty()) statusLine = "Found the key: " + proc.keyResult() + "   |   " + statusLine;
        const int hits = st.padHits.load();
        const bool hit = hits != lastHits;
        lastHits = hits;
        for (auto* c : padCards) c->tick (st.lastPad.load(), hit);
        for (auto* c : ccCards) c->repaint();
        midiInfo.setText ("Where the notes go:  " + proc.midiOutName() + "\n\n"
                          "Ableton Live: a plug-in on an audio track cannot send MIDI to other tracks there, so use the Songbird app "
                          "(on a Mac it shows up as a MIDI input called \"Songbird\": pick it as a MIDI track's input and arm the track). "
                          "In Logic, Reaper, Bitwig, Cubase and FL Studio the plug-in's MIDI out can feed a synth track directly.\n\n"
                          "Notes go out on the note channel, trigger pads on the trigger channel (10 is the usual drum channel). "
                          "Controller 1 sends breath (CC 2), which the other Skweepy synths follow like a NuRAD.", dontSendNotification);
        presetText = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        preset.setText (presetText);
        repaint (readout);
        repaint (meterArea.expanded (4, 30));
    }

    // ---- recordings ----
    bool isInterestedInFileDrag (const StringArray& files) override
    {
        for (auto& f : files) if (looksLikeRecording (f)) return true;
        return false;
    }
    void fileDragEnter (const StringArray&, int, int) override  { dropping = true;  repaint(); }
    void fileDragExit (const StringArray&) override              { dropping = false;  repaint(); }
    void filesDropped (const StringArray& files, int, int) override
    {
        dropping = false;  repaint();
        for (auto& f : files) if (looksLikeRecording (f)) { recording.open (File (f));  return; }
    }
    void paintOverChildren (Graphics& g) override
    {
        if (! dropping) return;
        g.setColour (canaryPalette().accent.withAlpha (0.16f));
        g.fillRect (getLocalBounds());
        g.setColour (canaryPalette().accent);
        g.drawRect (getLocalBounds().reduced (6), 3);
        g.setFont (strong (28.0f));
        g.drawText ("Drop to turn it into MIDI", getLocalBounds(), Justification::centred);
    }
    void chooseRecording()
    {
        StringArray pats;
        for (auto& e : recordingExtensions()) pats.add ("*." + e);
        chooser = std::make_unique<FileChooser> ("Open a recording to turn into MIDI", File::getSpecialLocation (File::userMusicDirectory), pats.joinIntoString (";"));
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            if (fc.getResult().existsAsFile()) recording.open (fc.getResult());
        });
    }

    void presetMenu()
    {
        PopupMenu m, user;
        m.addItem (1, "Init", true, proc.getCurrentPresetName() == "Init");
        const auto& fp = proc.getFactoryPresets();
        StringArray cats;
        for (const auto& f : fp) cats.addIfNotAlreadyThere (f.category);
        for (const auto& c : cats)
        {
            PopupMenu group;
            for (int i = 0; i < (int) fp.size(); ++i)
                if (fp[(size_t) i].category == c) group.addItem (100 + i, fp[(size_t) i].name, true, proc.getCurrentPresetName() == fp[(size_t) i].name);
            m.addSubMenu (c, group);
        }
        const auto userNames = proc.getUserPresetNames();
        for (int i = 0; i < userNames.size(); ++i) user.addItem (10000 + i, userNames[i], true, proc.getCurrentPresetName() == userNames[i]);
        if (userNames.isEmpty()) user.addItem (-1, "(none saved yet)", false);
        m.addSeparator();
        m.addSubMenu ("Your setups", user);
        m.addItem (2, "Save as...");
        m.addItem (3, "Delete \"" + proc.getCurrentPresetName() + "\"", userNames.contains (proc.getCurrentPresetName()));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset), [this, userNames] (int r)
        {
            if (r == 1) proc.initPatch();
            else if (r == 2) askToSave();
            else if (r == 3) proc.deleteUserPreset (proc.getCurrentPresetName());
            else if (r >= 10000) proc.loadUserPreset (userNames[r - 10000]);
            else if (r >= 100) proc.loadFactoryPreset (r - 100);
        });
    }

    void askToSave()
    {
        auto* w = new AlertWindow ("Save setup", "Name this setup (its trained pads are kept with it):", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Voice") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Songbird", res.getErrorMessage());
            }
        }), true);
    }

    // every control on every page, for the check
    void collect (Component& c, Array<Component*>& out) const
    {
        for (auto* child : c.getChildren())
        {
            if (dynamic_cast<Knob*> (child) != nullptr || dynamic_cast<Choice*> (child) != nullptr || dynamic_cast<ParamButton*> (child) != nullptr
                || dynamic_cast<Segmented*> (child) != nullptr)
                out.add (child);
            if (dynamic_cast<skweepy::ui::LoudnessButton*> (child) != nullptr)        // the LUFS pill opens the seven loudness settings
                for (int k = 0; k < 7; ++k) out.add (child);
            collect (*child, out);
        }
    }

    SongEditor& editor;
    SongProcessor& proc;
    PitchRoll roll;
    Segmented mode;
    Stepper preset;
    TextButton saveButton, initButton, calibrate, panic, findKey, openRecording;
    RecordingPanel recording { proc };
    std::unique_ptr<FileChooser> chooser;
    bool dropping = false;
    OwnedArray<TextButton> tabs;
    OwnedArray<Component> pages;
    Group gKey { "Key" }, gNotes { "Notes" }, gRange { "Range and Input" }, gChords { "Chords" }, gBend { "Pitch Bend" }, gTrig { "Triggers" },
          gSound { "Built-in Sound" }, gMidi { "MIDI" };
    Choice key, scale;
    Knob stick, octave, transpose, speed, release, tracking, velSens, fixedVel;
    ParamButton legato, accents;
    Knob low, high, threshold, input;
    Choice chord, voicing;
    Knob chordOct;
    ParamButton chordBass, bendOn;
    Knob bendRange, bendAmount, bendSmooth;
    Knob trigSens;
    Choice trigSpeed;
    Knob trigCh;
    OwnedArray<PadCard> padCards;
    OwnedArray<CcCard> ccCards;
    Choice sound;
    Knob soundDb;
    ParamButton follow, drums;
    Knob drumsDb, dry, noteCh, trigCh2;
    Label midiInfo;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
    OwnedArray<MapSpot> mapSpots;
    bool closing = false;
    Rectangle<int> meterArea, readout;
    String noteText, playText, chordText, keyText, statusLine, presetText;
    int current = 0, lastHits = 0;
};

// ---- the editor ----------------------------------------------------------------------------------------------------------------
SongEditor::SongEditor (SongProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    proc.getPresetBroadcaster().addChangeListener (this);
    content->tick();
    startTimerHz (30);
}

SongEditor::~SongEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void SongEditor::paint (Graphics& g)        { g.fillAll (look.pal.bgBottom); }

void SongEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void SongEditor::timerCallback()                                   { content->tick(); }
void SongEditor::changeListenerCallback (ChangeBroadcaster*)       { content->tick(); }
void SongEditor::showPage (int page)                               { content->show (page); }
int SongEditor::currentPage() const                                { return content->current; }
StringArray SongEditor::pageNames()                                { return Content::names(); }
String SongEditor::shownPresetName() const                         { return content->presetText; }
String SongEditor::shownNote() const                               { return content->playText; }
String SongEditor::shownPad (int pad) const                        { return content->padCards[pad]->stateText(); }
void SongEditor::clickTrain (int pad)                              { content->padCards[pad]->train.onClick(); }
void SongEditor::refreshForTests()                                 { content->tick(); }
int SongEditor::openRecordingForTests (const File& f, const File& midiOut, int gridId)
{
    content->recording.setGridForTests (gridId);
    content->recording.openAndWait (f);
    if (! content->recording.current().ok()) return -1;
    if (midiOut != File() && ! content->recording.writeTo (midiOut)) return -2;
    return (int) content->recording.current().notes.size();
}
bool SongEditor::recordingShown() const                            { return content->recording.isVisible(); }
bool SongEditor::acceptsDroppedFile (const String& path) const     { return content->isInterestedInFileDrag ({ path }); }

int SongEditor::countControls() const
{
    Array<Component*> all;
    content->collect (*content, all);
    return all.size();
}

StringArray SongEditor::controlledParameters() const
{
    Array<Component*> all;
    content->collect (*content, all);
    StringArray ids;
    for (auto* c : all) if (auto* k = dynamic_cast<Knob*> (c)) ids.addIfNotAlreadyThere (k->paramId());
    return ids;
}

} // namespace skweepy::song
