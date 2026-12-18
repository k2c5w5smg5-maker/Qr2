#include "HybProcessor.h"

#include "ui/HybEditor.h"

#include <mutex>

using namespace juce;

namespace skweepy::hyb
{

namespace
{
    const char* presetExtension = ".mockingbird";
    const Identifier soundType ("SOUND");
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Mockingbird");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Mockingbird");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Mockingbird/Presets");
       #endif
    }

    // Mockingbird's own modulators as the MAP panel lists them: the movement inside the newest sounding note, in the order of
    // Engine::Modulator
    std::vector<skweepy::map::Source> mapSources()
    {
        return { { "Over Time", false }, { "Vibrato", true }, { "Amp Curve", false }, { "Pitch Curve", true } };
    }
}

// ---- the background analysis -------------------------------------------------------------------------------------------------
// One job per slot at most: a newer request replaces one still waiting, and one that finishes after a newer request is dropped.
class HybProcessor::Worker final : public Thread
{
public:
    explicit Worker (HybProcessor& p) : Thread ("Mockingbird analysis"), owner (p)   { startThread (Thread::Priority::low); }
    ~Worker() override                                    { signalThreadShouldExit(); wake.signal(); stopThread (4000); }

    struct Job { int slot = 0, serial = 0; bool markModified = true; Slot slotData; };
    void add (Job&& j)
    {
        { const ScopedLock sl (queueLock); jobs[(size_t) j.slot] = std::move (j); has[(size_t) j.slot] = true; }
        wake.signal();
    }
    bool idle() const                                     { const ScopedLock sl (queueLock); return ! has[0] && ! has[1] && ! running[0] && ! running[1]; }
    bool busy (int slot) const                            { const ScopedLock sl (queueLock); return has[(size_t) slot] || running[(size_t) slot]; }

    void run() override
    {
        while (! threadShouldExit())
        {
            Job job; bool got = false;
            {
                const ScopedLock sl (queueLock);
                for (int k = 0; k < 2 && ! got; ++k)
                    if (has[(size_t) k]) { job = std::move (jobs[(size_t) k]); has[(size_t) k] = false; running[(size_t) k] = true; got = true; }
            }
            if (! got) { wake.wait (200); continue; }
            auto& sd = job.slotData;
            auto analysis = analyse (sd.audio.data(), (int) sd.audio.size(), sd.rate, sd.name.toStdString());
            if (owner.serial[(size_t) job.slot].load() == job.serial)
            {
                if (analysis == nullptr || analysis->empty())
                {
                    { const ScopedLock sl (owner.lock); owner.lastError[(size_t) job.slot] = "Nothing in " + sd.name + " could be cut into cycles."; }
                    owner.loudness.log.error ("sound " + String (job.slot == 0 ? "A" : "B") + ": nothing in \"" + sd.name + "\" could be cut into cycles; the sound before it stays");
                    owner.soundBroadcaster.sendChangeMessage();
                }
                else { sd.analysis = std::move (analysis); owner.install (job.slot, std::move (sd), job.markModified); }
            }
            { const ScopedLock sl (queueLock); running[(size_t) job.slot] = false; }
            owner.purgeRetired();
        }
    }

private:
    HybProcessor& owner;
    CriticalSection queueLock;
    std::array<Job, 2> jobs;
    std::array<bool, 2> has { false, false }, running { false, false };
    WaitableEvent wake;
};

namespace
{
    // The six built-in sounds are analysed once per process and shared by every instance: choosing one is instant.
    std::shared_ptr<Analysis> builtInAnalysis (int index)
    {
        static std::mutex m;
        static std::array<std::shared_ptr<Analysis>, 16> cache;
        const std::lock_guard<std::mutex> g (m);
        auto& c = cache[(size_t) jlimit (0, 15, index)];
        if (c == nullptr)
        {
            const auto audio = makeBuiltIn (index);
            c = analyse (audio.data(), (int) audio.size(), builtInRate, builtInNames()[(size_t) index]);
        }
        return c;
    }
}

HybProcessor::HybProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_MOCKINGBIRD", createLayout()),
      modMap (*this, apvts, mapSources()),
      binding (apvts),
      factory (factoryPresets())
{
    loudness.attach (*this, apvts);
    formats.registerBasicFormats();
    worker = std::make_unique<Worker> (*this);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (! skweepy::LoudnessControl::isOwnId (r->getParameterID())) apvts.addParameterListener (r->getParameterID(), this);
    setBuiltIn (0, 5);                                   // Init: the organ's cycles ...
    setBuiltIn (1, 3);                                   // ... ready to borrow from the voice
    modified.store (false);
}

