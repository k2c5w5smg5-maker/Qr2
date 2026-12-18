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

    // Bittern's own modulators as the MAP panel lists them, by the names the screen gives them: the wobble, the LFO, the amp and
    // filter envelopes under the hood, and the twelve drawn envelopes
    enum MapSource { srcWobble = 0, srcLfo, srcAmpEnv, srcFilterEnv, srcFirstDrawn };
    std::vector<skweepy::map::Source> mapSources()
    {
        std::vector<skweepy::map::Source> s { { "WOBBLE", true }, { "LFO", true }, { "AMP ENVELOPE", false }, { "FILTER ENVELOPE", false } };
        for (int e = 0; e < numEnvs; ++e) s.push_back ({ envName (e), false });
        return s;
    }
}

BassProcessor::BassProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Kick", AudioChannelSet::stereo(), false)),      // optional sidechain: the kick the 808 ducks under
      apvts (*this, nullptr, "SKWEEPY_BITTERN", createLayout()),
      modMap (*this, apvts, mapSources()),
      binding (apvts),
      factory (presets::factory())
{
    loudness.attach (*this, apvts);
    kickRoom.attach (apvts);
    stutReader.attach (apvts);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (! skweepy::LoudnessControl::isOwnId (r->getParameterID()) && ! KickRoom::isOwnId (r->getParameterID())) apvts.addParameterListener (r->getParameterID(), this);
    for (auto& a : sCutoff) a.store (-1.0f);
    for (auto& a : sEnvPos) a.store (-1.0f);
    for (int e = 0; e < numEnvs; ++e) { shapeIndex[(size_t) e] = defaultShapeIndex (e);  shapes[(size_t) e] = libraryShape (defaultShapeIndex (e)); }
    loadFactoryPreset (getPresetOrder().front());         // opens on the first performance preset; Init is one step back
    startTimerHz (20);
}

BassProcessor::~BassProcessor()
{
    stopTimer();
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool BassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo()
        && (in.isDisabled() || in == AudioChannelSet::mono() || in == AudioChannelSet::stereo());
}

void BassProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    router.prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
    kickRoom.prepare (sampleRate);
    stutter.prepare (sampleRate);
    stutTail = 0;
    sideScratch.setSize (2, std::max (samplesPerBlock, 512));
}

void BassProcessor::reset()
{
    engine.reset();
    router.reset();
    kickRoom.reset();
    stutter.reset();
    stutTail = 0;
}

void BassProcessor::handleMidi (const MidiMessage& m)
{
    const auto* raw = m.getRawData();
    const int size = m.getRawDataSize();
    if (size < 1 || raw[0] < 0x80 || raw[0] >= 0xF0) return;          // channel messages only
    router.handleMessage (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);
    if (m.isNoteOn()) stutter.noteOn (m.getNoteNumber());                  // (the stutter's NOTE mode starts again with every note)
    else if (m.isNoteOff()) stutter.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) stutter.allNotesOff();
}

void BassProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    // the sidechain kick (if the host feeds the "Kick" input) is copied out before the buffer becomes the synth's output
    int sideChannels = 0;
    if (auto* in = getBus (true, 0); in != nullptr && in->isEnabled() && getTotalNumInputChannels() > 0)
    {
        const auto side = getBusBuffer (buffer, true, 0);
        sideChannels = std::min (2, side.getNumChannels());
        if (sideScratch.getNumSamples() < numSamples) sideScratch.setSize (2, numSamples, false, false, true);
        for (int c = 0; c < sideChannels; ++c) sideScratch.copyFrom (c, 0, side, c, 0, numSamples);
    }
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    modMap.process (midi, numSamples);                      // MAP: what the player connected moves the values everything below reads
    if (shapeVersion.load (std::memory_order_relaxed) != shapeVersionPlayed) pushShapes();
    binding.read (params);
    engine.setParams (params);
    routerSettings.breathSource = (BreathSource) binding.breathSource();
    routerSettings.bendRange = binding.bendRange();
    double ppq = 0.0;  bool playing = false;
    if (testTransport) { engine.setTempo (testBpm);  lastBpm.store (testBpm, std::memory_order_relaxed);  ppq = testPpq;  playing = testPlaying; }
    else if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto b = pos->getBpm()) { engine.setTempo (*b);  lastBpm.store (*b, std::memory_order_relaxed); }
            if (const auto q = pos->getPpqPosition()) { ppq = *q;  playing = pos->getIsPlaying(); }
        }
    // the stutter runs while it is on, and for a moment after, to fade out; switched off it is not run at all (nothing changes)
    const bool stutOn = stutReader.isOn();
    stutReader.read (stutParams);
    stutter.setParams (stutParams);
    if (stutOn && stutTail <= 0) stutter.reset();                        // switched on: a fresh start
    if (stutOn) stutTail = (int) (0.05 * getSampleRate()) + numSamples;
    const bool stutRun = stutOn || stutTail > 0;
    if (stutRun)
    {
        stutter.setTransport (lastBpm.load (std::memory_order_relaxed), playing, ppq);
    }
    kickRoom.setTransport (lastBpm.load (std::memory_order_relaxed), ppq, playing);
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
            if (stutRun) stutter.process (left + position, right + position, at - position);
            router.advance (at - position);
            position = at;
        }
        handleMidi (meta.getMessage());
    }
    router.flush (engine);
    if (position < numSamples)
    {
        engine.render (left + position, right + position, numSamples - position);
        if (stutRun) stutter.process (left + position, right + position, numSamples - position);
        router.advance (numSamples - position);
    }
    midi.clear();
    modMap.setSource (srcWobble, engine.wobbleSwing());                     // MAP: where the modulators are now, for the next block
    modMap.setSource (srcLfo, engine.lfoSwing (0));
    modMap.setSource (srcAmpEnv, engine.ampEnvNow (0));
    modMap.setSource (srcFilterEnv, engine.filterEnvNow (0));
    for (int e = 0; e < numEnvs; ++e) modMap.setSource (srcFirstDrawn + e, engine.envValue (e));
    if (! stutOn) stutTail = std::max (0, stutTail - numSamples);
    {
        const auto st = stutter.status();
        sStutCycle.store (st.cycle, std::memory_order_relaxed);  sStutRepeat.store (st.repeat, std::memory_order_relaxed);
        sStutIndex.store (st.repeatIndex, std::memory_order_relaxed);  sStutEngaged.store (stutRun && st.engaged, std::memory_order_relaxed);
        sStutLive.store (st.live, std::memory_order_relaxed);
    }

    sLevel.store (engine.currentLevel(), std::memory_order_relaxed);
    sBreath.store (engine.breathLevel(), std::memory_order_relaxed);
    sNote.store (engine.currentNote(), std::memory_order_relaxed);
    if (engine.currentNote() >= 0) lastNote.store (engine.currentNote(), std::memory_order_relaxed);
    for (int e = 0; e < numEnvs; ++e)
    {
        sEnvPos[(size_t) e].store (engine.envPosition (e), std::memory_order_relaxed);
        sEnvValue[(size_t) e].store (engine.envValue (e), std::memory_order_relaxed);
    }
    sSeed.store (engine.seedPlaying(), std::memory_order_relaxed);
    sLowHz.store (engine.crossoverLowHz(), std::memory_order_relaxed);  sHighHz.store (engine.crossoverHighHz(), std::memory_order_relaxed);
    sBreathFound.store (router.activeBreathSource() != BreathSource::automatic, std::memory_order_relaxed);
    for (int k = 0; k < numEngines; ++k)
    {
        sLfo[(size_t) k].store (engine.lfoNow (k), std::memory_order_relaxed);
        sCutoff[(size_t) k].store (engine.cutoffNow (k), std::memory_order_relaxed);
    }
    {
        const float* sides[2] = { sideScratch.getReadPointer (0), sideScratch.getReadPointer (sideScratch.getNumChannels() > 1 ? 1 : 0) };
        kickRoom.process (left, right, numSamples, sideChannels > 0 ? sides : nullptr, sideChannels);
    }
    loudness.process (buffer);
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
    for (int e = 0; e < numEnvs; ++e)
    {
        s.envPos[(size_t) e] = sEnvPos[(size_t) e].load (std::memory_order_relaxed);
        s.envValue[(size_t) e] = sEnvValue[(size_t) e].load (std::memory_order_relaxed);
    }
    s.stutCycle = sStutCycle.load (std::memory_order_relaxed);  s.stutRepeat = sStutRepeat.load (std::memory_order_relaxed);
    s.stutIndex = sStutIndex.load (std::memory_order_relaxed);  s.stutEngaged = sStutEngaged.load (std::memory_order_relaxed);
    s.stutLive = sStutLive.load (std::memory_order_relaxed);  s.bpm = (float) lastBpm.load (std::memory_order_relaxed);
    s.seed = sSeed.load (std::memory_order_relaxed);  s.lowHz = sLowHz.load (std::memory_order_relaxed);  s.highHz = sHighHz.load (std::memory_order_relaxed);
    return s;
}

