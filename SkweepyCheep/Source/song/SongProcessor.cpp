#include "SongProcessor.h"

#include "ui/SongEditor.h"

using namespace juce;

namespace skweepy::song
{

namespace
{
    const char* presetExtension = ".songbird";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Songbird");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Songbird");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Songbird/Presets");
       #endif
    }
}

SongProcessor::SongProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_SONGBIRD", createLayout()),
      knobs (apvts),
      modMap (*this, apvts, {}, false),                     // no MIDI comes in, and no modulators of its own: the two map LFOs move its settings
      binding (apvts),
      factory (presets::factory())
{
    loudness.attach (*this, apvts);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (! skweepy::LoudnessControl::isOwnId (r->getParameterID())) apvts.addParameterListener (r->getParameterID(), this);
    binding.read (params);
    engine.setParams (params);
    engine.prepare (48000.0);
    startTimerHz (20);
}

SongProcessor::~SongProcessor()
{
    stopTimer();
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool SongProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    return (out == AudioChannelSet::stereo() || out == AudioChannelSet::mono()) && (in == AudioChannelSet::stereo() || in == AudioChannelSet::mono());
}

void SongProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateNow = sampleRate;
    binding.read (params);
    engine.setParams (params);
    engine.prepare (sampleRate);
    mono.assign ((size_t) jmax (samplesPerBlock, 512), 0.0f);
    events.reserve (512);
   #if JUCE_MAC || JUCE_LINUX
    // the standalone app opens its own MIDI port, so Live (or anything else) can take Songbird's notes like a keyboard's
    if (wrapperType == wrapperType_Standalone && virtualOut == nullptr)
        virtualOut = MidiOutput::createNewDevice ("Songbird");
   #endif
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void SongProcessor::reset()        { engine.reset(); }

int SongProcessor::latencyMs() const
{
    return roundToInt (1000.0 * engine.latencySamples() / jmax (1.0, sampleRateNow));
}

String SongProcessor::midiOutName() const
{
    if (virtualOut != nullptr) return "MIDI port \"Songbird\" (and the plug-in's MIDI out)";
    if (wrapperType == wrapperType_Standalone) return "The MIDI output chosen in Settings";
    return "This track's MIDI out";
}

void SongProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    midi.clear();
    if ((int) mono.size() < n) mono.resize ((size_t) n);
    if (auto* ph = getPlayHead())                         // the song's tempo, for recordings turned into MIDI
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 20.0) hostBpm.store (*bpm);

    // requests from the editor are taken here, between blocks, so the engine is only touched by this thread
    if (panicPending.exchange (false)) engine.flush (0);
    if (const int t = trainRequest.exchange (-1); t >= 0) engine.train (t, examplesPerTraining); else if (t == -2) engine.stopTraining();
    if (const int c = clearRequest.exchange (-1); c >= 0) engine.clearPad (c);
    if (calibRequest.exchange (false)) engine.startCalibration();
    if (const int k = keyRequest.exchange (0); k == 1) engine.startKeyListen(); else if (k == 2) engine.stopKeyListen();

    const int ins = getTotalNumInputChannels();
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (int ch = 0; ch < ins; ++ch) x += buffer.getReadPointer (ch)[i];
        x = ins > 1 ? x / (float) ins : x;
        mono[(size_t) i] = x;
        peak = jmax (peak, std::abs (x));
    }
    sIn.store (jmax (peak, sIn.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);

    modMap.process (midi, n);                               // MAP: what the player connected moves the values everything below reads
    binding.read (params);
    engine.setParams (params);
    events.clear();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (right == nullptr)
    {
        if ((int) scratchR.size() < n) scratchR.resize ((size_t) n);
        right = scratchR.data();
    }
    engine.process (mono.data(), left, right, n, events);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
    for (const auto& e : events)
    {
        const int at = jlimit (0, jmax (0, n - 1), e.offset);
        const int type = e.status & 0xF0;
        if (type == 0xC0 || type == 0xD0) midi.addEvent (MidiMessage (e.status, e.d1), at);
        else midi.addEvent (MidiMessage (e.status, e.d1, e.d2), at);
    }
    if (virtualOut != nullptr && ! midi.isEmpty()) virtualOut->sendBlockOfMessagesNow (midi);
    loudness.process (buffer);
}

AudioProcessorEditor* SongProcessor::createEditor()   { return new SongEditor (*this); }

// ---- the slow jobs: calibration, finding the key ------------------------------------------------------------------------------
void SongProcessor::setParam (const String& id, float value)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void SongProcessor::timerCallback()
{
    if (calibState.load() == 1 && ! calibRequest.load() && ! engine.calibrating)
    {
        const float t = engine.calibrationResult();
        if (! std::isnan (t)) { setParam ("threshold_db", t);  calibState.store (2); }
    }
    if (keyStateValue.load() == 1 && keyRequest.load() == 0 && engine.listening)
    {
        const double heard = engine.keySeconds();
        keyProgressValue.store ((float) jlimit (0.0, 1.0, heard / keySecondsNeeded));
        if (heard >= keySecondsNeeded)
        {
            int root = 0;  bool minor = false;  float sure = 0.0f;
            Engine::findKey (engine.keyHistogram(), root, minor, sure);
            engine.stopKeyListen();
            setParam ("root", (float) root);
            setParam ("scale", minor ? (float) presets::minor : (float) presets::major);
            { const ScopedLock sl (lock); foundKey = String (noteName (root)) + (minor ? " minor" : " major"); }
            keyStateValue.store (2);
        }
    }
}

