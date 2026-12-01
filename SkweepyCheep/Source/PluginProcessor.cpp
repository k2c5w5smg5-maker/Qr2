#include "PluginProcessor.h"

#include "FactoryPresets.h"
#include "dsp/WaveFromSample.h"

#include "ui/SkweepyEditor.h"

using namespace juce;

namespace skweepy
{

namespace
{
    const Identifier stateType ("SKWEEPYSTATE"), soundType ("SOUND"), paramsType ("PARAMS"), paramType ("PARAM"),
                     waveType ("WAVE"), macrosType ("MACROS"), mapType ("MAP"),
                     idId ("id"), valueId ("value"), pointsId ("points"),
                     macroId ("macro"), paramId_ ("param"), depthId ("depth"),
                     scaleId ("editorScale"), viewId ("editorView"), versionId ("version");

    Identifier wavePointsId (int osc)   { return Identifier ("osc" + String (osc + 1)); }

    String encodeWave (const EditorHost::WaveShape& shape)
    {
        StringArray parts;
        for (float v : shape) parts.add (String (v, 4));
        return parts.joinIntoString (",");
    }

    bool decodeWave (const String& text, EditorHost::WaveShape& shape)
    {
        StringArray parts;
        parts.addTokens (text, ",", {});
        if (parts.size() != EditorHost::numWavePoints) return false;
        for (int i = 0; i < parts.size(); ++i)
        {
            const float v = parts[i].getFloatValue();
            shape[(size_t) i] = std::isfinite (v) ? jlimit (-1.0f, 1.0f, v) : 0.0f;   // a damaged file must not put NaN in the audio
        }
        return true;
    }
}

// Slot numbers of every parameter the audio thread reads, looked up once.
struct SkweepyProcessor::Index
{
    int oscOn[numOscillators], oscWave[numOscillators], oscLevel[numOscillators], oscSemis[numOscillators], oscDetune[numOscillators];
    int pulseWidth, noiseLevel, octave;
    int filterOn, filterType, cutoff, resonance, drive, keyTrack, breathCutoff, fltEnvAmount;
    int fltAttack, fltDecay, fltSustain, fltRelease, ampAttack, ampDecay, ampSustain, ampRelease;
    int breathSource, dynamics, breathCurve, breathSmooth, mpeMode, mpeBendRange;
    int glideMode, glide, bendRange, vibRate, vibDepth;
    int flangerOn, flangerRate, flangerDepth, flangerFeedback, flangerMix;
    int delayOn, delayTime, delayFeedback, delayMix, reverb, gain;
    int macro[numMacros];
};

SkweepyProcessor::SkweepyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, paramsType, createParameterLayout())
{
    formats.registerBasicFormats();

    for (auto& row : macroDepth)
        for (auto& d : row)
            d.store (0.0f);

    // every parameter becomes a slot, in declaration order
    for (auto* p : AudioProcessor::getParameters())
        if (auto* ranged = dynamic_cast<RangedAudioParameter*> (p))
        {
            Slot s;
            s.param = ranged;
            s.raw = apvts.getRawParameterValue (ranged->paramID);
            s.mappable = dynamic_cast<AudioParameterFloat*> (ranged) != nullptr && ! ranged->paramID.startsWith ("macro");
            slots.push_back (s);
            slotIds.add (ranged->paramID);
            apvts.addParameterListener (ranged->paramID, this);
        }
    jassert ((int) slots.size() <= maxSlots);

    ix = std::make_unique<Index>();
    const auto find = [this] (const String& paramId) { const int i = slotIndex (paramId); jassert (i >= 0); return i; };
    for (int k = 0; k < numOscillators; ++k)
    {
        ix->oscOn[k] = find (oscParam (k, "On"));        ix->oscWave[k] = find (oscParam (k, "Wave"));
        ix->oscLevel[k] = find (oscParam (k, "Level"));  ix->oscSemis[k] = find (oscParam (k, "Semis"));
        ix->oscDetune[k] = find (oscParam (k, "Detune"));
    }
    for (int m = 0; m < numMacros; ++m) ix->macro[m] = find (macroParam (m));
    ix->pulseWidth = find (id::pulseWidth);      ix->noiseLevel = find (id::noiseLevel);    ix->octave = find (id::octave);
    ix->filterOn = find (id::filterOn);          ix->filterType = find (id::filterType);    ix->cutoff = find (id::cutoff);
    ix->resonance = find (id::resonance);        ix->drive = find (id::drive);              ix->keyTrack = find (id::keyTrack);
    ix->breathCutoff = find (id::breathCutoff);  ix->fltEnvAmount = find (id::fltEnvAmount);
    ix->fltAttack = find (id::fltAttack);        ix->fltDecay = find (id::fltDecay);
    ix->fltSustain = find (id::fltSustain);      ix->fltRelease = find (id::fltRelease);
    ix->ampAttack = find (id::ampAttack);        ix->ampDecay = find (id::ampDecay);
    ix->ampSustain = find (id::ampSustain);      ix->ampRelease = find (id::ampRelease);
    ix->breathSource = find (id::breathSource);  ix->dynamics = find (id::dynamics);
    ix->breathCurve = find (id::breathCurve);    ix->breathSmooth = find (id::breathSmooth);
    ix->mpeMode = find (id::mpeMode);            ix->mpeBendRange = find (id::mpeBendRange);
    ix->glideMode = find (id::glideMode);        ix->glide = find (id::glide);              ix->bendRange = find (id::bendRange);
    ix->vibRate = find (id::vibRate);            ix->vibDepth = find (id::vibDepth);
    ix->flangerOn = find (id::flangerOn);        ix->flangerRate = find (id::flangerRate);  ix->flangerDepth = find (id::flangerDepth);
    ix->flangerFeedback = find (id::flangerFeedback);  ix->flangerMix = find (id::flangerMix);
    ix->delayOn = find (id::delayOn);            ix->delayTime = find (id::delayTime);
    ix->delayFeedback = find (id::delayFeedback); ix->delayMix = find (id::delayMix);
    ix->reverb = find (id::reverb);              ix->gain = find (id::gain);

    StringArray factoryNames;
    for (const auto& preset : factoryPresets()) factoryNames.add (preset.name);

    PresetManager::SoundIO io;
    io.capture = [this] { return captureSound(); };
    io.apply   = [this] (const ValueTree& sound) { applySound (sound); };
    io.factory = [this] (int index) { return makeFactorySound (index); };
    io.changed = [this] { contentBroadcaster.sendChangeMessage(); };
    presets = std::make_unique<PresetManager> (std::move (io), factoryNames);

    for (int k = 0; k < numOscillators; ++k)
        setWaveInternal (k, factoryWave (0));
}

