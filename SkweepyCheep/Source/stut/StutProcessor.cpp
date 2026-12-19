#include "StutProcessor.h"

#include "ui/StutEditor.h"

using namespace juce;

namespace skweepy::stut
{

namespace
{
    const char* presetExtension = ".woodpecker";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Woodpecker");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Woodpecker");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Woodpecker/Presets");
       #endif
    }

    // Woodpecker's own modulator as the MAP panel lists it: how loud the sound coming in is
    // Input Level, then what a wind controller is doing (see midi/WindSources.h). Saved routes go by name, so this list can grow.
    std::vector<skweepy::map::Source> mapSources()
    {
        return { { "Input Level", false }, { "Breath", false }, { "Lip", false }, { "Bite", false }, { "Bend", true } };
    }
}

StutProcessor::StutProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_WOODPECKER", createLayout()),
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
    startTimerHz (30);
}

StutProcessor::~StutProcessor()
{
    stopTimer();
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool StutProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == AudioChannelSet::stereo() || out == AudioChannelSet::mono()) && layouts.getMainInputChannelSet() == out;
}

void StutProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    binding.read (params);
    engine.setParams (params);
    engine.prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    mapIn = 0.0f;  mapInFall = (float) std::exp (-1.0 / (0.15 * sampleRate));
    wind.prepare (sampleRate);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void StutProcessor::reset()        { engine.reset(); }

void StutProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch) buffer.clear (ch, 0, numSamples);
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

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
    binding.read (params);
    engine.setParams (params);
    double bpm = 120.0, ppq = 0.0;  bool playing = false;
    if (testTransport) { bpm = testBpm;  playing = testPlaying;  ppq = testPpq;  if (playing) testPpq += numSamples * bpm / (60.0 * getSampleRate()); }
    else if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (const auto q = pos->getPpqPosition()) ppq = *q; else playing = false;
        }
    engine.setTransport (bpm, playing, ppq);
    sBpm.store ((float) bpm, std::memory_order_relaxed);  sPlaying.store (playing, std::memory_order_relaxed);

    int position = 0;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController()) { ccPending[(size_t) m.getControllerNumber()].store (m.getControllerValue(), std::memory_order_relaxed);  continue; }
        if (! (m.isNoteOn() || m.isNoteOff() || m.isAllNotesOff())) continue;
        const int at = jlimit (position, numSamples, meta.samplePosition);
        if (at > position) { engine.process (left + position, right + position, at - position);  position = at; }
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else engine.allNotesOff();
    }
    if (position < numSamples) engine.process (left + position, right + position, numSamples - position);
    midi.clear();
    if (mono) for (int i = 0; i < numSamples; ++i) left[i] = 0.5f * (left[i] + right[i]);

    const auto st = engine.status();
    sCycle.store (st.cycle, std::memory_order_relaxed);  sRepeat.store (st.repeat, std::memory_order_relaxed);
    sSlice.store (st.sliceSeconds, std::memory_order_relaxed);  sCycleSeconds.store (st.cycleSeconds, std::memory_order_relaxed);
    sLevel.store (st.level, std::memory_order_relaxed);  sRepeatIndex.store (st.repeatIndex, std::memory_order_relaxed);
    sLive.store (st.live, std::memory_order_relaxed);  sEngaged.store (st.engaged, std::memory_order_relaxed);  sFrozen.store (st.frozen, std::memory_order_relaxed);
    loudness.process (buffer);
}

StutProcessor::Status StutProcessor::getStatus() const
{
    Status s;
    s.engine.cycle = sCycle.load (std::memory_order_relaxed);  s.engine.repeat = sRepeat.load (std::memory_order_relaxed);
    s.engine.sliceSeconds = sSlice.load (std::memory_order_relaxed);  s.engine.cycleSeconds = sCycleSeconds.load (std::memory_order_relaxed);
    s.engine.level = sLevel.load (std::memory_order_relaxed);  s.engine.repeatIndex = sRepeatIndex.load (std::memory_order_relaxed);
    s.engine.live = sLive.load (std::memory_order_relaxed);  s.engine.engaged = sEngaged.load (std::memory_order_relaxed);  s.engine.frozen = sFrozen.load (std::memory_order_relaxed);
    for (int i = 0; i < StutEngine::peakBins; ++i) s.peaks[(size_t) i] = engine.peak (i);
    s.bpm = sBpm.load (std::memory_order_relaxed);  s.inLevel = sIn.load (std::memory_order_relaxed);  s.hostPlaying = sPlaying.load (std::memory_order_relaxed);
    return s;
}

