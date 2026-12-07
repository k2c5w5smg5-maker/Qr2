#include "HybProcessor.h"

#include "ui/HybEditor.h"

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
}

HybProcessor::HybProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_MOCKINGBIRD", createLayout()),
      binding (apvts),
      factory (factoryPresets())
{
    formats.registerBasicFormats();
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.addParameterListener (r->getParameterID(), this);
    setBuiltIn (0, 6);                                   // Init: the analog saw ...
    setBuiltIn (1, 8);                                   // ... wobbling toward the growl
    modified.store (false);
}

HybProcessor::~HybProcessor()
{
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
    const SpinLock::ScopedLockType sl (audioLock);
    engine.prepare (sampleRate);
    polyMidi.prepare (sampleRate);
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
}

void HybProcessor::reset()
{
    const SpinLock::ScopedLockType sl (audioLock);
    engine.reset();
    polyMidi.reset();
}

void HybProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    const SpinLock::ScopedTryLockType sl (audioLock);    // held only while a new sound is being swapped in
    if (! sl.isLocked()) { midi.clear(); return; }

    binding.read (params);
    engine.setParams (params);
    engine.setBreathUsed (binding.breathUsed());
    polyMidi.begin (params.bendRange, binding.breathUsed(), engine);
    engine.setSounds (live[0].get(), live[1].get());
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
            if (const auto b = pos->getBpm()) engine.setTempo (*b);

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    int position = 0;
    auto renderTo = [&] (int at)
    {
        if (at > position) { polyMidi.slice (at - position, engine); engine.render (left + position, right + position, at - position); position = at; }
    };
    for (const auto meta : midi)
    {
        renderTo (jlimit (position, numSamples, meta.samplePosition));
        const auto m = meta.getMessage();
        {
            const auto* raw = m.getRawData();  const int size = m.getRawDataSize();
            if (size >= 1) polyMidi.handle (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);   // breath, MPE
        }
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), m.getChannel() - 1);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) { if (polyMidi.bendsEveryNote (m.getChannel() - 1)) engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f); }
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

    // big chords: above 0.75 the output bends over smoothly and never passes 0.97
    for (float* ch : { left, right })
        for (int i = 0; i < numSamples; ++i)
            if (const float a = std::abs (ch[i]); a > 0.75f)
                ch[i] = std::copysign (0.75f + 0.22f * std::tanh ((a - 0.75f) * 4.5f), ch[i]);

    sLevel.store (engine.level(), std::memory_order_relaxed);
    sPosA.store (engine.positionA(), std::memory_order_relaxed);
    sPosB.store (engine.positionB(), std::memory_order_relaxed);
    sWobble.store (engine.wobbleNow(), std::memory_order_relaxed);
    sBreathFound.store (polyMidi.breathFound(), std::memory_order_relaxed);
    sMpe.store (polyMidi.mpeActive(), std::memory_order_relaxed);
}

HybProcessor::Status HybProcessor::getStatus() const
{
    return { sLevel.load (std::memory_order_relaxed), sPosA.load (std::memory_order_relaxed), sPosB.load (std::memory_order_relaxed), sWobble.load (std::memory_order_relaxed),
             sBreathFound.load (std::memory_order_relaxed), sMpe.load (std::memory_order_relaxed) };
}

AudioProcessorEditor* HybProcessor::createEditor()   { return new HybEditor (*this); }

// ---- the sounds ----------------------------------------------------------------------------------------------------------------
void HybProcessor::install (int slot, Slot&& s)
{
    if (slot < 0 || slot > 1) return;
    std::shared_ptr<Analysis> old;
    {
        const ScopedLock sl (lock);
        slots[(size_t) slot] = std::move (s);
        const SpinLock::ScopedLockType al (audioLock);
        old = std::move (live[(size_t) slot]);
        live[(size_t) slot] = slots[(size_t) slot].analysis;
    }
    if (! loading.load()) modified.store (true);
    soundBroadcaster.sendChangeMessage();
}

void HybProcessor::setBuiltIn (int slot, int index)
{
    index = jlimit (0, (int) builtInNames().size() - 1, index);
    const auto audio = makeBuiltIn (index);
    Slot s;
    s.name = builtInNames()[(size_t) index];
    s.builtIn = index;
    s.analysis = analyse (audio.data(), (int) audio.size(), builtInRate, s.name.toStdString());
    install (slot, std::move (s));
}

void HybProcessor::setRecording (int slot, const String& name, const float* mono, int numSamples, double sampleRate)
{
    Slot s;
    s.name = name;
    s.builtIn = -1;
    s.rate = sampleRate;
    s.audio.assign (mono, mono + jmin (numSamples, (int) (sampleRate * maxSeconds)));
    s.analysis = analyse (s.audio.data(), (int) s.audio.size(), sampleRate, name.toStdString());
    install (slot, std::move (s));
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
    if (getAnalysis (slot) == nullptr || getAnalysis (slot)->empty()) return Result::fail ("Nothing in " + file.getFileName() + " could be cut into cycles.");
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
    loading.store (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p); withId == nullptr || withId->paramID != "breath")
            p->setValueNotifyingHost (p->getDefaultValue());               // the breath setting is the player's: it stays
    if (preset != nullptr)
        for (const auto& [id, value] : preset->values)
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
    setBuiltIn (0, preset != nullptr ? preset->soundA : 6);
    setBuiltIn (1, preset != nullptr ? preset->soundB : 8);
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
    apvts.replaceState (state);
    loading.store (false);
}

bool HybProcessor::loadUserPreset (const String& name)
{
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
    state.setProperty ("presetName", getCurrentPresetName(), nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void HybProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    restore (ValueTree::fromXml (*xml));
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (false);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::hyb

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::hyb::HybProcessor();
}