SkweepyProcessor::~SkweepyProcessor()
{
    cancelPendingUpdate();
    for (const auto& paramId : slotIds)
        apvts.removeParameterListener (paramId, this);
}

bool SkweepyProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::mono() || out == AudioChannelSet::stereo();
}

void SkweepyProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    router.prepare (sampleRate);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    reverbRunning = false;
    monoScratch.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    keyboardState.reset();
}

// ---- parameters -> engine ---------------------------------------------------------
int SkweepyProcessor::slotIndex (const String& paramId) const
{
    return slotIds.indexOf (paramId);
}

float SkweepyProcessor::value (int slot) const
{
    const auto& s = slots[(size_t) slot];
    const float real = s.raw->load (std::memory_order_relaxed);
    if (! s.mappable)
        return real;

    float offset = 0.0f;
    bool driven = false;
    for (int m = 0; m < numMacros; ++m)
    {
        const float depth = macroDepth[(size_t) m][(size_t) slot].load (std::memory_order_relaxed);
        if (depth > 0.0f || depth < 0.0f)
        {
            offset += depth * slots[(size_t) ix->macro[m]].raw->load (std::memory_order_relaxed);
            driven = true;
        }
    }
    if (! driven)
        return real;

    const auto& range = s.param->getNormalisableRange();
    const float moved = jlimit (0.0f, 1.0f, range.convertTo0to1 (real) + offset);
    return range.snapToLegalValue (range.convertFrom0to1 (moved));
}

