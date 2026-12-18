#include "WtProcessor.h"

#include "ui/WtEditor.h"

#include <juce_audio_formats/juce_audio_formats.h>

using namespace juce;

namespace skweepy::wt
{

namespace
{
    const char* presetExtension = ".skwt";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Kiwibird");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Kiwibird");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Kiwibird/Presets");
       #endif
    }

    // Kiwibird's own modulators as the MAP panel lists them: the envelopes and LFOs of the newest sounding voice
    std::vector<skweepy::map::Source> mapSources()
    {
        std::vector<skweepy::map::Source> s;
        for (int i = 0; i < numEnv; ++i) s.push_back ({ "Env " + String (i + 1), false });
        for (int i = 0; i < numLfo; ++i) s.push_back ({ "LFO " + String (i + 1), true });
        return s;
    }

    // settings that are the player's, not the sound's: changing presets leaves them alone
    bool isPlayersOwn (const String& id)   { return id == "quality" || id == "wind"; }
}

WtProcessor::WtProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_WAVETABLE", createLayout()),
      modMap (*this, apvts, mapSources()),
      binding (apvts),
      factory (presets::factory())
{
    loudness.attach (*this, apvts);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (! skweepy::LoudnessControl::isOwnId (r->getParameterID())) apvts.addParameterListener (r->getParameterID(), this);
}

WtProcessor::~WtProcessor()
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool WtProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void WtProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    polyMidi.prepare (sampleRate);
    engine.prepare (sampleRate);
    fxRack.prepare (sampleRate);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    reverbRunning = false;
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void WtProcessor::reset()
{
    engine.reset();
    polyMidi.reset();
    fxRack.reset();
    reverb.reset();
}

// The mod wheel: the knob or CC 1, whichever is higher. While a wind controller plays, its lip sensor counts too (it is
// CC 1 on a NuRAD, CC 4 on older firmware), so both move what the preset connected to the wheel.
float WtProcessor::modWheelNow() const
{
    const float wheel = std::max (cc1, binding.modWheelParam());
    return engine.windPlaying() ? std::max (wheel, polyMidi.lip()) : wheel;
}

// Is a wind controller playing now? If so its line (PolyMidi's line events) goes to the engine's one legato voice, and the
// raw note-ons and note-offs are kept away from it (see handleMidi). Call after polyMidi.begin, handle and slice; the line's
// events are waiting only after handle and slice. channel: of the note-on just handled (-1: there was none).
void WtProcessor::followWind (bool lineEventsWaiting, int channel)
{
    // Wind = On: breath is expected even before any has come, so the synth is silent until it does. MPE notes keep their own way.
    const bool wind = windMode == windOn ? ! polyMidi.mpeActive() : polyMidi.windPlaying();
    const bool starting = wind && ! engine.windPlaying();
    const int sounding = polyMidi.lineNote();
    const float soundingVelocity = starting && sounding >= 0 ? engine.keyVelocity (sounding) : 0.0f;
    engine.setWind (wind);                                  // starting lets go of the keys; stopping leaves the line's note to its note-off
    if (! wind) return;

    engine.setLip (polyMidi.lip());
    const int n = lineEventsWaiting ? polyMidi.numLineEvents() : 0;
    if (starting && n == 0 && sounding >= 0)                // the breath was found in the middle of a note: it carries on as the wind voice
        engine.windNoteOn (sounding, soundingVelocity);
    for (int i = 0; i < n; ++i)
    {
        const auto e = polyMidi.lineEvent (i);
        if (! e.on)         engine.windNoteOff();
        else if (e.legato)  engine.windSlur (e.note, e.velocity, engine.windSlurGlideMs (polyMidi.windGlideOn(), polyMidi.windGlideAmount()), channel);
        else                engine.windNoteOn (e.note, e.velocity, channel);
    }
}

