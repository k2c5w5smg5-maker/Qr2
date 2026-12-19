#include "StarProcessor.h"

#include "ui/StarEditor.h"

#include <juce_audio_formats/juce_audio_formats.h>

using namespace juce;

namespace skweepy::star
{

namespace
{
    const char* presetExtension = ".skmp";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Magpipes");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Magpipes");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Magpipes/Presets");
       #endif
    }

    // Magpipes' own modulators as the MAP panel lists them: every matrix source after "None", under the matrix's names and in
    // the matrix's order, so own source i of the map is matrix source i + 1. The map saves a route by its source's NAME, so a
    // project saved when the list was shorter (Amp Env up to Tracker 4) finds its routes on the same sources.
    // A per-note source (an envelope, the velocity) is the newest sounding note's; the map hears it one block late, as it hears
    // everything it adds: a whole-synth route runs one block behind the sound.
    constexpr int numMapSources = numSources - 1;
    static_assert (numMapSources <= skweepy::map::maxOwnSources, "the map takes every matrix source after None");
    constexpr bool swingsBothWays (int src)                  // an LFO, a performer set to bipolar, the key, the pitch wheel, the random values
    {
        return (src >= sMod1 && src < sTrack1) || src == sKey || src == sBend || src == sRandom1 || src == sRandom2;
    }
    std::vector<skweepy::map::Source> mapSources()
    {
        std::vector<skweepy::map::Source> s;
        for (int i = 0; i < numMapSources; ++i)
            s.push_back ({ String (sourceNames()[(size_t) (i + 1)]), swingsBothWays (i + 1) });
        return s;
    }

    // a short name for what a matrix row moves, for the default names of the macros and the mod wheel
    String shortDestName (int d, AudioProcessorValueTreeState& s)
    {
        const auto whole = [&s] (const String& id) { auto* v = s.getRawParameterValue (id);  return v != nullptr ? (int) std::lround (v->load()) : 0; };
        if (d == dPitch) return "Pitch";
        if ((d >= dOsc0 && d < dPm1Pitch) || (d >= dOscMore0 && d < dUniPos))
        {
            const int k = d < dPm1Pitch ? d - dOsc0 : d - dOscMore0;
            const int osc = (d < dPm1Pitch ? 0 : numWtFirst) + k / numOscDests;
            static const char* what[numOscDests] = { "Pitch", "Fine", "Position", "Shape", "Shape B", "Level", "Pan", "PM 1", "PM 2", "Aux" };
            return (osc == 0 ? String() : "Osc " + String (osc + 1) + " ") + what[k % numOscDests];
        }
        if (d >= dPm1Pitch && d <= dPm2Level) return "PM " + String ((d - dPm1Pitch) / 2 + 1) + ((d - dPm1Pitch) % 2 == 0 ? " Pitch" : " Level");
        if (d >= dNoise1Level && d <= dNoise2Color) return "Noise " + String ((d - dNoise1Level) / 2 + 1) + ((d - dNoise1Level) % 2 == 0 ? "" : " Colour");
        if (d >= dIns0 && d < dCutoff)
        {
            const int slot = (d - dIns0) / 3, w = (d - dIns0) % 3, type = whole (pid::ins (slot, "type"));
            if (w < 2 && type > itOff && type < numInsTypes) return insLabel (type, w);
            return "Insert " + String::charToString ((juce_wchar) ('A' + slot)) + (w == 2 ? " Mix" : " " + String (w + 1));
        }
        switch (d)
        {
            case dCutoff:     return "Cutoff";
            case dRes:        return "Resonance";
            case dFilThird:   return filThirdLabel (whole (pid::fil ("type")));
            case dFilMix:     return "Filter Mix";
            case dAmp:        return "Level";
            case dPan:        return "Pan";
            case dFeedback:   return "Feedback";
            case dUniDetune:  return "Detune";
            case dUniSpread:  return "Spread";
            case dUniPos:     return "Unison Pos";
            case dFilFm:      return "Filter FM";
            case dNoise1Pitch:
            case dNoise2Pitch: return "Noise " + String (d - dNoise1Pitch + 1) + " Pitch";
            case dAuxLevel:   return "Aux";
            default:          break;
        }
        if (d >= dOscFilter0 && d < dOscFilter0 + numWt) return d == dOscFilter0 ? String ("Osc Filter") : "Osc " + String (d - dOscFilter0 + 1) + " Filter";
        if (d >= dFx0 && d < dModRate0)
        {
            const int slot = (d - dFx0) / 3, w = (d - dFx0) % 3, type = whole (pid::fx (slot, "type"));
            if (type > fxOff && type < numFxTypes) return w == 2 ? String (fxNames()[(size_t) type]) : String (fxLabel (type, w));
            return w == 2 ? String ("FX Mix") : "FX " + String::charToString ((juce_wchar) ('X' + slot)) + " " + String (w + 1);
        }
        if (d >= dModRate0 && d < dOscMore0) return "Mod " + String (d - dModRate0 + 1) + " Rate";
        if (d >= dFxSend0 && d < dFxSend0 + numFx)                  // "Reverb Send" (the slot's type when it has a send), else "FX X Send"
        {
            const int slot = d - dFxSend0, type = whole (pid::fx (slot, "type"));
            if (fxHasSend (type)) return String (fxNames()[(size_t) type]) + " Send";
            return "FX " + String::charToString ((juce_wchar) ('X' + slot)) + " Send";
        }
        return {};
    }
}

StarProcessor::StarProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "SKWEEPY_MAGPIE", createLayout()),     // the name it was first saved under: kept so older sessions still load
      modMap (*this, apvts, mapSources()),
      engine (std::make_unique<Engine>()),
      binding (apvts),
      factory (presets::factory())
{
    modMap.setSavingNote ("Routes from its own modulators go with the sound.");     // controllers and LFO A / B stay with the project
    // A parameter with a skewed scale and steps (the PM ratios) starts one bit away from the value its own scale gives back.
    // Put it on that value now. Then a control that is moved and put back (MAP does this) leaves exactly what was there.
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (auto* raw = apvts.getRawParameterValue (r->getParameterID()))
            {
                const float at = r->getValue(), own = r->convertFrom0to1 (at);
                if (own < raw->load() || raw->load() < own) { r->setValueNotifyingHost (at < 0.5f ? 1.0f : 0.0f);  r->setValueNotifyingHost (at); }
            }
    loudness.attach (*this, apvts);
    resetPerformerPatterns();
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (! skweepy::LoudnessControl::isOwnId (r->getParameterID())) apvts.addParameterListener (r->getParameterID(), this);
    for (int i = 0; i < numMacro; ++i)                      // nothing has played yet: the macros as heard are the macros as set
    {
        macroKnob[(size_t) i] = apvts.getRawParameterValue (pid::macro (i));
        statusMacro[(size_t) i].store (macroKnob[(size_t) i]->load());
    }
    for (auto& c : padCorner) c.store (0.0f);
    for (const auto& d : paramDefs())                       // Vary reads and writes the sound in paramDefs() order
    {
        soundParam.push_back (dynamic_cast<RangedAudioParameter*> (apvts.getParameter (d.id)));
        soundValue.push_back (apvts.getRawParameterValue (d.id));
        jassert (soundParam.back() != nullptr && soundValue.back() != nullptr);
    }
    applyNames (nullptr);                                   // the names of the sound as it starts: "Macro 1".. and "Mod Wheel"
}

StarProcessor::~StarProcessor()
{
    fromAudio.reset();                                      // the worker stops before anything it reads goes
    toolTimer.stopTimer();
    previewLive.store (nullptr);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool StarProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void StarProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    polyMidi.prepare (sampleRate);
    binding.read (engine->params);
    animator.reset();
    applyPad (engine->params, 0, 120.0, -1.0, -1, -1);
    publishMacros (engine->params);
    engine->prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void StarProcessor::reset()
{
    animator.reset();
    engine->reset();
    polyMidi.reset();
}

// ---- the performers' patterns ---------------------------------------------------------------------------------------------------------
void StarProcessor::resetPerformerPatterns()
{
    for (int p = 0; p < numPerf; ++p)
        for (int q = 0; q < perfPatterns; ++q)
            for (int s = 0; s < perfSteps; ++s)
            {
                perfValue[(size_t) perfCell (p, q, s)].store (defaultPerfValue (q, s));
                perfSlope[(size_t) perfCell (p, q, s)].store (defaultPerfSlope (q, s));
            }
}
float StarProcessor::getPerfValue (int p, int q, int s) const
{
    return isPositiveAndBelow (p, numPerf) && isPositiveAndBelow (q, perfPatterns) && isPositiveAndBelow (s, perfSteps) ? perfValue[(size_t) perfCell (p, q, s)].load() : 0.0f;
}
float StarProcessor::getPerfSlope (int p, int q, int s) const
{
    return isPositiveAndBelow (p, numPerf) && isPositiveAndBelow (q, perfPatterns) && isPositiveAndBelow (s, perfSteps) ? perfSlope[(size_t) perfCell (p, q, s)].load() : 0.0f;
}
void StarProcessor::setPerfStep (int p, int q, int s, float value, float slope)
{
    if (! (isPositiveAndBelow (p, numPerf) && isPositiveAndBelow (q, perfPatterns) && isPositiveAndBelow (s, perfSteps))) return;
    perfValue[(size_t) perfCell (p, q, s)].store (jlimit (0.0f, 1.0f, value));
    perfSlope[(size_t) perfCell (p, q, s)].store (jlimit (0.0f, 1.0f, slope));
    modified.store (true);
}

// ---- MIDI and sound ---------------------------------------------------------------------------------------------------------------------
// A wind controller (NuRAD, EWI) plays one line. Wind Controller = Auto: the line is played once its breath is found, and
// never for a keyboard, a piano roll or an MPE controller. On: always. Off: never.
void StarProcessor::updateWind()
{
    engine->setWindLine (engine->params.wind == 2 || polyMidi.windPlaying());
    engine->setBite (polyMidi.windGlideOn(), polyMidi.windGlideAmount());
    engine->setLip (polyMidi.lip());
}

// after each polyMidi.handle and polyMidi.slice: the line's notes go to the engine's one legato voice
void StarProcessor::playWindLine()
{
    updateWind();
    if (! engine->windLinePlaying()) return;
    for (int i = 0; i < polyMidi.numLineEvents(); ++i)
    {
        const auto e = polyMidi.lineEvent (i);
        if (e.on) engine->windNoteOn (e.note, e.velocity, e.legato);
        else      engine->windNoteOff();
    }
}

void StarProcessor::handleMidi (const MidiMessage& m)
{
    {
        const auto* raw = m.getRawData();  const int size = m.getRawDataSize();
        if (size >= 1) { polyMidi.handle (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, *engine);  playWindLine(); }   // breath, the wind line, MPE
    }
    const bool keys = ! engine->windLinePlaying();           // a wind controller's notes have just gone in as its line
    if (m.isNoteOn())                  { if (keys) engine->noteOn (m.getNoteNumber(), m.getFloatVelocity(), m.getChannel() - 1); }
    else if (m.isNoteOff())            { if (keys) engine->noteOff (m.getNoteNumber()); }
    else if (m.isPitchWheel())         { if (polyMidi.bendsEveryNote (m.getChannel() - 1)) engine->setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f); }
    else if (m.isChannelPressure())    engine->setAftertouch ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())         engine->setAftertouch ((float) m.getAfterTouchValue() / 127.0f);
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1)                   engine->setModWheel ((float) v / 127.0f);
        else if (cc == 64)             engine->setSustain (v >= 64);
        else if (cc == 120 || cc == 123) engine->allNotesOff();
        else if (cc == 121)            { engine->setModWheel (0.0f);  engine->setPitchBend (0.0f); }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())  engine->allNotesOff();
}

void StarProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    modMap.process (midi, numSamples);                      // MAP: what the player connected moves the values everything below reads
    auto& P = engine->params;
    binding.read (P);
    for (int p = 0; p < numPerf; ++p)
        for (int q = 0; q < perfPatterns; ++q)
            for (int s = 0; s < perfSteps; ++s)
            {
                P.perf[(size_t) p].value[(size_t) q][(size_t) s] = perfValue[(size_t) perfCell (p, q, s)].load (std::memory_order_relaxed);
                P.perf[(size_t) p].slope[(size_t) q][(size_t) s] = perfSlope[(size_t) perfCell (p, q, s)].load (std::memory_order_relaxed);
            }
    polyMidi.begin (P.bendRange, P.wind != 1, *engine);     // Wind Controller = Off: breath is not looked for
    updateWind();
    double bpm = 120.0, ppq = -1.0;
    int hostPlaying = -1;                                   // the transport, for the preview (-1: no play head)
    {
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto b = pos->getBpm()) bpm = *b;
                hostPlaying = pos->getIsPlaying() ? 1 : 0;
                if (pos->getIsPlaying())
                    if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        engine->setTempo (bpm, ppq);
    }
    {   // the pad: where it is for this block (a new note restarts the animator in Retrigger), and the linked macros as heard
        int firstNote = -1, lastNote = -1;
        for (const auto meta : midi)
            if (meta.numBytes >= 3 && (meta.data[0] & 0xf0) == 0x90 && meta.data[2] > 0)
            {
                if (firstNote < 0) firstNote = meta.samplePosition;
                lastNote = meta.samplePosition;
            }
        applyPad (P, numSamples, bpm, ppq, firstNote, lastNote);
    }

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    int position = 0;                                       // render in slices so every MIDI message lands on its exact sample
    for (const auto meta : midi)
    {
        const int at = jlimit (position, numSamples, meta.samplePosition);
        if (at > position) { polyMidi.slice (at - position, *engine);  playWindLine();  engine->render (left + position, right + position, at - position);  position = at; }
        handleMidi (meta.getMessage());
    }
    polyMidi.slice (numSamples - position, *engine);
    playWindLine();
    if (position < numSamples) engine->render (left + position, right + position, numSamples - position);
    midi.clear();
    for (int i = 0; i < numMapSources; ++i) modMap.setSource (i, engine->sourceNow (i + 1));    // MAP: the newest voice's sources, for the next block

    statusLevel.store (engine->currentLevel(), std::memory_order_relaxed);
    statusBreath.store (engine->breathNow(), std::memory_order_relaxed);
    statusVoices.store (engine->soundingVoices(), std::memory_order_relaxed);
    statusWind.store (engine->windActive(), std::memory_order_relaxed);
    for (int i = 0; i < numPerf; ++i) { statusStep[(size_t) i].store (engine->performerStep (i), std::memory_order_relaxed);  statusPattern[(size_t) i].store (engine->patternNow (i), std::memory_order_relaxed); }
    for (int i = 0; i < numMod; ++i) statusMod[(size_t) i].store (engine->sourceNow (sMod1 + i), std::memory_order_relaxed);
    // the player's hands, the newest note and what the matrix adds to each destination for it: only read, for the screen
    statusBend.store (engine->bendNow(), std::memory_order_relaxed);
    statusWheel.store (engine->wheelNow(), std::memory_order_relaxed);
    statusAftertouch.store (engine->aftertouchNow(), std::memory_order_relaxed);
    statusVelocity.store (engine->newestVelocity(), std::memory_order_relaxed);
    statusKey.store (engine->newestKey(), std::memory_order_relaxed);
    {
        float dests[numDests];
        engine->destsNow (dests);
        for (int d = 0; d < numDests; ++d) statusDest[(size_t) d].store (dests[d], std::memory_order_relaxed);
    }
    publishMacros (P);
    loudness.process (buffer, false);                       // the loudness stage works on the synth alone...

    // From Audio's preview: added after everything (the master and the loudness stage); it stops when the transport starts or stops
    const bool transportMoved = hostPlaying >= 0 && hostWasPlaying >= 0 && hostPlaying != hostWasPlaying;
    if (hostPlaying >= 0) hostWasPlaying = hostPlaying;
    mixPreview (buffer, transportMoved);
    loudness.readOutput (buffer);                           // ...and the meter reads what goes out, the preview with it
    audioBlocks.fetch_add (1, std::memory_order_acq_rel);   // anything retired before this block can go now
}

// ---- the pad and the animator ------------------------------------------------------------------------------------------------------------
// Audio thread: reads the corners and links (atomics), writes only the engine's Params and the status. With no macro linked
// the macros are left exactly as the binding read them.
void StarProcessor::applyPad (Params& P, int samples, double bpm, double ppq, int firstNote, int lastNote)
{
    anim::Settings s;
    s.on = P.pad.on;  s.shape = P.pad.shape;  s.speed = P.pad.speed;  s.sync = P.pad.sync;  s.direction = P.pad.direction;  s.mode = P.pad.mode;
    const auto moved = animator.step (s, getSampleRate() > 0.0 ? getSampleRate() : 44100.0, samples, bpm, ppq, firstNote, lastNote);
    const float x = s.on ? moved.x : jlimit (0.0f, 1.0f, P.pad.x);
    const float y = s.on ? moved.y : jlimit (0.0f, 1.0f, P.pad.y);
    statusPadX.store (x, std::memory_order_relaxed);
    statusPadY.store (y, std::memory_order_relaxed);
    statusAnimating.store (s.on, std::memory_order_relaxed);
    const auto links = padLinks.load (std::memory_order_relaxed);
    if (links == 0) return;
    for (int m = 0; m < numMacro; ++m)
    {
        if ((links & (1u << m)) == 0) continue;
        const auto corner = [this, m] (int c) { return padCorner[(size_t) (c * numMacro + m)].load (std::memory_order_relaxed); };
        const float mapAdds = P.macro[(size_t) m] - macroKnob[(size_t) m]->load (std::memory_order_relaxed);   // what the MAP adds to the knob
        P.macro[(size_t) m] = jlimit (0.0f, 1.0f, anim::blend (corner (0), corner (1), corner (2), corner (3), x, y) + mapAdds);
    }
}

float StarProcessor::getPadCorner (int corner, int macro) const
{
    return isPositiveAndBelow (corner, anim::numCorners) && isPositiveAndBelow (macro, numMacro) ? padCorner[(size_t) (corner * numMacro + macro)].load() : 0.0f;
}

void StarProcessor::setPadCorner (int corner, int macro, float value)
{
    if (! (isPositiveAndBelow (corner, anim::numCorners) && isPositiveAndBelow (macro, numMacro)) || ! std::isfinite (value)) return;
    padCorner[(size_t) (corner * numMacro + macro)].store (jlimit (0.0f, 1.0f, value));
    padChanged();
}

void StarProcessor::storePadCorner (int corner)
{
    if (! isPositiveAndBelow (corner, anim::numCorners)) return;
    for (int m = 0; m < numMacro; ++m) padCorner[(size_t) (corner * numMacro + m)].store (jlimit (0.0f, 1.0f, macroKnob[(size_t) m]->load()));
    padChanged();
}

void StarProcessor::randomPadCorner (int corner, Random& random)
{
    if (! isPositiveAndBelow (corner, anim::numCorners)) return;
    const auto links = padLinks.load();
    for (int m = 0; m < numMacro; ++m)
        if ((links & (1u << m)) != 0) padCorner[(size_t) (corner * numMacro + m)].store (random.nextFloat());
    padChanged();
}

