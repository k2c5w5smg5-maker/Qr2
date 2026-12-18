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
                     waveType ("WAVE"), macrosType ("MACROS"), mapType ("MAP"), envelopesType ("ENVELOPES"),
                     idId ("id"), valueId ("value"), pointsId ("points"),
                     macroId ("macro"), paramId_ ("param"), depthId ("depth"),
                     scaleId ("editorScale"), versionId ("version");

    Identifier wavePointsId (int osc)   { return Identifier ("osc" + String (osc + 1)); }
    Identifier envelopeId (int osc, int env) { return Identifier ("osc" + String (osc + 1) + "env" + String (env + 1)); }

    using EnvelopeBank = std::array<std::array<EnvShape, numEnvelopes>, numOscillators>;

    // The envelopes of a sound made before the grid envelopes: the old filter envelope (an ADSR) becomes every
    // oscillator's envelope 1 (to Cutoff, at the old Filter Env Amount), and with Wave Sweep set it also drives the
    // tongue's envelope 2 (to Position, by the sweep). `legacy` reads an old parameter (or gives its default);
    // `setParam` stores a parameter value of the converted sound.
    EnvelopeBank convertLegacyEnvelopes (const std::function<float (const char*, float)>& legacy,
                                         const std::function<void (const String&, float)>& setParam)
    {
        const auto adsr = EnvShape::fromAdsr (legacy ("fltAttack", 2.0f), legacy ("fltDecay", 250.0f),
                                              legacy ("fltSustain", 0.0f), legacy ("fltRelease", 150.0f));
        EnvelopeBank bank;
        for (int k = 0; k < numOscillators; ++k)
        {
            bank[(size_t) k][0] = adsr;
            for (int e = 1; e < numEnvelopes; ++e)
                bank[(size_t) k][(size_t) e] = EnvShape::standard();
            setParam (envParam (k, 0, "Target"), (float) EnvTarget::cutoff);
            setParam (envParam (k, 0, "Amount"), legacy ("fltEnvAmount", 0.0f));
        }
        const float sweep = legacy ("osc1Sweep", 0.0f);
        if (std::abs (sweep) > 1.0e-4f)
        {
            bank[0][1] = adsr;
            setParam (envParam (0, 1, "Target"), (float) EnvTarget::position);
            setParam (envParam (0, 1, "Amount"), sweep);
        }
        return bank;
    }

    // Skweepy Cheep's own modulators as the MAP panel lists them: the LFO, the vibrato, and the newest note's amp envelope
    // and grid envelopes (I, II, III: the oscillator each set belongs to, as on the screen). The order is the one
    // feedMapSources() hands their values over in.
    constexpr int mapLfo = 0, mapVibrato = 1, mapAmpEnv = 2, mapFirstEnv = 3;
    std::vector<skweepy::map::Source> mapSources()
    {
        std::vector<skweepy::map::Source> s { { "LFO", true }, { "Vibrato", true }, { "Amp Env", false } };
        const char* romans[] = { "I", "II", "III" };
        for (int k = 0; k < numOscillators; ++k)
            for (int e = 0; e < numEnvelopes; ++e)
                s.push_back ({ String (romans[k]) + " Env " + String (e + 1), false });
        return s;
    }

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
    int oscSpread[numOscillators] = {};
    int osc1Table, osc1Position, osc1Voices;
    int envTarget[numOscillators][numEnvelopes], envAmount[numOscillators][numEnvelopes];
    int pulseWidth, noiseLevel, octave;
    int filterOn, filterType, cutoff, resonance, drive, keyTrack, breathCutoff;
    int ampAttack, ampDecay, ampSustain, ampRelease;
    int breathSource, dynamics, breathCurve, breathSmooth, mpeMode, mpeBendRange;
    int glideMode, glide, bendRange, vibRate, vibDepth;
    int lfoOn, lfoShape, lfoRate, lfoSync, lfoRetrigger, lfoToCutoff, lfoToPitch, lfoToAmp, lfoToPw, lfoToFm;
    int fmAmount, fmRatio, grit, lfoDelay;
    int poly, modWheel, modToLfo, modToCutoff, modToFm;
    int flangerOn, flangerRate, flangerDepth, flangerFeedback, flangerMix;
    int delayOn, delayTime, delayFeedback, delayMix, reverb, gain;
    int macro[numMacros];
};