void SkweepyProcessor::updateEngineParameters()
{
    auto& p = engine.params;
    for (int k = 0; k < numOscillators; ++k)
    {
        p.osc[k].on     = flag (ix->oscOn[k]);
        p.osc[k].wave   = (Wave) choice (ix->oscWave[k]);
        p.osc[k].level  = value (ix->oscLevel[k]);
        p.osc[k].semis  = value (ix->oscSemis[k]);
        p.osc[k].detune = value (ix->oscDetune[k]);
    }
    p.pulseWidth  = value (ix->pulseWidth);
    p.noiseLevel  = value (ix->noiseLevel);
    p.octave      = roundToInt (value (ix->octave));

    p.filterOn        = flag (ix->filterOn);
    p.filterType      = (FilterType) choice (ix->filterType);
    p.cutoffHz        = value (ix->cutoff);
    p.resonance       = value (ix->resonance);
    p.drive           = value (ix->drive);
    p.keyTrack        = value (ix->keyTrack);
    p.breathToCutoff  = value (ix->breathCutoff);
    p.filterEnvAmount = value (ix->fltEnvAmount);

    p.fltAttack = value (ix->fltAttack);  p.fltDecay = value (ix->fltDecay);
    p.fltSustain = value (ix->fltSustain);  p.fltRelease = value (ix->fltRelease);
    p.ampAttack = value (ix->ampAttack);  p.ampDecay = value (ix->ampDecay);
    p.ampSustain = value (ix->ampSustain);  p.ampRelease = value (ix->ampRelease);

    p.dynamics       = (Dynamics) choice (ix->dynamics);
    p.breathCurve    = value (ix->breathCurve);
    p.breathSmoothMs = value (ix->breathSmooth);
    p.glideMode      = (GlideMode) choice (ix->glideMode);
    p.glideMs        = value (ix->glide);
    p.vibratoRateHz  = value (ix->vibRate);
    p.vibratoDepth   = value (ix->vibDepth);

    p.flangerOn = flag (ix->flangerOn);  p.flangerRate = value (ix->flangerRate);  p.flangerDepth = value (ix->flangerDepth);
    p.flangerFeedback = value (ix->flangerFeedback);  p.flangerMix = value (ix->flangerMix);
    p.delayOn = flag (ix->delayOn);  p.delayTimeMs = value (ix->delayTime);
    p.delayFeedback = value (ix->delayFeedback);  p.delayMix = value (ix->delayMix);
    p.gain = Decibels::decibelsToGain (value (ix->gain), -80.0f);

    routerSettings.breathSource = (BreathSource) choice (ix->breathSource);
    routerSettings.mpeMode      = (MpeMode) choice (ix->mpeMode);
    routerSettings.bendRange    = value (ix->bendRange);
    routerSettings.mpeBendRange = value (ix->mpeBendRange);
}

// ---- audio ------------------------------------------------------------------------------
void SkweepyProcessor::handleMidi (const MidiMessage& m)
{
    const auto* raw = m.getRawData();
    const int size = m.getRawDataSize();
    if (size < 1 || size > 3 || raw[0] >= 0xF0)
        return;
    router.handleMessage (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);
}

void SkweepyProcessor::consumeMidi (MidiBuffer& midi, int numSamples)
{
    keyboardState.processNextMidiBuffer (midi, 0, jmax (1, numSamples), true);
    router.applySettings (routerSettings, engine);
    for (const auto meta : midi)
        handleMidi (meta.getMessage());                     // note-offs in particular must never be lost
    router.flush (engine);
    router.advance (numSamples);
    midi.clear();
}

void SkweepyProcessor::reset()
{
    resetRequested.store (true);                           // may be called from any thread: handled in the next block
}

void SkweepyProcessor::processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    // keep following the player so nothing is stuck when the plug-in is switched back on
    updateEngineParameters();
    if (resetRequested.exchange (false))
        router.allNotesOff (engine);
    consumeMidi (midi, buffer.getNumSamples());
    buffer.clear();
}

void SkweepyProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (resetRequested.exchange (false))
        router.allNotesOff (engine);

    if (numChannels == 0 || numSamples == 0)
    {
        updateEngineParameters();
        consumeMidi (midi, numSamples);
        return;
    }

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);   // on-screen and computer-key notes join in

    updateEngineParameters();
    for (int k = 0; k < numOscillators; ++k)
        engine.setWavetable (k, wavetableHandoffs[(size_t) k].get());
    router.applySettings (routerSettings, engine);

    if ((int) monoScratch.size() < numSamples)
        monoScratch.resize ((size_t) numSamples);          // only if a host exceeds the block size it announced
    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : monoScratch.data();

    // Render in slices so every MIDI message (breath above all) lands on its exact sample.
    int position = 0;
    bool sawMidi = false;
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
        sawMidi = true;
    }
    router.flush (engine);
    if (position < numSamples)
    {
        engine.render (left + position, right + position, numSamples - position);
        router.advance (numSamples - position);
    }
    midi.clear();

    // reverb (skipped entirely while its knob is at zero)
    const float wet = value (ix->reverb);
    if (wet > 0.001f)
    {
        // juce::Reverb scales dry by 2 and wet by 3 internally, so 0.5 is unity for the dry path
        Reverb::Parameters rp;
        rp.roomSize = 0.62f;  rp.damping = 0.45f;  rp.width = 1.0f;
        rp.wetLevel = wet * 0.3f;  rp.dryLevel = 0.5f * (1.0f - wet * 0.25f);
        reverb.setParameters (rp);
        reverb.processStereo (left, right, numSamples);
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = softLimit (left[i]);          // dry + reverb can add up: keep the output inside +-1
            right[i] = softLimit (right[i]);
        }
        reverbRunning = true;
    }
    else if (reverbRunning)
    {
        reverb.reset();
        reverbRunning = false;
    }

    // scope + status for the editor
    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) w] = 0.5f * (left[i] + right[i]);
        w = (w + 1) & (scopeSize - 1);
    }
    scopeWrite.store (w, std::memory_order_release);

    statusLevel.store (engine.currentLevel(), std::memory_order_relaxed);
    statusBreathDriven.store (engine.isBreathDriven(), std::memory_order_relaxed);
    statusBreathSource.store ((int) router.activeBreathSource(), std::memory_order_relaxed);
    statusMpe.store (router.mpeActive(), std::memory_order_relaxed);
    if (sawMidi)
        midiActivity.store ((int) (0.5 * getSampleRate()), std::memory_order_relaxed);
    else if (midiActivity.load (std::memory_order_relaxed) > 0)
        midiActivity.fetch_sub (numSamples, std::memory_order_relaxed);

    if (numChannels == 1)
        for (int i = 0; i < numSamples; ++i)
            left[i] = 0.5f * (left[i] + right[i]);
    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);
}

// ---- editor ---------------------------------------------------------------------------------
AudioProcessorEditor* SkweepyProcessor::createEditor()
{
    return new SkweepyEditor (*this, *this);
}

EditorHost::Status SkweepyProcessor::getStatus() const
{
    static const char* const sourceNames[] = { "", "CC2", "CC11", "CC7", "CC1", "CC74", "Aftertouch", "CC20" };
    Status s;
    s.level = statusLevel.load (std::memory_order_relaxed);
    s.breathDriven = statusBreathDriven.load (std::memory_order_relaxed);
    s.breathSource = sourceNames[jlimit (0, 7, statusBreathSource.load (std::memory_order_relaxed))];
    s.mpeActive = statusMpe.load (std::memory_order_relaxed);
    s.midiActive = midiActivity.load (std::memory_order_relaxed) > 0;
    return s;
}

int SkweepyProcessor::readScope (float* dest, int maxSamples)
{
    const int count = jlimit (0, scopeSize / 4, maxSamples);
    const int search = scopeSize / 2;                               // look this far back for a trigger point
    const int end = scopeWrite.load (std::memory_order_acquire);
    const auto at = [this] (int i) { return scope[(size_t) (i & (scopeSize - 1))]; };

    // start at the most recent rising zero crossing that still leaves `count` samples after it
    int start = end - count;
    for (int i = end - count; i > end - count - search; --i)
        if (at (i - 1) < 0.0f && at (i) >= 0.0f) { start = i; break; }

    for (int i = 0; i < count; ++i)
        dest[i] = at (start + i);
    return count;
}

void SkweepyProcessor::contentChanged()
{
    presets->markModified();
    contentBroadcaster.sendChangeMessage();
    triggerAsyncUpdate();
}