bool StarProcessor::isPadLinked (int macro) const     { return isPositiveAndBelow (macro, numMacro) && (padLinks.load() & (1u << macro)) != 0; }

void StarProcessor::setPadLinked (int macro, bool linked)
{
    if (! isPositiveAndBelow (macro, numMacro)) return;
    const uint32 bit = 1u << macro;
    if (linked) padLinks.fetch_or (bit);
    else        padLinks.fetch_and (~bit);
    padChanged();
}

void StarProcessor::clearPad()
{
    padLinks.store (0);
    for (auto& c : padCorner) c.store (0.0f);
    padChanged();
}

StarProcessor::KeepAnimator::KeepAnimator (StarProcessor& p)
{
    auto* lock = p.apvts.getRawParameterValue ("anim_lock");
    if (lock == nullptr || lock->load() < 0.5f) return;
    for (auto* prm : p.getParameters())
        if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm); w != nullptr && isAnimatorId (w->paramID))
            saved.push_back ({ prm, prm->getValue() });
}

StarProcessor::KeepAnimator::~KeepAnimator()
{
    for (auto& [prm, v] : saved)
        if (! exactlyEqual (prm->getValue(), v)) prm->setValueNotifyingHost (v);
}

void StarProcessor::publishMacros (const Params& params)
{
    for (int i = 0; i < numMacro; ++i) statusMacro[(size_t) i].store (params.macro[(size_t) i], std::memory_order_relaxed);
}

StarProcessor::Status StarProcessor::getStatus() const
{
    Status s;
    s.level = statusLevel.load (std::memory_order_relaxed);  s.breath = statusBreath.load (std::memory_order_relaxed);
    s.voices = statusVoices.load (std::memory_order_relaxed);  s.wind = statusWind.load (std::memory_order_relaxed);
    for (int i = 0; i < numPerf; ++i) { s.step[(size_t) i] = statusStep[(size_t) i].load (std::memory_order_relaxed);  s.pattern[(size_t) i] = statusPattern[(size_t) i].load (std::memory_order_relaxed); }
    for (int i = 0; i < numMod; ++i) s.mod[(size_t) i] = statusMod[(size_t) i].load (std::memory_order_relaxed);
    for (int i = 0; i < numMacro; ++i) s.macro[(size_t) i] = apvts.getRawParameterValue (pid::macro (i))->load (std::memory_order_relaxed);
    s.bend = statusBend.load (std::memory_order_relaxed);  s.wheel = statusWheel.load (std::memory_order_relaxed);
    s.aftertouch = statusAftertouch.load (std::memory_order_relaxed);
    s.velocity = statusVelocity.load (std::memory_order_relaxed);  s.key = statusKey.load (std::memory_order_relaxed);
    for (int d = 0; d < numDests; ++d) s.dest[(size_t) d] = statusDest[(size_t) d].load (std::memory_order_relaxed);
    for (int i = 0; i < numMacro; ++i) s.macroHeard[(size_t) i] = statusMacro[(size_t) i].load (std::memory_order_relaxed);
    s.padX = statusPadX.load (std::memory_order_relaxed);  s.padY = statusPadY.load (std::memory_order_relaxed);
    s.animating = statusAnimating.load (std::memory_order_relaxed);
    return s;
}

float StarProcessor::getDestNow (int dest) const       { return isPositiveAndBelow (dest, numDests) ? statusDest[(size_t) dest].load (std::memory_order_relaxed) : 0.0f; }
float StarProcessor::getMacroHeard (int macro) const   { return isPositiveAndBelow (macro, numMacro) ? statusMacro[(size_t) macro].load (std::memory_order_relaxed) : 0.0f; }

AudioProcessorEditor* StarProcessor::createEditor()   { return new StarEditor (*this); }

// ---- Vary: variations and character (StarMutate.h) ----------------------------------------------------------------------------------
namespace
{
    // the same value but for rounding: closer than a millionth of the knob's travel (a skewed knob's own scale, so a few
    // hundredths of a millisecond near zero count)
    bool sameValue (const RangedAudioParameter& p, float a, float b)
    {
        if (! (a < b) && ! (b < a)) return true;
        return std::abs (p.convertTo0to1 (a) - p.convertTo0to1 (b)) <= 1.0e-6f;
    }
}

mutate::Sound StarProcessor::getSound() const
{
    mutate::Sound s;
    for (size_t i = 0; i < soundValue.size(); ++i) s.v[i] = soundValue[i]->load();
    return s;
}

bool StarProcessor::soundIs (const mutate::Sound& s, const std::vector<int>* only) const
{
    const auto same = [this, &s] (size_t i) { return sameValue (*soundParam[i], soundValue[i]->load(), s.v[i]); };
    if (only != nullptr) { for (int i : *only) if (! same ((size_t) i)) return false;  return true; }
    for (size_t i = 0; i < soundValue.size(); ++i) if (! same (i)) return false;
    return true;
}

struct StarProcessor::ExtrasSwap final : UndoableAction
{
    explicit ExtrasSwap (StarProcessor& o) : p (o) {}
    StarProcessor& p;
    int osc = -1, noise = -1;
    UserTable tableBefore, tableAfter;
    UserAir airBefore, airAfter;
    void apply (const UserTable& t, const UserAir& a)
    {
        if (osc >= 0) p.putUserTable (osc, t);
        if (noise >= 0) p.setUserAir (noise, a.air, a.air != nullptr ? a.serial : 0);
    }
    bool perform() override        { apply (tableAfter, airAfter);  return true; }
    bool undo() override           { apply (tableBefore, airBefore);  return true; }
    int getSizeInUnits() override  { return 1 + (int) ((tableBefore.data.getSize() + tableAfter.data.getSize()) / 1024); }
};

void StarProcessor::setSound (const mutate::Sound& sound, const String& undoName, UndoableAction* alsoInStep)
{
    const bool step = undoName.isNotEmpty();
    if (step) { apvts.copyState();  undoManager.beginNewTransaction (undoName); }      // copyState puts every pending change in the tree first
    if (alsoInStep != nullptr)
    {
        if (step) undoManager.perform (alsoInStep);
        else { std::unique_ptr<UndoableAction> a (alsoInStep);  a->perform(); }
    }
    for (size_t i = 0; i < soundParam.size() && i < sound.v.size(); ++i)
        if (! sameValue (*soundParam[i], soundValue[i]->load(), sound.v[i]))
            soundParam[i]->setValueNotifyingHost (soundParam[i]->convertTo0to1 (sound.v[i]));
    if (step) { apvts.copyState();  undoManager.beginNewTransaction(); }               // the change is in this step; what follows is not
}

void StarProcessor::dropReplaced()
{
    if (! soundReplaced.exchange (false)) return;
    vary = Variations();
    character = CharacterState();
}

void StarProcessor::makeVariations (juce::uint32 seed, float amount, float diversity, int groups)
{
    dropReplaced();
    vary.original = getSound();
    vary.variant = mutate::variations (vary.original, seed, { amount, diversity, groups });
    vary.moved.clear();
    for (int i = 0; i < vary.original.size(); ++i)
    {
        bool moved = false;
        for (const auto& v : vary.variant) moved = moved || ! sameValue (*soundParam[(size_t) i], v.v[(size_t) i], vary.original.v[(size_t) i]);
        if (moved) vary.moved.push_back (i);
    }
    vary.made = true;
    varyRevision.fetch_add (1);
}

bool StarProcessor::hasVariations() const     { return vary.made && ! soundReplaced.load(); }

mutate::Values StarProcessor::getVariation (int k) const
{
    if (! hasVariations() || ! isPositiveAndBelow (k, mutate::numVariations)) return {};
    return vary.variant[(size_t) k].changesFrom (vary.original);
}

bool StarProcessor::auditionVariation (int k)
{
    dropReplaced();
    if (! vary.made || k < -1 || k >= mutate::numVariations) return false;
    const auto& from = k < 0 ? vary.original : vary.variant[(size_t) k];
    auto target = getSound();                               // only what the variations move is written
    for (int i : vary.moved) target.v[(size_t) i] = from.v[(size_t) i];
    setSound (target, k < 0 ? String ("Back to the original") : "Variation " + String (k + 1));
    resetCharacter();
    return true;
}

int StarProcessor::getAuditioned() const
{
    if (! hasVariations()) return -2;
    for (int k = 0; k < mutate::numVariations; ++k) if (soundIs (vary.variant[(size_t) k], &vary.moved)) return k;
    return soundIs (vary.original, &vary.moved) ? -1 : -2;
}

void StarProcessor::keepVariation()
{
    dropReplaced();
    vary = Variations();
    varyRevision.fetch_add (1);
}

float StarProcessor::getCharacter (int which) const
{
    return isPositiveAndBelow (which, mutate::numCharacters) && ! soundReplaced.load() ? character.amount[(size_t) which] : 0.0f;
}

void StarProcessor::setCharacter (int which, float amount)
{
    if (! isPositiveAndBelow (which, mutate::numCharacters)) return;
    dropReplaced();
    auto& c = character;
    if (! c.valid || ! soundIs (c.written))                 // something else changed the sound: move on from it as it is now
    {
        c.base = getSound();
        c.rest = c.amount;
        c.valid = true;
    }
    c.amount[(size_t) which] = jlimit (-1.0f, 1.0f, amount);
    std::array<float, mutate::numCharacters> by {};
    for (size_t i = 0; i < by.size(); ++i) by[i] = jlimit (-1.0f, 1.0f, c.amount[i] - c.rest[i]);
    c.written = mutate::withCharacter (c.base, by);
    setSound (c.written);
    c.written = getSound();                                 // as the parameters hold it (their own rounding)
    varyRevision.fetch_add (1);
}