SkweepyProcessor::SkweepyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, paramsType, createParameterLayout()),
      modMap (*this, apvts, mapSources())
{
    loudness.attach (*this, apvts);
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
            s.raw = skweepy::map::raw (apvts, ranged->paramID);
            const bool loudnessSetting = LoudnessControl::isOwnId (ranged->paramID);        // the player's, not the sound's
            s.mappable = dynamic_cast<AudioParameterFloat*> (ranged) != nullptr && ! ranged->paramID.startsWith ("macro") && ! loudnessSetting;
            slots.push_back (s);
            slotIds.add (ranged->paramID);
            if (! loudnessSetting) apvts.addParameterListener (ranged->paramID, this);
        }
    jassert ((int) slots.size() <= maxSlots);

    ix = std::make_unique<Index>();
    const auto find = [this] (const String& paramId) { const int i = slotIndex (paramId); jassert (i >= 0); return i; };
    for (int k = 0; k < numOscillators; ++k)
    {
        ix->oscOn[k] = find (oscParam (k, "On"));        ix->oscWave[k] = k > 0 ? find (oscParam (k, "Wave")) : -1;
        ix->oscLevel[k] = find (oscParam (k, "Level"));  ix->oscSemis[k] = find (oscParam (k, "Semis"));
        ix->oscDetune[k] = find (oscParam (k, "Detune"));
        ix->oscSpread[k] = find (oscParam (k, "Spread"));
        for (int e = 0; e < numEnvelopes; ++e)
        {
            ix->envTarget[k][e] = find (envParam (k, e, "Target"));
            ix->envAmount[k][e] = find (envParam (k, e, "Amount"));
        }
    }
    for (int m = 0; m < numMacros; ++m) ix->macro[m] = find (macroParam (m));
    ix->pulseWidth = find (id::pulseWidth);      ix->noiseLevel = find (id::noiseLevel);    ix->octave = find (id::octave);
    ix->osc1Table = find (id::osc1Table);        ix->osc1Position = find (id::osc1Position);
    ix->osc1Voices = find (id::osc1Voices);
    ix->filterOn = find (id::filterOn);          ix->filterType = find (id::filterType);    ix->cutoff = find (id::cutoff);
    ix->resonance = find (id::resonance);        ix->drive = find (id::drive);              ix->keyTrack = find (id::keyTrack);
    ix->breathCutoff = find (id::breathCutoff);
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
    ix->flangerOn = find (id::flangerOn);        ix->flangerRate = find (id::flangerRate);  ix->flangerDepth = find (id::flangerDepth);
    ix->flangerFeedback = find (id::flangerFeedback);  ix->flangerMix = find (id::flangerMix);
    ix->delayOn = find (id::delayOn);            ix->delayTime = find (id::delayTime);
    ix->delayFeedback = find (id::delayFeedback); ix->delayMix = find (id::delayMix);
    ix->reverb = find (id::reverb);              ix->gain = find (id::gain);

    StringArray factoryNames;
    for (const auto& preset : factoryPresets()) factoryNames.add (preset.name);

    PresetManager::SoundIO io;
    io.capture = [this] { return captureSound(); };
    io.apply   = [this] (const ValueTree& sound) { const LoudnessControl::Keep keepLoudness (apvts);  applySound (sound); };   // presets and A/B leave the loudness settings alone
    io.factory = [this] (int index) { return makeFactorySound (index); };
    io.changed = [this] { contentBroadcaster.sendChangeMessage(); };
    presets = std::make_unique<PresetManager> (std::move (io), factoryNames);

    for (int k = 0; k < numOscillators; ++k)
        setWaveInternal (k, factoryWave (0));
    const auto envelopes = convertLegacyEnvelopes ([] (const char*, float def) { return def; }, [] (const String&, float) {});
    for (int k = 0; k < numOscillators; ++k)
        setEnvelopesInternal (k, envelopes[(size_t) k]);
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
    loudness.prepare (sampleRate, getTotalNumOutputChannels(), samplesPerBlock);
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
        // oscillator 1 (the tongue) is the wavetable synth; the angels play their wave (or their drawn one)
        p.osc[k].wave   = k == 0 ? Wave::wavetable : (Wave) jlimit (0, 4, choice (ix->oscWave[k]));
        p.osc[k].spread = k > 0 ? value (ix->oscSpread[k]) : 0.0f;
        p.osc[k].level  = value (ix->oscLevel[k]);
        p.osc[k].semis  = value (ix->oscSemis[k]);
        p.osc[k].detune = value (ix->oscDetune[k]);
        for (int e = 0; e < numEnvelopes; ++e)
        {
            p.envTarget[k][e] = (EnvTarget) jlimit (0, numEnvTargets - 1, choice (ix->envTarget[k][e]));
            p.envAmount[k][e] = value (ix->envAmount[k][e]);
        }
    }
    p.pulseWidth  = value (ix->pulseWidth);
    p.noiseLevel  = value (ix->noiseLevel);
    p.octave      = roundToInt (value (ix->octave));
    p.wtTable     = choice (ix->osc1Table);
    p.wtPosition  = value (ix->osc1Position);
    p.wtVoices    = roundToInt (value (ix->osc1Voices));
    p.wtDetune    = value (ix->oscSpread[0]);

    p.filterOn        = flag (ix->filterOn);
    p.filterType      = (FilterType) choice (ix->filterType);
    p.cutoffHz        = value (ix->cutoff);
    p.resonance       = value (ix->resonance);
    p.drive           = value (ix->drive);
    p.keyTrack        = value (ix->keyTrack);
    p.breathToCutoff  = value (ix->breathCutoff);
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
    if ((raw[0] & 0xF0) == 0x90 && size > 2 && raw[2] > 0)
        engine.setKeyChannel (raw[1], raw[0] & 0x0F);
    router.handleMessage (raw[0], size > 1 ? raw[1] : (uint8) 0, size > 2 ? raw[2] : (uint8) 0, engine);

    // MPE: with poly on, every key's voice follows its own channel
    const bool mpe = router.mpeActive();
    engine.setMpe (mpe, router.activeBreathSource() == skweepy::BreathSource::aftertouch);
    if (mpe)
        for (int c = 0; c < 16; ++c)
            engine.setChannelExpression (c, router.memberBendSemitones (c), router.isMemberChannel (c) ? router.masterBendSemitones (c) : 0.0f, router.memberPressure (c));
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
    modMap.process (midi, buffer.getNumSamples());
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

    modMap.process (midi, numSamples);                      // MAP: what the player connected moves the values everything below reads
    engine.watchLfo (((modMap.ownSourcesRouted() >> mapLfo) & 1u) != 0);   // an LFO the MAP uses runs with its switch off too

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
    {
        engine.setWavetable (k, wavetableHandoffs[(size_t) k].get());
        engine.setEnvelopes (k, envHandoffs[(size_t) k].get());
    }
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
    feedMapSources();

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
    statusMod.store (engine.currentMod(), std::memory_order_relaxed);
    statusVoices.store (engine.soundingVoices(), std::memory_order_relaxed);
    for (int k = 0; k < numOscillators; ++k)
        for (int e = 0; e < numEnvelopes; ++e)
            statusEnvPos[(size_t) (k * numEnvelopes + e)].store ((float) engine.envelopePosition (k, e), std::memory_order_relaxed);
    if (sawMidi)
        midiActivity.store ((int) (0.5 * getSampleRate()), std::memory_order_relaxed);
    else if (midiActivity.load (std::memory_order_relaxed) > 0)
        midiActivity.fetch_sub (numSamples, std::memory_order_relaxed);

    if (numChannels == 1)
        for (int i = 0; i < numSamples; ++i)
            left[i] = 0.5f * (left[i] + right[i]);
    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);
    loudness.process (buffer);
}