void WtProcessor::handleMidi (const MidiMessage& m)
{
    {
        const auto* raw = m.getRawData();  const int size = m.getRawDataSize();
        if (size >= 1) polyMidi.handle (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);   // breath, MPE, a wind controller's line
    }
    followWind (true, m.isNoteOn() ? m.getChannel() - 1 : -1);
    const bool wind = engine.windPlaying();                 // the notes of a wind controller have just gone to its one voice
    if (m.isNoteOn())                  { if (! wind) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), m.getChannel() - 1); }
    else if (m.isNoteOff())            { if (! wind) engine.noteOff (m.getNoteNumber()); }
    else if (m.isPitchWheel())         { if (polyMidi.bendsEveryNote (m.getChannel() - 1)) engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f); }
    else if (m.isChannelPressure())    engine.setAftertouch ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())         engine.setAftertouch ((float) m.getAfterTouchValue() / 127.0f);
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1)                   { cc1 = (float) v / 127.0f;  engine.setModWheel (modWheelNow()); }
        else if (cc == 4 && wind)      engine.setModWheel (modWheelNow());       // the lip sensor of older firmware
        else if (cc == 64)             engine.setSustain (v >= 64);
        else if (cc == 120 || cc == 123) engine.allNotesOff();
        else if (cc == 121)            { cc1 = 0.0f;  engine.setPitchBend (0.0f); }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())  engine.allNotesOff();
}

void WtProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    modMap.process (midi, numSamples);                      // MAP: what the player connected moves the values everything below reads
    engine.watchModulators ((unsigned) modMap.ownSourcesRouted());   // an envelope or LFO the MAP uses runs even when no slot reads it
    binding.read (engine.params);
    engine.params.delayOn = false;                          // the delay is in the effects rack now
    binding.readFx (fxParams);
    engine.setModWheel (modWheelNow());
    windMode = binding.windMode();
    polyMidi.begin (engine.params.bendRange, windMode != windOff, engine);
    followWind (false);
    {
        double bpm = 120.0, ppq = -1.0;
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                    if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        engine.setTempo (bpm, ppq);
        fxRack.configure (fxParams, bpm);
    }

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    int position = 0;                                       // render in slices so every MIDI message lands on its exact sample
    for (const auto meta : midi)
    {
        const int at = jlimit (position, numSamples, meta.samplePosition);
        if (at > position)
        {
            polyMidi.slice (at - position, engine);
            followWind (true);
            engine.render (left + position, right + position, at - position);
            position = at;
        }
        handleMidi (meta.getMessage());
    }
    polyMidi.slice (numSamples - position, engine);
    followWind (true);
    if (position < numSamples) engine.render (left + position, right + position, numSamples - position);
    midi.clear();
    for (int i = 0; i < numEnv; ++i) modMap.setSource (i, engine.envelopeNow (i));               // MAP: the newest voice's modulators, for the next block
    for (int i = 0; i < numLfo; ++i) modMap.setSource (numEnv + i, engine.lfoNow (i));
    fxRack.process (left, right, numSamples);

    const float wet = binding.reverbAmount();
    if (wet > 0.001f)
    {
        Reverb::Parameters rp;
        rp.roomSize = binding.reverbSize();  rp.damping = binding.reverbDamping();  rp.width = binding.reverbWidth();
        rp.wetLevel = wet * 0.3f;  rp.dryLevel = 0.5f * (1.0f - wet * 0.25f);
        reverb.setParameters (rp);
        reverb.processStereo (left, right, numSamples);
        for (int i = 0; i < numSamples; ++i) { left[i] = softLimit (left[i]);  right[i] = softLimit (right[i]); }
        reverbRunning = true;
    }
    else
    {
        if (reverbRunning) { reverb.reset();  reverbRunning = false; }
        for (int i = 0; i < numSamples; ++i) { left[i] = softLimit (left[i]);  right[i] = softLimit (right[i]); }
    }

    statusLevel.store (engine.currentLevel(), std::memory_order_relaxed);
    statusMod.store (engine.modWheelNow(), std::memory_order_relaxed);
    statusVoices.store (engine.soundingVoices(), std::memory_order_relaxed);
    statusBass.store (engine.bassSounding(), std::memory_order_relaxed);
    statusWind.store (engine.windPlaying(), std::memory_order_relaxed);
    loudness.process (buffer);
}

