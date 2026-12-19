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

    // Nightjar's own modulators as the MAP panel lists them, named as on the modulation page: the two LFOs and the two free
    // envelopes of the newest sounding voice
    std::vector<skweepy::map::Source> mapSources()
    {
        std::vector<skweepy::map::Source> s;
        for (int l = 0; l < numLfos; ++l) s.push_back ({ modSrcName (srcLfo1 + l), true });
        s.push_back ({ modSrcName (srcModEnv), false });
        s.push_back ({ modSrcName (srcPitchEnv), true });                // its levels run from -1 to +1
        return s;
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
      modMap (*this, apvts, mapSources()),
      binding (apvts),
      factory (makeFactoryPresets())
{
    loudness.attach (*this, apvts);
    for (const auto& p : paramDefs()) apvts.addParameterListener (p.id, this);
    morphOnIndex = paramIndex ("morph_on");  morphXIndex = paramIndex ("morph_x");  morphYIndex = paramIndex ("morph_y");  windIndex = paramIndex ("wind");
    for (const auto& p : paramDefs()) params.push_back (dynamic_cast<RangedAudioParameter*> (apvts.getParameter (p.id)));
    for (const auto& p : paramDefs()) knobs.push_back (apvts.getRawParameterValue (p.id));
    for (auto& a : sOp) a.store (0.0f);
    for (auto& c : ccMap) c.store (-1);
    for (auto& c : ccPending) c.store (-1.0f);
    values = defaultValues();
    modified.store (false);
    startTimerHz (30);
}

NjProcessor::~NjProcessor()
{
    stopTimer();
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
    polyMidi.prepare (sampleRate);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
    keyboard.reset();
}

void NjProcessor::reset()        { engine.reset();  polyMidi.reset(); }

void NjProcessor::readKnobs (Values& v) const
{
    v.resize (knobs.size());
    for (size_t i = 0; i < knobs.size(); ++i) v[i] = knobs[i]->load();
}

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

    modMap.process (midi, numSamples);                     // MAP: what the player connected moves the values everything below reads
    binding.read (values);
    // a mapped CC's newest value wins until the message thread has handed it to the parameter (then the parameter holds it anyway)
    for (size_t cc = 0; cc < ccPending.size(); ++cc)
    {
        const float pv = ccPending[cc].load (std::memory_order_relaxed);
        if (pv < 0.0f) continue;
        const int target = ccMap[cc].load (std::memory_order_relaxed);
        if (target >= 0 && params[(size_t) target] != nullptr) values[(size_t) target] = params[(size_t) target]->convertFrom0to1 (pv);
    }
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

    engine.setTempo (tr.bpm);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    std::vector<float> monoRight;
    if (right == nullptr) { monoRight.assign ((size_t) numSamples, 0.0f);  right = monoRight.data(); }

    // A wind controller (NuRAD, EWI). PolyMidi sees every message, finds the breath and follows the player's one line. While a
    // wind controller plays (Wind = Auto and its breath was found, or Wind = On) the engine gets that line in place of the
    // notes themselves; a keyboard, a piano roll or an MPE controller plays as it always did.
    const int windMode = settings.wind;                                  // 0 auto, 1 off, 2 on
    polyMidi.begin (settings.bendRange, windMode != 1, engine);
    auto syncWind = [&]
    {
        const bool now = windMode == 2 || polyMidi.windPlaying();
        if (now != engine.windOn()) engine.setWind (now, polyMidi.lineNote(), settings);
    };
    auto playLine = [&]                                                  // what the line did at the last message
    {
        if (! engine.windOn()) return;
        for (int i = 0; i < polyMidi.numLineEvents(); ++i)
        {
            const auto e = polyMidi.lineEvent (i);
            if (! e.on)          engine.windRelease (settings);          // the breath stopped
            else if (! e.legato) engine.windStart (e.note, e.velocity, settings);   // a tongued note
            else                                                         // a slur: it glides while the mouthpiece is bitten, harder = longer,
            {                                                            // up to 250 ms. A sound with a glide of its own keeps that.
                const bool bitten = polyMidi.windGlideOn() && settings.glideMs <= 0.5f;
                engine.windSlur (e.note, e.velocity, bitten ? polyMidi.windGlideAmount() * 250.0f : -1.0f, settings);
            }
        }
    };
    syncWind();

    // play the block in pieces, each MIDI event at its own sample
    int done = 0;
    auto renderTo = [&] (int upTo)
    {
        while (done < upTo)
        {
            const int n = jmin (upTo - done, 256);
            polyMidi.slice (n, engine);                                  // (a note-off counts only once nothing follows it at the same instant)
            syncWind();
            playLine();
            engine.setLip (polyMidi.lip());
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
        // a controller that MIDI learn gave to a parameter (or is about to) does only that: it is not shown to PolyMidi
        const bool taken = m.isController() && ! m.isAllNotesOff() && ! m.isAllSoundOff()
                           && (learnTarget.load (std::memory_order_relaxed) >= 0 || ccMap[(size_t) m.getControllerNumber()].load (std::memory_order_relaxed) >= 0);
        if (! taken)
        {
            const auto* raw = m.getRawData();
            const int size = m.getRawDataSize();
            if (size >= 1) polyMidi.handle (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);
            syncWind();
            playLine();
        }
        const bool windNow = engine.windOn();                            // then the notes came through playLine
        if (m.isNoteOn())       { if (! windNow) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), settings); }
        else if (m.isNoteOff()) { if (! windNow) engine.noteOff (m.getNoteNumber(), settings); }
        else if (m.isPitchWheel()) perf.bend = jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isChannelPressure()) perf.after = (float) m.getChannelPressureValue() / 127.0f;
        else if (m.isAftertouch()) perf.after = (float) m.getAfterTouchValue() / 127.0f;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        else if (m.isController())
        {
            const float v = (float) m.getControllerValue() / 127.0f;
            const int cc = m.getControllerNumber();
            // MIDI learn: the first CC after "MIDI Learn" takes the parameter (from any CC that had it)
            if (int learn = learnTarget.load(); learn >= 0 && learnTarget.compare_exchange_strong (learn, -1))
            {
                for (auto& c : ccMap) { int had = learn;  c.compare_exchange_strong (had, -1); }
                ccPending[(size_t) cc].store (-1.0f);
                ccMap[(size_t) cc].store (learn);
                learnt.store (cc);
            }
            // a mapped CC moves its parameter now (in this block's settings) and leaves the value for serviceMidi to pass on
            if (const int target = ccMap[(size_t) cc].load (std::memory_order_relaxed); target >= 0 && params[(size_t) target] != nullptr)
            {
                const float real = params[(size_t) target]->convertFrom0to1 (v);
                values[(size_t) target] = real;
                paramDefs()[(size_t) target].apply (settings, real);
                ccPending[(size_t) cc].store (v, std::memory_order_relaxed);
            }
            else switch (cc)
            {
                case 1:  perf.wheel = v;  break;
                case 2:  perf.breath = v;  break;
                case 11: if (! windNow) perf.expr = v;  break;           // (a NuRAD sends CC 11 = 127 after its menus: not the player's doing)
                case 64: perf.sustainPedal = v >= 0.5f;  engine.setSustain (perf.sustainPedal, settings);  break;
                default: break;
            }
        }
    }
    renderTo (numSamples);
    midi.clear();
    // MAP: the newest voice's LFOs and envelopes, for the next block
    for (int l = 0; l < numLfos; ++l) modMap.setSource (l, jlimit (-1.0f, 1.0f, engine.lfoNow (l)));
    modMap.setSource (numLfos, jlimit (0.0f, 1.0f, engine.modEnvNow()));
    modMap.setSource (numLfos + 1, jlimit (-1.0f, 1.0f, engine.pitchEnvNow()));
    if (buffer.getNumChannels() == 1) for (int i = 0; i < numSamples; ++i) left[i] = 0.5f * (left[i] + right[i]);

    sOut.store (engine.outputLevel(), std::memory_order_relaxed);
    sVoices.store (engine.activeVoices(), std::memory_order_relaxed);
    sWind.store (engine.windOn(), std::memory_order_relaxed);
    sArp.store (engine.arpCurrentStep(), std::memory_order_relaxed);
    for (int k = 0; k < numOps; ++k) sOp[(size_t) k].store (engine.opLevel (k), std::memory_order_relaxed);
    loudness.process (buffer);
    tap.push (buffer.getReadPointer (0), buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0), numSamples);
}