void StarProcessor::resetCharacter()
{
    character = CharacterState();
    varyRevision.fetch_add (1);
}

// ---- From Audio: sounds made from a recording (StarMatch.h) ---------------------------------------------------------------------------
void StarProcessor::makeFromAudio (const File& file, double start, double end, const match::Settings& settings)
{
    if (fromAudio == nullptr) fromAudio = std::make_unique<match::Worker> (factory);
    soundsJobFile = file;
    fromAudio->start ({ file, start, end, settings });
}

void StarProcessor::cancelFromAudio()                  { if (fromAudio != nullptr) fromAudio->cancel(); }
bool StarProcessor::isMakingFromAudio() const          { return fromAudio != nullptr && fromAudio->isBusy(); }
float StarProcessor::getFromAudioProgress() const      { return fromAudio != nullptr ? fromAudio->getProgress() : 0.0f; }
int StarProcessor::getFromAudioRevision() const        { return fromAudio != nullptr ? fromAudio->getRevision() : 0; }
match::Result StarProcessor::getFromAudioResult() const { return fromAudio != nullptr ? fromAudio->getResult() : match::Result(); }
Thread::ThreadID StarProcessor::getFromAudioThreadId() const   { return fromAudio != nullptr ? fromAudio->getThreadId() : nullptr; }

bool StarProcessor::auditionFromAudio (int k)
{
    if (fromAudio == nullptr || ! isPositiveAndBelow (k, match::numVariants)) return false;
    if (! fromAudio->getResult().ok) return false;
    match::Placed placed;
    const auto sound = madeSoundFor (k, &placed);
    ExtrasSwap* swap = nullptr;
    if (placed.noise >= 0) madeAirNoise.store (placed.noise);
    if (const auto& L = madeTable.layer; placed.noise >= 0 && L.recordedAir && L.airSample != nullptr)
    {
        swap = new ExtrasSwap (*this);                       // the made air goes into the noise that plays it, in the same step
        swap->noise = placed.noise;
        swap->airBefore = userAirs[(size_t) placed.noise];
        swap->airAfter = { L.airSample, swap->airBefore.air == L.airSample ? swap->airBefore.serial : ++tableSerials };
    }
    setSound (sound, "Sound from audio " + String (k + 1), swap);
    resetCharacter();
    return true;
}

int StarProcessor::getMadeAirNoise() const
{
    const auto on = [this] (int k)
    {
        const auto* v = apvts.getRawParameterValue (pid::noise (k, "on"));
        return v != nullptr && v->load() >= 0.5f;
    };
    const auto recorded = [this] (int k)
    {
        const auto* t = apvts.getRawParameterValue (pid::noise (k, "type"));
        return t != nullptr && juce::roundToInt (t->load()) == ntRecorded && userAirs[(size_t) k].air != nullptr;
    };
    if (const int k = madeAirNoise.load(); isPositiveAndBelow (k, numNoise) && on (k)) return k;
    for (int k = 0; k < numNoise; ++k) if (on (k) && recorded (k)) return k;      // a project or preset that plays a made air
    return -1;
}

void StarProcessor::setKeepWavetable (bool keep)
{
    keepWavetable.store (keep);
    if (keep) removeViewSetting ("keepWavetable");
    else setViewSetting ("keepWavetable", 0);
}

// sound k with the player's own settings (match::keeps) as they are now, and the made wavetable when it is kept
mutate::Sound StarProcessor::madeSoundFor (int k, match::Placed* placed) const
{
    auto target = getSound();
    if (fromAudio == nullptr || ! isPositiveAndBelow (k, match::numVariants)) return target;
    const auto r = fromAudio->getResult();
    if (! r.ok) return target;
    const auto& v = r.variant[(size_t) k];
    for (int i = 0; i < target.size() && i < v.sound.size(); ++i)
        if (! match::keeps (i)) target.v[(size_t) i] = v.sound.v[(size_t) i];
    if (isWavetableKept())
    {
        const auto& L = madeTable.layer;
        // the table plays at the level of the oscillator it replaces, or of the sound's loudest oscillator when that one is off
        float level = target.on (pid::osc (L.osc, "on")) ? target.get (pid::osc (L.osc, "level")) : 0.0f;
        if (level <= 0.0f)
            for (int q = 0; q < numWt; ++q)
                if (target.on (pid::osc (q, "on"))) level = std::max (level, target.get (pid::osc (q, "level")));
        if (level <= 0.0f) level = 0.8f;
        const auto p = match::applyLayer (target, L, false, mapBusyMods(), L.note >= 0 ? L.note - v.playNote : 0, level);
        if (placed != nullptr) *placed = p;
    }
    return target;
}

int StarProcessor::getFromAudioAuditioned() const
{
    if (fromAudio == nullptr) return -1;
    const auto r = fromAudio->getResult();
    if (! r.ok) return -1;
    std::vector<int> own;
    for (int i = 0; i < (int) soundValue.size(); ++i) if (! match::keeps (i)) own.push_back (i);
    for (int k = 0; k < match::numVariants; ++k) if (soundIs (madeSoundFor (k), &own)) return k;
    return -1;
}

bool StarProcessor::isWavetableKept() const
{
    if (! keepWavetable.load() || ! madeTable.layer.ok) return false;
    const auto& u = userTables[(size_t) jlimit (0, numWt - 1, madeTable.layer.osc)];
    return u.table != nullptr && u.serial == madeTable.serial && madeTable.file == soundsJobFile;
}

int StarProcessor::getKeptWavetableOsc() const        { return isWavetableKept() ? madeTable.layer.osc : -1; }

uint32 StarProcessor::mapBusyMods() const
{
    uint32 bits = 0;
    for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        if (const auto v = modMap.route (r); v.kind == skweepy::map::mod && v.source >= 0 && v.source < modMap.numOwnSources())
            if (const int src = v.source + 1; src >= sMod1 && src < sMod1 + numMod) bits |= 1u << (src - sMod1);   // own source i is matrix source i + 1
    return bits;
}

// ---- From Audio: a wavetable from the recording, and the preview (StarFromAudioTools.h) ---------------------------------------------
void StarProcessor::makeWavetableFromAudio (const File& file, double start, double end, int osc, int part, int detail)
{
    match::ToolWorker::Job job;
    job.kind = match::ToolWorker::wavetable;
    job.file = file;  job.start = start;  job.end = end;
    job.osc = jlimit (0, numWt - 1, osc);
    job.part = jlimit (0, (int) match::numParts - 1, part);
    job.detail = detail == match::detailClean ? match::detailClean : match::detailFull;
    tableJobFile = file;
    { const ScopedLock sl (lock);  tableMessage.clear(); }
    tableWorker.start (job);
    toolTimer.startTimer (40);
}

bool StarProcessor::isMakingWavetable() const              { return tableWorker.isBusy(); }
String StarProcessor::getWavetableFromAudioMessage() const  { const ScopedLock sl (lock);  return tableMessage; }

void StarProcessor::previewFromAudio (const File& file, double start, double end, int part)
{
    stopPreview();
    match::ToolWorker::Job job;
    job.kind = match::ToolWorker::preview;
    job.file = file;  job.start = start;  job.end = end;
    job.part = jlimit (0, (int) match::numParts - 1, part);
    job.hostRate = getSampleRate();
    job.targetLufs = loudness.targetLufs();                 // matched to the loudness the player aims for
    { const ScopedLock sl (lock);  previewMessage.clear(); }
    previewWorker.start (job);
    toolTimer.startTimer (40);
}

bool StarProcessor::isPreviewPending() const               { return previewWorker.isBusy(); }
String StarProcessor::getPreviewMessage() const             { const ScopedLock sl (lock);  return previewMessage; }

// Any thread: only atomics (and a pending read is cancelled, so it does not start after this)
void StarProcessor::stopPreview()
{
    previewWorker.cancel();
    if (auto* live = previewLive.load()) previewStopFor.store (live);
}

bool StarProcessor::isPreviewPlaying() const
{
    const auto* live = previewLive.load();
    return live != nullptr && previewEnded.load() != live;
}

void StarProcessor::setPreviewLevelDb (float db)
{
    const float v = juce::jlimit (previewLevelMin, previewLevelMax, db);
    previewLevelDb.store (v);
    const int tenths = roundToInt (v * 10.0f);             // the project's, as a view setting (none at 0)
    if (tenths == 0) removeViewSetting ("previewLevel");
    else setViewSetting ("previewLevel", tenths);
}

float StarProcessor::getPreviewMatchDb() const
{
    const auto* held = previewHeld.get();
    return held != nullptr && held->levelled ? held->matchDb : 0.0f;
}

double StarProcessor::getPreviewSeconds() const
{
    const auto* held = previewHeld.get();
    return held != nullptr && held->rate > 0.0 ? previewPos.load() / held->rate : 0.0;
}

// Message thread. The old buffer is not freed here: the audio thread may be inside a block that read it. It is retired with
// the block count, and freed once a block has ended after that (dropRetired).
void StarProcessor::playPreviewBuffer (std::unique_ptr<match::PreviewAudio> audio)
{
    previewLive.store (nullptr, std::memory_order_release);
    std::atomic_thread_fence (std::memory_order_seq_cst);  // the audio thread sees no buffer before the block count is read
    if (previewHeld != nullptr) retiredPreviews.push_back ({ std::move (previewHeld), audioBlocks.load (std::memory_order_acquire) });
    dropRetired();
    if (audio == nullptr || audio->audio.getNumSamples() == 0 || audio->rate <= 0.0) return;
    previewHeld = std::move (audio);
    previewPos.store (0.0);
    previewEnded.store (nullptr);
    previewStopFor.store (nullptr);
    previewLive.store (previewHeld.get(), std::memory_order_release);
}