AudioProcessorEditor* StutProcessor::createEditor()   { return new StutEditor (*this); }

// ---- presets -------------------------------------------------------------------------------------------------------------------
void StutProcessor::parameterChanged (const String& id, float)
{
    if (loading.load()) return;
    if (! modMap.isPicking()) modified.store (true);     // a control touched to be picked in MAP is not an edit
    if (learning.load()) learnParam.store (paramIndex (id));
}

int StutProcessor::paramIndex (const String& id) const
{
    const auto it = indexOf.find (id);
    return it != indexOf.end() ? it->second : -1;
}

void StutProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void StutProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, factory[(size_t) index].name);
}

void StutProcessor::initPatch()       { applyValues ({}, "Init"); }

File StutProcessor::getUserPresetFolder() const
{
    return userFolder != File() ? userFolder : defaultUserFolder();
}

StringArray StutProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void StutProcessor::loadAdjacentPreset (int delta)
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

bool StutProcessor::loadUserPreset (const String& name)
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

void StutProcessor::loadTree (const ValueTree& tree)
{
    loading.store (true);
    apvts.replaceState (tree);
    readControllers (tree);
    loading.store (false);
}

Result StutProcessor::saveUserPreset (const String& name)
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

bool StutProcessor::deleteUserPreset (const String& name)
{
    const auto f = getUserPresetFolder().getChildFile (name + presetExtension);
    if (! f.existsAsFile() || ! f.deleteFile()) return false;
    modified.store (true);
    presetBroadcaster.sendChangeMessage();
    return true;
}

// ---- by chance, and by description ------------------------------------------------------------------------------------------------
void StutProcessor::randomise (int64 seed)
{
    // the generator's first numbers barely differ between neighbouring seeds, so the seed is scrambled and a few are thrown away
    Random r ((int64) ((uint64) seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull));
    for (int i = 0; i < 4; ++i) r.nextInt();
    std::vector<std::pair<String, float>> v;
    static const int lengths[] = { presets::s64, presets::s32t, presets::s32, presets::s32, presets::s16t, presets::s16, presets::s16, presets::s16, presets::s8t, presets::s16d, presets::s8, presets::s8, presets::s8d, presets::s4 };
    const int len = lengths[r.nextInt (numElementsInArray (lengths))];
    const int minRefresh = len >= presets::s4 ? presets::r1 : len >= presets::s8t ? presets::r2 : presets::r4;
    v.emplace_back ("stutter", (float) len);
    v.emplace_back ("refresh", (float) jmin ((int) presets::r2bars, minRefresh + r.nextInt (3)));
    if (r.nextFloat() < 0.3f) v.emplace_back ("roll", r.nextBool() ? 0.5f + 0.5f * r.nextFloat() : -(0.5f + 0.5f * r.nextFloat()));
    if (r.nextFloat() < 0.3f) v.emplace_back ("pitch", (float) (r.nextBool() ? 1 : -1) * (float) (r.nextBool() ? 12 : 7));
    if (r.nextFloat() < 0.35f) v.emplace_back ("reverse", 0.2f + 0.8f * r.nextFloat());
    if (r.nextFloat() < 0.2f) v.emplace_back ("stop", r.nextBool() ? 0.25f : 0.5f);
    if (r.nextFloat() < 0.25f) v.emplace_back ("swing", 0.3f + 0.5f * r.nextFloat());
    Array<int> pool;
    for (int m = 0; m < numModules; ++m) if (m != modLimiter && m != modComp && m != modDeEss) pool.add (m);
    const int count = 1 + r.nextInt (4);
    for (int i = 0; i < count && ! pool.isEmpty(); ++i)
    {
        const int m = pool.removeAndReturn (r.nextInt (pool.size()));
        v.emplace_back (moduleParam (m, "on"), 1.0f);
        v.emplace_back (moduleParam (m, "amt"), 0.2f + 0.5f * r.nextFloat());
        if (r.nextFloat() < 0.5f) v.emplace_back (moduleParam (m, "x"), r.nextFloat());
    }
    applyValues (v, "Random " + String (std::abs ((int) (seed % 1000))).paddedLeft ('0', 3));
    modified.store (true);
}