// MAP: where the engine's modulators stand at the end of this block, for the routes of the next one
void SkweepyProcessor::feedMapSources()
{
    modMap.setSource (mapLfo, engine.lfoNow());
    modMap.setSource (mapVibrato, engine.vibratoNow());
    modMap.setSource (mapAmpEnv, engine.ampEnvelopeNow());
    for (int k = 0; k < numOscillators; ++k)
        for (int e = 0; e < numEnvelopes; ++e)
            modMap.setSource (mapFirstEnv + k * numEnvelopes + e, engine.envelopeNow (k, e));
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

// ---- the shape library ---------------------------------------------------------------------------------------
File SkweepyProcessor::getShapeFolder() const
{
    return shapeFolder != File() ? shapeFolder : presets->getUserPresetFolder().getChildFile ("Shapes");
}

StringArray SkweepyProcessor::getShapeNames() const
{
    StringArray names;
    for (const auto& f : getShapeFolder().findChildFiles (File::findFiles, false, "*.skshape"))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

Result SkweepyProcessor::saveShape (const String& name, const WaveShape& shape)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty())
        return Result::fail ("Give the shape a name.");
    const auto folder = getShapeFolder();
    if (! folder.createDirectory())
        return Result::fail ("Could not create " + folder.getFullPathName());
    if (! folder.getChildFile (cleaned + ".skshape").replaceWithText (encodeWave (shape)))
        return Result::fail ("Could not write the shape.");
    return Result::ok();
}

