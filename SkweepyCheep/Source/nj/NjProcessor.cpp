#include "NjProcessor.h"

#include "ui/NjEditor.h"

using namespace juce;

namespace skweepy::nj
{

namespace
{
    const char* presetExtension = ".nightjar";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Nightjar");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Nightjar");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Nightjar/Presets");
       #endif
    }

    // "fx2=chorus:0.4": one of Lyrebird's units in an effect slot, with that unit's own knob settings
    void addEffect (ValueList& v, int slot, const String& spec)
    {
        const String id = spec.upToFirstOccurrenceOf (":", false, false).trim();
        const float mix = spec.containsChar (':') ? spec.fromFirstOccurrenceOf (":", false, false).getFloatValue() : 1.0f;
        const int type = lyre::typeFromId (id.toRawUTF8());
        if (type < 0) { jassertfalse;  return; }
        const String p = "fx" + String (slot + 1);
        v.push_back ({ p + "_type", (float) type });
        v.push_back ({ p + "_on", 1.0f });
        v.push_back ({ p + "_mix", mix });
        const auto& info = lyre::unitInfo (type);
        for (int k = 0; k < lyre::numKnobs; ++k)
            v.push_back ({ fxKnobId (slot, k), info.k[k].kind == lyre::Kind::none ? 0.5f : lyre::knobNorm (info.k[k], info.k[k].def) });
    }
}

ValueList parseValues (const String& text)
{
    ValueList v;
    for (auto item : StringArray::fromTokens (text, ";", ""))
    {
        const String key = item.upToFirstOccurrenceOf ("=", false, false).trim(), val = item.fromFirstOccurrenceOf ("=", false, false).trim();
        if (key.isEmpty()) continue;
        if (key.startsWith ("fx") && key.length() == 3 && CharacterFunctions::isDigit (key[2])) addEffect (v, key.getTrailingIntValue() - 1, val);
        else v.push_back ({ key, val.getFloatValue() });
    }
    return v;
}

std::vector<NjPreset> makeFactoryPresets()
{
    std::vector<NjPreset> out;
    int count = 0;
    const auto* r = factoryRecipes (count);
    for (int i = 0; i < count; ++i) out.push_back ({ r[i].name, r[i].category, parseValues (r[i].values) });
    return out;
}

NjProcessor::NjProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_NIGHTJAR", createLayout()),
      binding (apvts),
      factory (makeFactoryPresets())
{
    loudness.attach (*this, apvts);
    for (const auto& p : paramDefs()) apvts.addParameterListener (p.id, this);
    morphOnIndex = paramIndex ("morph_on");  morphXIndex = paramIndex ("morph_x");  morphYIndex = paramIndex ("morph_y");
    for (auto& a : sOp) a.store (0.0f);
    values = defaultValues();
    modified.store (false);
}

NjProcessor::~NjProcessor()
{
    for (const auto& p : paramDefs()) apvts.removeParameterListener (p.id, this);
}

bool NjProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void NjProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (samplesPerBlock, 512));
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
    keyboard.reset();
}

void NjProcessor::reset()        { engine.reset(); }

void NjProcessor::blend (Values& v, float x, float y) const
{
    const auto& d = paramDefs();
    const float w[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };
    for (size_t i = 0; i < d.size(); ++i)
    {
        if (! d[i].morphs) continue;
        float sum = 0.0f;
        for (int c = 0; c < 4; ++c) sum += w[c] * (corners[(size_t) c].size() == d.size() ? corners[(size_t) c][i] : v[i]);
        v[i] = d[i].kind == ParamDef::real ? sum : (float) std::lround (sum);
    }
}

void NjProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboard.processNextMidiBuffer (midi, 0, numSamples, true);

    binding.read (values);
    const bool morphing = values[(size_t) morphOnIndex] > 0.5f && (cornerStored (0) || cornerStored (1) || cornerStored (2) || cornerStored (3));
    float x = values[(size_t) morphXIndex], y = values[(size_t) morphYIndex];
    if (morphing)
    {
        x = jlimit (0.0f, 1.0f, x + engine.morphModX());  y = jlimit (0.0f, 1.0f, y + engine.morphModY());
        const ScopedTryLock sl (lock);                     // the corners change only from the editor; skip the blend for a block rather than wait
        if (sl.isLocked()) blend (values, x, y);
    }
    mX.store (x);  mY.store (y);
    toSettings (values, settings);

    lyre::Transport tr;
    if (testTransport) { tr.bpm = testBpm;  tr.playing = testPlaying;  tr.ppq = testPpq;  if (tr.playing) testPpq += numSamples * tr.bpm / (60.0 * getSampleRate()); }
    else if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto b = pos->getBpm()) tr.bpm = *b;
            tr.playing = pos->getIsPlaying();
            if (const auto q = pos->getPpqPosition()) tr.ppq = *q; else tr.playing = false;
        }

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    std::vector<float> monoRight;
    if (right == nullptr) { monoRight.assign ((size_t) numSamples, 0.0f);  right = monoRight.data(); }

    // play the block in pieces, each MIDI event at its own sample
    int done = 0;
    auto renderTo = [&] (int upTo)
    {
        while (done < upTo)
        {
            const int n = jmin (upTo - done, 256);
            lyre::Transport t = tr;
            t.ppq = tr.ppq + done * tr.bpm / (60.0 * getSampleRate());
            engine.process (left + done, right + done, n, settings, perf, t);
            done += n;
        }
    };
    for (const auto meta : midi)
    {
        renderTo (jlimit (0, numSamples, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), settings);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), settings);
        else if (m.isPitchWheel()) perf.bend = jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isChannelPressure()) perf.after = (float) m.getChannelPressureValue() / 127.0f;
        else if (m.isAftertouch()) perf.after = (float) m.getAfterTouchValue() / 127.0f;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        else if (m.isController())
        {
            const float v = (float) m.getControllerValue() / 127.0f;
            switch (m.getControllerNumber())
            {
                case 1:  perf.wheel = v;  break;
                case 2:  perf.breath = v;  break;
                case 11: perf.expr = v;  break;
                case 64: perf.sustainPedal = v >= 0.5f;  engine.setSustain (perf.sustainPedal, settings);  break;
                default: break;
            }
        }
    }
    renderTo (numSamples);
    midi.clear();
    if (buffer.getNumChannels() == 1) for (int i = 0; i < numSamples; ++i) left[i] = 0.5f * (left[i] + right[i]);

    sOut.store (engine.outputLevel(), std::memory_order_relaxed);
    sVoices.store (engine.activeVoices(), std::memory_order_relaxed);
    sArp.store (engine.arpCurrentStep(), std::memory_order_relaxed);
    for (int k = 0; k < numOps; ++k) sOp[(size_t) k].store (engine.opLevel (k), std::memory_order_relaxed);
    loudness.process (buffer);
}

Settings NjProcessor::currentSettings() const
{
    Values v;
    binding.read (v);
    if (v[(size_t) morphOnIndex] > 0.5f)
    {
        const ScopedLock sl (lock);
        blend (v, mX.load(), mY.load());
    }
    Settings s;
    toSettings (v, s);
    return s;
}

// ---- parameters and presets --------------------------------------------------------------------------------------------------------
void NjProcessor::setParam (int index, float real)
{
    if (auto* prm = apvts.getParameter (paramDefs()[(size_t) index].id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}

void NjProcessor::parameterChanged (const String& id, float)
{
    if (! loading.load() && id != "morph_x" && id != "morph_y") modified.store (true);
}

void NjProcessor::applyValues (const ValueList& list, const String& name)
{
    loading.store (true);
    const auto& d = paramDefs();
    Values v = defaultValues();
    for (const auto& [id, value] : list)
    {
        const int i = paramIndex (id);
        if (i >= 0) v[(size_t) i] = value;
    }
    // the morph and its position belong to the player, not to the sound
    for (int keep : { morphOnIndex, morphXIndex, morphYIndex }) v[(size_t) keep] = binding.get (keep);
    for (size_t i = 0; i < d.size(); ++i) setParam ((int) i, v[i]);
    {
        const ScopedLock sl (lock);
        presetName = name;
    }
    loading.store (false);
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void NjProcessor::initPatch()                     { factoryIndex = -1;  applyValues ({}, "Init"); }

void NjProcessor::loadFactoryPreset (int index)
{
    if (! isPositiveAndBelow (index, (int) factory.size())) return;
    factoryIndex = index;
    applyValues (factory[(size_t) index].values, factory[(size_t) index].name);
}

void NjProcessor::loadAdjacentPreset (int delta)
{
    const int n = (int) factory.size();
    if (n == 0) return;
    loadFactoryPreset (((factoryIndex < 0 ? (delta > 0 ? -1 : 0) : factoryIndex) + delta + n) % n);
}

File NjProcessor::getUserPresetFolder() const    { return userFolder == File() ? defaultUserFolder() : userFolder; }

StringArray NjProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

Result NjProcessor::saveUserPreset (const String& name)
{
    const String clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return Result::fail ("The preset needs a name.");
    auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Cannot make the folder " + folder.getFullPathName());
    ValueTree t ("NIGHTJAR_PRESET");
    t.setProperty ("name", clean, nullptr);
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i) t.setProperty (d[i].id, binding.get ((int) i), nullptr);
    std::unique_ptr<XmlElement> xml (t.createXml());
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (clean + presetExtension))) return Result::fail ("Cannot write the preset.");
    {
        const ScopedLock sl (lock);
        presetName = clean;
    }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return Result::ok();
}

bool NjProcessor::loadUserPreset (const String& name)
{
    auto xml = XmlDocument::parse (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr) return false;
    const auto t = ValueTree::fromXml (*xml);
    if (! t.hasType ("NIGHTJAR_PRESET")) return false;
    ValueList v;
    for (int i = 0; i < t.getNumProperties(); ++i)
    {
        const auto key = t.getPropertyName (i).toString();
        if (key != "name") v.push_back ({ key, (float) t.getProperty (t.getPropertyName (i)) });
    }
    factoryIndex = -1;
    applyValues (v, name);
    return true;
}

