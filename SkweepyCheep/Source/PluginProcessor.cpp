#include "PluginProcessor.h"

#include "FactoryPresets.h"

#include "ui/SkweepyEditor.h"

using namespace juce;

namespace skweepy
{

namespace
{
    const Identifier stateType ("SKWEEPYSTATE"), soundType ("SOUND"), paramsType ("PARAMS"), paramType ("PARAM"),
                     waveType ("WAVE"), sampleType ("SAMPLE"), macrosType ("MACROS"), mapType ("MAP"),
                     idId ("id"), valueId ("value"), pointsId ("points"), nameId ("name"), dataId ("data"),
                     truncatedId ("truncated"), macroId ("macro"), paramId_ ("param"), depthId ("depth"),
                     scaleId ("editorScale"), versionId ("version");

    constexpr int numPeakColumns = 480;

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
            shape[(size_t) i] = jlimit (-1.0f, 1.0f, parts[i].getFloatValue());
        return true;
    }
}

// Slot numbers of every parameter the audio thread reads, looked up once.
struct SkweepyProcessor::Index
{
    int oscOn[numOscillators], oscWave[numOscillators], oscLevel[numOscillators], oscSemis[numOscillators], oscDetune[numOscillators];
    int pulseWidth, noiseLevel, octave, sampleRoot, sampleLoop, sampleStart, sampleEnd;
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
    ix->sampleRoot = find (id::sampleRoot);      ix->sampleLoop = find (id::sampleLoop);
    ix->sampleStart = find (id::sampleStart);    ix->sampleEnd = find (id::sampleEnd);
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
    p.sampleRoot  = value (ix->sampleRoot);
    p.sampleLoop  = flag (ix->sampleLoop);
    p.sampleStart = value (ix->sampleStart);
    p.sampleEnd   = value (ix->sampleEnd);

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

void SkweepyProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0 || numSamples == 0)
        return;

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);   // on-screen and computer-key notes join in

    updateEngineParameters();
    for (int k = 0; k < numOscillators; ++k)
        engine.setWavetable (k, wavetableHandoffs[(size_t) k].get());
    engine.setSample (sampleHandoff.get());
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
            engine.render (left + position, right + position, at - position);
            router.advance (at - position);
            position = at;
        }
        handleMidi (meta.getMessage());
        sawMidi = true;
    }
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
    static const char* const sourceNames[] = { "", "CC2", "CC11", "CC7", "CC1", "CC74", "Aftertouch" };
    Status s;
    s.level = statusLevel.load (std::memory_order_relaxed);
    s.breathDriven = statusBreathDriven.load (std::memory_order_relaxed);
    s.breathSource = sourceNames[jlimit (0, 6, statusBreathSource.load (std::memory_order_relaxed))];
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

    auto table = std::make_unique<Wavetable>();
    table->build (shape.data(), numWavePoints);
    const ScopedLock lock (contentLock);
    waveShapes[(size_t) osc] = shape;
    wavetableHandoffs[(size_t) osc].set (std::move (table));
}

void SkweepyProcessor::setCustomWave (int osc, const WaveShape& shape)
{
    setWaveInternal (osc, shape);
    presets->markModified();        // no broadcast: the editor that is drawing already shows it
}

// ---- sample -------------------------------------------------------------------------------------------
Result SkweepyProcessor::setSampleFromReader (AudioFormatReader& reader, const String& name)
{
    if (reader.sampleRate <= 0.0 || reader.lengthInSamples <= 0 || reader.numChannels == 0)
        return Result::fail ("That file contains no audio.");

    const int64 maxLength = (int64) (SampleData::maxSeconds * reader.sampleRate);
    const bool truncated = reader.lengthInSamples > maxLength;
    const int length = (int) jmin (reader.lengthInSamples, maxLength);

    AudioBuffer<float> audio ((int) reader.numChannels, length);
    if (! reader.read (&audio, 0, length, 0, true, true))
        return Result::fail ("Could not read the audio in that file.");

    auto sample = std::make_unique<SampleData>();
    sample->sampleRate = reader.sampleRate;
    sample->data.resize ((size_t) length);
    const float channelGain = 1.0f / (float) audio.getNumChannels();
    for (int i = 0; i < length; ++i)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < audio.getNumChannels(); ++ch) sum += audio.getSample (ch, i);
        sample->data[(size_t) i] = sum * channelGain;               // the voice is mono
    }

    SampleDisplay display;
    display.name = name;
    display.lengthSeconds = (double) length / reader.sampleRate;
    display.truncated = truncated;
    display.peaks.assign ((size_t) numPeakColumns, 0.0f);
    for (int i = 0; i < length; ++i)
    {
        auto& column = display.peaks[(size_t) ((int64) i * numPeakColumns / length)];
        column = jmax (column, std::abs (sample->data[(size_t) i]));
    }

    // Keep a compressed copy so projects and presets carry their sample with them.
    MemoryBlock file;
    {
        AudioBuffer<float> mono (1, length);
        mono.copyFrom (0, 0, sample->data.data(), length);
        const auto write = [&] (AudioFormat& format, int bits)
        {
            file.reset();
            auto stream = std::make_unique<MemoryOutputStream> (file, false);
            std::unique_ptr<AudioFormatWriter> writer (format.createWriterFor (stream.get(), reader.sampleRate, 1u, bits, StringPairArray(), 5));
            if (writer == nullptr) return false;
            stream.release();                                       // the writer owns the stream now
            const bool ok = writer->writeFromAudioSampleBuffer (mono, 0, length);
            writer.reset();                                         // flushes
            return ok && file.getSize() > 0;
        };
        FlacAudioFormat flac;
        WavAudioFormat wav;
        if (! write (flac, 24) && ! write (wav, 24))               // FLAC only takes standard sample rates
            return Result::fail ("Could not store that sample (unusual sample rate).");
    }

    {
        const ScopedLock lock (contentLock);
        sampleDisplay = std::move (display);
        sampleFile = std::move (file);
        sampleHandoff.set (std::move (sample));
    }
    return Result::ok();
}