HybProcessor::~HybProcessor()
{
    worker.reset();                                      // first: it may still be installing a sound
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.removeParameterListener (r->getParameterID(), this);
}

bool HybProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void HybProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    polyMidi.prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
}

void HybProcessor::reset()
{
    engine.reset();
    polyMidi.reset();
}

void HybProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    blocksStarted.fetch_add (1);                         // before the sounds are read: see install()
    modMap.process (midi, numSamples);                   // MAP: what the player connected moves the values everything below reads
    binding.read (params);
    engine.setParams (params);
    const auto wind = binding.wind();                    // the Breath menu: Auto, Off or On
    engine.setBreathUsed (binding.breathUsed());
    polyMidi.begin (params.bendRange, binding.breathUsed(), engine);
    engine.setSounds (livePtr[0].load(), livePtr[1].load());

    // A wind controller plays one line (see midi/PolyMidi.h). Auto: from the moment its breath is found. On: always, and
    // the breath is expected before any has come, so it is silent until then. Never while MPE is on, and never on Off.
    bool windLine = false;
    auto followWind = [&]
    {
        windLine = wind == Binding::windOn ? ! polyMidi.mpeActive() : polyMidi.windPlaying();
        engine.setBreathExpected (wind == Binding::windOn && windLine);
        engine.setWindPlaying (windLine, polyMidi.lineNote());
    };
    // the line's notes, as one legato voice: a tongued note starts it, a slur moves it, the breath stopping lets it go
    auto playLine = [&]
    {
        for (int i = 0; i < polyMidi.numLineEvents(); ++i)
        {
            const auto e = polyMidi.lineEvent (i);
            if (! e.on) { engine.windNoteOff(); continue; }
            // A slur glides while the mouthpiece is bitten: harder = longer, up to a quarter of a second, or up to the Glide
            // knob if that is longer. With no bite it only glides if the preset does (Mono with a Glide time).
            float glideMs = 0.0f;
            if (params.mono && params.glideMs > 0.5f) glideMs = params.glideMs;
            else if (polyMidi.windGlideOn()) glideMs = polyMidi.windGlideAmount() * jmax (params.glideMs, Engine::windBiteGlideMs);
            engine.windNoteOn (e.note, e.velocity, e.legato, glideMs);
        }
    };
    followWind();

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    int position = 0;
    auto renderTo = [&] (int at)
    {
        if (at <= position) return;
        polyMidi.slice (at - position, engine);
        followWind();
        if (windLine) playLine();
        engine.render (left + position, right + position, at - position);
        position = at;
    };
    for (const auto meta : midi)
    {
        renderTo (jlimit (position, numSamples, meta.samplePosition));
        const auto m = meta.getMessage();
        {
            const auto* raw = m.getRawData();  const int size = m.getRawDataSize();
            if (size >= 1) polyMidi.handle (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);   // breath, MPE
        }
        followWind();
        if (windLine) playLine();                        // a wind controller: its notes come as the one line, not as keys
        else if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), m.getChannel() - 1);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        if (m.isPitchWheel()) { if (polyMidi.bendsEveryNote (m.getChannel() - 1)) engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f); }
        else if (m.isController())
        {
            const int cc = m.getControllerNumber();
            const float v = (float) m.getControllerValue() / 127.0f;
            if (cc == 1 || cc == 4) engine.setMod (v);               // mod wheel, or a wind controller's lip sensor
            else if (cc == 123 || cc == 120) engine.allNotesOff();
        }
    }
    renderTo (numSamples);
    midi.clear();
    for (int i = 0; i < Engine::numModulators; ++i) modMap.setSource (i, engine.modulatorNow (i));   // MAP: the newest note's movement, for the next block

    // big chords: above 0.8 the output bends over smoothly and never passes 1
    for (float* ch : { left, right })
        for (int i = 0; i < numSamples; ++i)
            if (const float a = std::abs (ch[i]); a > 0.8f)
                ch[i] = std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) * 5.0f), ch[i]);

    sLevel.store (engine.level(), std::memory_order_relaxed);
    sVoices.store (engine.numSounding(), std::memory_order_relaxed);
    sWind.store (engine.windPlaying(), std::memory_order_relaxed);
    sPosA.store (engine.positionA(), std::memory_order_relaxed);
    sPosB.store (engine.positionB(), std::memory_order_relaxed);
    {
        const auto b = engine.shownBlends();
        sTimbre.store (b.c < 0.0f ? -1.0f : 0.5f * (b.c + b.t), std::memory_order_relaxed);
        sMove.store (b.c < 0.0f ? -1.0f : 0.5f * (b.p + b.a), std::memory_order_relaxed);
        sCyc.store (b.c, std::memory_order_relaxed);
    }
    loudness.process (buffer);
    blocksDone.fetch_add (1);
}