void SkweepyProcessor::handleAsyncUpdate()
{
    // drawn waves and macro mappings are not parameters, so the host would not otherwise know
    // the project needs saving (coalesced: drawing calls this many times a second)
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

// ---- drawn waves (one per oscillator) ------------------------------------------------------------
EditorHost::WaveShape SkweepyProcessor::getCustomWave (int osc) const
{
    const ScopedLock lock (contentLock);
    return waveShapes[(size_t) jlimit (0, numOscillators - 1, osc)];
}

void SkweepyProcessor::setWaveInternal (int osc, const WaveShape& shape)
{
    if (! isPositiveAndBelow (osc, numOscillators))
        return;

    WaveShape clean = shape;
    for (auto& v : clean)
        v = std::isfinite (v) ? jlimit (-1.0f, 1.0f, v) : 0.0f;

    auto table = std::make_unique<Wavetable>();
    table->build (clean.data(), numWavePoints);
    const ScopedLock lock (contentLock);
    waveShapes[(size_t) osc] = clean;
    wavetableHandoffs[(size_t) osc].set (std::move (table));
}

void SkweepyProcessor::setCustomWave (int osc, const WaveShape& shape)
{
    setWaveInternal (osc, shape);
    presets->markModified();        // no broadcast: the editor that is drawing already shows it
    triggerAsyncUpdate();
}

// ---- a recording becomes an oscillator's wave ---------------------------------------------------
Result SkweepyProcessor::loadWaveFromSample (int osc, const File& file, String& description)
{
    if (! isPositiveAndBelow (osc, numOscillators))
        return Result::fail ("No such oscillator.");

    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return Result::fail ("Could not open \"" + file.getFileName() + "\".\nUse a WAV, AIFF, FLAC or OGG file (MP3 works on macOS).");
    if (reader->sampleRate < 1000.0 || reader->sampleRate > 768000.0 || reader->lengthInSamples <= 0 || reader->numChannels == 0)
        return Result::fail ("\"" + file.getFileName() + "\" contains no usable audio.");

    const int length = (int) jmin (reader->lengthInSamples, (int64) (maxSampleSeconds * reader->sampleRate));
    const int channels = jmin (2, (int) reader->numChannels);
    AudioBuffer<float> audio (channels, length);
    if (! reader->read (&audio, 0, length, 0, true, channels > 1))
        return Result::fail ("Could not read the audio in \"" + file.getFileName() + "\".");

    // mono mix; if the channels cancel each other out (one inverted), use the louder channel instead
    std::vector<float> mono ((size_t) length, 0.0f);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < length; ++i)
            mono[(size_t) i] += audio.getSample (ch, i) / (float) channels;
    if (channels > 1)
    {
        double mixEnergy = 0.0, e0 = 0.0, e1 = 0.0;
        for (int i = 0; i < length; ++i)
        {
            mixEnergy += (double) mono[(size_t) i] * mono[(size_t) i];
            e0 += (double) audio.getSample (0, i) * audio.getSample (0, i);
            e1 += (double) audio.getSample (1, i) * audio.getSample (1, i);
        }
        if (mixEnergy < 0.25 * jmax (e0, e1))
        {
            const int louder = e1 > e0 ? 1 : 0;
            for (int i = 0; i < length; ++i)
                mono[(size_t) i] = audio.getSample (louder, i);
        }
    }

    WaveShape shape {};
    const auto found = extractCycle (mono.data(), length, reader->sampleRate, shape.data(), numWavePoints);
    if (found.kind == CycleResult::Kind::silent)
        return Result::fail ("\"" + file.getFileName() + "\" is silent.");

    setCustomWave (osc, shape);

    const auto set = [this] (const String& paramId, float real)
    {
        auto* p = apvts.getParameter (paramId);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (real));
        p->endChangeGesture();
    };
    set (oscParam (osc, "Wave"), (float) (int) Wave::custom);
    set (oscParam (osc, "On"), 1.0f);

    description = file.getFileNameWithoutExtension() + ": "
                + (found.kind == CycleResult::Kind::pitched ? String (roundToInt (found.hz)) + " Hz cycle" : String ("a slice (no clear pitch)"));
    contentChanged();
    return Result::ok();
}

// ---- macros ----------------------------------------------------------------------------------------------
bool SkweepyProcessor::canMapToMacro (const String& paramId) const
{
    const int slot = slotIndex (paramId);
    return slot >= 0 && slots[(size_t) slot].mappable;
}

