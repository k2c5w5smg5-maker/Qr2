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
                     waveType ("WAVE"), sampleType ("SAMPLE"), macrosType ("MACROS"), mapType ("MAP"),
                     idId ("id"), valueId ("value"), pointsId ("points"), nameId ("name"), dataId ("data"), truncatedId ("truncated"),
                     macroId ("macro"), paramId_ ("param"), depthId ("depth"),
                     scaleId ("editorScale"), viewId ("editorView"), versionId ("version");

    Identifier wavePointsId (int osc)   { return Identifier ("osc" + String (osc + 1)); }

    constexpr int numPeakColumns = 1000;
    constexpr int readChunk = 32768;
    constexpr double minSampleRate = 1000.0, maxSampleRateAllowed = 384000.0;

    // A recording read from a file or from a saved state: mono, at its own sample rate.
    struct Recording
    {
        std::vector<float> mono;
        double sampleRate = 0.0;
        bool truncated = false;
    };

    // Reads up to the first minute, in chunks (a long file at a high sample rate must not need a huge
    // temporary buffer), mixing stereo down to mono. If the two channels cancel each other out (one is
    // an inverted copy of the other) the louder channel is used on its own.
    Result readRecording (AudioFormatReader& reader, Recording& out)
    {
        if (reader.sampleRate < minSampleRate || reader.sampleRate > maxSampleRateAllowed
              || reader.lengthInSamples <= 0 || reader.numChannels == 0)
            return Result::fail ("This file contains no usable audio.");

        const int64 wanted = (int64) (EditorHost::maxSampleSeconds * reader.sampleRate);
        out.truncated = reader.lengthInSamples > wanted;
        const int length = (int) jmin (reader.lengthInSamples, wanted);
        const int channels = jmin (2, (int) reader.numChannels);
        out.sampleRate = reader.sampleRate;
        out.mono.assign ((size_t) length, 0.0f);

        AudioBuffer<float> chunk (channels, readChunk);
        double mixEnergy = 0.0, energy[2] = { 0.0, 0.0 };

        for (int done = 0; done < length; done += readChunk)
        {
            const int n = jmin (readChunk, length - done);
            if (! reader.read (&chunk, 0, n, done, true, channels > 1))
                return Result::fail ("Could not read the audio in this file.");

            for (int ch = 0; ch < channels; ++ch)
            {
                const float* in = chunk.getReadPointer (ch);
                for (int i = 0; i < n; ++i)
                {
                    out.mono[(size_t) (done + i)] += in[i] / (float) channels;
                    energy[ch] += (double) in[i] * in[i];
                }
            }
            for (int i = 0; i < n; ++i)
                mixEnergy += (double) out.mono[(size_t) (done + i)] * out.mono[(size_t) (done + i)];
        }

        if (channels > 1 && mixEnergy < 0.25 * jmax (energy[0], energy[1]))
        {
            const bool right = energy[1] > energy[0];
            AudioBuffer<float> single (1, readChunk);
            for (int done = 0; done < length; done += readChunk)
            {
                const int n = jmin (readChunk, length - done);
                if (! reader.read (&single, 0, n, done, ! right, right))
                    return Result::fail ("Could not read the audio in this file.");
                std::copy (single.getReadPointer (0), single.getReadPointer (0) + n, out.mono.begin() + done);
            }
        }

        // a damaged file can decode to NaN or huge values; the synth must never see them
        for (auto& v : out.mono)
            v = std::isfinite (v) ? jlimit (-1.0f, 1.0f, v) : 0.0f;

        return Result::ok();
    }

    Result readRecording (AudioFormatManager& formats, const File& file, Recording& out)
    {
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
            return Result::fail ("Could not open \"" + file.getFileName() + "\".\nUse a WAV, AIFF, FLAC or OGG file (MP3 works on macOS).");

        const auto result = readRecording (*reader, out);
        return result.failed() ? Result::fail ("\"" + file.getFileName() + "\": " + result.getErrorMessage()) : result;
    }

    // Compressed copy for saving with the project / a preset: FLAC where the sample rate allows it, else WAV.
    MemoryBlock compress (const std::vector<float>& mono, double sampleRate)
    {
        MemoryBlock out;
        const auto write = [&] (AudioFormat& format)
        {
            out.reset();
            auto stream = std::make_unique<MemoryOutputStream> (out, false);
            std::unique_ptr<AudioFormatWriter> writer (format.createWriterFor (stream.get(), sampleRate, 1u, 24, StringPairArray(), 5));
            if (writer == nullptr)
                return false;
            stream.release();                                       // the writer owns the stream now

            bool ok = true;
            for (size_t done = 0; ok && done < mono.size(); done += (size_t) readChunk)
            {
                const float* channel = mono.data() + done;
                ok = writer->writeFromFloatArrays (&channel, 1, (int) jmin ((size_t) readChunk, mono.size() - done));
            }
            writer.reset();                                         // flushes
            return ok && out.getSize() > 0;
        };

        FlacAudioFormat flac;
        WavAudioFormat wav;
        if (! write (flac) && ! write (wav))                       // FLAC only takes standard sample rates
            out.reset();
        return out;
    }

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
    int oscSpread[numOscillators] = {}, oscFm[numOscillators] = {};
    int pulseWidth, noiseLevel, octave, sampleRoot, sampleLoop, sampleStart, sampleEnd;
    int filterOn, filterType, cutoff, resonance, drive, keyTrack, breathCutoff, fltEnvAmount;
    int fltAttack, fltDecay, fltSustain, fltRelease, ampAttack, ampDecay, ampSustain, ampRelease;
    int breathSource, dynamics, breathCurve, breathSmooth, mpeMode, mpeBendRange;
    int glideMode, glide, bendRange, vibRate, vibDepth;
    int lfoOn, lfoShape, lfoRate, lfoSync, lfoRetrigger, lfoToCutoff, lfoToPitch, lfoToAmp, lfoToPw, lfoToFm;
    int fmAmount, fmRatio, grit, lfoDelay;
    int poly, modWheel, modToLfo, modToCutoff, modToFm;
    int grainOn, grainSize, grainDensity, grainSpray, grainPitch, grainScan;
    int opRatio[numFmOperators], opOffset[numFmOperators], opOut[numFmOperators], opAttack[numFmOperators], opDecay[numFmOperators],
        opSustain[numFmOperators], opRelease[numFmOperators], opBreath[numFmOperators], opKey[numFmOperators];
    int fmMatrix[numFmOperators][numFmOperators];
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
        if (k > 0) { ix->oscSpread[k] = find (oscParam (k, "Spread"));  ix->oscFm[k] = find (oscParam (k, "Fm")); }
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
    ix->lfoOn = find (id::lfoOn);                ix->lfoShape = find (id::lfoShape);        ix->lfoRate = find (id::lfoRate);
    ix->lfoSync = find (id::lfoSync);            ix->lfoRetrigger = find (id::lfoRetrigger);
    ix->lfoToCutoff = find (id::lfoToCutoff);    ix->lfoToPitch = find (id::lfoToPitch);
    ix->lfoToAmp = find (id::lfoToAmp);          ix->lfoToPw = find (id::lfoToPw);          ix->lfoToFm = find (id::lfoToFm);
    ix->fmAmount = find (id::fmAmount);          ix->fmRatio = find (id::fmRatio);          ix->grit = find (id::grit);
    ix->lfoDelay = find (id::lfoDelay);
    ix->poly = find (id::poly);  ix->modWheel = find (id::modWheel);  ix->modToLfo = find (id::modToLfo);
    ix->modToCutoff = find (id::modToCutoff);  ix->modToFm = find (id::modToFm);
    ix->grainOn = find (id::grainOn);            ix->grainSize = find (id::grainSize);      ix->grainDensity = find (id::grainDensity);
    ix->grainSpray = find (id::grainSpray);      ix->grainPitch = find (id::grainPitch);    ix->grainScan = find (id::grainScan);
    for (int k = 0; k < numFmOperators; ++k)
    {
        ix->opRatio[k] = find (opParam (k, "Ratio"));      ix->opOffset[k] = find (opParam (k, "Offset"));    ix->opOut[k] = find (opParam (k, "Out"));
        ix->opAttack[k] = find (opParam (k, "Attack"));    ix->opDecay[k] = find (opParam (k, "Decay"));      ix->opSustain[k] = find (opParam (k, "Sustain"));
        ix->opRelease[k] = find (opParam (k, "Release"));  ix->opBreath[k] = find (opParam (k, "Breath"));    ix->opKey[k] = find (opParam (k, "Key"));
        for (int to = 0; to < numFmOperators; ++to)
            ix->fmMatrix[k][to] = find (fmMatrixParam (k, to));
    }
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
        // oscillator 1 (the eye) is only a sampler; each angel is subtractive (its wave) or FM (its operator pair), switchable while playing
        if (k == 0)                           p.osc[k].wave = Wave::sample;
        else if (flag (ix->oscFm[k]))         p.osc[k].wave = Wave::fm;
        else                                  p.osc[k].wave = (Wave) jlimit (0, 4, choice (ix->oscWave[k]));
        p.osc[k].spread = k > 0 ? value (ix->oscSpread[k]) : 0.0f;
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
    p.lfoOn          = flag (ix->lfoOn);
    p.lfoShape       = (LfoShape) choice (ix->lfoShape);
    p.lfoRateHz      = value (ix->lfoRate);
    p.lfoSync        = choice (ix->lfoSync);
    p.lfoRetrigger   = flag (ix->lfoRetrigger);
    p.lfoToCutoff    = value (ix->lfoToCutoff);
    p.lfoToPitch     = value (ix->lfoToPitch);
    p.lfoToAmp       = value (ix->lfoToAmp);
    p.lfoToPw        = value (ix->lfoToPw);
    p.lfoToFm        = value (ix->lfoToFm);
    p.fmAmount       = value (ix->fmAmount);
    p.fmRatio        = value (ix->fmRatio);
    p.grit           = value (ix->grit);
    p.lfoDelayMs     = value (ix->lfoDelay);
    p.poly           = flag (ix->poly);
    p.modWheel       = value (ix->modWheel);
    p.modToLfo       = value (ix->modToLfo);
    p.modToCutoff    = value (ix->modToCutoff);
    p.modToFm        = value (ix->modToFm);
    p.grainOn        = flag (ix->grainOn);
    p.grainSizeMs    = value (ix->grainSize);
    p.grainDensity   = value (ix->grainDensity);
    p.grainSpray     = value (ix->grainSpray);
    p.grainPitch     = value (ix->grainPitch);
    p.grainScan      = value (ix->grainScan);
    for (int k = 0; k < numFmOperators; ++k)
    {
        auto& o = p.fm.op[k];
        o.ratio = value (ix->opRatio[k]);      o.offset = value (ix->opOffset[k]);    o.out = value (ix->opOut[k]);
        o.attack = value (ix->opAttack[k]);    o.decay = value (ix->opDecay[k]);      o.sustain = value (ix->opSustain[k]);
        o.release = value (ix->opRelease[k]);  o.breath = value (ix->opBreath[k]);    o.key = value (ix->opKey[k]);
        for (int to = 0; to < numFmOperators; ++to)
            p.fm.matrix[k][to] = value (ix->fmMatrix[k][to]);
    }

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
    {
        double bpm = 120.0, ppq = -1.0;                     // a tempo-synced LFO follows the host
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                    if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        engine.setTempo (bpm, ppq);
    }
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
    statusPlayhead.store (engine.samplePlayhead(), std::memory_order_relaxed);
    statusBreathDriven.store (engine.isBreathDriven(), std::memory_order_relaxed);
    statusBreathSource.store ((int) router.activeBreathSource(), std::memory_order_relaxed);
    statusMpe.store (router.mpeActive(), std::memory_order_relaxed);
    statusMod.store (engine.currentMod(), std::memory_order_relaxed);
    statusVoices.store (engine.soundingVoices(), std::memory_order_relaxed);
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
    s.samplePlayhead = statusPlayhead.load (std::memory_order_relaxed);
    s.modWheel = statusMod.load (std::memory_order_relaxed);
    s.voices = statusVoices.load (std::memory_order_relaxed);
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
void SkweepyProcessor::setParameterFromUi (const String& paramId, float realValue)
{
    if (auto* p = apvts.getParameter (paramId))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

Result SkweepyProcessor::loadWaveFromSample (int osc, const File& file, String& description)
{
    if (! isPositiveAndBelow (osc, numOscillators))
        return Result::fail ("No such oscillator.");

    Recording rec;
    if (const auto read = readRecording (formats, file, rec); read.failed())
        return read;

    WaveShape shape {};
    const auto found = extractCycle (rec.mono.data(), (int) rec.mono.size(), rec.sampleRate, shape.data(), numWavePoints);
    if (found.kind == CycleResult::Kind::silent)
        return Result::fail ("\"" + file.getFileName() + "\" is silent.");

    setCustomWave (osc, shape);
    setParameterFromUi (oscParam (osc, "Wave"), (float) (int) Wave::custom);
    setParameterFromUi (oscParam (osc, "On"), 1.0f);

    description = file.getFileNameWithoutExtension() + ": "
                + (found.kind == CycleResult::Kind::pitched ? String (roundToInt (found.hz)) + " Hz cycle" : String ("a slice (no clear pitch)"));
    contentChanged();
    return Result::ok();
}

// ---- the sampler: oscillator 1 plays a recording ------------------------------------------------------------
void SkweepyProcessor::setSampleInternal (std::unique_ptr<SampleData> data, SampleDisplay display, MemoryBlock compressed)
{
    const ScopedLock lock (contentLock);
    sampleDisplay = std::move (display);
    sampleFile = std::move (compressed);
    sampleHandoff.set (std::move (data));
}

Result SkweepyProcessor::loadSample (const File& file, String& description)
{
    Recording rec;
    if (const auto read = readRecording (formats, file, rec); read.failed())
        return read;

    float peak = 0.0f;
    for (float v : rec.mono)
        peak = jmax (peak, std::abs (v));
    if (! (peak > 1.0e-5f))
        return Result::fail ("\"" + file.getFileName() + "\" is silent.");

    // a clear pitch becomes the root note, so playing that note plays the recording as it was
    WaveShape unused {};
    const auto found = extractCycle (rec.mono.data(), (int) rec.mono.size(), rec.sampleRate, unused.data(), numWavePoints);
    const bool pitched = found.kind == CycleResult::Kind::pitched;
    const int rootNote = pitched ? jlimit (24, 96, roundToInt (69.0 + 12.0 * std::log2 ((double) found.hz / 440.0))) : 60;

    SampleDisplay display;
    display.name = file.getFileNameWithoutExtension();
    display.lengthSeconds = (double) rec.mono.size() / rec.sampleRate;
    display.truncated = rec.truncated;
    display.peaks.assign ((size_t) numPeakColumns, 0.0f);
    const auto length = (int64) rec.mono.size();
    for (int64 i = 0; i < length; ++i)
    {
        auto& column = display.peaks[(size_t) (i * numPeakColumns / length)];
        column = jmax (column, std::abs (rec.mono[(size_t) i]));
    }

    auto compressed = compress (rec.mono, rec.sampleRate);
    if (compressed.getSize() == 0)
        return Result::fail ("Could not store \"" + file.getFileName() + "\" (unusual sample rate).");

    auto data = std::make_unique<SampleData>();
    data->sampleRate = rec.sampleRate;
    data->data = std::move (rec.mono);

    description = display.name + " - " + String (display.lengthSeconds, 1) + " s"
                + (pitched ? ", root " + MidiMessage::getMidiNoteName (rootNote, true, true, 4) : String())
                + (rec.truncated ? " (the first minute)" : String());

    setSampleInternal (std::move (data), std::move (display), std::move (compressed));

    // play it straight away, from the whole recording
    setParameterFromUi (oscParam (0, "Wave"), (float) (int) Wave::sample);
    setParameterFromUi (oscParam (0, "On"), 1.0f);
    setParameterFromUi (id::sampleStart, 0.0f);
    setParameterFromUi (id::sampleEnd, 1.0f);
    setParameterFromUi (id::sampleRoot, (float) rootNote);

    contentChanged();
    return Result::ok();
}

void SkweepyProcessor::clearSample()
{
    setSampleInternal (nullptr, {}, {});
    setParameterFromUi (oscParam (0, "On"), 0.0f);                              // the eye is only a sampler: nothing left to play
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

    // the recording: restore it, or clear the sampler when the sound has none
    {
        const auto sample = sound.getChildWithName (sampleType);
        bool restored = false;

        if (const auto* bytes = sample[dataId].getBinaryData())
        {
            std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (std::make_unique<MemoryInputStream> (*bytes, true)));
            Recording rec;

            if (reader != nullptr && readRecording (*reader, rec).wasOk() && ! rec.mono.empty())
            {
                SampleDisplay display;
                display.name = sample[nameId].toString();
                display.lengthSeconds = (double) rec.mono.size() / rec.sampleRate;
                display.truncated = (bool) sample[truncatedId];
                display.peaks.assign ((size_t) numPeakColumns, 0.0f);
                const auto length = (int64) rec.mono.size();
                for (int64 i = 0; i < length; ++i)
                {
                    auto& column = display.peaks[(size_t) (i * numPeakColumns / length)];
                    column = jmax (column, std::abs (rec.mono[(size_t) i]));
                }

                auto data = std::make_unique<SampleData>();
                data->sampleRate = rec.sampleRate;
                data->data = std::move (rec.mono);
                setSampleInternal (std::move (data), std::move (display), *bytes);
                restored = true;
            }
        }

        if (! restored)
            setSampleInternal (nullptr, {}, {});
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
    {
        const int which = preset == nullptr ? 0 : (k == 2 && preset->drawnWaveOsc3 >= 0 ? preset->drawnWaveOsc3 : preset->drawnWave);
        wave.setProperty (wavePointsId (k), encodeWave (factoryWave (which)), nullptr);
    }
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
    // A project holds the settings (a few kilobytes) and, when the sampler is used, the recording as FLAC: up to
    // a minute at 96 kHz in 24 bit is some 10 MB, a worst case (noise) several times that. Anything bigger is not ours.
    if (data == nullptr || sizeInBytes <= 0 || (int64) sizeInBytes > (int64) 512 * 1024 * 1024)
        return;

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