HybProcessor::Status HybProcessor::getStatus() const
{
    return { sLevel.load (std::memory_order_relaxed), sPosA.load (std::memory_order_relaxed), sPosB.load (std::memory_order_relaxed),
             sTimbre.load (std::memory_order_relaxed), sMove.load (std::memory_order_relaxed), sCyc.load (std::memory_order_relaxed),
             sVoices.load (std::memory_order_relaxed), sWind.load (std::memory_order_relaxed) };
}

AudioProcessorEditor* HybProcessor::createEditor()   { return new HybEditor (*this); }

// ---- the sounds ----------------------------------------------------------------------------------------------------------------
// Called from the message thread or the analysis thread. The audio thread never waits for this.
void HybProcessor::install (int slot, Slot&& s, bool markModified)
{
    if (slot < 0 || slot > 1) return;
    {
        const ScopedLock sl (lock);
        auto old = std::move (slots[(size_t) slot].analysis);
        slots[(size_t) slot] = std::move (s);
        lastError[(size_t) slot] = {};
        livePtr[(size_t) slot].store (slots[(size_t) slot].analysis.get());
        // a block that started before this point may still be reading the old sound: keep it until that block is done
        if (old != nullptr) retired.push_back ({ std::move (old), blocksStarted.load() });
    }
    purgeRetired();
    if (markModified) modified.store (true);
    soundBroadcaster.sendChangeMessage();
}

void HybProcessor::purgeRetired()
{
    const ScopedLock sl (lock);
    const auto done = blocksDone.load();
    retired.erase (std::remove_if (retired.begin(), retired.end(), [done] (const Retired& r) { return done >= r.stamp; }), retired.end());
}

void HybProcessor::setBuiltIn (int slot, int index)
{
    if (slot < 0 || slot > 1) return;
    index = jlimit (0, (int) builtInNames().size() - 1, index);
    serial[(size_t) slot].fetch_add (1);                 // a file still being analysed for this slot is no longer wanted
    Slot s;
    s.name = builtInNames()[(size_t) index];
    s.builtIn = index;
    s.analysis = builtInAnalysis (index);
    install (slot, std::move (s), ! loading.load());
}

void HybProcessor::requestAnalysis (int slot, Slot&& s)
{
    if (slot < 0 || slot > 1) return;
    const int id = serial[(size_t) slot].fetch_add (1) + 1;
    { const ScopedLock sl (lock); lastError[(size_t) slot] = {}; }
    if (synchronous.load() || loading.load())            // tests, and a project being opened: the host expects the sound at once
    {
        s.analysis = analyse (s.audio.data(), (int) s.audio.size(), s.rate, s.name.toStdString());
        if (s.analysis == nullptr || s.analysis->empty())
        {
            { const ScopedLock sl (lock); lastError[(size_t) slot] = "Nothing in " + s.name + " could be cut into cycles."; }
            loudness.log.error ("sound " + String (slot == 0 ? "A" : "B") + ": nothing in \"" + s.name + "\" could be cut into cycles; the sound before it stays");
            soundBroadcaster.sendChangeMessage();
            return;
        }
        install (slot, std::move (s), ! loading.load());
        return;
    }
    worker->add ({ slot, id, ! loading.load(), std::move (s) });
    soundBroadcaster.sendChangeMessage();                // so the editor can show "analysing"
}

void HybProcessor::setRecording (int slot, const String& name, const float* mono, int numSamples, double sampleRate)
{
    Slot s;
    s.name = name;
    s.builtIn = -1;
    s.rate = sampleRate;
    s.audio.assign (mono, mono + jmax (0, jmin (numSamples, (int) (sampleRate * maxSeconds))));
    requestAnalysis (slot, std::move (s));
}