std::vector<EditorHost::MacroMapping> SkweepyProcessor::getMacroMappings() const
{
    const ScopedLock lock (contentLock);
    return mappings;
}

void SkweepyProcessor::rebuildMacroMatrix()           // call with contentLock held
{
    // build the new depths first, then store each once, so the audio thread never sees a cleared matrix
    std::array<std::array<float, maxSlots>, numMacros> fresh {};
    for (const auto& map : mappings)
    {
        const int slot = slotIndex (map.paramId);
        if (slot >= 0 && slot < maxSlots)
            fresh[(size_t) map.macro][(size_t) slot] = map.depth;
    }
    for (size_t m = 0; m < fresh.size(); ++m)
        for (size_t i = 0; i < fresh[m].size(); ++i)
            macroDepth[m][i].store (fresh[m][i], std::memory_order_relaxed);
}

void SkweepyProcessor::setMappingsInternal (const std::vector<MacroMapping>& incoming)
{
    const ScopedLock lock (contentLock);
    mappings.clear();
    for (const auto& map : incoming)
        if (isPositiveAndBelow (map.macro, numMacros) && canMapToMacro (map.paramId))
            mappings.push_back ({ map.macro, map.paramId, jlimit (-1.0f, 1.0f, map.depth) });
    rebuildMacroMatrix();
}

void SkweepyProcessor::addMacroMapping (int macro, const String& paramId)
{
    if (! isPositiveAndBelow (macro, numMacros) || ! canMapToMacro (paramId))
        return;

    // A fresh mapping sweeps from where the knob is now to the far end of its travel.
    const float position = slots[(size_t) slotIndex (paramId)].param->getValue();
    setMacroDepth (macro, paramId, position <= 0.5f ? 1.0f - position : -position);
}

void SkweepyProcessor::setMacroDepth (int macro, const String& paramId, float depth)
{
    if (! isPositiveAndBelow (macro, numMacros) || ! canMapToMacro (paramId))
        return;
    {
        const ScopedLock lock (contentLock);
        depth = jlimit (-1.0f, 1.0f, depth);
        bool found = false;
        for (auto& map : mappings)
            if (map.macro == macro && map.paramId == paramId) { map.depth = depth; found = true; }
        if (! found)
            mappings.push_back ({ macro, paramId, depth });
        rebuildMacroMatrix();
    }
    contentChanged();
}

void SkweepyProcessor::removeMacroMapping (int macro, const String& paramId)
{
    {
        const ScopedLock lock (contentLock);
        mappings.erase (std::remove_if (mappings.begin(), mappings.end(),
                                        [&] (const MacroMapping& m) { return m.macro == macro && m.paramId == paramId; }),
                        mappings.end());
        rebuildMacroMatrix();
    }
    contentChanged();
}

// ---- sounds (presets, A/B, project state) ---------------------------------------------------------------
ValueTree SkweepyProcessor::captureSound() const
{
    ValueTree sound (soundType);
    sound.appendChild (const_cast<AudioProcessorValueTreeState&> (apvts).copyState(), nullptr);

    const ScopedLock lock (contentLock);
    ValueTree wave (waveType);
    for (int k = 0; k < numOscillators; ++k)
        wave.setProperty (wavePointsId (k), encodeWave (waveShapes[(size_t) k]), nullptr);
    sound.appendChild (wave, nullptr);


    ValueTree macros (macrosType);
    for (const auto& map : mappings)
    {
        ValueTree entry (mapType);
        entry.setProperty (macroId, map.macro, nullptr);
        entry.setProperty (paramId_, map.paramId, nullptr);
        entry.setProperty (depthId, map.depth, nullptr);
        macros.appendChild (entry, nullptr);
    }
    sound.appendChild (macros, nullptr);
    return sound;
}