void StarProcessor::dropRetired()
{
    const auto now = audioBlocks.load (std::memory_order_acquire);
    retiredPreviews.erase (std::remove_if (retiredPreviews.begin(), retiredPreviews.end(), [now] (const auto& r) { return r.second != now; }), retiredPreviews.end());
    retiredTables.erase (std::remove_if (retiredTables.begin(), retiredTables.end(), [now] (const auto& r) { return r.second != now; }), retiredTables.end());
    retiredAirs.erase (std::remove_if (retiredAirs.begin(), retiredAirs.end(), [now] (const auto& r) { return r.second != now; }), retiredAirs.end());
}

void StarProcessor::collectFromAudioTools()
{
    match::ToolWorker::Result r;
    if (tableWorker.take (r))
    {
        if (r.ok && r.table.ok && r.table.frames > 0)
        {
            const int osc = jlimit (0, numWt - 1, r.osc);
            MemoryBlock data (r.table.data.data(), r.table.data.size() * sizeof (float));
            auto swap = std::make_unique<ExtrasSwap> (*this);    // UNDO brings back the oscillator's table (and the noise's air) from before
            swap->osc = osc;
            swap->tableBefore = userTables[(size_t) osc];
            setUserTableFrames (osc, r.table.name, data, r.table.frames);
            swap->tableAfter = userTables[(size_t) osc];
            String said;
            match::Layer layer;
            if (r.detail != match::detailClean && r.layer.ok)
            {
                // Full: a whole sound around the table, written as one step of UNDO (the player's own settings stay)
                layer = r.layer;
                layer.osc = osc;
                mutate::Sound full;
                const auto placed = match::applyLayer (full, layer, true, mapBusyMods());
                madeAirNoise.store (placed.noise);
                auto target = getSound();
                for (int i = 0; i < target.size(); ++i) if (! match::keeps (i)) target.v[(size_t) i] = full.v[(size_t) i];
                if (layer.recordedAir && layer.airSample != nullptr && placed.noise >= 0)
                {
                    swap->noise = placed.noise;
                    swap->airBefore = userAirs[(size_t) placed.noise];
                    swap->airAfter = { layer.airSample, ++tableSerials };
                }
                setSound (target, "Make wavetable", swap.release());
                resetCharacter();
                said = "Full: " + String (r.table.frames) + " frames at " + match::noteName (r.table.note) + ". " + placed.said.joinIntoString (" ");
                if (layer.tooLoud) said << " The recording is louder than one oscillator: turn the master up.";
            }
            else
            {
                // Clean: the table alone (one step of UNDO, which brings back the table from before)
                apvts.copyState();
                undoManager.beginNewTransaction ("Make wavetable");
                undoManager.perform (swap.release());
                if (auto* p = apvts.getParameter (pid::osc (osc, "table")))
                    p->setValueNotifyingHost (p->convertTo0to1 ((float) Tables::userIndex()));
                apvts.copyState();
                undoManager.beginNewTransaction();
                said = r.message.dropLastCharacters (1) + " in Osc " + String (osc + 1) + ".";
                if (auto* on = apvts.getRawParameterValue (pid::osc (osc, "on")); on != nullptr && on->load() < 0.5f)
                    said << " Osc " << String (osc + 1) << " is off: turn it on to hear it.";
                layer.ok = true;  layer.full = false;  layer.osc = osc;  layer.note = r.table.note;
                if (r.table.note >= 0 && r.table.hz > 0.0f)
                    layer.fine = jlimit (-50.0f, 50.0f, (float) (1200.0 * std::log2 (r.table.hz / (440.0 * std::exp2 ((r.table.note - 69) / 12.0)))));
            }
            madeTable.layer = layer;                         // what the made sounds keep
            madeTable.file = tableJobFile;
            madeTable.serial = userTables[(size_t) osc].serial;
            { const ScopedLock sl (lock);  tableMessage = said; }
            tableMade.store (true);
        }
        else
        {
            { const ScopedLock sl (lock);  tableMessage = r.message; }
            tableMade.store (false);
        }
        tableRevision.fetch_add (1);
    }
    if (previewWorker.take (r))
    {
        if (r.ok && r.preview != nullptr) playPreviewBuffer (std::move (r.preview));
        else { const ScopedLock sl (lock);  previewMessage = r.message; }
    }
    dropRetired();
    if (! tableWorker.isBusy() && ! previewWorker.isBusy() && retiredPreviews.empty() && retiredTables.empty() && retiredAirs.empty()) toolTimer.stopTimer();
}

// Audio thread: reads the buffer handed over (no allocation, no lock), adds it to the output, and moves the position on.
// At a rate other than the buffer's (the host's rate changed since it was made) it is read at that ratio. A new buffer is
// known by its pointer, and starts at 0. (An old buffer's address cannot come back as a new one's while this thread still
// remembers it: a retired buffer is freed only after a block that saw its replacement.)
// Its gain: the level knob, plus how far the loudness target has moved since the part was matched to it, never more than
// keeps its loudest sample at -1 dBFS. The gain glides from where the last block left it.
void StarProcessor::mixPreview (AudioBuffer<float>& buffer, bool stopNow)
{
    auto* clip = previewLive.load (std::memory_order_acquire);
    const bool fresh = clip != audioPreview;
    if (fresh)
    {
        audioPreview = clip;  audioPreviewPos = 0.0;  audioPreviewDuck = 1.0f;
        // the synth sounding (short-term over -50 LUFS, as it left the loudness stage): match to it, for the whole part
        const float own = loudness.ownShortTermLufs();
        audioPreviewRefSynth = own > -50.0f;
        audioPreviewRef = own;
    }
    if (clip == nullptr || previewEnded.load() == clip) { previewDuckDb.store (0.0f, std::memory_order_relaxed);  return; }
    const float matchTo = audioPreviewRefSynth ? audioPreviewRef : loudness.targetLufs();
    previewMatchLufs.store (matchTo, std::memory_order_relaxed);
    previewMatchedToSynth.store (audioPreviewRefSynth, std::memory_order_relaxed);
    float gainDb = previewLevelDb.load (std::memory_order_relaxed);
    if (clip->levelled) gainDb += matchTo - clip->targetLufs;
    float gain = std::pow (10.0f, gainDb / 20.0f);
    if (clip->peak > 0.0f) gain = jmin (gain, 0.999f * std::pow (10.0f, match::previewCeilingDb / 20.0f) / clip->peak);
    const float g0 = fresh ? gain : audioPreviewGain;
    audioPreviewGain = gain;
    const int n = buffer.getNumSamples(), len = clip->audio.getNumSamples();
    const double rate = getSampleRate();
    const double step = rate > 0.0 ? clip->rate / rate : 1.0;
    const bool stopping = stopNow || previewStopFor.load() == clip;
    double pos = audioPreviewPos;
    const float* in[2] = { clip->audio.getReadPointer (0), clip->audio.getReadPointer (clip->audio.getNumChannels() > 1 ? 1 : 0) };
    const int outs = jmin (2, buffer.getNumChannels());
    const int fade = stopping ? jmax (1, jmin (n, (int) (rate * 0.005))) : 0;   // a stop fades out over 5 ms (or this block)
    // the sum's ceiling: where synth + preview would pass it, the preview alone comes down (at once) and goes back up over
    // 150 ms. A synth already over it on its own is left as it is; the preview then only may not make it louder.
    const float ceiling = 0.999f * loudness.outputCeiling();
    const float release = rate > 0.0 ? 1.0f - std::exp (-1.0f / (0.15f * (float) rate)) : 1.0f;
    float duck = audioPreviewDuck, deepest = 1.0f;
    int i = 0;
    for (; i < n; ++i)
    {
        const int at = (int) pos;
        if (at + 1 >= len || (stopping && i >= fade)) break;
        const float frac = (float) (pos - at);
        const float g = (stopping ? 1.0f - (float) i / (float) fade : 1.0f) * (g0 + (gain - g0) * (float) (i + 1) / (float) n);
        float pv[2] = { 0.0f, 0.0f }, need = 1.0f;
        for (int c = 0; c < outs; ++c)
        {
            pv[c] = g * (in[c][at] + (in[c][at + 1] - in[c][at]) * frac);
            const float p = pv[c], s = buffer.getSample (c, i);
            if (std::abs (p) > 1.0e-12f)
            {
                const float limit = jmax (ceiling, std::abs (s)), along = p > 0.0f ? s : -s;      // the synth's part in the preview's direction
                need = jmin (need, jmax (0.0f, (limit - along) / std::abs (p)));
            }
        }
        duck = need < duck ? need : jmin (need, duck + (1.0f - duck) * release);
        deepest = jmin (deepest, duck);
        for (int c = 0; c < outs; ++c) buffer.setSample (c, i, buffer.getSample (c, i) + duck * pv[c]);
        pos += step;
    }
    audioPreviewDuck = duck;
    previewDuckDb.store (deepest < 1.0f ? 20.0f * std::log10 (jmax (1.0e-6f, deepest)) : 0.0f, std::memory_order_relaxed);
    audioPreviewPos = pos;
    previewPos.store (pos, std::memory_order_relaxed);
    if (i < n) previewEnded.store (clip);                   // the end, or the stop's fade is done
}