AudioProcessorEditor* BassProcessor::createEditor()   { return new BassEditor (*this); }

// ---- presets -------------------------------------------------------------------------------------------------------------------
void BassProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name, const std::array<int, numEnvs>* presetShapes)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    const KickRoom::Keep keepKickRoom (apvts);                     // and so is the kick room
    loading.store (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p); withId == nullptr || withId->paramID != "breath_src")
            p->setValueNotifyingHost (p->getDefaultValue());               // the breath source is the player's setting: it stays
    bool setsGlide = false, setsFall = false;  float glideValue = 0.0f;
    for (const auto& [id, value] : values)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
        if (id == "glide") { setsGlide = true;  glideValue = value; }
        if (id == "glide_fall") setsFall = true;
    }
    if (setsGlide && ! setsFall)                                           // one glide time: it goes for up and down
        if (auto* p = apvts.getParameter ("glide_fall")) p->setValueNotifyingHost (p->convertTo0to1 (glideValue));
    for (int e = 0; e < numEnvs; ++e)
    {
        const int idx = presetShapes != nullptr && (*presetShapes)[(size_t) e] >= 0 ? (*presetShapes)[(size_t) e] : defaultShapeIndex (e);
        const SpinLock::ScopedLockType sl (shapeLock);
        shapes[(size_t) e] = libraryShape (idx);  shapeIndex[(size_t) e] = idx;
    }
    shapeVersion.fetch_add (1);
    enginePending.store (false);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void BassProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (factory[(size_t) index].values, String (factory[(size_t) index].name), &factory[(size_t) index].shapes);
}

void BassProcessor::initPatch()       { applyValues ({}, "Init"); }

std::vector<int> BassProcessor::getPresetOrder() const
{
    std::vector<int> order;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < (int) factory.size(); ++i)
            if ((factory[(size_t) i].tag != "Classic") == (pass == 0)) order.push_back (i);
    return order;
}

// ---- the drawn shapes -------------------------------------------------------------------------------------------------------------
Shape BassProcessor::getShape (int env) const
{
    const SpinLock::ScopedLockType sl (const_cast<SpinLock&> (shapeLock));
    return shapes[(size_t) jlimit (0, numEnvs - 1, env)];
}
int BassProcessor::getShapeLibraryIndex (int env) const
{
    const SpinLock::ScopedLockType sl (const_cast<SpinLock&> (shapeLock));
    return shapeIndex[(size_t) jlimit (0, numEnvs - 1, env)];
}
void BassProcessor::setShape (int env, const Shape& sh, int libraryIndex)
{
    if (! isPositiveAndBelow (env, numEnvs)) return;
    {
        const SpinLock::ScopedLockType sl (shapeLock);
        shapes[(size_t) env] = sh;  shapeIndex[(size_t) env] = libraryIndex;
    }
    shapeVersion.fetch_add (1);
    if (! loading.load()) modified.store (true);
}
void BassProcessor::pushShapes()
{
    const SpinLock::ScopedTryLockType sl (shapeLock);          // the audio thread never waits: a shape being drawn arrives a block later
    if (! sl.isLocked()) return;
    shapeVersionPlayed = shapeVersion.load (std::memory_order_relaxed);
    for (int e = 0; e < numEnvs; ++e) engine.setShape (e, shapes[(size_t) e]);
}
void BassProcessor::writeShapes (ValueTree& state) const
{
    ValueTree t ("SHAPES");
    for (int e = 0; e < numEnvs; ++e)
    {
        const auto sh = getShape (e);
        String hex;
        hex.preallocateBytes ((size_t) shapePoints * 4 + 8);
        for (float v : sh) hex << String::toHexString (jlimit (0, 65535, roundToInt (v * 65535.0f))).paddedLeft ('0', 4);
        t.setProperty ("s" + String (e), hex, nullptr);
        t.setProperty ("i" + String (e), getShapeLibraryIndex (e), nullptr);
    }
    state.removeChild (state.getChildWithName ("SHAPES"), nullptr);
    state.appendChild (t, nullptr);
}
void BassProcessor::readShapes (const ValueTree& state)
{
    const auto t = state.getChildWithName ("SHAPES");
    for (int e = 0; e < numEnvs; ++e)
    {
        Shape sh = libraryShape (defaultShapeIndex (e));
        int idx = defaultShapeIndex (e);
        const String hex = t.getProperty ("s" + String (e)).toString();
        if (t.isValid() && hex.length() >= shapePoints * 4)
        {
            for (int i = 0; i < shapePoints; ++i) sh[(size_t) i] = (float) hex.substring (i * 4, i * 4 + 4).getHexValue32() / 65535.0f;
            idx = (int) t.getProperty ("i" + String (e), -1);
        }
        const SpinLock::ScopedLockType sl (shapeLock);
        shapes[(size_t) e] = sh;  shapeIndex[(size_t) e] = idx;
    }
    shapeVersion.fetch_add (1);
}

