#include "LyreProcessor.h"

#include "ui/LyreEditor.h"

using namespace juce;

namespace skweepy::lyre
{

namespace
{
    const char* presetExtension = ".lyrebird";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Lyrebird");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Lyrebird");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Lyrebird/Presets");
       #endif
    }

    // Lyrebird's own modulator as the MAP panel lists it: how loud the sound coming in is
    // Input Level, then what a wind controller is doing (see midi/WindSources.h). Saved routes go by name, so this list can grow.
    std::vector<skweepy::map::Source> mapSources()
    {
        return { { "Input Level", false }, { "Breath", false }, { "Lip", false }, { "Bite", false }, { "Bend", true } };
    }
}

LyreProcessor::LyreProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_LYREBIRD", createLayout()),
      modMap (*this, apvts, mapSources()),
      binding (apvts),
      factory (presets::factory())
{
    loudness.attach (*this, apvts);
    int index = 0;
    for (auto* p : getParameters())
    {
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
        {
            if (! skweepy::LoudnessControl::isOwnId (r->getParameterID())) apvts.addParameterListener (r->getParameterID(), this);
            indexOf[r->getParameterID()] = index;
        }
        ++index;
    }
    for (auto& c : ccParam) c.store (-1);
    for (auto& c : ccPending) c.store (-1);
    for (auto& a : sActivity) a.store (0.0f);
    // a new rack starts with each type's own knob settings in its slots
    for (int s = 0; s < numSlots; ++s) chooseType (s, tEmpty);
    modified.store (false);
    startTimerHz (30);
}

LyreProcessor::~LyreProcessor()
{
    stopTimer();
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool LyreProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == AudioChannelSet::stereo() || out == AudioChannelSet::mono()) && layouts.getMainInputChannelSet() == out;
}

void LyreProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    binding.read (settings);
    rack.prepare (sampleRate, jmax (samplesPerBlock, 512));
    monoScratch.assign ((size_t) jmax (samplesPerBlock, 512), 0.0f);
    mapIn = 0.0f;  mapInFall = (float) std::exp (-1.0 / (0.15 * sampleRate));
    wind.prepare (sampleRate);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void LyreProcessor::reset()        { rack.reset(); }

void LyreProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch) buffer.clear (ch, 0, numSamples);

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    const bool mono = buffer.getNumChannels() < 2;
    float* left = buffer.getWritePointer (0);
    float* right = mono ? monoScratch.data() : buffer.getWritePointer (1);
    if (mono) std::copy (left, left + numSamples, right);
    float in = 0.0f;
    for (int i = 0; i < numSamples; ++i) in = std::max (in, std::max (std::abs (left[i]), std::abs (right[i])));
    sIn.store (std::max (in, sIn.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    mapIn = std::max (std::min (in, 1.0f), mapIn * std::pow (mapInFall, (float) numSamples));     // up at once, back down over about 150 ms whatever the block size
    modMap.setSource (0, mapIn);                            // MAP: the level of this very block, so a route from it moves with the sound
    wind.begin();                                           // MAP: a wind controller's breath, lip, bite and bend, as of this block
    for (const auto meta : midi)
        if (meta.numBytes >= 2 && meta.numBytes <= 3)
            wind.handle (meta.data[0], meta.data[1], meta.numBytes > 2 ? meta.data[2] : (juce::uint8) 0, meta.samplePosition);
    wind.end (numSamples);
    modMap.setSource (1, wind.breath());  modMap.setSource (2, wind.lip());  modMap.setSource (3, wind.bite());  modMap.setSource (4, wind.bend());

    modMap.process (midi, numSamples);                      // MAP: what the player connected moves the values everything below reads
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController()) ccPending[(size_t) m.getControllerNumber()].store (m.getControllerValue(), std::memory_order_relaxed);
    }
    midi.clear();

    binding.read (settings);
    Transport tr;
    if (testTransport) { tr.bpm = testBpm;  tr.playing = testPlaying;  tr.ppq = testPpq;  if (tr.playing) testPpq += numSamples * tr.bpm / (60.0 * getSampleRate()); }
    else if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto b = pos->getBpm()) tr.bpm = *b;
            tr.playing = pos->getIsPlaying();
            if (const auto q = pos->getPpqPosition()) tr.ppq = *q; else tr.playing = false;
        }
    sBpm.store ((float) tr.bpm, std::memory_order_relaxed);  sPlaying.store (tr.playing, std::memory_order_relaxed);

    rack.process (left, right, numSamples, settings, tr);
    if (mono) for (int i = 0; i < numSamples; ++i) left[i] = 0.5f * (left[i] + right[i]);

    for (int s = 0; s < numSlots; ++s) sActivity[(size_t) s].store (rack.slotActivity (s), std::memory_order_relaxed);
    sOut.store (rack.outputLevel(), std::memory_order_relaxed);
    loudness.process (buffer);
}