bool NjProcessor::deleteUserPreset (const String& name)    { return getUserPresetFolder().getChildFile (name + presetExtension).deleteFile(); }

// ---- DX7 ---------------------------------------------------------------------------------------------------------------------------
String NjProcessor::importDx7 (const File& file)
{
    MemoryBlock data;
    if (! file.loadFileAsData (data)) return "Cannot read " + file.getFileName();
    String error;
    auto bank = readDx7 (data, error);
    if (bank.empty()) return error;
    dxBank = std::move (bank);
    loadDx7Voice (0);
    return {};
}

void NjProcessor::loadDx7Voice (int index)
{
    if (! isPositiveAndBelow (index, (int) dxBank.size())) return;
    factoryIndex = -1;
    applyValues (dxBank[(size_t) index].values, dxBank[(size_t) index].name);
}

// ---- morph -------------------------------------------------------------------------------------------------------------------------
void NjProcessor::storeCorner (int corner)
{
    if (! isPositiveAndBelow (corner, 4)) return;
    Values v;
    binding.read (v);
    const ScopedLock sl (lock);
    corners[(size_t) corner] = v;
}

void NjProcessor::clearCorners()
{
    const ScopedLock sl (lock);
    for (auto& c : corners) c.clear();
}

// ---- a sound by chance -------------------------------------------------------------------------------------------------------------
void NjProcessor::randomise (int64 seed)
{
    Random r (seed);
    ValueList v;
    static const float ratios[] = { 0.5f, 1, 1, 1, 2, 2, 3, 4, 5, 6, 7, 8, 1.41f, 3.5f, 2.76f };
    const int algo = 1 + r.nextInt (32);
    const bool perc = r.nextBool();
    addAlgorithm (v, algo, 0.2f + 0.5f * r.nextFloat(), 0.6f, r.nextFloat() * 0.6f);
    for (int k = 0; k < numFm; ++k)
    {
        const String p = opPrefix (k), e = envPrefix (k);
        v.push_back ({ p + "_ratio", ratios[r.nextInt ((int) std::size (ratios))] });
        if (r.nextInt (6) == 0) v.push_back ({ p + "_wave", (float) r.nextInt (numWaves) });
        v.push_back ({ e + "_t1", perc ? 1.0f + r.nextFloat() * 10.0f : 50.0f + r.nextFloat() * 800.0f });
        v.push_back ({ e + "_t2", 100.0f + r.nextFloat() * (perc ? 1500.0f : 2000.0f) });
        v.push_back ({ e + "_l2", perc ? r.nextFloat() * 0.2f : 0.5f + r.nextFloat() * 0.5f });
        v.push_back ({ e + "_t3", 100.0f + r.nextFloat() * 1200.0f });
        v.push_back ({ p + "_vel", r.nextFloat() });
        if (r.nextInt (4) == 0) v.push_back ({ p + "_cents", (r.nextFloat() - 0.5f) * 14.0f });
    }
    if (r.nextInt (3) == 0) { v.push_back ({ "mod1_src", (float) srcLfo1 });  v.push_back ({ "mod1_dst", (float) dstBright });  v.push_back ({ "mod1_amt", r.nextFloat() * 0.6f }); v.push_back ({ "lfo1_rate", 0.1f + r.nextFloat() * 6.0f }); }
    static const char* fx[] = { "chorus", "ensemble", "phaser", "delay", "pingpong", "room", "hall", "plate", "tape", "rotary", "sat" };
    addEffect (v, 0, String (fx[r.nextInt ((int) std::size (fx))]) + ":0.35");
    addEffect (v, 1, String (fx[5 + r.nextInt (3)]) + ":0.3");
    factoryIndex = -1;
    applyValues (v, "Random " + String (seed % 10000));
}

// ---- state -------------------------------------------------------------------------------------------------------------------------
void NjProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const ScopedLock sl (lock);
        state.setProperty ("presetName", presetName, nullptr);
        for (int c = 0; c < 4; ++c)
        {
            StringArray s;
            for (float f : corners[(size_t) c]) s.add (String (f, 6));
            state.setProperty ("corner" + String (c), s.joinIntoString (","), nullptr);
        }
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void NjProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);
    loading.store (true);
    const auto tree = ValueTree::fromXml (*xml);
    apvts.replaceState (tree);
    {
        const ScopedLock sl (lock);
        presetName = tree.getProperty ("presetName", "Init").toString();
        for (int c = 0; c < 4; ++c)
        {
            corners[(size_t) c].clear();
            const auto s = StringArray::fromTokens (tree.getProperty ("corner" + String (c)).toString(), ",", "");
            if (s.size() == (int) paramDefs().size()) for (auto& f : s) corners[(size_t) c].push_back (f.getFloatValue());
        }
    }
    loading.store (false);
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

AudioProcessorEditor* NjProcessor::createEditor()    { return new NjEditor (*this); }

} // namespace skweepy::nj

AudioProcessor* JUCE_CALLTYPE createPluginFilter()    { return new skweepy::nj::NjProcessor(); }