void SkweepyProcessor::applySound (const ValueTree& sound)
{
    if (! sound.hasType (soundType))
        return;

    // parameters: anything the sound does not mention goes back to its default
    auto params = sound.getChildWithName (paramsType).createCopy();
    if (! params.isValid())
        params = ValueTree (paramsType);
    for (int i = params.getNumChildren(); --i >= 0;)
    {
        auto entry = params.getChild (i);
        const int slot = slotIndex (entry[idId].toString());
        if (slot < 0)
            params.removeChild (i, nullptr);                // a parameter from an older version
        else if (! std::isfinite ((double) entry[valueId]))
            entry.setProperty (valueId, slots[(size_t) slot].param->convertFrom0to1 (slots[(size_t) slot].param->getDefaultValue()), nullptr);
    }
    for (const auto& slot : slots)
        if (! params.getChildWithProperty (idId, slot.param->paramID).isValid())
        {
            ValueTree entry (paramType);
            entry.setProperty (idId, slot.param->paramID, nullptr);
            entry.setProperty (valueId, slot.param->convertFrom0to1 (slot.param->getDefaultValue()), nullptr);
            params.appendChild (entry, nullptr);
        }
    apvts.replaceState (params);

    const auto waves = sound.getChildWithName (waveType);
    for (int k = 0; k < numOscillators; ++k)
    {
        WaveShape shape = factoryWave (0);
        if (! decodeWave (waves[wavePointsId (k)].toString(), shape))
            decodeWave (waves[pointsId].toString(), shape);       // older sounds kept one wave for all three
        setWaveInternal (k, shape);
    }

    std::vector<MacroMapping> incoming;
    for (const auto& entry : sound.getChildWithName (macrosType))
        incoming.push_back ({ (int) entry[macroId], entry[paramId_].toString(), (float) entry[depthId] });
    setMappingsInternal (incoming);

    contentBroadcaster.sendChangeMessage();
}

ValueTree SkweepyProcessor::makeFactorySound (int index) const
{
    const auto& all = factoryPresets();
    const FactoryPreset* preset = isPositiveAndBelow (index, (int) all.size()) ? &all[(size_t) index] : nullptr;

    ValueTree sound (soundType);
    ValueTree params (paramsType);
    if (preset != nullptr)
        for (const auto& [paramId, real] : preset->values)
        {
            jassert (slotIndex (paramId) >= 0);
            ValueTree entry (paramType);
            entry.setProperty (idId, String (paramId), nullptr);
            entry.setProperty (valueId, real, nullptr);
            params.appendChild (entry, nullptr);
        }
    sound.appendChild (params, nullptr);        // applySound fills in defaults for everything else

    ValueTree wave (waveType);
    for (int k = 0; k < numOscillators; ++k)
        wave.setProperty (wavePointsId (k), encodeWave (factoryWave (preset != nullptr ? preset->drawnWave : 0)), nullptr);
    sound.appendChild (wave, nullptr);

    ValueTree macros (macrosType);
    if (preset != nullptr)
        for (const auto& map : preset->macros)
        {
            ValueTree entry (mapType);
            entry.setProperty (macroId, map.macro, nullptr);
            entry.setProperty (paramId_, map.paramId, nullptr);
            entry.setProperty (depthId, map.depth, nullptr);
            macros.appendChild (entry, nullptr);
        }
    sound.appendChild (macros, nullptr);
    return sound;
}

void SkweepyProcessor::getStateInformation (MemoryBlock& destData)
{
    ValueTree state (stateType);
    state.setProperty (versionId, 1, nullptr);
    state.setProperty (scaleId, editorScale.load(), nullptr);
    state.setProperty (viewId, editorView.load(), nullptr);
    state.appendChild (captureSound(), nullptr);
    state.appendChild (presets->saveSession(), nullptr);

    MemoryOutputStream stream (destData, false);
    state.writeToStream (stream);
}

void SkweepyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0 || sizeInBytes > 16 * 1024 * 1024)
        return;                                             // our state is a few kilobytes: this is not ours

    ValueTree state;
    try
    {
        state = ValueTree::readFromData (data, (size_t) sizeInBytes);
    }
    catch (const std::exception&)
    {
        return;                                             // corrupt data can claim absurd sizes
    }
    if (! state.hasType (stateType))
        return;

    editorScale.store (jlimit (0.5f, 2.5f, (float) state.getProperty (scaleId, 1.0f)));
    editorView.store (jlimit (0, 1, (int) state.getProperty (viewId, (int) celestialView)));
    applySound (state.getChildWithName (soundType));
    presets->restoreSession (state.getChildWithName ("SESSION"));
}

} // namespace skweepy

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::SkweepyProcessor();
}