bool SkweepyProcessor::loadShape (const String& name, WaveShape& shape) const
{
    const auto file = getShapeFolder().getChildFile (name + ".skshape");
    WaveShape read {};
    if (! file.existsAsFile() || ! decodeWave (file.loadFileAsString().trim(), read))
        return false;
    shape = read;
    return true;
}

bool SkweepyProcessor::deleteShape (const String& name)
{
    const auto file = getShapeFolder().getChildFile (name + ".skshape");
    return file.existsAsFile() && file.deleteFile();
}

// ---- the grid envelopes ------------------------------------------------------------------------------------
String SkweepyProcessor::encodeEnvelope (const EnvShape& shape)
{
    // "1;sync;sustain;loop;t:l:c,t:l:c,..."
    StringArray points;
    for (int i = 0; i < shape.count; ++i)
        points.add (String (shape.time[i], 5) + ":" + String (shape.level[i], 4) + ":" + String (shape.curve[i], 3));
    return "1;" + String (shape.sync ? 1 : 0) + ";" + String (shape.sustain) + ";" + String (shape.loop) + ";" + points.joinIntoString (",");
}

bool SkweepyProcessor::decodeEnvelope (const String& text, EnvShape& shape)
{
    StringArray fields;
    fields.addTokens (text, ";", {});
    if (fields.size() != 5 || fields[0] != "1")
        return false;
    StringArray points;
    points.addTokens (fields[4], ",", {});
    if (points.isEmpty() || points.size() > EnvShape::maxPoints)
        return false;
    EnvShape read;
    read.sync = fields[1].getIntValue() != 0;
    read.sustain = fields[2].getIntValue();
    read.loop = fields[3].getIntValue();
    for (const auto& point : points)
    {
        StringArray parts;
        parts.addTokens (point, ":", {});
        if (parts.size() != 3)
            return false;
        read.add (parts[0].getFloatValue(), parts[1].getFloatValue(), parts[2].getFloatValue());
    }
    read.sanitise();                // a damaged file must not put NaN or a backwards time in the audio
    shape = read;
    return true;
}

void SkweepyProcessor::setEnvelopesInternal (int osc, const std::array<EnvShape, numEnvelopes>& shapes)
{
    if (! isPositiveAndBelow (osc, numOscillators))
        return;
    auto set = std::make_unique<EnvSet>();
    for (int e = 0; e < numEnvelopes; ++e)
        set->shape[e] = shapes[(size_t) e];
    set->prepare();
    const ScopedLock lock (contentLock);
    for (int e = 0; e < numEnvelopes; ++e)
        envShapes[(size_t) osc][(size_t) e] = set->shape[e];
    envHandoffs[(size_t) osc].set (std::move (set));
}