namespace
{
    struct Word { const char* words; std::vector<std::pair<String, float>> sets; };
    std::vector<std::pair<String, float>> module (int m, float amount, float second = -1.0f)
    {
        std::vector<std::pair<String, float>> v { { moduleParam (m, "on"), 1.0f }, { moduleParam (m, "amt"), amount } };
        if (second >= 0.0f) v.emplace_back (moduleParam (m, "x"), second);
        return v;
    }
    const std::vector<Word>& vocabulary()
    {
        using namespace presets;
        static const std::vector<Word> table = {
            // how long the repeats are
            { "slow slower lazy", { { "stutter", (float) s8 } } },
            { "medium steady", { { "stutter", (float) s16 } } },
            { "fast quick rapid", { { "stutter", (float) s32 } } },
            { "faster fastest buzz buzzing tiny machinegun", { { "stutter", (float) s64 }, { "refresh", (float) r4 } } },
            { "triplet triplets", { { "stutter", (float) s8t } } },
            { "dotted skip skipping", { { "stutter", (float) s8d }, { "refresh", (float) r1 } } },
            { "quarter quarters", { { "stutter", (float) s4 }, { "refresh", (float) r1 } } },
            { "eighth eighths 8th 8ths", { { "stutter", (float) s8 } } },
            { "sixteenth sixteenths 16th 16ths", { { "stutter", (float) s16 } } },
            { "32nd 32nds", { { "stutter", (float) s32 } } },
            { "64th 64ths", { { "stutter", (float) s64 } } },
            // how often a new piece is grabbed
            { "beat beats", { { "refresh", (float) r4 } } },
            { "bar bars", { { "refresh", (float) r1 } } },
            { "long longer", { { "refresh", (float) r2bars } } },
            // how the repeats move
            { "roll rolls rolling build buildup accelerate accelerating speeding", { { "stutter", (float) s8 }, { "refresh", (float) r1 }, { "roll", 1.0f } } },
            { "decelerate decelerating slowing slowdown", { { "stutter", (float) s32 }, { "refresh", (float) r1 }, { "roll", -1.0f } } },
            { "rise rising riser up upward upwards climb climbing", { { "pitch", 12.0f }, { "refresh", (float) r1 } } },
            { "fall falling drop dropping down downward downwards dive", { { "pitch", -12.0f }, { "refresh", (float) r1 } } },
            { "reverse reversed backwards backward rewind", { { "reverse", 1.0f } } },
            { "random glitch glitchy glitched broken chaos chaotic", { { "stutter", (float) s32 }, { "refresh", (float) r4 }, { "reverse", 0.4f } } },
            { "stop stops tapestop brake halt", { { "stop", 0.5f }, { "refresh", (float) r1 } } },
            { "swing swung shuffle groovy groove", { { "swing", 0.6f } } },
            { "freeze frozen stuck locked lock", { { "freeze", 1.0f } } },
            { "soft subtle gentle light", { { "mix", 0.5f } } },
            // the tone
            { "dark darker muffled underwater dull", module (modLoPass, 0.5f) },
            { "bright brighter crisp airy shiny", module (modExcite, 0.5f) },
            { "thin thinner", module (modHiPass, 0.4f) },
            { "telephone phone radio", module (modPhone, 0.8f) },
            { "warm warmer", module (modSaturate, 0.4f) },
            { "dirty gritty distorted distortion heavy aggressive angry", module (modDistort, 0.5f) },
            { "crushed crush bitcrush bitcrushed 8bit digital", module (modCrush, 0.6f, 0.2f) },
            { "lofi retro old sampler", module (modLofi, 0.4f) },
            { "vinyl dusty dust crackle record", module (modVinyl, 0.5f, 0.6f) },
            { "tape wobbly worn", module (modTape, 0.6f, 0.6f) },
            // movement and width
            { "vibrato", module (modVibrato, 0.5f) },
            { "tremolo", module (modTremolo, 0.7f) },
            { "chorus lush thick", module (modChorus, 0.5f) },
            { "flanger flange jet", module (modFlanger, 0.6f) },
            { "phaser phase swirl swirling", module (modPhaser, 0.6f) },
            { "wide wider stereo huge", module (modSpread, 0.7f) },
            // space
            { "echo echoes delay dub", module (modDelay, 0.5f) },
            { "reverb space spacey spacious hall wet washed dreamy", module (modReverb, 0.5f) },
            // level
            { "gate gated choppy chop chopped staccato", module (modGate, 0.5f) },
            { "pump pumping sidechain duck ducking", module (modDuck, 0.8f) },
            { "fade fading", module (modFade, 0.7f) },
            { "loud louder smash smashed punchy", { { "comp_on", 1.0f }, { "comp_amt", 0.5f }, { "limit_on", 1.0f }, { "limit_amt", 0.4f } } },
        };
        return table;
    }
}