// ---- state: the parameters plus each pad's learned sounds -----------------------------------------------------------------------
void SongProcessor::writePads (ValueTree& tree) const
{
    tree.removeChild (tree.getChildWithName ("PADS"), nullptr);
    ValueTree pads ("PADS");
    for (int i = 0; i < numPads; ++i)
    {
        if (! engine.padTrained (i)) continue;
        MemoryBlock mb;
        for (const auto& f : engine.pad (i).examples) mb.append (f.data(), f.size() * sizeof (float));
        ValueTree pad ("PAD");
        pad.setProperty ("index", i, nullptr);
        pad.setProperty ("size", dsp::numFeatures, nullptr);
        pad.setProperty ("data", mb.toBase64Encoding(), nullptr);
        pads.appendChild (pad, nullptr);
    }
    tree.appendChild (pads, nullptr);
}

void SongProcessor::readPads (const ValueTree& tree)
{
    for (int i = 0; i < numPads; ++i) engine.setPadExamples (i, {});
    const auto pads = tree.getChildWithName ("PADS");
    for (int k = 0; k < pads.getNumChildren(); ++k)
    {
        const auto pad = pads.getChild (k);
        const int i = pad.getProperty ("index", -1);
        if (! isPositiveAndBelow (i, numPads) || (int) pad.getProperty ("size", 0) != dsp::numFeatures) continue;
        MemoryBlock mb;
        if (! mb.fromBase64Encoding (pad.getProperty ("data").toString())) continue;
        const size_t each = dsp::numFeatures * sizeof (float);
        std::vector<Engine::Features> ex;
        for (size_t at = 0; at + each <= mb.getSize() && ex.size() < (size_t) maxExamples; at += each)
        {
            Engine::Features f {};
            std::memcpy (f.data(), static_cast<const char*> (mb.getData()) + at, each);
            ex.push_back (f);
        }
        engine.setPadExamples (i, ex);
    }
}

void SongProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    writePads (state);
    state.setProperty ("preset", getCurrentPresetName(), nullptr);
    modMap.save (state);                                    // the MAP routes are saved with the project, not with setups
    if (const auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void SongProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    auto tree = ValueTree::fromXml (*xml);
    modMap.load (tree);                                     // the MAP routes of the project (none saved: none)
    loading.store (true);
    apvts.replaceState (tree);
    readPads (tree);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = tree.getProperty ("preset", "Init").toString(); }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

// ---- presets -------------------------------------------------------------------------------------------------------------------
void SongProcessor::parameterChanged (const String&, float)
{
    if (! loading.load() && ! modMap.isPicking()) modified.store (true);     // a control touched to be picked in MAP is not an edit
}

void SongProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& [id, value] : values) setParam (id, value);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void SongProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, factory[(size_t) index].name);
}

void SongProcessor::initPatch()       { applyValues ({}, "Init"); }

File SongProcessor::getUserPresetFolder() const   { return userFolder != File() ? userFolder : defaultUserFolder(); }

StringArray SongProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void SongProcessor::loadAdjacentPreset (int delta)
{
    StringArray all;
    all.add ("Init");
    for (const auto& f : factory) all.add (f.name);
    const int nFactory = (int) factory.size();
    for (const auto& u : getUserPresetNames()) all.add (u);
    int current = all.indexOf (getCurrentPresetName());
    if (current < 0) current = 0;
    const int next = (current + delta + all.size()) % all.size();
    if (next == 0) initPatch();
    else if (next <= nFactory) loadFactoryPreset (next - 1);
    else loadUserPreset (all[next]);
}

bool SongProcessor::loadUserPreset (const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    auto tree = ValueTree::fromXml (*xml);
    loading.store (true);
    apvts.replaceState (tree);
    readPads (tree);                 // a setup keeps the sounds its pads were taught
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

Result SongProcessor::saveUserPreset (const String& name)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty()) return Result::fail ("Give the setup a name.");
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Could not create " + folder.getFullPathName());
    auto state = apvts.copyState();
    writePads (state);
    const auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (cleaned + presetExtension))) return Result::fail ("Could not write the setup.");
    { const ScopedLock sl (lock); presetName = cleaned; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return Result::ok();
}

bool SongProcessor::deleteUserPreset (const String& name)
{
    const auto f = getUserPresetFolder().getChildFile (name + presetExtension);
    if (! f.existsAsFile() || ! f.deleteFile()) return false;
    modified.store (true);
    presetBroadcaster.sendChangeMessage();
    return true;
}

} // namespace skweepy::song

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::song::SongProcessor();
}