// ---- presets ---------------------------------------------------------------------------------------------------------------------------
void StarProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name, const StarPreset* from)
{
    static_assert (StarPreset::macros == numMacro && StarPreset::corners == anim::numCorners, "the bank's extras match the processor");
    stopPreview();                                          // From Audio's preview stops when another sound comes in
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    {
        const KeepAnimator keepAnimator (*this);            // Lock on: the animator's settings stay
        removeSoundRoutes();                                // a factory preset brings no modulator routes of its own in the MAP
        for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
        for (const auto& [id, value] : values)
            if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
        resetPerformerPatterns();
        if (from == nullptr || from->padLinks == 0) clearPad();   // no corners and no links of its own
        else
        {
            // a factory preset's pad: its corners and links. The pad starts at corner 1, which holds the macros as stored, so
            // the preset sounds as it always did until the pad moves.
            for (size_t i = 0; i < padCorner.size(); ++i) padCorner[i].store (jlimit (0.0f, 1.0f, from->padCorner[i]));
            padLinks.store (from->padLinks);
            padChanged();
        }
        if (from == nullptr) applyNames (nullptr);
        else
        {
            SoundExtras x;
            for (int i = 0; i < numMacro; ++i)
                if (const auto n = cleanName (from->macroName[(size_t) i]); n.isNotEmpty()) { x.hasMacro[(size_t) i] = true;  x.names.macro[(size_t) i] = n; }
            if (const auto n = cleanName (from->wheelName); n.isNotEmpty()) { x.hasWheel = true;  x.names.wheel = n; }
            applyNames (&x);
        }
    }
    loading.store (false);
    soundReplaced.store (true);                             // Vary: the variations and the character knobs start again
    varyRevision.fetch_add (1);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void StarProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, String (factory[(size_t) index].name), &factory[(size_t) index]);
}

void StarProcessor::initPatch()       { applyValues ({}, "Init"); }

File StarProcessor::getUserPresetFolder() const   { return userFolder != File() ? userFolder : defaultUserFolder(); }

StringArray StarProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void StarProcessor::loadAdjacentPreset (int delta)
{
    StringArray all;
    all.add ("Init");
    for (const auto& p : factory) all.add (String (p.name));
    const int nFactory = (int) factory.size();
    for (const auto& u : getUserPresetNames()) all.add (u);
    int current = all.indexOf (getCurrentPresetName());
    if (current < 0) current = 0;
    const int next = (current + delta + all.size()) % all.size();
    if (next == 0) initPatch();
    else if (next <= nFactory) loadFactoryPreset (next - 1);
    else loadUserPreset (all[next]);
}

bool StarProcessor::loadUserPreset (const String& name)
{
    stopPreview();                                          // From Audio's preview stops when another sound comes in
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    const auto extras = readExtras (*xml);
    loading.store (true);
    {
        const KeepAnimator keepAnimator (*this);            // Lock on: the animator's settings stay
        removeSoundRoutes();                                // the sound's modulator routes are the preset's; the controller and LFO A / B routes stay
        apvts.replaceState (ValueTree::fromXml (*xml));
        addSoundRoutes (extras.routes);
        applyNames (&extras);
    }
    loading.store (false);
    soundReplaced.store (true);
    varyRevision.fetch_add (1);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

Result StarProcessor::saveUserPreset (const String& name)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty()) return Result::fail ("Give the preset a name.");
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Could not create " + folder.getFullPathName());
    const auto xml = apvts.copyState().createXml();
    if (xml != nullptr) writeExtras (*xml);
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (cleaned + presetExtension))) return Result::fail ("Could not write the preset.");
    { const ScopedLock sl (lock); presetName = cleaned; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return Result::ok();
}

bool StarProcessor::deleteUserPreset (const String& name)
{
    const bool ok = getUserPresetFolder().getChildFile (name + presetExtension).deleteFile();
    presetBroadcaster.sendChangeMessage();
    return ok;
}

// ---- the user's wavetables (the same reading rules as Kiwibird's) ------------------------------------------------------------------------
Result StarProcessor::loadUserWavetable (int osc, const File& file)
{
    if (! isPositiveAndBelow (osc, numWt)) return Result::fail ("No such oscillator.");
    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return Result::fail ("Magpipes can't read " + file.getFileName() + ": use a .wav, .aif or .flac file.");
    const int len = (int) std::min<int64> (reader->lengthInSamples, (int64) frameSize * 256);
    if (len < 8) return Result::fail (file.getFileName() + " is too short to be a wavetable.");
    AudioBuffer<float> buf (1, len);
    reader->read (&buf, 0, len, 0, true, false);

    int cycle = 0;
    for (const auto& key : reader->metadataValues.getAllKeys())
        if (const auto v = reader->metadataValues[key]; v.contains ("<!>"))
            cycle = v.fromFirstOccurrenceOf ("<!>", false, false).getIntValue();
    if (cycle <= 0 || cycle > len) cycle = len % frameSize == 0 ? frameSize : (len <= frameSize * 2 ? len : frameSize);
    const int frames = jlimit (1, 256, len / cycle);

    MemoryBlock data ((size_t) frames * frameSize * sizeof (float), true);
    auto* out = static_cast<float*> (data.getData());
    const float* in = buf.getReadPointer (0);
    for (int f = 0; f < frames; ++f)
        for (int i = 0; i < frameSize; ++i)
        {
            const double x = (double) i * cycle / frameSize;
            const int i0 = (int) x;  const double t = x - i0;
            const float a = in[f * cycle + i0], b = in[f * cycle + (i0 + 1) % cycle];
            out[(size_t) f * frameSize + (size_t) i] = (float) (a + (b - a) * t);
        }
    setUserTableFrames (osc, file.getFileNameWithoutExtension(), data, frames);
    if (auto* p = apvts.getParameter (pid::osc (osc, "table")))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) Tables::userIndex()));
    return Result::ok();
}

void StarProcessor::setUserTableFrames (int osc, const String& name, const MemoryBlock& frames, int frameCount)
{
    std::shared_ptr<Table> table;
    if (frameCount > 0)
    {
        const auto* src = static_cast<const float*> (frames.getData());
        std::vector<std::vector<double>> f ((size_t) frameCount, std::vector<double> ((size_t) frameSize));
        for (int k = 0; k < frameCount; ++k)
            for (int i = 0; i < frameSize; ++i) f[(size_t) k][(size_t) i] = src[(size_t) k * frameSize + (size_t) i];
        table = std::make_shared<Table>();
        table->build (name.toStdString(), f);
    }
    auto& u = userTables[(size_t) osc];
    // the engine is pointed at the new table first; the old one is kept until the audio thread has ended a block after that
    // (it may be inside one that read the old pointer), then dropRetired() lets it go
    engine->setUserTable (osc, table.get());
    std::atomic_thread_fence (std::memory_order_seq_cst);  // the new pointer is seen before the block count is read
    if (u.table != nullptr) retiredTables.push_back ({ u.table, audioBlocks.load (std::memory_order_acquire) });
    dropRetired();
    u.table = table;  u.name = frameCount > 0 ? name : String();  u.data = frameCount > 0 ? frames : MemoryBlock();
    u.serial = ++tableSerials;
    wavetableBroadcaster.sendChangeMessage();
}

void StarProcessor::putUserTable (int osc, const UserTable& u)
{
    auto& now = userTables[(size_t) osc];
    if (now.table == u.table && now.serial == u.serial) return;
    engine->setUserTable (osc, u.table.get());
    std::atomic_thread_fence (std::memory_order_seq_cst);
    if (now.table != nullptr) retiredTables.push_back ({ now.table, audioBlocks.load (std::memory_order_acquire) });
    dropRetired();
    now = u;
    wavetableBroadcaster.sendChangeMessage();
    toolTimer.startTimer (40);                              // lets the old one go once a block has ended
}

void StarProcessor::setUserAir (int k, std::shared_ptr<const dsp::AirSample> air, int serial)
{
    if (! isPositiveAndBelow (k, numNoise)) return;
    auto& now = userAirs[(size_t) k];
    if (now.air == air && (serial == 0 || now.serial == serial)) return;
    engine->setUserAir (k, air.get());                      // as with the tables: the old one lives until a block has ended
    std::atomic_thread_fence (std::memory_order_seq_cst);
    if (now.air != nullptr) retiredAirs.push_back ({ now.air, audioBlocks.load (std::memory_order_acquire) });
    dropRetired();
    now.air = std::move (air);
    now.serial = now.air == nullptr ? 0 : (serial != 0 ? serial : ++tableSerials);
    toolTimer.startTimer (40);
}

void StarProcessor::clearUserWavetable (int osc)
{
    if (! isPositiveAndBelow (osc, numWt)) return;
    setUserTableFrames (osc, {}, {}, 0);
    if (auto* p = apvts.getParameter (pid::osc (osc, "table")); p != nullptr && (int) std::lround (p->convertFrom0to1 (p->getValue())) == Tables::userIndex())
        p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
}

String StarProcessor::getUserWavetableName (int osc) const    { return isPositiveAndBelow (osc, numWt) ? userTables[(size_t) osc].name : String(); }

const Table* StarProcessor::getDisplayTable (int osc) const
{
    osc = jlimit (0, numWt - 1, osc);
    const int idx = (int) std::lround (apvts.getRawParameterValue (pid::osc (osc, "table"))->load());
    if (idx == Tables::userIndex() && userTables[(size_t) osc].table != nullptr) return userTables[(size_t) osc].table.get();
    return &Tables::get().table (std::min (idx, Tables::count() - 1));
}