// ---- envelope points ---------------------------------------------------------------------------------------------------------------
bool NjProcessor::insertEnvPoint (int env, float atMs, float level)
{
    if (! isPositiveAndBelow (env, numEnvs)) return false;
    const String p = envPrefix (env);
    auto get = [this, &p] (const String& s) { return knob (paramIndex (p + s)); };
    auto put = [this, &p] (const String& s, float x) { setParam (paramIndex (p + s), x); };
    const int n = jlimit (2, envPoints, roundToInt (get ("_points")));
    if (n >= envPoints) return false;
    int at = n;                                                      // the new point's index: after every point that starts before it
    float start = 0.0f;
    for (int i = 1; i < n; ++i) { if (start + get ("_t" + String (i)) > atMs) { at = i;  break; }  start += get ("_t" + String (i)); }
    for (int j = n - 1; j >= at; --j)
    {
        if (j > 0) { put ("_t" + String (j + 1), get ("_t" + String (j)));  put ("_c" + String (j + 1), get ("_c" + String (j))); }
        put ("_l" + String (j + 1), get ("_l" + String (j)));
    }
    const float t = jlimit (0.0f, 20000.0f, atMs - start);
    if (at < n) put ("_t" + String (at + 1), jmax (0.0f, get ("_t" + String (at + 1)) - t));   // the next point keeps its place in time
    put ("_t" + String (at), t);  put ("_c" + String (at), 0.0f);  put ("_l" + String (at), level);
    const int sus = roundToInt (get ("_sus")), loop = roundToInt (get ("_loop"));
    put ("_points", (float) (n + 1));
    if (sus >= at) put ("_sus", (float) (sus + 1));
    if (loop >= at) put ("_loop", (float) (loop + 1));
    return true;
}