LyreProcessor::Status LyreProcessor::getStatus() const
{
    Status s;
    for (int i = 0; i < numSlots; ++i) s.activity[(size_t) i] = sActivity[(size_t) i].load (std::memory_order_relaxed);
    s.inLevel = sIn.load (std::memory_order_relaxed);  s.outLevel = sOut.load (std::memory_order_relaxed);
    s.bpm = sBpm.load (std::memory_order_relaxed);  s.hostPlaying = sPlaying.load (std::memory_order_relaxed);
    return s;
}

AudioProcessorEditor* LyreProcessor::createEditor()   { return new LyreEditor (*this); }

// ---- the rack ----------------------------------------------------------------------------------------------------------------------
void LyreProcessor::setParam (const String& id, float real)
{
    if (auto* p = dynamic_cast<RangedAudioParameter*> (apvts.getParameter (id)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (real));
        p->endChangeGesture();
    }
}

int LyreProcessor::slotType (int slot) const
{
    return roundToInt (apvts.getRawParameterValue (slotParam (jlimit (0, numSlots - 1, slot), "type"))->load());
}

void LyreProcessor::chooseType (int slot, int type)
{
    if (! isPositiveAndBelow (slot, numSlots)) return;
    type = jlimit (0, numTypes - 1, type);
    const auto& info = unitInfo (type);
    setParam (slotParam (slot, "type"), (float) type);
    for (int k = 0; k < numKnobs; ++k) setParam (knobParam (slot, k), info.k[k].kind == Kind::none ? 0.5f : knobNorm (info.k[k], info.k[k].def));
    if (type != tEmpty) setParam (slotParam (slot, "on"), 1.0f);
}

LyreProcessor::SlotValues LyreProcessor::readSlot (int slot) const
{
    SlotValues v;
    v.type = apvts.getRawParameterValue (slotParam (slot, "type"))->load();
    v.on = apvts.getRawParameterValue (slotParam (slot, "on"))->load();
    v.mix = apvts.getRawParameterValue (slotParam (slot, "mix"))->load();
    for (int k = 0; k < numKnobs; ++k) v.knob[(size_t) k] = apvts.getRawParameterValue (knobParam (slot, k))->load();
    return v;
}

void LyreProcessor::writeSlot (int slot, const SlotValues& v)
{
    setParam (slotParam (slot, "type"), v.type);
    setParam (slotParam (slot, "on"), v.on);
    setParam (slotParam (slot, "mix"), v.mix);
    for (int k = 0; k < numKnobs; ++k) setParam (knobParam (slot, k), v.knob[(size_t) k]);
}