// ---- the engines ----------------------------------------------------------------------------------------------------------------
void BassProcessor::applyEngine (int recipeIndex)
{
    if (recipeIndex < 1 || recipeIndex > numEngineRecipes()) return;
    const bool wasLoading = loading.exchange (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p))
            if (withId->paramID.startsWith ("wt_"))
                p->setValueNotifyingHost (p->getDefaultValue());
    for (const char* id : { "wob_filter", "wob_morph", "wob_grit" })       // the envelopes do the moving now
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (0.0f);
    for (const auto& [id, value] : recipes::all()[(size_t) (recipeIndex - 1)].values)
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    if (auto* p = apvts.getParameter ("core_engine")) p->setValueNotifyingHost (p->convertTo0to1 ((float) recipeIndex));
    enginePending.store (false);
    loading.store (wasLoading);
    modified.store (true);
}

void BassProcessor::syncEngine()
{
    if (! enginePending.exchange (false)) return;
    applyEngine (roundToInt (apvts.getRawParameterValue ("core_engine")->load()));
}

void BassProcessor::markCustom()
{
    if (roundToInt (apvts.getRawParameterValue ("core_engine")->load()) == 0) return;
    const bool wasLoading = loading.exchange (true);
    if (auto* p = apvts.getParameter ("core_engine")) p->setValueNotifyingHost (0.0f);
    loading.store (wasLoading);
    modified.store (true);
}

// ---- the last note, as a file ----------------------------------------------------------------------------------------------------
File BassProcessor::exportLastNote (double seconds)
{
    const double rate = 48000.0, bpm = lastBpm.load();
    const double held = seconds > 0.0 ? seconds : 240.0 / bpm;              // one bar unless told otherwise
    auto synth = std::make_unique<BassEngine>();
    Params q;
    binding.read (q);
    synth->prepare (rate);
    for (int e = 0; e < numEnvs; ++e) synth->setShape (e, getShape (e));
    synth->setTempo (bpm);
    synth->setParams (q);
    const int note = lastNote.load();
    const int heldSamples = (int) (held * rate), maxSamples = heldSamples + (int) (6.0 * rate), block = 256;
    AudioBuffer<float> out (2, maxSamples);
    out.clear();
    synth->noteOn (note, 0.8f, false);
    std::unique_ptr<stut::StutEngine> rep;                     // the stutter, when it is on, as it plays
    if (stutReader.isOn())
    {
        rep = std::make_unique<stut::StutEngine>();
        stut::Params sp;
        stutReader.read (sp);
        rep->prepare (rate);
        rep->setParams (sp);
        rep->reset();
        rep->setTransport (bpm, false, 0.0);
        rep->noteOn (note);
    }
    int done = 0;  bool released = false;
    while (done < maxSamples)
    {
        if (! released && done >= heldSamples) { synth->noteOff();  if (rep != nullptr) rep->noteOff (note);  released = true; }
        const int n = jmin (block, maxSamples - done);
        synth->render (out.getWritePointer (0) + done, out.getWritePointer (1) + done, n);
        if (rep != nullptr) rep->process (out.getWritePointer (0) + done, out.getWritePointer (1) + done, n);
        done += n;
        if (released && ! synth->anyActive()) break;
    }
    const auto folder = File::getSpecialLocation (File::tempDirectory).getChildFile ("Bittern");
    folder.createDirectory();
    const auto file = folder.getChildFile (File::createLegalFileName (getCurrentPresetName() + " " + MidiMessage::getMidiNoteName (note, true, true, 3) + ".wav"));
    file.deleteFile();
    WavAudioFormat wav;
    if (auto stream = file.createOutputStream())
        if (auto* writer = wav.createWriterFor (stream.get(), rate, 2, 24, {}, 0))
        {
            stream.release();
            std::unique_ptr<AudioFormatWriter> w (writer);
            w->writeFromAudioSampleBuffer (out, 0, done);
        }
    return file;
}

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
    const auto order = getPresetOrder();
    for (int i : order) all.add (String (factory[(size_t) i].name));
    const int nFactory = (int) factory.size();
    for (const auto& u : getUserPresetNames()) all.add (u);
    int current = all.indexOf (getCurrentPresetName());
    if (current < 0) current = 0;
    const int next = (current + delta + all.size()) % all.size();
    if (next == 0) initPatch();
    else if (next <= nFactory) loadFactoryPreset (order[(size_t) (next - 1)]);
    else loadUserPreset (all[next]);
}

