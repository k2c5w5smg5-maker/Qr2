#include "BassProcessor.h"

#include "ui/BassEditor.h"

using namespace juce;

namespace skweepy::bass
{

namespace
{
    const char* presetExtension = ".bittern";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Bittern");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Bittern");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Bittern/Presets");
       #endif
    }
}

BassProcessor::BassProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_BITTERN", createLayout()),
      binding (apvts),
      factory (presets::factory())
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.addParameterListener (r->getParameterID(), this);
    for (auto& a : sCutoff) a.store (-1.0f);
}

BassProcessor::~BassProcessor()
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool BassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void BassProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    router.prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
}

void BassProcessor::reset()
{
    engine.reset();
    router.reset();
}

void BassProcessor::handleMidi (const MidiMessage& m)
{
    const auto* raw = m.getRawData();
    const int size = m.getRawDataSize();
    if (size < 1 || raw[0] < 0x80 || raw[0] >= 0xF0) return;          // channel messages only
    router.handleMessage (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);
}

void BassProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    binding.read (params);
    engine.setParams (params);
    routerSettings.breathSource = (BreathSource) binding.breathSource();
    routerSettings.bendRange = binding.bendRange();
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
            if (const auto b = pos->getBpm()) engine.setTempo (*b);
    router.applySettings (routerSettings, engine);

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    int position = 0;                                       // slices, so every MIDI message (breath above all) lands on its exact sample
    for (const auto meta : midi)
    {
        const int at = jlimit (position, numSamples, meta.samplePosition);
        if (at > position)
        {
            router.flush (engine);
            engine.render (left + position, right + position, at - position);
            router.advance (at - position);
            position = at;
        }
        handleMidi (meta.getMessage());
    }
    router.flush (engine);
    if (position < numSamples)
    {
        engine.render (left + position, right + position, numSamples - position);
        router.advance (numSamples - position);
    }
    midi.clear();

    sLevel.store (engine.currentLevel(), std::memory_order_relaxed);
    sBreath.store (engine.breathLevel(), std::memory_order_relaxed);
    sNote.store (engine.currentNote(), std::memory_order_relaxed);
    sBreathFound.store (router.activeBreathSource() != BreathSource::automatic, std::memory_order_relaxed);
    for (int k = 0; k < numEngines; ++k)
    {
        sLfo[(size_t) k].store (engine.lfoNow (k), std::memory_order_relaxed);
        sCutoff[(size_t) k].store (engine.cutoffNow (k), std::memory_order_relaxed);
    }
}

BassProcessor::Status BassProcessor::getStatus() const
{
    Status s;
    s.level = sLevel.load (std::memory_order_relaxed);  s.breath = sBreath.load (std::memory_order_relaxed);
    s.note = sNote.load (std::memory_order_relaxed);  s.breathFound = sBreathFound.load (std::memory_order_relaxed);
    for (int k = 0; k < numEngines; ++k)
    {
        s.lfo[(size_t) k] = sLfo[(size_t) k].load (std::memory_order_relaxed);
        s.cutoff[(size_t) k] = sCutoff[(size_t) k].load (std::memory_order_relaxed);
    }
    return s;
}

AudioProcessorEditor* BassProcessor::createEditor()   { return new BassEditor (*this); }

// ---- presets -------------------------------------------------------------------------------------------------------------------
void BassProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    loading.store (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p); withId == nullptr || withId->paramID != "breath_src")
            p->setValueNotifyingHost (p->getDefaultValue());               // the breath source is the player's setting: it stays
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void BassProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, String (factory[(size_t) index].name));
}

void BassProcessor::initPatch()       { applyValues ({}, "Init"); }

File BassProcessor::getUserPresetFolder() const   { return userFolder != File() ? userFolder : defaultUserFolder(); }

StringArray BassProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void BassProcessor::loadAdjacentPreset (int delta)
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

bool BassProcessor::loadUserPreset (const String& name)
{
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    loading.store (true);
    const auto tree = ValueTree::fromXml (*xml);
    const bool hasWobble = tree.getChildWithProperty ("id", "wob_filter").isValid();
    apvts.replaceState (tree);
    if (! hasWobble)                                   // saved before the wobble existed: it stays off
        for (const char* id : { "wob_filter", "wob_morph", "wob_grit" })
            if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (0.0f);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

Result BassProcessor::saveUserPreset (const String& name)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty()) return Result::fail ("Give the preset a name.");
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Could not create " + folder.getFullPathName());
    const auto xml = apvts.copyState().createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (cleaned + presetExtension))) return Result::fail ("Could not write the preset.");
    { const ScopedLock sl (lock); presetName = cleaned; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return Result::ok();
}

bool BassProcessor::deleteUserPreset (const String& name)
{
    const auto f = getUserPresetFolder().getChildFile (name + presetExtension);
    if (! f.existsAsFile() || ! f.deleteFile()) return false;
    modified.store (true);
    presetBroadcaster.sendChangeMessage();
    return true;
}

// ---- project state ---------------------------------------------------------------------------------------------------------------
void BassProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", getCurrentPresetName(), nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void BassProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    loading.store (true);
    const auto tree = ValueTree::fromXml (*xml);
    const bool hasWobble = tree.getChildWithProperty ("id", "wob_filter").isValid();
    apvts.replaceState (tree);
    if (! hasWobble)                                   // saved before the wobble existed: it stays off, so the sound is as it was
        for (const char* id : { "wob_filter", "wob_morph", "wob_grit" })
            if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (0.0f);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::bass

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::bass::BassProcessor();
}