// the user's wavetables and the drawn performer patterns travel with the state and with user presets
void StarProcessor::writeExtras (XmlElement& xml) const
{
    for (int k = 0; k < numWt; ++k)
        if (const auto& u = userTables[(size_t) k]; u.table != nullptr)
        {
            auto* e = xml.createNewChildElement ("UserWavetable");
            e->setAttribute ("osc", k);  e->setAttribute ("name", u.name);  e->setAttribute ("frames", (int) (u.data.getSize() / (frameSize * sizeof (float))));
            e->addTextElement (u.data.toBase64Encoding());
        }
    MemoryBlock pat ((size_t) perfCells * 2 * sizeof (float), true);
    auto* f = static_cast<float*> (pat.getData());
    for (size_t i = 0; i < (size_t) perfCells; ++i) { f[i] = perfValue[i].load();  f[(size_t) perfCells + i] = perfSlope[i].load(); }
    xml.createNewChildElement ("Performers")->addTextElement (pat.toBase64Encoding());
    for (int k = 0; k < numNoise; ++k)                          // the recorded airs (noise type Recorded)
        if (const auto& a = userAirs[(size_t) k].air; a != nullptr)
        {
            auto* e = xml.createNewChildElement ("UserAir");
            e->setAttribute ("noise", k);
            match::writeAir (*e, *a);
        }

    // The sound's modulator routes in the MAP (from Magpipes' own sources: they belong to the sound, like the matrix). The
    // controller routes and the routes from LFO A and LFO B stay with the project, in the map's own MODMAP tree.
    for (int r = 0; r < skweepy::map::maxRoutes; ++r)
    {
        const auto v = modMap.route (r);
        if (v.kind != skweepy::map::mod || v.source < 0 || v.source >= modMap.numOwnSources() || modMap.paramId (v.param).isEmpty()) continue;
        auto* e = xml.createNewChildElement ("Assign");
        e->setAttribute ("from", modMap.source (v.source).name);  e->setAttribute ("to", modMap.paramId (v.param));  e->setAttribute ("amount", (double) v.amount);
    }
    // the names under the macros and the mod wheel (the XML writer escapes quotes, angle brackets and ampersands)
    Names n;
    { const ScopedLock sl (lock);  n = soundNames; }
    auto* e = xml.createNewChildElement ("Names");
    e->setAttribute ("wheel", n.wheel);
    for (int i = 0; i < numMacro; ++i) e->setAttribute ("macro" + String (i + 1), n.macro[(size_t) i]);

    // the pad's four corners (sixteen macro values each, as raw floats) and which macros are linked ("1" per linked macro).
    // Written only when there is something: a sound that does not use the pad saves what it did before.
    const auto links = padLinks.load();
    bool any = links != 0;
    for (const auto& c : padCorner) any = any || c.load() > 0.0f;      // corners hold 0..1
    if (any)
    {
        MemoryBlock corners ((size_t) padCorner.size() * sizeof (float), true);
        auto* cf = static_cast<float*> (corners.getData());
        for (size_t i = 0; i < padCorner.size(); ++i) cf[i] = padCorner[i].load();
        String linked;
        for (int m = 0; m < numMacro; ++m) linked << ((links & (1u << m)) != 0 ? "1" : "0");
        auto* pad = xml.createNewChildElement ("Pad");
        pad->setAttribute ("links", linked);
        pad->addTextElement (corners.toBase64Encoding());
    }
}

StarProcessor::SoundExtras StarProcessor::readExtras (XmlElement& xml)
{
    SoundExtras x;
    for (int k = 0; k < numWt; ++k)
    {
        MemoryBlock data;  String name;  int frames = 0;
        for (auto* e : xml.getChildWithTagNameIterator ("UserWavetable"))
            if (e->getIntAttribute ("osc", -1) == k && data.fromBase64Encoding (e->getAllSubText().trim()))
            {
                frames = jmin (e->getIntAttribute ("frames"), (int) (data.getSize() / (frameSize * sizeof (float))));
                name = e->getStringAttribute ("name");
            }
        if (frames > 0 || userTables[(size_t) k].table != nullptr) setUserTableFrames (k, name, data, frames);
    }
    for (int k = 0; k < numNoise; ++k)
    {
        std::shared_ptr<const dsp::AirSample> air;
        for (auto* e : xml.getChildWithTagNameIterator ("UserAir"))
            if (e->getIntAttribute ("noise", -1) == k) air = match::readAir (*e);
        if (air != nullptr || userAirs[(size_t) k].air != nullptr) setUserAir (k, std::move (air));
    }
    resetPerformerPatterns();
    if (auto* e = xml.getChildByName ("Performers"))
    {
        MemoryBlock pat;
        if (pat.fromBase64Encoding (e->getAllSubText().trim()) && pat.getSize() == (size_t) perfCells * 2 * sizeof (float))
        {
            const auto* f = static_cast<const float*> (pat.getData());
            for (size_t i = 0; i < (size_t) perfCells; ++i) { perfValue[i].store (jlimit (0.0f, 1.0f, f[i]));  perfSlope[i].store (jlimit (0.0f, 1.0f, f[(size_t) perfCells + i])); }
        }
    }
    for (auto* e : xml.getChildWithTagNameIterator ("Assign"))
        if (const auto amount = (float) e->getDoubleAttribute ("amount"); std::isfinite (amount))
            x.routes.push_back ({ e->getStringAttribute ("from"), e->getStringAttribute ("to"), jlimit (-1.0f, 1.0f, amount) });
    if (auto* e = xml.getChildByName ("Names"))
    {
        if ((x.hasWheel = e->hasAttribute ("wheel"))) x.names.wheel = cleanName (e->getStringAttribute ("wheel"));
        for (int i = 0; i < numMacro; ++i)
            if ((x.hasMacro[(size_t) i] = e->hasAttribute ("macro" + String (i + 1)))) x.names.macro[(size_t) i] = cleanName (e->getStringAttribute ("macro" + String (i + 1)));
    }
    // the pad: none saved, none used
    {
        uint32 links = 0;
        std::array<float, anim::numCorners * numMacro> corners {};
        if (auto* e = xml.getChildByName ("Pad"))
        {
            const auto linked = e->getStringAttribute ("links");
            for (int m = 0; m < numMacro && m < linked.length(); ++m) if (linked[m] == '1') links |= 1u << m;
            MemoryBlock data;
            if (data.fromBase64Encoding (e->getAllSubText().trim()) && data.getSize() == corners.size() * sizeof (float))
            {
                const auto* f = static_cast<const float*> (data.getData());
                for (size_t i = 0; i < corners.size(); ++i) corners[i] = std::isfinite (f[i]) ? jlimit (0.0f, 1.0f, f[i]) : 0.0f;
            }
        }
        for (size_t i = 0; i < corners.size(); ++i) padCorner[i].store (corners[i]);
        padLinks.store (links);
        padRevision.fetch_add (1);
    }
    for (auto* tag : { "UserWavetable", "UserAir", "Performers", "Assign", "Names", "Pad", "View", "MadeTable" })   // View, MadeTable: the project's, never the sound's
        while (auto* e = xml.getChildByName (tag)) xml.removeChildElement (e, true);
    return x;
}

// ---- the sound's modulator routes in the MAP -------------------------------------------------------------------------------------------
// Only the map's public calls are used: a route is found by route(), taken out by removeRoute() and made by addModRoute().
// Undo does not bring these routes back after a preset load: UNDO follows the parameters only (like the performers' patterns and
// the user's wavetables), and a user preset or a project load clears the undo history in any case.
void StarProcessor::removeSoundRoutes()
{
    for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        if (const auto v = modMap.route (r); v.kind == skweepy::map::mod && v.source >= 0 && v.source < modMap.numOwnSources())
            modMap.removeRoute (r);
}

void StarProcessor::addSoundRoutes (const std::vector<SoundRoute>& routes)
{
    for (const auto& a : routes)
    {
        int source = -1;
        for (int i = 0; i < modMap.numOwnSources() && source < 0; ++i)
            if (modMap.source (i).name == a.from) source = i;
        const int param = modMap.indexOf (a.to);
        if (source < 0 || param < 0) continue;                  // a source or a parameter this version does not have
        const int r = modMap.addModRoute (source, param, a.amount);
        if (r >= 0) modMap.setAmount (r, a.amount);             // the pair was there already (an older project's MODMAP): the preset's amount
    }
}

// ---- names -----------------------------------------------------------------------------------------------------------------------------
String StarProcessor::cleanName (const String& s)
{
    String out;
    for (auto c : s) out += (c < 32 || c == 127) ? (juce_wchar) ' ' : c;      // one line of plain text
    return out.trim().substring (0, maxNameLength).trim();
}