EnvShape SkweepyProcessor::getEnvelope (int osc, int env) const
{
    const ScopedLock lock (contentLock);
    return envShapes[(size_t) jlimit (0, numOscillators - 1, osc)][(size_t) jlimit (0, numEnvelopes - 1, env)];
}

void SkweepyProcessor::setEnvelope (int osc, int env, const EnvShape& shape)
{
    if (! isPositiveAndBelow (osc, numOscillators) || ! isPositiveAndBelow (env, numEnvelopes))
        return;
    std::array<EnvShape, numEnvelopes> shapes;
    {
        const ScopedLock lock (contentLock);
        shapes = envShapes[(size_t) osc];
    }
    shapes[(size_t) env] = shape;
    setEnvelopesInternal (osc, shapes);
    presets->markModified();        // no broadcast: the editor that is drawing already shows it
    triggerAsyncUpdate();
}

double SkweepyProcessor::getEnvelopePosition (int osc, int env) const
{
    if (! isPositiveAndBelow (osc, numOscillators) || ! isPositiveAndBelow (env, numEnvelopes))
        return -1.0;
    return statusEnvPos[(size_t) (osc * numEnvelopes + env)].load (std::memory_order_relaxed);
}

File SkweepyProcessor::getEnvelopeFolder() const
{
    return envelopeFolder != File() ? envelopeFolder : presets->getUserPresetFolder().getChildFile ("Envelopes");
}