Result SkweepyProcessor::loadSample (const File& file)
{
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return Result::fail ("Could not open \"" + file.getFileName() + "\".\nUse a WAV, AIFF, FLAC or OGG file (MP3 works on macOS).");

    const auto result = setSampleFromReader (*reader, file.getFileNameWithoutExtension());
    if (result.failed())
        return result;

    // Make it audible straight away: if no oscillator is set to Sample, switch oscillator 1 over.
    bool inUse = false;
    for (int k = 0; k < numOscillators; ++k)
        inUse = inUse || (flag (ix->oscOn[k]) && choice (ix->oscWave[k]) == (int) Wave::sample);
    if (! inUse)
    {
        const auto set = [this] (int slot, float real)
        {
            auto* p = slots[(size_t) slot].param;
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (real));
            p->endChangeGesture();
        };
        set (ix->oscWave[0], (float) (int) Wave::sample);
        set (ix->oscOn[0], 1.0f);
    }

    contentChanged();
    return Result::ok();
}

void SkweepyProcessor::clearSample()
{
    {
        const ScopedLock lock (contentLock);
        sampleDisplay = {};
        sampleFile.reset();
        sampleHandoff.set (nullptr);
    }
    contentChanged();
}

EditorHost::SampleDisplay SkweepyProcessor::getSampleDisplay() const
{
    const ScopedLock lock (contentLock);
    return sampleDisplay;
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
    for (auto& row : macroDepth)
        for (auto& d : row)
            d.store (0.0f, std::memory_order_relaxed);
    for (const auto& map : mappings)
    {
        const int slot = slotIndex (map.paramId);
        if (slot >= 0)
            macroDepth[(size_t) map.macro][(size_t) slot].store (map.depth, std::memory_order_relaxed);
    }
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

    if (sampleDisplay.isLoaded() && sampleFile.getSize() > 0)
    {
        ValueTree sample (sampleType);
        sample.setProperty (nameId, sampleDisplay.name, nullptr);
        sample.setProperty (truncatedId, sampleDisplay.truncated, nullptr);
        sample.setProperty (dataId, sampleFile, nullptr);
        sound.appendChild (sample, nullptr);
    }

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

    bool sampleRestored = false;
    const auto sample = sound.getChildWithName (sampleType);
    if (const auto* data = sample[dataId].getBinaryData())
    {
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (std::make_unique<MemoryInputStream> (*data, true)));
        if (reader != nullptr && setSampleFromReader (*reader, sample[nameId].toString()).wasOk())
        {
            const ScopedLock lock (contentLock);
            sampleDisplay.truncated = (bool) sample[truncatedId];
            sampleRestored = true;
        }
    }
    if (! sampleRestored)
    {
        const ScopedLock lock (contentLock);
        sampleDisplay = {};
        sampleFile.reset();
        sampleHandoff.set (nullptr);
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
    state.appendChild (captureSound(), nullptr);
    state.appendChild (presets->saveSession(), nullptr);

    MemoryOutputStream stream (destData, false);
    state.writeToStream (stream);
}

void SkweepyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto state = ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! state.hasType (stateType))
        return;

    editorScale.store (jlimit (0.5f, 2.5f, (float) state.getProperty (scaleId, 1.0f)));
    applySound (state.getChildWithName (soundType));
    presets->restoreSession (state.getChildWithName ("SESSION"));
}

} // namespace skweepy

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::SkweepyProcessor();
}