WtProcessor::Status WtProcessor::getStatus() const
{
    Status s;
    s.level = statusLevel.load (std::memory_order_relaxed);  s.mod = statusMod.load (std::memory_order_relaxed);
    s.voices = statusVoices.load (std::memory_order_relaxed);  s.bass = statusBass.load (std::memory_order_relaxed);
    s.wind = statusWind.load (std::memory_order_relaxed);
    return s;
}

AudioProcessorEditor* WtProcessor::createEditor()   { return new WtEditor (*this); }

// ---- presets ---------------------------------------------------------------------------------------------------------------------
void WtProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p); withId == nullptr || ! isPlayersOwn (withId->paramID))
            p->setValueNotifyingHost (p->getDefaultValue());               // the quality and the wind controller setting are the user's, not the preset's: they stay
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id); p != nullptr && ! isPlayersOwn (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void WtProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, String (factory[(size_t) index].name));
}

void WtProcessor::initPatch()       { applyValues ({}, "Init"); }

File WtProcessor::getUserPresetFolder() const   { return userFolder != File() ? userFolder : defaultUserFolder(); }

StringArray WtProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void WtProcessor::loadAdjacentPreset (int delta)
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

bool WtProcessor::loadUserPreset (const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    readUserTables (*xml);
    auto* windParam = apvts.getParameter ("wind");                 // the wind controller setting is the player's: a preset does not change it
    const float windBefore = windParam->getValue();
    loading.store (true);
    apvts.replaceState (ValueTree::fromXml (*xml));
    windParam->setValueNotifyingHost (windBefore);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

Result WtProcessor::saveUserPreset (const String& name)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty()) return Result::fail ("Give the preset a name.");
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Could not create " + folder.getFullPathName());
    const auto xml = apvts.copyState().createXml();
    if (xml != nullptr) writeUserTables (*xml);
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (cleaned + presetExtension))) return Result::fail ("Could not write the preset.");
    { const ScopedLock sl (lock); presetName = cleaned; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return Result::ok();
}

bool WtProcessor::deleteUserPreset (const String& name)
{
    const bool ok = getUserPresetFolder().getChildFile (name + presetExtension).deleteFile();
    presetBroadcaster.sendChangeMessage();
    return ok;
}

// ---- the user's wavetables ---------------------------------------------------------------------------------------------------------
// A .wav becomes frames of 2048 samples: a Serum-style table (its "clm " chunk names the frame size, otherwise 2048 is assumed when
// the length divides evenly), or one cycle of any length, which is stretched to 2048. At most 256 frames.
Result WtProcessor::loadUserWavetable (int osc, const File& file)
{
    if (! isPositiveAndBelow (osc, numOsc)) return Result::fail ("No such oscillator.");
    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return Result::fail ("Kiwibird can't read " + file.getFileName() + ": use a .wav, .aif or .flac file.");
    const int len = (int) std::min<int64> (reader->lengthInSamples, (int64) frameSize * 256);
    if (len < 8) return Result::fail (file.getFileName() + " is too short to be a wavetable.");
    AudioBuffer<float> buf (1, len);
    reader->read (&buf, 0, len, 0, true, false);

    int cycle = 0;                                                   // Serum writes "clm <!>2048 ..." into the file's metadata
    for (const auto& key : reader->metadataValues.getAllKeys())
        if (const auto v = reader->metadataValues[key]; v.contains ("<!>"))
            cycle = v.fromFirstOccurrenceOf ("<!>", false, false).getIntValue();
    if (cycle <= 0 || cycle > len) cycle = len % frameSize == 0 ? frameSize : (len <= frameSize * 2 ? len : frameSize);
    const int frames = jlimit (1, 256, len / cycle);

    MemoryBlock data ((size_t) frames * frameSize * sizeof (float), true);
    auto* out = static_cast<float*> (data.getData());
    const float* in = buf.getReadPointer (0);
    for (int f = 0; f < frames; ++f)
        for (int i = 0; i < frameSize; ++i)                          // linear resampling of each cycle to 2048 samples
        {
            const double x = (double) i * cycle / frameSize;
            const int i0 = (int) x;  const double t = x - i0;
            const float a = in[f * cycle + i0], b = in[f * cycle + (i0 + 1) % cycle];
            out[(size_t) f * frameSize + (size_t) i] = (float) (a + (b - a) * t);
        }
    setUserTableFrames (osc, file.getFileNameWithoutExtension(), data, frames);
    if (auto* p = apvts.getParameter (pid::osc (osc, "table")))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) Library::userIndex()));
    return Result::ok();
}