bool HybProcessor::isAnalysing (int slot) const     { return worker != nullptr && worker->busy (jlimit (0, 1, slot)); }
String HybProcessor::getLastError (int slot) const  { const ScopedLock sl (lock); return lastError[(size_t) jlimit (0, 1, slot)]; }

bool HybProcessor::waitForAnalysis (int timeoutMs)
{
    const auto end = Time::getMillisecondCounter() + (uint32) jmax (0, timeoutMs);
    while (! worker->idle())
    {
        if (Time::getMillisecondCounter() >= end) return false;
        Thread::sleep (2);
    }
    return true;
}

Result HybProcessor::loadFile (int slot, const File& file)
{
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr) return Result::fail ("Could not read " + file.getFileName() + " as audio.");
    const int length = (int) jmin ((int64) (reader->sampleRate * maxSeconds), reader->lengthInSamples);
    if (length < 256) return Result::fail (file.getFileName() + " is too short.");
    AudioBuffer<float> buffer ((int) reader->numChannels, length);
    reader->read (&buffer, 0, length, 0, true, true);
    std::vector<float> mono ((size_t) length, 0.0f);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < length; ++i) mono[(size_t) i] += buffer.getSample (ch, i) / (float) buffer.getNumChannels();
    // more than 48 kHz is more than the cycles keep: halve it (a two-sample average first)
    double rate = reader->sampleRate;
    while (rate > 50000.0)
    {
        std::vector<float> half (mono.size() / 2);
        for (size_t i = 0; i < half.size(); ++i) half[i] = 0.5f * (mono[2 * i] + mono[2 * i + 1]);
        mono.swap (half);
        rate *= 0.5;
    }
    float peak = 0.0f;
    for (float v : mono) peak = jmax (peak, std::abs (v));
    if (peak < 1.0e-4f) return Result::fail (file.getFileName() + " is silent.");
    setRecording (slot, file.getFileNameWithoutExtension(), mono.data(), (int) mono.size(), rate);
    if (const auto e = getLastError (slot); e.isNotEmpty()) return Result::fail (e);   // only known now when analysed at once
    return Result::ok();
}

std::shared_ptr<const Analysis> HybProcessor::getAnalysis (int slot) const
{
    const ScopedLock sl (lock);
    return slots[(size_t) jlimit (0, 1, slot)].analysis;
}

String HybProcessor::getSoundName (int slot) const     { const ScopedLock sl (lock); return slots[(size_t) jlimit (0, 1, slot)].name; }
int HybProcessor::getBuiltInIndex (int slot) const     { const ScopedLock sl (lock); return slots[(size_t) jlimit (0, 1, slot)].builtIn; }

// ---- presets -------------------------------------------------------------------------------------------------------------------
void HybProcessor::applyValues (const HybPreset* preset, const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    loading.store (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p); withId == nullptr || (withId->paramID != "breath" && withId->paramID != "breath_bright"))
            p->setValueNotifyingHost (p->getDefaultValue());               // the breath settings are the player's: they stay
    if (preset != nullptr)
        for (const auto& [id, value] : preset->values)
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
    setBuiltIn (0, preset != nullptr ? preset->soundA : 5);
    setBuiltIn (1, preset != nullptr ? preset->soundB : 3);
    loading.store (false);
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

void HybProcessor::loadFactoryPreset (int index)
{
    if (isPositiveAndBelow (index, (int) factory.size()))
        applyValues (&factory[(size_t) index], String (factory[(size_t) index].name));
}

void HybProcessor::initPatch()       { applyValues (nullptr, "Init"); }

File HybProcessor::getUserPresetFolder() const   { return userFolder != File() ? userFolder : defaultUserFolder(); }

StringArray HybProcessor::getUserPresetNames() const
{
    StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (File::findFiles, false, String ("*") + presetExtension))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

void HybProcessor::loadAdjacentPreset (int delta)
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