StringArray SkweepyProcessor::getEnvelopeNames() const
{
    StringArray names;
    for (const auto& f : getEnvelopeFolder().findChildFiles (File::findFiles, false, "*.skenv"))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

Result SkweepyProcessor::saveEnvelope (const String& name, const EnvShape& shape)
{
    const auto cleaned = File::createLegalFileName (name.trim());
    if (cleaned.isEmpty())
        return Result::fail ("Give the envelope a name.");
    const auto folder = getEnvelopeFolder();
    if (! folder.createDirectory())
        return Result::fail ("Could not create " + folder.getFullPathName());
    if (! folder.getChildFile (cleaned + ".skenv").replaceWithText (encodeEnvelope (shape)))
        return Result::fail ("Could not write the envelope.");
    return Result::ok();
}

bool SkweepyProcessor::loadEnvelope (const String& name, EnvShape& shape) const
{
    const auto file = getEnvelopeFolder().getChildFile (name + ".skenv");
    return file.existsAsFile() && decodeEnvelope (file.loadFileAsString().trim(), shape);
}

bool SkweepyProcessor::deleteEnvelope (const String& name)
{
    const auto file = getEnvelopeFolder().getChildFile (name + ".skenv");
    return file.existsAsFile() && file.deleteFile();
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

    ValueTree envelopes (envelopesType);
    for (int k = 0; k < numOscillators; ++k)
        for (int e = 0; e < numEnvelopes; ++e)
            envelopes.setProperty (envelopeId (k, e), encodeEnvelope (envShapes[(size_t) k][(size_t) e]), nullptr);
    sound.appendChild (envelopes, nullptr);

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

    // the grid envelopes; a sound from before them has its filter envelope (and Wave Sweep) turned into envelopes
    const auto envelopeTree = sound.getChildWithName (envelopesType);
    EnvelopeBank envelopes;
    {
        const auto setParam = [&params] (const String& paramId, float real)
        {
            auto entry = params.getChildWithProperty (idId, paramId);
            if (! entry.isValid())
            {
                entry = ValueTree (paramType);
                entry.setProperty (idId, paramId, nullptr);
                params.appendChild (entry, nullptr);
            }
            entry.setProperty (valueId, real, nullptr);
        };
        if (envelopeTree.isValid())
            envelopes = convertLegacyEnvelopes ([] (const char*, float def) { return def; }, [] (const String&, float) {});
        else
            envelopes = convertLegacyEnvelopes ([&params] (const char* paramId, float def)
                                                {
                                                    const auto entry = params.getChildWithProperty (idId, String (paramId));
                                                    const float v = entry.isValid() ? (float) (double) entry[valueId] : def;
                                                    return std::isfinite (v) ? v : def;
                                                }, setParam);
        for (int k = 0; k < numOscillators; ++k)
            for (int e = 0; e < numEnvelopes; ++e)
                if (envelopeTree.hasProperty (envelopeId (k, e)))
                    decodeEnvelope (envelopeTree[envelopeId (k, e)].toString(), envelopes[(size_t) k][(size_t) e]);
    }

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
    for (int k = 0; k < numOscillators; ++k)
        setEnvelopesInternal (k, envelopes[(size_t) k]);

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
            jassert (slotIndex (paramId) >= 0 || isLegacyEnvelopeParam (paramId));    // old ones become envelopes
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

    std::vector<FactoryEnvelope> drawn;
    if (preset != nullptr)
        for (const auto& env : factoryEnvelopes())
            if (String (env.preset) == preset->name)
                drawn.push_back (env);
    if (! drawn.empty())
    {
        // drawn envelopes: the rest come from the preset's filter envelope, as for an older sound
        auto bank = convertLegacyEnvelopes ([preset] (const char* paramId, float def)
                                            {
                                                for (const auto& [id, real] : preset->values)
                                                    if (String (id) == paramId) return real;
                                                return def;
                                            },
                                            [&params, this] (const String& paramId, float real)
                                            {
                                                if (params.getChildWithProperty (idId, paramId).isValid() || slotIndex (paramId) < 0)
                                                    return;        // the preset's own value wins
                                                ValueTree entry (paramType);
                                                entry.setProperty (idId, paramId, nullptr);
                                                entry.setProperty (valueId, real, nullptr);
                                                params.appendChild (entry, nullptr);
                                            });
        for (const auto& env : drawn)
            if (isPositiveAndBelow (env.osc, numOscillators) && isPositiveAndBelow (env.env, numEnvelopes))
            {
                const bool ok = decodeEnvelope (env.shape, bank[(size_t) env.osc][(size_t) env.env]);
                jassertquiet (ok);
            }
        ValueTree envelopes (envelopesType);
        for (int k = 0; k < numOscillators; ++k)
            for (int e = 0; e < numEnvelopes; ++e)
                envelopes.setProperty (envelopeId (k, e), encodeEnvelope (bank[(size_t) k][(size_t) e]), nullptr);
        sound.appendChild (envelopes, nullptr);
    }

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
    modMap.save (state);                                    // the MAP routes are saved with the project, not with presets

    MemoryOutputStream stream (destData, false);
    state.writeToStream (stream);
}

void SkweepyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // A project holds the settings: a few kilobytes (older projects could also hold a sampler recording, ignored now).
    if (data == nullptr || sizeInBytes <= 0 || (int64) sizeInBytes > (int64) 512 * 1024 * 1024)
    {
        loudness.log.error ("the host gave a saved project state of " + String (sizeInBytes) + " bytes; ignored");
        return;
    }

    ValueTree state;
    try
    {
        state = ValueTree::readFromData (data, (size_t) sizeInBytes);
    }
    catch (const std::exception&)
    {
        loudness.log.error ("the saved project state is damaged (" + String (sizeInBytes) + " bytes); the settings were left as they were");
        return;                                             // corrupt data can claim absurd sizes
    }
    if (! state.hasType (stateType))
    {
        loudness.log.error ("could not read the saved project state (" + String (sizeInBytes) + " bytes): not Skweepy Cheep's data; the settings were left as they were");
        return;
    }

    editorScale.store (jlimit (0.5f, 2.5f, (float) state.getProperty (scaleId, 1.0f)));
    applySound (state.getChildWithName (soundType));
    presets->restoreSession (state.getChildWithName ("SESSION"));
    modMap.load (state);                                    // the MAP routes of the project (none saved: none)
}

} // namespace skweepy

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new skweepy::SkweepyProcessor();
}
