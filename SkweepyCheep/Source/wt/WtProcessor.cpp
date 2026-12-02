#include "WtProcessor.h"

#include "ui/WtEditor.h"

using namespace juce;

namespace skweepy::wt
{

namespace
{
    const char* presetExtension = ".skwt";
    File defaultUserFolder()
    {
       #if JUCE_MAC
        return File ("~/Library/Audio/Presets/Skweepy/Skweepy Wavetable");
       #elif JUCE_WINDOWS
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VST3 Presets/Skweepy/Skweepy Wavetable");
       #else
        return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Skweepy/Skweepy Wavetable/Presets");
       #endif
    }
}

WtProcessor::WtProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SKWEEPY_WAVETABLE", createLayout()),
      binding (apvts),
      factory (presets::factory())
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            apvts.addParameterListener (r->getParameterID(), this);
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
    engine.prepare (sampleRate);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    monoScratch.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
    reverbRunning = false;
}

void WtProcessor::reset()
{
    engine.reset();
    reverb.reset();
}

void WtProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn())                  engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())            engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())         engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())    engine.setAftertouch ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())         engine.setAftertouch ((float) m.getAfterTouchValue() / 127.0f);
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1)                   { cc1 = (float) v / 127.0f;  engine.setModWheel (std::max (cc1, binding.modWheelParam())); }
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

    binding.read (engine.params);
    engine.setModWheel (std::max (cc1, binding.modWheelParam()));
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
    }

    if ((int) monoScratch.size() < numSamples) monoScratch.resize ((size_t) numSamples);
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    int position = 0;                                       // render in slices so every MIDI message lands on its exact sample
    for (const auto meta : midi)
    {
        const int at = jlimit (position, numSamples, meta.samplePosition);
        if (at > position) { engine.render (left + position, right + position, at - position);  position = at; }
        handleMidi (meta.getMessage());
    }
    if (position < numSamples) engine.render (left + position, right + position, numSamples - position);
    midi.clear();

    const float wet = binding.reverbAmount();
    if (wet > 0.001f)
    {
        Reverb::Parameters rp;
        rp.roomSize = 0.62f;  rp.damping = 0.45f;  rp.width = 1.0f;
        rp.wetLevel = wet * 0.3f;  rp.dryLevel = 0.5f * (1.0f - wet * 0.25f);
        reverb.setParameters (rp);
        reverb.processStereo (left, right, numSamples);
        for (int i = 0; i < numSamples; ++i) { left[i] = softLimit (left[i]);  right[i] = softLimit (right[i]); }
        reverbRunning = true;
    }
    else if (reverbRunning) { reverb.reset();  reverbRunning = false; }

    statusLevel.store (engine.currentLevel(), std::memory_order_relaxed);
    statusMod.store (engine.modWheelNow(), std::memory_order_relaxed);
    statusVoices.store (engine.soundingVoices(), std::memory_order_relaxed);
    statusBass.store (engine.bassSounding(), std::memory_order_relaxed);
}

WtProcessor::Status WtProcessor::getStatus() const
{
    Status s;
    s.level = statusLevel.load (std::memory_order_relaxed);  s.mod = statusMod.load (std::memory_order_relaxed);
    s.voices = statusVoices.load (std::memory_order_relaxed);  s.bass = statusBass.load (std::memory_order_relaxed);
    return s;
}

AudioProcessorEditor* WtProcessor::createEditor()   { return new WtEditor (*this); }

// ---- presets ---------------------------------------------------------------------------------------------------------------------
void WtProcessor::applyValues (const std::vector<std::pair<String, float>>& values, const String& name)
{
    loading.store (true);
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (p); withId == nullptr || withId->paramID != "quality")
            p->setValueNotifyingHost (p->getDefaultValue());               // the quality is the user's setting, not the preset's: it stays
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id); p != nullptr && id != "quality")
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
    const auto xml = parseXML (getUserPresetFolder().getChildFile (name + presetExtension));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;
    loading.store (true);
    apvts.replaceState (ValueTree::fromXml (*xml));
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

// ---- state ------------------------------------------------------------------------------------------------------------------------
void WtProcessor::getStateInformation (MemoryBlock& dest)
{
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->setAttribute ("presetName", getCurrentPresetName());
    xml->setAttribute ("modified", modified.load() ? 1 : 0);
    copyXmlToBinary (*xml, dest);
}

void WtProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    loading.store (true);
    apvts.replaceState (ValueTree::fromXml (*xml));
    loading.store (false);
    { const ScopedLock sl (lock); presetName = xml->getStringAttribute ("presetName", "Init"); }
    modified.store (xml->getIntAttribute ("modified", 0) != 0);
    presetBroadcaster.sendChangeMessage();
}

} // namespace skweepy::wt