bool NjProcessor::removeEnvPoint (int env, int point)
{
    if (! isPositiveAndBelow (env, numEnvs)) return false;
    const String p = envPrefix (env);
    auto get = [this, &p] (const String& s) { return knob (paramIndex (p + s)); };
    auto put = [this, &p] (const String& s, float x) { setParam (paramIndex (p + s), x); };
    const int n = jlimit (2, envPoints, roundToInt (get ("_points")));
    if (n <= 2 || point < 1 || point >= n) return false;
    if (point + 1 < n) put ("_t" + String (point + 1), jmin (20000.0f, get ("_t" + String (point + 1)) + get ("_t" + String (point))));   // the later points keep their times
    for (int j = point; j < n - 1; ++j)
    {
        put ("_t" + String (j), get ("_t" + String (j + 1)));  put ("_c" + String (j), get ("_c" + String (j + 1)));  put ("_l" + String (j), get ("_l" + String (j + 1)));
    }
    int sus = roundToInt (get ("_sus")), loop = roundToInt (get ("_loop"));
    if (sus > point) --sus;
    if (loop > point) --loop;
    else if (loop == point) loop = -1;
    sus = jlimit (1, n - 2, sus);
    put ("_points", (float) (n - 1));  put ("_sus", (float) sus);  put ("_loop", (float) (loop >= sus ? -1 : loop));
    return true;
}

// ---- MIDI learn ----------------------------------------------------------------------------------------------------------------------
void NjProcessor::startMidiLearn (int paramIndex)  { learnTarget.store (isPositiveAndBelow (paramIndex, (int) params.size()) ? paramIndex : -1); }

void NjProcessor::mapCc (int cc, int paramIndex)
{
    if (! isPositiveAndBelow (cc, 128)) return;
    if (paramIndex >= 0) forgetMidi (paramIndex);
    ccPending[(size_t) cc].store (-1.0f);
    ccMap[(size_t) cc].store (isPositiveAndBelow (paramIndex, (int) params.size()) ? paramIndex : -1);
}

void NjProcessor::forgetMidi (int paramIndex)
{
    for (size_t cc = 0; cc < ccMap.size(); ++cc)
        if (ccMap[cc].load() == paramIndex) { ccMap[cc].store (-1);  ccPending[cc].store (-1.0f); }
}

int NjProcessor::ccForParam (int paramIndex) const
{
    for (size_t cc = 0; cc < ccMap.size(); ++cc) if (paramIndex >= 0 && ccMap[cc].load() == paramIndex) return (int) cc;
    return -1;
}