void LyreProcessor::moveSlot (int from, int to)
{
    if (! isPositiveAndBelow (from, numSlots) || ! isPositiveAndBelow (to, numSlots) || from == to) return;
    std::array<SlotValues, numSlots> all;
    for (int s = 0; s < numSlots; ++s) all[(size_t) s] = readSlot (s);
    const auto moving = all[(size_t) from];
    if (from < to) for (int s = from; s < to; ++s) all[(size_t) s] = all[(size_t) (s + 1)];
    else           for (int s = from; s > to; --s) all[(size_t) s] = all[(size_t) (s - 1)];
    all[(size_t) to] = moving;
    for (int s = jmin (from, to); s <= jmax (from, to); ++s) writeSlot (s, all[(size_t) s]);
}

void LyreProcessor::clearSlot (int slot)              { chooseType (slot, tEmpty);  setParam (slotParam (slot, "mix"), 1.0f); }
void LyreProcessor::copySlot (int from, int to)
{
    if (isPositiveAndBelow (from, numSlots) && isPositiveAndBelow (to, numSlots) && from != to) writeSlot (to, readSlot (from));
}

void LyreProcessor::randomise (int64 seed, bool defects)
{
    Random r ((int64) ((uint64) seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull));
    for (int i = 0; i < 4; ++i) r.nextInt();
    Array<int> effects, broken;
    for (int t = 1; t < numTypes; ++t) (unitInfo (t).defect ? broken : effects).add (t);
    std::vector<std::pair<String, float>> v;
    const int count = 2 + r.nextInt (3);
    for (int s = 0; s < count; ++s)
    {
        const bool pickDefect = defects ? r.nextFloat() < 0.7f : r.nextFloat() < 0.2f;
        auto& pool = pickDefect ? broken : effects;
        if (pool.isEmpty()) continue;
        const int t = pool.removeAndReturn (r.nextInt (pool.size()));
        const auto& info = unitInfo (t);
        v.emplace_back (slotParam (s, "type"), (float) t);
        v.emplace_back (slotParam (s, "mix"), String (info.group) == "Reverb" || String (info.group) == "Delay" ? 0.3f + 0.4f * r.nextFloat() : 1.0f);
        for (int k = 0; k < numKnobs; ++k)
        {
            float n = knobNorm (info.k[k], info.k[k].def);
            if (info.k[k].kind != Kind::none && info.k[k].kind != Kind::choice && r.nextFloat() < 0.6f) n = jlimit (0.0f, 1.0f, n + (r.nextFloat() - 0.5f) * 0.6f);
            v.emplace_back (knobParam (s, k), n);
        }
    }
    applyValues (v, String (defects ? "Wreck " : "Random ") + String (std::abs ((int) (seed % 1000))).paddedLeft ('0', 3));
    modified.store (true);
}

void LyreProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    for (int s = 0; s < numSlots; ++s)                              // an empty slot holds its knobs in the middle
        for (int k = 0; k < numKnobs; ++k)
            if (auto* p = apvts.getParameter (knobParam (s, k))) p->setValueNotifyingHost (0.5f);
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

// ---- presets -------------------------------------------------------------------------------------------------------------------
void LyreProcessor::parameterChanged (const String& id, float)
{
    if (loading.load()) return;
    if (! modMap.isPicking()) modified.store (true);     // a control touched to be picked in MAP is not an edit
    if (learning.load()) learnParam.store (paramIndex (id));
}

int LyreProcessor::paramIndex (const String& id) const
{
    const auto it = indexOf.find (id);
    return it != indexOf.end() ? it->second : -1;
}

void LyreProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, factory[(size_t) index].name);
}

void LyreProcessor::initPatch()       { applyValues ({}, "Init"); }

File LyreProcessor::getUserPresetFolder() const
{
    return userFolder != File() ? userFolder : defaultUserFolder();
}

StringArray LyreProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void LyreProcessor::loadAdjacentPreset (int delta)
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

