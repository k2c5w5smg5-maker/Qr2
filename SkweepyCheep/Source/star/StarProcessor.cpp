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

    // Magpipes' own modulators as the MAP panel lists them: the amp envelope, the eight modulators, the three performers and the
    // four trackers of the newest sounding voice, under the names the matrix gives them and in the engine's own order
    constexpr int numMapSources = 1 + numMod + numPerf + numTrack;
    static_assert (sAmpEnv + numMapSources == sMacro1 && numMapSources <= skweepy::map::maxOwnSources, "the sources handed to the MAP are the ones from Amp Env up to the last tracker");
    std::vector<skweepy::map::Source> mapSources()
    {
        std::vector<skweepy::map::Source> s;
        for (int i = 0; i < numMapSources; ++i)
        {
            const int src = sAmpEnv + i;
            // the amp envelope and the trackers stay in 0..1; a modulator set to an LFO, or a performer set to bipolar, swings both ways
            s.push_back ({ String (sourceNames()[(size_t) src]), src >= sMod1 && src < sTrack1 });
        }
        return s;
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
        statusMacro[(size_t) i].store (apvts.getRawParameterValue (pid::macro (i))->load());
}

StarProcessor::~StarProcessor()
{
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
    publishMacros (engine->params);
    engine->prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void StarProcessor::reset()
{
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
    {
        double bpm = 120.0, ppq = -1.0;
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                    if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        engine->setTempo (bpm, ppq);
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
    for (int i = 0; i < numMapSources; ++i) modMap.setSource (i, engine->sourceNow (sAmpEnv + i));    // MAP: the newest voice's modulators, for the next block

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
    loudness.process (buffer);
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
    return s;
}

float StarProcessor::getDestNow (int dest) const       { return isPositiveAndBelow (dest, numDests) ? statusDest[(size_t) dest].load (std::memory_order_relaxed) : 0.0f; }
float StarProcessor::getMacroHeard (int macro) const   { return isPositiveAndBelow (macro, numMacro) ? statusMacro[(size_t) macro].load (std::memory_order_relaxed) : 0.0f; }

AudioProcessorEditor* StarProcessor::createEditor()   { return new StarEditor (*this); }

// ---- presets ---------------------------------------------------------------------------------------------------------------------------
void StarProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    resetPerformerPatterns();
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void StarProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, String (factory[(size_t) index].name));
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
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    readExtras (*xml);
    loading.store (true);
    apvts.replaceState (ValueTree::fromXml (*xml));
    loading.store (false);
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
    const auto now = Time::getMillisecondCounter();
    retiredTables.erase (std::remove_if (retiredTables.begin(), retiredTables.end(), [now] (const auto& r) { return now - r.second > 5000; }), retiredTables.end());
    if (u.table != nullptr) retiredTables.push_back ({ u.table, now });
    u.table = table;  u.name = frameCount > 0 ? name : String();  u.data = frameCount > 0 ? frames : MemoryBlock();
    engine->setUserTable (osc, table.get());
    wavetableBroadcaster.sendChangeMessage();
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
}

void StarProcessor::readExtras (XmlElement& xml)
{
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
    while (auto* e = xml.getChildByName ("UserWavetable")) xml.removeChildElement (e, true);
    while (auto* e = xml.getChildByName ("Performers")) xml.removeChildElement (e, true);
}

void StarProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    modMap.save (state);                                    // the MAP routes are saved with the project, not with presets
    auto xml = state.createXml();
    if (xml == nullptr) return;
    xml->setAttribute ("presetName", getCurrentPresetName());
    xml->setAttribute ("modified", modified.load() ? 1 : 0);
    writeExtras (*xml);
    copyXmlToBinary (*xml, dest);
}

void StarProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    readExtras (*xml);
    const auto state = ValueTree::fromXml (*xml);
    modMap.load (state);                                    // the MAP routes of the project (none saved: none)
    loading.store (true);
    apvts.replaceState (state);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (xml->getIntAttribute ("modified", 0) != 0);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::star

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::star::StarProcessor();
}