void NjProcessor::serviceMidi()
{
    // while the MAP panel waits for the player to touch a control, a gesture is a touch: a controller moving its parameter then
    // sets the value with no gesture round it, so the panel does not take it for the player's hand
    const bool picking = modMap.isPicking();
    for (size_t cc = 0; cc < ccPending.size(); ++cc)
    {
        float pv = ccPending[cc].load();
        if (pv < 0.0f) continue;
        const int target = ccMap[cc].load();
        if (auto* prm = target >= 0 ? params[(size_t) target] : nullptr)
            if (std::abs (prm->getValue() - pv) > 1.0e-6f)
            {
                if (! picking) prm->beginChangeGesture();
                prm->setValueNotifyingHost (pv);
                if (! picking) prm->endChangeGesture();
            }
        ccPending[cc].compare_exchange_strong (pv, -1.0f);         // a newer value that came meanwhile stays for the next round
    }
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
    if (! loading.load() && ! modMap.isPicking() && id != "morph_x" && id != "morph_y") modified.store (true);     // a control touched to be picked in MAP is not an edit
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
    for (int keep : { morphOnIndex, morphXIndex, morphYIndex, windIndex }) v[(size_t) keep] = knob (keep);   // (so does the wind controller switch)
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
    for (size_t i = 0; i < d.size(); ++i) t.setProperty (d[i].id, knob ((int) i), nullptr);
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
    readKnobs (v);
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

// ---- one section by chance, or the whole sound nudged -----------------------------------------------------------------------------
namespace
{
    // the table's values by id, clamped to each parameter's range
    struct Patch
    {
        Values& v;
        float get (const String& id) const              { const int i = paramIndex (id);  jassert (i >= 0);  return i >= 0 ? v[(size_t) i] : 0.0f; }
        void set (const String& id, float x)
        {
            const int i = paramIndex (id);
            jassert (i >= 0);
            if (i >= 0) { const auto& d = paramDefs()[(size_t) i];  v[(size_t) i] = jlimit (d.lo, d.hi, x); }
        }
        void set (const ValueList& list)                { for (auto& [id, x] : list) set (id, x); }
        bool on (int op) const                          { return get (opPrefix (op) + "_on") > 0.5f; }
    };
    float between (Random& r, float lo, float hi)       { return lo + (hi - lo) * r.nextFloat(); }
    float logBetween (Random& r, float lo, float hi)    { return lo * std::pow (hi / lo, r.nextFloat()); }
    template <typename T, size_t N> T pick (Random& r, const T (&a)[N])  { return a[(size_t) r.nextInt ((int) N)]; }
}

StringArray NjProcessor::sectionNames()                { return { "Operators", "Matrix", "Envelopes", "Filters, X and Z", "LFOs and mod", "Effects" }; }

void NjProcessor::randomiseSection (int section, int64 seed)
{
    Random r (seed);
    Values v;
    readKnobs (v);
    Patch P { v };
    auto carrier = [&P] (int k) { return P.on (k) && P.get (opPrefix (k) + "_out") > 0.05f; };
    switch (section)
    {
        case secOperators:                                           // frequencies, waves, scaling; not which operators play (the matrix's job)
            for (int k = 0; k < numFm; ++k)
            {
                const String p = opPrefix (k);
                static const float carrierRatios[] = { 0.5f, 1, 1, 1, 2, 2, 3 };
                static const float modRatios[] = { 0.5f, 1, 1, 2, 2, 3, 4, 5, 6, 7, 8, 9, 11, 14, 1.41f, 3.5f, 2.76f, 0.71f };
                P.set (p + "_ratio", carrier (k) ? pick (r, carrierRatios) : pick (r, modRatios));
                P.set (p + "_wave", r.nextInt (4) == 0 ? (float) r.nextInt (numWaves) : 0.0f);
                const bool fixed = ! carrier (k) && r.nextInt (12) == 0;
                P.set (p + "_fixed", fixed ? 1.0f : 0.0f);
                if (fixed) P.set (p + "_hz", logBetween (r, 80.0f, 3000.0f));
                P.set (p + "_cents", r.nextInt (3) == 0 ? between (r, -7.0f, 7.0f) : 0.0f);
                P.set (p + "_offset", r.nextInt (6) == 0 ? between (r, -2.0f, 2.0f) : 0.0f);
                P.set (p + "_vel", between (r, 0.2f, 1.0f));
                P.set (p + "_ksl", between (r, -0.3f, 0.3f));
                P.set (p + "_ksr", between (r, -0.3f, 0.3f));
                P.set (p + "_kbreak", (float) (48 + r.nextInt (25)));
                P.set (p + "_rate", between (r, 0.0f, 0.6f));
                if (carrier (k)) P.set (p + "_pan", between (r, -0.3f, 0.3f));
                // the key curve: often flat, else a gentle tilt (modulators softer up high, say) with a little wobble
                const bool flat = r.nextBool();
                const float tilt = between (r, -4.0f, 2.0f);
                for (int i = 0; i < numKeyPoints; ++i)
                    P.set (keyCurveId (k, i), flat ? 0.0f : jlimit (-18.0f, 6.0f, tilt * (float) (i - 3) + between (r, -2.0f, 2.0f)));
            }
            break;

        case secMatrix:                                              // a DX7 algorithm with its depths, maybe one extra route; X and Z keep theirs
        {
            for (int a = 0; a < numFm; ++a) for (int b = 0; b < numFm; ++b) P.set (matrixId (a, b), 0.0f);
            const int algo = 1 + r.nextInt (32);
            int carriers = 0;
            for (int i = 0; i < numFm; ++i) carriers += isCarrier (dxAlgorithm (algo), i) ? 1 : 0;
            float before = 0.0f, now = 0.0f;                         // the carriers share out what the old ones sent, so the level stays put
            for (int k = 0; k < numFm; ++k) if (P.on (k)) before += P.get (opPrefix (k) + "_out");
            ValueList list;
            addAlgorithm (list, algo, between (r, 0.2f, 0.65f), 0.85f / std::sqrt ((float) std::max (1, carriers)), between (r, 0.0f, 0.6f));
            P.set (list);
            for (int k = 0; k < numFm; ++k) now += P.get (opPrefix (k) + "_out");
            if (before > 0.05f && now > 0.05f)
                for (int k = 0; k < numFm; ++k) P.set (opPrefix (k) + "_out", jmin (1.0f, P.get (opPrefix (k) + "_out") * jmin (2.0f, before / now)));
            else if (before <= 0.05f)                                // the old sound went out through X or Z: so do the new carriers
                for (int to : { (int) opX, (int) opZ })
                {
                    float via = 0.0f;
                    for (int k = 0; k < numFm; ++k) via = jmax (via, P.get (matrixId (k, to)));
                    if (via > 0.05f && P.on (to) && P.get (opPrefix (to) + "_out") > 0.05f)
                        for (int k = 0; k < numFm; ++k) if (P.get (opPrefix (k) + "_out") > 0.0f) P.set (matrixId (k, to), via);
                }
            if (before <= 0.05f)
                for (int k = 0; k < numFm; ++k) P.set (opPrefix (k) + "_out", 0.0f);
            if (r.nextInt (3) == 0)
            {
                const int a = r.nextInt (numFm), b = r.nextInt (numFm);
                if (a != b && P.get (opPrefix (b) + "_out") < 0.05f) P.set (matrixId (a, b), between (r, 0.1f, 0.4f));
            }
            break;
        }

        case secEnvelopes:                                           // one character for the whole sound: percussive, keys, pad or organ
        {
            const int kind = r.nextInt (4);
            auto shape = [&] (int e, bool loud)
            {
                const String p = envPrefix (e);
                static const int counts[] = { 4, 4, 4, 5, 6 };
                const int n = pick (r, counts), sus = n - 2;
                const float attack = kind == 0 ? between (r, 0.5f, 8.0f) : kind == 1 ? between (r, 1.0f, 20.0f) : kind == 2 ? logBetween (r, 150.0f, 1500.0f) : between (r, 2.0f, 20.0f);
                const float hold = kind == 0 ? between (r, 0.0f, 0.12f) : kind == 1 ? between (r, 0.05f, 0.4f) : kind == 2 ? between (r, 0.6f, 1.0f) : between (r, 0.85f, 1.0f);
                const float decay = kind == 0 ? logBetween (r, 80.0f, 900.0f) : kind == 1 ? logBetween (r, 400.0f, 4000.0f) : logBetween (r, 300.0f, 2500.0f);
                const float release = kind == 2 ? logBetween (r, 600.0f, 3000.0f) : logBetween (r, 40.0f, 600.0f);
                const float peak = loud ? 1.0f : between (r, 0.5f, 1.0f);
                P.set (p + "_points", (float) n);  P.set (p + "_sus", (float) sus);  P.set (p + "_loop", -1.0f);
                P.set (p + "_l0", 0.0f);
                P.set (p + "_t1", attack);  P.set (p + "_l1", peak);  P.set (p + "_c1", 0.0f);
                for (int i = 2; i <= sus; ++i)                       // the way down to the held level, in one or more steps
                {
                    const float x = (float) (i - 1) / (float) std::max (1, sus - 1);
                    P.set (p + "_t" + String (i), decay / (float) std::max (1, sus - 1));
                    P.set (p + "_l" + String (i), sus == 1 ? hold : peak + (hold * peak - peak) * x + (i < sus ? between (r, -0.1f, 0.1f) : 0.0f));
                    P.set (p + "_c" + String (i), between (r, 0.0f, 0.6f));
                }
                P.set (p + "_t" + String (n - 1), release);  P.set (p + "_l" + String (n - 1), 0.0f);  P.set (p + "_c" + String (n - 1), between (r, 0.0f, 0.5f));
                if (! loud && kind != 2 && r.nextInt (8) == 0) P.set (p + "_loop", 0.0f);    // now and then a modulator that keeps moving
            };
            for (int k = 0; k < numOps; ++k) shape (k, carrier (k));
            shape (envMod, false);
            if (r.nextInt (4) == 0)                                  // a small blip of pitch at the start
            {
                P.set ("ep_points", 2.0f);  P.set ("ep_sus", 1.0f);  P.set ("ep_loop", -1.0f);
                P.set ("ep_l0", between (r, -0.15f, 0.15f));  P.set ("ep_t1", logBetween (r, 10.0f, 200.0f));  P.set ("ep_l1", 0.0f);
            }
            break;
        }

        case secFilters:
        {
            static const float type1[] = { 0, 1, 1, 4, 2 }, type2[] = { 6, 6, 6, 0, 2, 4, 5 };
            P.set ("z_type1", pick (r, type1));  P.set ("z_type2", pick (r, type2));
            P.set ("z_cut1", logBetween (r, 300.0f, 9000.0f));  P.set ("z_cut2", logBetween (r, 300.0f, 9000.0f));
            P.set ("z_res1", between (r, 0.0f, 0.6f));  P.set ("z_res2", between (r, 0.0f, 0.6f));
            P.set ("z_route", (float) r.nextInt (2));  P.set ("z_key", between (r, 0.0f, 1.0f));  P.set ("z_env", between (r, -2.0f, 4.0f));
            P.set ("x_drive", between (r, 0.0f, 0.8f));  P.set ("x_asym", between (r, -0.4f, 0.4f));
            P.set ("x_noise", r.nextInt (5) < 3 ? 0.0f : between (r, 0.05f, 0.5f));
            P.set ("x_ncut", logBetween (r, 500.0f, 12000.0f));  P.set ("x_nres", between (r, 0.0f, 0.7f));
            break;
        }

        case secModulation:
        {
            for (int l = 0; l < numLfos; ++l)
            {
                const String p = "lfo" + String (l + 1);
                P.set (p + "_wave", (float) r.nextInt (numLfoWaves));  P.set (p + "_rate", logBetween (r, 0.1f, 8.0f));
                P.set (p + "_sync", r.nextInt (3) == 0 ? 1.0f : 0.0f);  P.set (p + "_div", (float) (3 + r.nextInt (8)));
                P.set (p + "_delay", r.nextBool() ? 0.0f : between (r, 0.0f, 800.0f));  P.set (p + "_fade", r.nextBool() ? 0.0f : between (r, 0.0f, 1500.0f));
                P.set (p + "_retrig", r.nextInt (4) == 0 ? 0.0f : 1.0f);
            }
            for (int m = 0; m < numModSlots; ++m) { const String p = "mod" + String (m + 1);  P.set (p + "_src", 0.0f);  P.set (p + "_dst", 0.0f);  P.set (p + "_amt", 0.0f); }
            static const int srcs[] = { srcLfo1, srcLfo1, srcLfo2, srcModEnv, srcWheel, srcAfter, srcVel, srcKey, srcRandom };
            static const int dsts[] = { dstPitch, dstPan, dstOpA, dstOpA + 1, dstOpA + 2, dstOpA + 3, dstOpA + 4, dstOpA + 5, dstCut1, dstCut2, dstRes,
                                        dstBright, dstBright, dstFeedback, dstNoise, dstLfo1Rate, dstLfo2Rate, dstPitchA, dstPitchA + 1, dstPitchA + 2 };
            const int count = 2 + r.nextInt (3);
            for (int m = 0; m < count; ++m)
            {
                const String p = "mod" + String (m + 1);
                const int dst = pick (r, dsts);
                const float amt = dst == dstPitch ? between (r, -0.02f, 0.02f)                       // a quarter tone at most
                                : (dst >= dstPitchA && dst <= dstPitchF) ? between (r, -0.01f, 0.01f)
                                : (dst >= dstOpA && dst <= dstOpF) || dst == dstBright ? between (r, -0.3f, 0.6f) : between (r, -0.5f, 0.5f);
                P.set (p + "_src", (float) pick (r, srcs));  P.set (p + "_dst", (float) dst);  P.set (p + "_amt", amt);
            }
            break;
        }

        case secEffects:                                             // one to three effects, a space last; the other slots empty
        {
            for (int f = 0; f < numFx; ++f) { P.set ("fx" + String (f + 1) + "_type", (float) lyre::tEmpty);  P.set ("fx" + String (f + 1) + "_on", 1.0f);  P.set ("fx" + String (f + 1) + "_mix", 1.0f); }
            static const char* colour[] = { "chorus", "ensemble", "phaser", "flanger", "tremolo", "rotary", "sat", "tape", "overdrive", "comp" };
            static const char* echo[] = { "delay", "pingpong", "tapedelay", "slapback", "dubdelay" };
            static const char* space[] = { "room", "hall", "plate", "spring", "shimmer" };
            ValueList list;
            int slot = 0;
            if (r.nextInt (3) > 0) addEffect (list, slot++, String (pick (r, colour)) + ":" + String (between (r, 0.25f, 0.6f), 2));
            if (r.nextBool())      addEffect (list, slot++, String (pick (r, echo)) + ":" + String (between (r, 0.15f, 0.35f), 2));
            addEffect (list, slot, String (pick (r, space)) + ":" + String (between (r, 0.15f, 0.35f), 2));
            P.set (list);
            P.set ("fx_on", 1.0f);
            break;
        }
        default: return;
    }
    makePlayable (v, r);
    commit (v);
}

void NjProcessor::mutate (float amount, int64 seed)
{
    amount = jlimit (0.0f, 1.0f, amount);
    if (amount <= 0.0f) return;
    Random r (seed);
    Values v;
    readKnobs (v);
    const auto& d = paramDefs();
    static const StringArray keep { "volume", "tune", "bend", "glide", "poly", "unison", "transpose", "vmode" };   // the player's, not the sound's
    for (size_t i = 0; i < d.size(); ++i)
    {
        const auto& p = d[i];
        auto* prm = params[i];
        if (prm == nullptr || ! p.morphs || p.kind == ParamDef::toggle || p.kind == ParamDef::integer || keep.contains (p.id)) continue;
        if (p.kind == ParamDef::choice)
        {
            if (p.id.endsWith ("_wave") && r.nextFloat() < amount * 0.15f) v[i] = (float) r.nextInt (p.choices.size());
            continue;
        }
        if (p.id.endsWith ("_ratio"))                                // ratios step to a neighbour, so the sound stays in tune with itself
        {
            if (r.nextFloat() < amount * 0.5f)
            {
                const float x = v[i];
                const int how = r.nextInt (4);
                v[i] = jlimit (0.5f, 40.0f, how == 0 ? x * 2.0f : how == 1 ? x * 0.5f : how == 2 ? std::floor (x) + 1.0f : std::max (1.0f, std::ceil (x) - 1.0f));
            }
            continue;
        }
        if (std::abs (v[i]) < 1.0e-9f && std::abs (p.def) < 1.0e-9f && r.nextFloat() > amount * 0.1f) continue;   // what is off (a route, a mod amount, a pitch level) mostly stays off
        if ((p.unit == "ms" || p.unit == "Hz") && v[i] > 0.5f)       // times and frequencies by a factor: up to four times either way
        {
            v[i] = jlimit (jmax (p.lo, 0.5f), p.hi, v[i] * std::pow (2.0f, (r.nextFloat() * 2.0f - 1.0f) * amount * 2.0f));
            continue;
        }
        const float n = jlimit (0.0f, 1.0f, prm->convertTo0to1 (v[i]) + (r.nextFloat() * 2.0f - 1.0f) * amount * 0.5f);
        v[i] = prm->convertFrom0to1 (n);
    }
    makePlayable (v, r);
    commit (v);
}

// whatever was changed, it must still play: something on its way to the output, envelopes that open, a level that a modulator cannot take away
void NjProcessor::makePlayable (Values& v, Random&)
{
    Patch P { v };
    auto routes = [&P] (int to) { float m = 0;  for (int k = 0; k < numFm; ++k) if (P.on (k)) m = std::max (m, P.get (matrixId (k, to)));  return m; };
    int best = -1;  float bestOut = 0.0f;
    for (int k = 0; k < numFm; ++k) if (P.on (k) && P.get (opPrefix (k) + "_out") > bestOut) { best = k;  bestOut = P.get (opPrefix (k) + "_out"); }
    const bool viaZ = P.on (opZ) && P.get ("z_out") >= 0.25f && routes (opZ) >= 0.3f, viaX = P.on (opX) && P.get ("x_out") >= 0.25f && routes (opX) >= 0.3f;
    if (bestOut < 0.25f && ! viaX && ! viaZ)
    {
        best = best < 0 ? 0 : best;
        P.set (opPrefix (best) + "_on", 1.0f);  P.set (opPrefix (best) + "_out", 0.7f);
    }
    if (bestOut < 0.25f && viaZ && ! viaX)                           // Z is the way out: it must let something through
        for (int f : { 1, 2 }) P.set ("z_cut" + String (f), jlimit (150.0f, 12000.0f, P.get ("z_cut" + String (f))));
    const float attackScale = std::max (0.1f, P.get ("easy_attack"));
    for (int k = 0; k < numFm; ++k)
    {
        const String p = opPrefix (k), e = envPrefix (k);
        const bool feedsOut = P.on (k) && (P.get (p + "_out") >= 0.05f || (viaZ && P.get (matrixId (k, opZ)) >= 0.3f) || (viaX && P.get (matrixId (k, opX)) >= 0.3f));
        if (! feedsOut) continue;
        if (P.get (p + "_fixed") > 0.5f) P.set (p + "_hz", jlimit (30.0f, 8000.0f, P.get (p + "_hz")));
        else P.set (p + "_ratio", std::max (0.25f, P.get (p + "_ratio")));
        const int n = jlimit (2, envPoints, roundToInt (P.get (e + "_points"))), sus = jlimit (1, n - 1, roundToInt (P.get (e + "_sus")));
        float peak = 0.0f;
        for (int i = 1; i <= sus; ++i) peak = std::max (peak, P.get (e + "_l" + String (i)));
        if (peak < 0.3f) P.set (e + "_l1", 1.0f);
        P.set (e + "_t1", std::min (P.get (e + "_t1"), 3000.0f / attackScale));
        float fall = 0.0f;                                           // a sound that dies away needs time to be heard
        for (int i = 2; i <= sus; ++i) fall += P.get (e + "_t" + String (i));
        if (sus >= 2 && P.get (e + "_l" + String (sus)) < 0.1f && fall < 60.0f) P.set (e + "_t2", P.get (e + "_t2") + 60.0f - fall);
        P.set (p + "_vel", std::min (P.get (p + "_vel"), 0.9f));
        P.set (p + "_ksl", jlimit (-0.5f, 0.5f, P.get (p + "_ksl")));  P.set (p + "_ksr", jlimit (-0.5f, 0.5f, P.get (p + "_ksr")));
        for (int i = 0; i < numKeyPoints; ++i) P.set (keyCurveId (k, i), std::max (-12.0f, P.get (keyCurveId (k, i))));
    }
    for (int k = 0; k < numOps; ++k) P.set (matrixId (k, k), std::min (P.get (matrixId (k, k)), k < numFm ? 0.85f : 0.5f));
    for (int m = 0; m < numModSlots; ++m)                            // nothing that can pull the volume or an operator's level to nothing
    {
        const String p = "mod" + String (m + 1);
        const int dst = roundToInt (P.get (p + "_dst"));
        if (dst == dstAmp || (dst >= dstOpA && dst <= dstZ)) P.set (p + "_amt", std::max (-0.5f, P.get (p + "_amt")));
    }
}

void NjProcessor::commit (const Values& v)
{
    for (size_t i = 0; i < v.size() && i < params.size(); ++i)
        if (std::abs (v[i] - knob ((int) i)) > 1.0e-6f) setParam ((int) i, v[i]);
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
    StringArray map;                                                 // "cc=parameter id;..."
    for (size_t cc = 0; cc < ccMap.size(); ++cc)
        if (const int t = ccMap[cc].load(); t >= 0) map.add (String ((int) cc) + "=" + paramDefs()[(size_t) t].id);
    state.setProperty ("midiMap", map.joinIntoString (";"), nullptr);
    modMap.save (state);                                             // the MAP routes are saved with the project, not with presets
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
    modMap.load (tree);                                              // the MAP routes of the project (none saved: none)
    apvts.replaceState (tree);
    {
        const ScopedLock sl (lock);
        presetName = tree.getProperty ("presetName", "Init").toString();
        for (int c = 0; c < 4; ++c)
        {
            corners[(size_t) c].clear();
            const auto s = StringArray::fromTokens (tree.getProperty ("corner" + String (c)).toString(), ",", "");
            if (s.size() > 0 && s.size() <= (int) paramDefs().size())    // an older version's corner is shorter: the parameters added since keep their defaults
            {
                corners[(size_t) c] = defaultValues();
                for (int i = 0; i < s.size(); ++i) corners[(size_t) c][(size_t) i] = s[i].getFloatValue();
            }
        }
    }
    for (size_t cc = 0; cc < ccMap.size(); ++cc) { ccMap[cc].store (-1);  ccPending[cc].store (-1.0f); }
    for (auto& item : StringArray::fromTokens (tree.getProperty ("midiMap").toString(), ";", ""))
    {
        const int cc = item.upToFirstOccurrenceOf ("=", false, false).getIntValue(), index = paramIndex (item.fromFirstOccurrenceOf ("=", false, false));
        if (isPositiveAndBelow (cc, 128) && index >= 0) ccMap[(size_t) cc].store (index);
    }
    loading.store (false);
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

AudioProcessorEditor* NjProcessor::createEditor()    { return new NjEditor (*this); }

} // namespace skweepy::nj

AudioProcessor* JUCE_CALLTYPE createPluginFilter()    { return new skweepy::nj::NjProcessor(); }