// the parameters plus the two sounds (a loaded recording travels with the project, as 16-bit audio)
ValueTree HybProcessor::fullState() const
{
    auto state = const_cast<AudioProcessorValueTreeState&> (apvts).copyState();
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild (i).hasType (soundType)) state.removeChild (i, nullptr);
    const ScopedLock sl (lock);
    for (int k = 0; k < 2; ++k)
    {
        const Slot& s = slots[(size_t) k];
        ValueTree t (soundType);
        t.setProperty ("slot", k, nullptr);
        t.setProperty ("name", s.name, nullptr);
        t.setProperty ("builtIn", s.builtIn, nullptr);
        if (s.builtIn < 0 && ! s.audio.empty())
        {
            MemoryBlock block (s.audio.size() * sizeof (int16));
            auto* d = static_cast<int16*> (block.getData());
            for (size_t i = 0; i < s.audio.size(); ++i) d[i] = (int16) roundToInt (jlimit (-1.0f, 1.0f, s.audio[i]) * 32767.0f);
            t.setProperty ("rate", s.rate, nullptr);
            t.setProperty ("audio", block.toBase64Encoding(), nullptr);
        }
        state.appendChild (t, nullptr);
    }
    return state;
}

void HybProcessor::restore (const ValueTree& stateIn)
{
    auto state = stateIn.createCopy();
    loading.store (true);
    std::array<bool, 2> found { false, false };
    for (int i = state.getNumChildren(); --i >= 0;)
    {
        const auto t = state.getChild (i);
        if (! t.hasType (soundType)) continue;
        const int k = (int) t.getProperty ("slot", 0);
        if (k >= 0 && k <= 1 && ! found[(size_t) k])
        {
            const int builtIn = (int) t.getProperty ("builtIn", 0);
            MemoryBlock block;
            if (builtIn < 0 && block.fromBase64Encoding (t.getProperty ("audio").toString()) && block.getSize() >= 512)
            {
                const auto* d = static_cast<const int16*> (block.getData());
                std::vector<float> audio (block.getSize() / sizeof (int16));
                for (size_t n = 0; n < audio.size(); ++n) audio[n] = (float) d[n] / 32767.0f;
                setRecording (k, t.getProperty ("name").toString(), audio.data(), (int) audio.size(), jlimit (4000.0, 96000.0, (double) t.getProperty ("rate", 44100.0)));
            }
            else setBuiltIn (k, jmax (0, builtIn));
            found[(size_t) k] = true;
        }
        state.removeChild (i, nullptr);
    }
    if (state.isValid() && state.getNumChildren() > 0)
    {
        bool hasAdv = false;
        for (const auto& c : state) if (c.getProperty ("id").toString() == "blend_adv") hasAdv = true;
        if (! hasAdv)                                     // saved before Blend existed: it blended each part on its own
        {
            ValueTree p ("PARAM");
            p.setProperty ("id", "blend_adv", nullptr);
            p.setProperty ("value", 1.0f, nullptr);
            state.appendChild (p, nullptr);
        }
    }
    apvts.replaceState (state);
    loading.store (false);
}

bool HybProcessor::loadUserPreset (const String& name)
{
    const skweepy::LoudnessControl::Keep keepLoudness (apvts);     // the loudness settings are the player's, not the preset's
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    restore (ValueTree::fromXml (*xml));
    { const ScopedLock sl (lock); presetName = name; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return true;
}

Result HybProcessor::saveUserPreset (const String& name)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty()) return Result::fail ("Give the preset a name.");
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return Result::fail ("Could not create " + folder.getFullPathName());
    const auto xml = fullState().createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (cleaned + presetExtension))) return Result::fail ("Could not write the preset.");
    { const ScopedLock sl (lock); presetName = cleaned; }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
    return Result::ok();
}

bool HybProcessor::deleteUserPreset (const String& name)
{
    const auto f = getUserPresetFolder().getChildFile (name + presetExtension);
    if (! f.existsAsFile() || ! f.deleteFile()) return false;
    modified.store (true);
    presetBroadcaster.sendChangeMessage();
    return true;
}

// ---- project state ---------------------------------------------------------------------------------------------------------------
void HybProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = fullState();
    modMap.save (state);                                 // the MAP routes are saved with the project, not with presets
    state.setProperty ("presetName", getCurrentPresetName(), nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void HybProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        { loudness.log.error ("could not read the saved project state (" + juce::String (size) + " bytes): not this plug-in's data, or damaged; the settings were left as they were");  return; }
    const auto state = ValueTree::fromXml (*xml);
    modMap.load (state);                                 // the MAP routes of the project (none saved: none); taken out of the tree before it becomes the parameters' state
    restore (state);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::hyb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::hyb::HybProcessor();
}