void WtProcessor::setUserTableFrames (int osc, const String& name, const MemoryBlock& frames, int frameCount)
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
    engine.setUserTable (osc, table.get());
    wavetableBroadcaster.sendChangeMessage();
}

void WtProcessor::clearUserWavetable (int osc)
{
    if (! isPositiveAndBelow (osc, numOsc)) return;
    setUserTableFrames (osc, {}, {}, 0);
    if (auto* p = apvts.getParameter (pid::osc (osc, "table")); p != nullptr && (int) std::lround (p->convertFrom0to1 (p->getValue())) == Library::userIndex())
        p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
}

String WtProcessor::getUserWavetableName (int osc) const    { return isPositiveAndBelow (osc, numOsc) ? userTables[(size_t) osc].name : String(); }

const Table* WtProcessor::getDisplayTable (int osc) const
{
    osc = jlimit (0, numOsc - 1, osc);
    const int idx = (int) std::lround (apvts.getRawParameterValue (pid::osc (osc, "table"))->load());
    if (idx == Library::userIndex() && userTables[(size_t) osc].table != nullptr) return userTables[(size_t) osc].table.get();
    return &Library::get().table (idx);
}

// the user's wavetables travel with the state and with user presets, as <UserWavetable> children
void WtProcessor::writeUserTables (XmlElement& xml) const
{
    for (int k = 0; k < numOsc; ++k)
        if (const auto& u = userTables[(size_t) k]; u.table != nullptr)
        {
            auto* e = xml.createNewChildElement ("UserWavetable");
            e->setAttribute ("osc", k);  e->setAttribute ("name", u.name);  e->setAttribute ("frames", (int) (u.data.getSize() / (frameSize * sizeof (float))));
            e->addTextElement (u.data.toBase64Encoding());
        }
}

void WtProcessor::readUserTables (XmlElement& xml)
{
    for (int k = 0; k < numOsc; ++k)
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
    while (auto* e = xml.getChildByName ("UserWavetable")) xml.removeChildElement (e, true);
}

// ---- state ------------------------------------------------------------------------------------------------------------------------
void WtProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    modMap.save (state);                                    // the MAP routes are saved with the project, not with presets
    auto xml = state.createXml();
    if (xml == nullptr) return;
    xml->setAttribute ("presetName", getCurrentPresetName());
    xml->setAttribute ("modified", modified.load() ? 1 : 0);
    writeUserTables (*xml);
    copyXmlToBinary (*xml, dest);
}

void WtProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    readUserTables (*xml);
    const auto state = ValueTree::fromXml (*xml);
    modMap.load (state);                                    // the MAP routes of the project (none saved: none)
    loading.store (true);
    apvts.replaceState (state);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (xml->getIntAttribute ("modified", 0) != 0);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::wt

// the plug-in's entry point: the VST3 wrapper and the standalone app call this to make Kiwibird
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::wt::WtProcessor();
}