// A macro is named after what the matrix rows it feeds (or lets through, as their Via) move ("Cutoff", "Position", "Reverb"); two or more different things: the first
// and a "+". A macro that only feeds a MAP route is named after that parameter. Nothing at all: "Macro N". The wheel likewise.
StarProcessor::Names StarProcessor::namesFromSound() const
{
    auto& s = const_cast<AudioProcessorValueTreeState&> (apvts);
    const auto value = [&s] (const String& id) { auto* v = s.getRawParameterValue (id);  return v != nullptr ? v->load() : 0.0f; };
    std::array<StringArray, numMacro + 1> moves;                // the last one: the mod wheel
    for (int k = 0; k < numSlots; ++k)
    {
        const int src = (int) std::lround (value (pid::slot (k, "src"))), dst = (int) std::lround (value (pid::slot (k, "dst")));
        const float amt = value (pid::slot (k, "amt"));
        if (dst <= dNone || dst >= numDests || ! (amt < 0.0f || amt > 0.0f)) continue;
        const int which = src >= sMacro1 && src < sMacro1 + numMacro ? src - sMacro1 : src == sModWheel ? numMacro : -1;
        if (which >= 0) moves[(size_t) which].addIfNotAlreadyThere (shortDestName (dst, s));
        // a macro as the row's Via lets the source through, so it moves the destination too
        const int via = (int) std::lround (value (pid::slot (k, "via")));
        if (src != sNone && via >= sMacro1 && via < sMacro1 + numMacro) moves[(size_t) (via - sMacro1)].addIfNotAlreadyThere (shortDestName (dst, s));
    }
    for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        if (const auto v = modMap.route (r); v.kind == skweepy::map::mod && std::abs (v.amount) > 0.0f)
        {
            const int src = v.source + 1;                           // own source i is matrix source i + 1
            const int which = src >= sMacro1 && src < sMacro1 + numMacro ? src - sMacro1 : src == sModWheel ? numMacro : -1;
            if (which >= 0 && moves[(size_t) which].isEmpty()) moves[(size_t) which].add (modMap.paramName (v.param));
        }
    const auto nameOf = [] (const StringArray& m, const String& otherwise)
    {
        if (m.isEmpty() || m[0].isEmpty()) return otherwise;
        return m.size() == 1 ? cleanName (m[0]) : cleanName (m[0].substring (0, maxNameLength - 2) + " +");
    };
    Names n;
    for (int i = 0; i < numMacro; ++i) n.macro[(size_t) i] = nameOf (moves[(size_t) i], defaultMacroName (i));
    n.wheel = nameOf (moves[(size_t) numMacro], defaultWheelName());
    return n;
}

void StarProcessor::applyNames (const SoundExtras* x)
{
    auto n = namesFromSound();
    if (x != nullptr)
    {
        for (int i = 0; i < numMacro; ++i)
            if (x->hasMacro[(size_t) i]) n.macro[(size_t) i] = x->names.macro[(size_t) i].isNotEmpty() ? x->names.macro[(size_t) i] : defaultMacroName (i);
        if (x->hasWheel) n.wheel = x->names.wheel.isNotEmpty() ? x->names.wheel : defaultWheelName();
    }
    { const ScopedLock sl (lock);  soundNames = n; }
    namesRevision.fetch_add (1);
}

String StarProcessor::getMacroName (int macro) const
{
    if (! isPositiveAndBelow (macro, numMacro)) return {};
    const ScopedLock sl (lock);
    return soundNames.macro[(size_t) macro];
}

void StarProcessor::setMacroName (int macro, const String& name)
{
    if (! isPositiveAndBelow (macro, numMacro)) return;
    auto n = cleanName (name);
    if (n.isEmpty()) n = defaultMacroName (macro);
    { const ScopedLock sl (lock);  if (soundNames.macro[(size_t) macro] == n) return;  soundNames.macro[(size_t) macro] = n; }
    namesRevision.fetch_add (1);
    modified.store (true);
}

String StarProcessor::getWheelName() const
{
    const ScopedLock sl (lock);
    return soundNames.wheel;
}

void StarProcessor::setWheelName (const String& name)
{
    auto n = cleanName (name);
    if (n.isEmpty()) n = defaultWheelName();
    { const ScopedLock sl (lock);  if (soundNames.wheel == n) return;  soundNames.wheel = n; }
    namesRevision.fetch_add (1);
    modified.store (true);
}

// ---- what the screen showed (the project's, not the sound's) -----------------------------------------------------------------------------
int StarProcessor::getViewSetting (const String& key, int fallback) const
{
    const ScopedLock sl (lock);
    const auto* v = key.isNotEmpty() ? viewSettings.getVarPointer (Identifier (key)) : nullptr;
    return v != nullptr ? (int) *v : fallback;
}

void StarProcessor::setViewSetting (const String& key, int value)
{
    if (key.isEmpty() || ! XmlElement::isValidXmlName (key)) return;
    const ScopedLock sl (lock);
    viewSettings.set (Identifier (key), value);
}

void StarProcessor::removeViewSetting (const String& key)
{
    if (key.isEmpty()) return;
    const ScopedLock sl (lock);
    viewSettings.remove (Identifier (key));
}

StringArray StarProcessor::getViewSettingNames() const
{
    const ScopedLock sl (lock);
    StringArray names;
    for (int i = 0; i < viewSettings.size(); ++i) names.add (viewSettings.getName (i).toString());
    return names;
}

void StarProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    modMap.save (state);                                    // the MAP's controller routes and LFO A / B are saved with the project
    if (auto saved = state.getChildWithName (skweepy::map::ModMap::treeType()); saved.isValid())
    {
        // the routes from Magpipes' own sources belong to the sound: writeExtras puts them in the Assign list, as in a user preset
        bool any = false;
        for (int i = saved.getNumChildren(); --i >= 0;)
        {
            const auto c = saved.getChild (i);
            if (! c.hasType ("ROUTE")) continue;
            bool own = false;
            for (int k = 0; k < modMap.numOwnSources() && ! own; ++k) own = c.hasProperty ("from") && c.getProperty ("from").toString() == modMap.source (k).name;
            if (own) saved.removeChild (i, nullptr);
            else any = true;
        }
        const bool lfosAsNew = std::abs (modMap.lfoRate (0) - 1.0f) < 1.0e-6f && std::abs (modMap.lfoRate (1) - 0.25f) < 1.0e-6f
                            && modMap.lfoShape (0) == 0 && modMap.lfoShape (1) == 0 && modMap.lfoSync (0) == 0 && modMap.lfoSync (1) == 0;
        if (! any && lfosAsNew) state.removeChild (saved, nullptr);      // nothing left for the map: saved as before it had anything
    }
    auto xml = state.createXml();
    if (xml == nullptr) return;
    xml->setAttribute ("presetName", getCurrentPresetName());
    xml->setAttribute ("modified", modified.load() ? 1 : 0);
    writeExtras (*xml);
    // what MAKE WAVETABLE made last, while its table is still in its oscillator: so the made sounds keep it in the reopened project
    if (const auto& L = madeTable.layer; L.ok && userTables[(size_t) L.osc].table != nullptr && userTables[(size_t) L.osc].serial == madeTable.serial)
    {
        auto* e = xml->createNewChildElement ("MadeTable");
        e->setAttribute ("file", madeTable.file.getFullPathName());
        match::writeLayer (*e, L);
        if (L.airSample != nullptr)
        {
            int in = -1;
            for (int k = 0; k < numNoise; ++k) if (userAirs[(size_t) k].air == L.airSample) in = k;
            if (in >= 0) e->setAttribute ("airNoise", in);      // it is in that noise's UserAir already
            else match::writeAir (*e->createNewChildElement ("Air"), *L.airSample);
        }
    }
    {   // what the screen showed, for the project only (left out when there is nothing to say)
        const ScopedLock sl (lock);
        if (! viewSettings.isEmpty())
        {
            auto* v = xml->createNewChildElement ("View");
            viewSettings.copyToXmlAttributes (*v);
        }
    }
    copyXmlToBinary (*xml, dest);
}

void StarProcessor::setStateInformation (const void* data, int size)
{
    stopPreview();                                          // From Audio's preview stops when a project comes in (it is never saved)
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    {   // what the screen showed (readExtras takes the element out, so it never reaches the parameters)
        NamedValueSet view;
        if (auto* v = xml->getChildByName ("View"))
            for (int i = 0; i < v->getNumAttributes(); ++i) view.set (v->getAttributeName (i), v->getAttributeValue (i).getIntValue());
        const ScopedLock sl (lock);
        viewSettings = std::move (view);
        const auto* level = viewSettings.getVarPointer ("previewLevel");     // From Audio's preview level knob (tenths of a dB)
        previewLevelDb.store (jlimit (previewLevelMin, previewLevelMax, level != nullptr ? 0.1f * (float) (int) *level : 0.0f));
        const auto* keep = viewSettings.getVarPointer ("keepWavetable");     // "Keep my wavetable" (saved only when off)
        keepWavetable.store (keep == nullptr || (int) *keep != 0);
        viewRevision.fetch_add (1);
    }
    std::unique_ptr<XmlElement> made;                       // read after the tables and airs are in (readExtras takes it out)
    if (auto* e = xml->getChildByName ("MadeTable")) made = std::make_unique<XmlElement> (*e);
    const auto extras = readExtras (*xml);
    madeTable = MadeTableInfo();
    if (made != nullptr)
    {
        auto L = match::readLayer (*made);
        if (L.recordedAir)
        {
            if (const int in = made->getIntAttribute ("airNoise", -1); isPositiveAndBelow (in, numNoise)) L.airSample = userAirs[(size_t) in].air;
            else if (auto* a = made->getChildByName ("Air")) L.airSample = match::readAir (*a);
            if (L.airSample == nullptr) L.recordedAir = false;
        }
        if (userTables[(size_t) L.osc].table != nullptr)
        {
            madeTable.layer = L;
            const auto path = made->getStringAttribute ("file");
            madeTable.file = File::isAbsolutePath (path) ? File (path) : File();
            madeTable.serial = userTables[(size_t) L.osc].serial;
        }
    }
    const auto state = ValueTree::fromXml (*xml);
    modMap.load (state);                                    // the MAP routes of the project (none saved: none); an older project has its own-source routes here too
    loading.store (true);
    apvts.replaceState (state);
    addSoundRoutes (extras.routes);                         // the sound's modulator routes (Assign)
    applyNames (&extras);
    loading.store (false);
    soundReplaced.store (true);
    varyRevision.fetch_add (1);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (xml->getIntAttribute ("modified", 0) != 0);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::star

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::star::StarProcessor();
}