bool LyreProcessor::loadUserPreset (const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    auto tree = ValueTree::fromXml (*xml);
    writeControllers (tree);                               // the controllers are the player's, not the preset's
    loadTree (tree);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

void LyreProcessor::loadTree (const ValueTree& tree)
{
    loading.store (true);
    apvts.replaceState (tree);
    readControllers (tree);
    loading.store (false);
}

Result LyreProcessor::saveUserPreset (const String& name)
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

bool LyreProcessor::deleteUserPreset (const String& name)
{
    const auto f = getUserPresetFolder().getChildFile (name + presetExtension);
    if (! f.existsAsFile() || ! f.deleteFile()) return false;
    modified.store (true);
    presetBroadcaster.sendChangeMessage();
    return true;
}

// ---- controllers -----------------------------------------------------------------------------------------------------------------
void LyreProcessor::timerCallback()
{
    for (int cc = 0; cc < 128; ++cc)
    {
        const int v = ccPending[(size_t) cc].exchange (-1, std::memory_order_relaxed);
        if (v >= 0) handleController (cc, v);
    }
}

void LyreProcessor::handleController (int cc, int value)
{
    if (! isPositiveAndBelow (cc, 128)) return;
    if (learning.load() && learnParam.load() >= 0)
    {
        const int target = learnParam.load();
        for (auto& c : ccParam) if (c.load() == target) c.store (-1);
        ccParam[(size_t) cc].store (target);
        learning.store (false);  learnParam.store (-1);
        presetBroadcaster.sendChangeMessage();
        return;
    }
    const int index = ccParam[(size_t) cc].load();
    const auto& all = getParameters();
    if (isPositiveAndBelow (index, all.size()))
    {
        const bool wasLoading = loading.exchange (true);        // a controller move is not "the patch was edited"
        const skweepy::map::ModMap::NotAPick notAPick (modMap);  // nor a control touched to be picked in MAP
        all[index]->setValueNotifyingHost (jlimit (0.0f, 1.0f, (float) value / 127.0f));
        loading.store (wasLoading);
    }
}

String LyreProcessor::learnTarget() const
{
    const int index = learnParam.load();
    const auto& all = getParameters();
    return learning.load() && isPositiveAndBelow (index, all.size()) ? all[index]->getName (64) : String();
}

int LyreProcessor::controllerFor (const String& paramId) const
{
    const int index = paramIndex (paramId);
    if (index < 0) return -1;
    for (int cc = 0; cc < 128; ++cc) if (ccParam[(size_t) cc].load() == index) return cc;
    return -1;
}

void LyreProcessor::forgetControllers()
{
    for (auto& c : ccParam) c.store (-1);
    presetBroadcaster.sendChangeMessage();
}

void LyreProcessor::writeControllers (ValueTree& state) const
{
    StringArray parts;
    const auto& all = getParameters();
    for (int cc = 0; cc < 128; ++cc)
    {
        const int index = ccParam[(size_t) cc].load();
        if (isPositiveAndBelow (index, all.size()))
            if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (all[index]))
                parts.add (String (cc) + "=" + withId->paramID);
    }
    state.setProperty ("controllers", parts.joinIntoString (","), nullptr);
}

void LyreProcessor::readControllers (const ValueTree& state)
{
    for (auto& c : ccParam) c.store (-1);
    StringArray parts;
    parts.addTokens (state.getProperty ("controllers").toString(), ",", {});
    for (const auto& part : parts)
    {
        const int cc = part.upToFirstOccurrenceOf ("=", false, false).getIntValue();
        const int index = paramIndex (part.fromFirstOccurrenceOf ("=", false, false));
        if (isPositiveAndBelow (cc, 128) && index >= 0) ccParam[(size_t) cc].store (index);
    }
}

// ---- project state ---------------------------------------------------------------------------------------------------------------
void LyreProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", getCurrentPresetName(), nullptr);
    writeControllers (state);
    modMap.save (state);                                    // the MAP routes are saved with the project, not with presets
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void LyreProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    const auto tree = ValueTree::fromXml (*xml);
    modMap.load (tree);                                     // the MAP routes of the project (none saved: none)
    loadTree (tree);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::lyre

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::lyre::LyreProcessor();
}