StringArray StutProcessor::knownWords()
{
    StringArray all;
    for (const auto& w : vocabulary()) all.addTokens (String (w.words), " ", {});
    return all;
}

StringArray StutProcessor::describe (const String& text)
{
    const auto cleaned = text.toLowerCase().replace ("tape stop", "tapestop").replace ("lo-fi", "lofi").replace ("lo fi", "lofi").replace ("8-bit", "8bit").replace ("8 bit", "8bit")
                             .replace ("side chain", "sidechain").replace ("machine gun", "machinegun").replace ("slow down", "slowdown").replace ("build up", "buildup");
    StringArray tokens;
    tokens.addTokens (cleaned, " ,.;:!?/\n\t", {});
    tokens.removeEmptyStrings();
    StringArray understood;
    std::vector<std::pair<String, float>> values;
    for (const auto& token : tokens)
        for (const auto& w : vocabulary())
        {
            StringArray words;
            words.addTokens (String (w.words), " ", {});
            if (! words.contains (token)) continue;
            for (const auto& s : w.sets) values.push_back (s);
            understood.addIfNotAlreadyThere (token);
            break;
        }
    if (understood.isEmpty()) return understood;
    applyValues (values, text.trim().substring (0, 28));
    modified.store (true);
    return understood;
}

// ---- controllers -----------------------------------------------------------------------------------------------------------------
void StutProcessor::timerCallback()
{
    for (int cc = 0; cc < 128; ++cc)
    {
        const int v = ccPending[(size_t) cc].exchange (-1, std::memory_order_relaxed);
        if (v >= 0) handleController (cc, v);
    }
}

void StutProcessor::handleController (int cc, int value)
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

String StutProcessor::learnTarget() const
{
    const int index = learnParam.load();
    const auto& all = getParameters();
    return learning.load() && isPositiveAndBelow (index, all.size()) ? all[index]->getName (64) : String();
}

int StutProcessor::controllerFor (const String& paramId) const
{
    const int index = paramIndex (paramId);
    if (index < 0) return -1;
    for (int cc = 0; cc < 128; ++cc) if (ccParam[(size_t) cc].load() == index) return cc;
    return -1;
}

void StutProcessor::forgetControllers()
{
    for (auto& c : ccParam) c.store (-1);
    presetBroadcaster.sendChangeMessage();
}

void StutProcessor::writeControllers (ValueTree& state) const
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

void StutProcessor::readControllers (const ValueTree& state)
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
void StutProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", getCurrentPresetName(), nullptr);
    writeControllers (state);
    modMap.save (state);                                    // the MAP routes are saved with the project, not with presets
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void StutProcessor::setStateInformation (const void* data, int size)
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

} // namespace skweepy::stut

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::stut::StutProcessor();
}