bool BassProcessor::loadUserPreset (const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    const KickRoom::Keep keepKickRoom (apvts);                     // and so is the kick room
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    loadTree (ValueTree::fromXml (*xml));
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

// a saved patch or project: whatever it does not contain (it was saved by an older version) is set so that it sounds as it did
void BassProcessor::loadTree (const ValueTree& tree)
{
    loading.store (true);
    const bool hasWobble = tree.getChildWithProperty ("id", "wob_filter").isValid();
    const bool hasLayer = tree.getChildWithProperty ("id", "ev_gain_amt").isValid();
    // saved when there were three synths under the hood: what was playing becomes the nearest thing on the wavetable synth
    auto find = [&tree] (const String& id, float& value)
    {
        const auto child = tree.getChildWithProperty ("id", id);
        if (! child.isValid()) return false;
        value = (float) (double) child.getProperty ("value");
        return true;
    };
    const bool old = legacy::isOld (find);
    const auto converted = old ? legacy::toWavetable (find) : legacy::Values();
    apvts.replaceState (tree);
    for (const auto& [id, value] : converted)
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    if (old)                                           // the two synths that are gone leave nothing behind in what is saved next
        for (int i = apvts.state.getNumChildren(); --i >= 0;)
        {
            const auto id = apvts.state.getChild (i).getProperty ("id").toString();
            if (id.startsWith ("an_") || id.startsWith ("fm_") || id == "wt_on") apvts.state.removeChild (i, nullptr);
        }
    if (old)                                           // the pages were Oscillator, Filters, Analog, Wavetable, FM, Play
    {
        const int was = getUiValue ("page", 0);
        setUiValue ("page", was >= 5 ? 3 : was >= 2 ? 2 : was);
    }
    if (! tree.getChildWithProperty ("id", "stut_on").isValid())          // saved before the stutter existed: it stays off
        for (auto* prm : getParameters())
            if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm); w != nullptr && Stutter::isOwnId (w->paramID)) prm->setValueNotifyingHost (prm->getDefaultValue());
    if (! hasWobble)                                   // saved before the wobble existed: it stays off
        for (const char* id : { "wob_filter", "wob_morph", "wob_grit" })
            if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (0.0f);
    if (! hasLayer)                                    // saved before the envelopes existed: they stay out of the way
    {
        for (const auto& id : performanceParameterIds())
            if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->getDefaultValue());
        if (auto* fall = apvts.getParameter ("glide_fall"))
            fall->setValueNotifyingHost (fall->convertTo0to1 (apvts.getRawParameterValue ("glide")->load()));
    }
    readShapes (tree);
    enginePending.store (false);
    loading.store (false);
}

Result BassProcessor::saveUserPreset (const String& name)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty()) return Result::fail ("Give the preset a name.");
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Could not create " + folder.getFullPathName());
    auto state = apvts.copyState();
    writeShapes (state);
    const auto xml = state.createXml();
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
    writeShapes (state);
    modMap.save (state);                                    // the MAP routes are saved with the project, not with presets
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void BassProcessor::setStateInformation (const void* data, int size)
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

} // namespace skweepy::bass

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::bass::BassProcessor();
}
