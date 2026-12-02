// Renders the editor to a PNG against a stub host, so the UI can be built and checked on its own
// (no audio engine, no display needed).
//
//   skweepy_ui_preview <out.png> [scale=1] [state=init] [pixelDensity=1]
//
// scale is the editor's own size setting (0.6 .. 2.0); pixelDensity > 1 renders as a high-DPI screen would.
// States: init, bassist, sample (a recording dropped on oscillator 2), custom, mapping, list, sampler, and the
// celestial face: celestial, celestial-<any of the above>, celestial-waves (three waves at once),
// celestial-off (an oscillator switched off), celestial-bench (animates for 3 s and prints timings).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "EditorHost.h"
#include "dsp/WaveFromSample.h"
#include "Parameters.h"
#include "ui/SkweepyEditor.h"

namespace
{

class StubProcessor : public juce::AudioProcessor
{
public:
    StubProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override                              { return "Skweepy Cheep (UI preview)"; }
    void prepareToPlay (double, int) override                                {}
    void releaseResources() override                                         {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { buffer.clear(); }
    double getTailLengthSeconds() const override                             { return 0.0; }
    bool acceptsMidi() const override                                        { return true; }
    bool producesMidi() const override                                       { return false; }
    juce::AudioProcessorEditor* createEditor() override                      { return nullptr; }
    bool hasEditor() const override                                          { return false; }
    int getNumPrograms() override                                            { return 1; }
    int getCurrentProgram() override                                         { return 0; }
    void setCurrentProgram (int) override                                    {}
    const juce::String getProgramName (int) override                         { return {}; }
    void changeProgramName (int, const juce::String&) override               {}
    void getStateInformation (juce::MemoryBlock&) override                   {}
    void setStateInformation (const void*, int) override                     {}
};

//==============================================================================
class StubHost : public skweepy::EditorHost,
                 public skweepy::PresetController
{
public:
    explicit StubHost (juce::AudioProcessor& processor)
        : params (processor, nullptr, "PARAMS", skweepy::createParameterLayout())
    {
        for (auto& wave : waves)
            for (int i = 0; i < numWavePoints; ++i)
                wave[(size_t) i] = std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) numWavePoints);

        scope.assign (512, 0.0f);
    }

    // returns false for an unknown state name
    bool applyState (const juce::String& state)
    {
        if (state == "celestial")   // the celestial face with the default sound
            return true;

        if (state == "celestial-waves" || state == "celestial-bench")   // all three on, three different waves, one drawn
        {
            set ("osc2On", 1.0f);  set ("osc2Wave", 1.0f);  set ("osc2Level", 0.8f);
            set ("osc3On", 1.0f);  set ("osc3Wave", 4.0f);  set ("osc3Level", 0.5f);  set ("osc3Semis", 7.0f);
            set ("filterOn", 1.0f);  set ("flangerOn", 1.0f);  set ("cutoff", 2400.0f);

            for (int i = 0; i < numWavePoints; ++i)
            {
                const float ph = (float) i / (float) numWavePoints, twoPi = juce::MathConstants<float>::twoPi;
                waves[2][(size_t) i] = juce::jlimit (-1.0f, 1.0f, 0.7f * std::sin (twoPi * ph) + 0.35f * std::sin (twoPi * 5.0f * ph + 0.8f)
                                                                  + (ph > 0.3f && ph < 0.42f ? 0.5f : 0.0f));
            }

            status.level = 0.45f;
            status.breathDriven = true;
            status.breathSource = "CC2";
            status.midiActive = true;
            presetName = "Three Lights";
            return true;
        }

        if (state == "celestial-fm")    // the left angel in FM mode (its ring of light), the right angel subtractive
        {
            set ("osc2On", 1.0f);  set ("osc2Fm", 1.0f);  set ("osc2Level", 0.9f);
            set ("osc3On", 1.0f);  set ("osc3Wave", 3.0f);  set ("osc3Level", 0.6f);
            status.level = 0.5f;  status.breathDriven = true;  status.breathSource = "CC2";  status.midiActive = true;
            presetName = "FM Keys";
            return true;
        }

        if (state == "celestial-off")   // oscillator 2 switched off: a faint ghost
        {
            set ("osc2On", 0.0f);  set ("osc2Wave", 2.0f);
            set ("osc3On", 1.0f);  set ("osc3Wave", 2.0f);  set ("osc3Level", 0.6f);
            status.level = 0.2f;
            presetName = "Two Voices";
            return true;
        }

        if (state.endsWith ("-page"))                // the sound-design page over a sound that uses it: FM on the left angel, the LFO on
        {
            set ("osc2On", 1.0f);  set ("osc2Fm", 1.0f);  set ("osc3On", 1.0f);  set ("osc3Wave", 2.0f);  set ("osc3Spread", 12.0f);
            set ("lfoOn", 1.0f);  set ("lfoSync", 4.0f);  set ("lfoToCutoff", 0.6f);  set ("lfoDelay", 250.0f);  set ("grit", 0.3f);
            set ("opBRatio", 2.0f);  set ("fmBA", 0.45f);  set ("fmBB", 0.2f);  set ("opBBreath", 0.8f);  set ("opBDecay", 600.0f);  set ("opBSustain", 0.5f);
            presetName = "FM Wobble";
            return true;
        }

        if (state.startsWith ("celestial-") && state != "celestial-sampler")
            return applyState (state.fromFirstOccurrenceOf ("celestial-", false, false));

        if (state == "init")
            return true;

        if (state == "sampler" || state == "celestial-sampler")   // a recording loaded into the tongue (oscillator 1), markers moved
        {
            set ("osc1On", 1.0f);  set ("osc1Wave", 5.0f);
            set ("sampleStart", 0.18f);  set ("sampleEnd", 0.72f);  set ("sampleRoot", 50.0f);  set ("sampleLoop", 1.0f);
            makeSample ("Cello D3", 14.2, false);
            status.samplePlayhead = 0.41f;
            status.level = 0.5f;
            status.midiActive = true;
            presetName = "Cello Loop";
            return true;
        }

        if (state == "bassist" || state == "mapping" || state == "list")
        {
            set ("osc2On", 1.0f);   set ("osc2Wave", 2.0f);   set ("osc2Level", 0.9f);   set ("osc2Spread", 9.0f);
            set ("osc3On", 1.0f);   set ("osc3Wave", 3.0f);   set ("osc3Level", 0.55f);  set ("osc3Semis", -12.0f);
            set ("pulseWidth", 0.38f);
            set ("octave", -1.0f);
            set ("filterOn", 1.0f); set ("filterType", 0.0f); set ("cutoff", 420.0f);    set ("resonance", 0.42f);
            set ("drive", 0.45f);   set ("fltEnvAmount", 0.55f);
            set ("fltAttack", 6.0f);   set ("fltDecay", 380.0f);  set ("fltSustain", 0.25f);  set ("fltRelease", 220.0f);
            set ("ampAttack", 4.0f);   set ("ampDecay", 300.0f);  set ("ampSustain", 0.8f);   set ("ampRelease", 140.0f);
            set ("glide", 90.0f);
            set ("macro1", 0.55f);  set ("macro2", 0.3f);
            set ("gain", -9.0f);

            mappings = { { 0, "cutoff", 0.45f }, { 0, "resonance", 0.3f }, { 1, "flangerMix", 0.6f } };
            status.level = 0.6f;
            status.breathDriven = true;
            status.breathSource = "CC2";
            status.midiActive = true;
            presetName = "Bassist";
            slot = 1;

            for (size_t i = 0; i < scope.size(); ++i)
            {
                const float phase = std::fmod ((float) i / 190.0f, 1.0f);
                scope[i] = 0.62f * (1.0f - 2.0f * phase) * (1.0f - std::exp (-phase * 18.0f));   // saw with a rounded edge
            }

            return true;
        }

        if (state == "sample")      // a recording has just been dropped on oscillator 2 (see main)
        {
            set ("osc2Wave", 2.0f);
            status.midiActive = true;
            presetName = "Init";
            return true;
        }

        if (state == "custom")
        {
            set ("osc1Wave", 4.0f);
            set ("osc2On", 1.0f);       set ("osc2Wave", 1.0f);     set ("osc2Semis", 7.0f);    set ("osc2Level", 0.4f);
            set ("flangerOn", 1.0f);    set ("flangerRate", 0.6f);  set ("flangerMix", 0.4f);
            set ("delayOn", 1.0f);      set ("delayTime", 420.0f);  set ("delayMix", 0.35f);
            set ("reverb", 0.3f);
            set ("mpeMode", 2.0f);
            set ("breathCurve", 1.6f);

            for (int i = 0; i < numWavePoints; ++i)
            {
                const float p = (float) i / (float) numWavePoints;
                const float twoPi = juce::MathConstants<float>::twoPi;
                float v = 0.62f * std::sin (twoPi * p) + 0.3f * std::sin (twoPi * 3.0f * p + 0.6f) + 0.16f * std::sin (twoPi * 7.0f * p);

                if (p > 0.58f && p < 0.72f)
                    v = -0.85f;   // a hand-drawn notch

                waves[0][(size_t) i] = juce::jlimit (-1.0f, 1.0f, v);
                waves[2][(size_t) i] = juce::jlimit (-1.0f, 1.0f, p < 0.5f ? 0.9f - 3.2f * p : -0.7f + 0.3f * std::sin (twoPi * 4.0f * p));
            }
            set ("osc3On", 1.0f);  set ("osc3Wave", 4.0f);  set ("osc3Level", 0.5f);

            for (size_t i = 0; i < scope.size(); ++i)
                scope[i] = 0.7f * waves[0][(size_t) ((i * 3 * (size_t) numWavePoints / scope.size()) % (size_t) numWavePoints)];

            status.level = 0.35f;
            status.mpeActive = true;
            status.midiActive = true;
            presetName = "Glass Reed";
            userPresets.addIfNotAlreadyThere (presetName);
            modified = true;
            return true;
        }

        return false;
    }

    //==============================================================================
    // EditorHost
    juce::AudioProcessorValueTreeState& getParameters() override   { return params; }
    juce::MidiKeyboardState& getKeyboardState() override           { return keyboardState; }
    skweepy::PresetController& getPresets() override               { return *this; }
    Status getStatus() const override                              { return status; }

    WaveShape getCustomWave (int osc) const override                { return waves[(size_t) juce::jlimit (0, 2, osc)]; }
    void setCustomWave (int osc, const WaveShape& w) override      { waves[(size_t) juce::jlimit (0, 2, osc)] = w; }

    // the real conversion, so the preview shows what a dropped recording really turns into
    // a recognisable sample shape for previews: a few notes with decays
    void makeSample (const juce::String& name, double seconds, bool truncated)
    {
        sample = {};
        sample.name = name;
        sample.lengthSeconds = seconds;
        sample.truncated = truncated;
        juce::Random rng (5);
        for (int i = 0; i < 1000; ++i)
        {
            const float t = (float) i / 1000.0f;
            const float env = std::abs (std::sin (t * 17.0f)) * std::exp (-std::fmod (t * 5.3f, 1.0f) * 2.2f);
            sample.peaks.push_back (juce::jlimit (0.02f, 1.0f, 0.12f + 0.85f * env * (0.7f + 0.3f * rng.nextFloat())));
        }
    }

    juce::Result loadSample (const juce::File& file, juce::String& description) override
    {
        if (! file.existsAsFile())
            return juce::Result::fail ("Could not open " + file.getFileName());

        makeSample (file.getFileNameWithoutExtension(), 9.3, false);
        set ("osc1Wave", 5.0f);  set ("osc1On", 1.0f);
        set ("sampleStart", 0.0f);  set ("sampleEnd", 1.0f);
        description = sample.name + " - 9.3 s";
        return juce::Result::ok();
    }

    void clearSample() override                                    { sample = {}; set ("osc1On", 0.0f); }
    SampleDisplay getSampleDisplay() const override                { return sample; }

    juce::Result loadWaveFromSample (int osc, const juce::File& file, juce::String& description) override
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
            return juce::Result::fail ("Could not open \"" + file.getFileName() + "\".");

        const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (maxSampleSeconds * reader->sampleRate));
        juce::AudioBuffer<float> audio ((int) reader->numChannels, n);
        reader->read (&audio, 0, n, 0, true, true);
        auto& shape = waves[(size_t) juce::jlimit (0, 2, osc)];
        const auto found = skweepy::extractCycle (audio.getReadPointer (0), n, reader->sampleRate, shape.data(), numWavePoints);
        if (found.kind == skweepy::CycleResult::Kind::silent)
            return juce::Result::fail ("\"" + file.getFileName() + "\" is silent.");

        set (skweepy::oscParam (osc, "Wave"), 4.0f);
        set (skweepy::oscParam (osc, "On"), 1.0f);
        description = file.getFileNameWithoutExtension() + ": " + juce::String (juce::roundToInt (found.hz)) + " Hz cycle";
        return juce::Result::ok();
    }

    bool canMapToMacro (const juce::String& paramId) const override
    {
        return ! paramId.startsWith ("macro") && dynamic_cast<juce::AudioParameterFloat*> (params.getParameter (paramId)) != nullptr;
    }

    std::vector<MacroMapping> getMacroMappings() const override    { return mappings; }

    void addMacroMapping (int macro, const juce::String& paramId) override
    {
        removeMacroMapping (macro, paramId);
        mappings.push_back ({ macro, paramId, 0.5f });
    }

    void setMacroDepth (int macro, const juce::String& paramId, float depth) override
    {
        for (auto& m : mappings)
            if (m.macro == macro && m.paramId == paramId)
                m.depth = depth;
    }

    void removeMacroMapping (int macro, const juce::String& paramId) override
    {
        mappings.erase (std::remove_if (mappings.begin(), mappings.end(),
                                        [&] (const MacroMapping& m) { return m.macro == macro && m.paramId == paramId; }),
                        mappings.end());
    }

    int readScope (float* dest, int maxSamples) override
    {
        const int n = juce::jmin (maxSamples, (int) scope.size());
        std::copy (scope.begin(), scope.begin() + n, dest);
        return n;
    }

    juce::ChangeBroadcaster& getContentBroadcaster() override      { return broadcaster; }
    float getEditorScale() const override                          { return editorScale; }
    int getEditorView() const override                              { return view; }
    void setEditorView (int v) override                             { view = v; }
    void setEditorScale (float s) override                         { editorScale = s; }

    //==============================================================================
    // PresetController (in memory)
    juce::StringArray getFactoryPresetNames() const override       { return { "Bassist", "Moog Bass", "Breathy Flute", "Brass Section", "Solo Violin" }; }
    juce::StringArray getUserPresetNames() const override          { return userPresets; }
    juce::String getCurrentPresetName() const override             { return presetName; }
    bool isModified() const override                               { return modified; }

    void initPatch() override                                      { presetName = "Init"; modified = false; }
    void loadFactoryPreset (int index) override                    { presetName = getFactoryPresetNames()[index]; modified = false; }
    bool loadUserPreset (const juce::String& name) override        { presetName = name; modified = false; return true; }
    void loadAdjacentPreset (int delta) override
    {
        const auto names = getFactoryPresetNames();
        const int count = names.size();
        loadFactoryPreset (((names.indexOf (presetName) + delta) % count + count) % count);
    }

    bool userPresetExists (const juce::String& name) const override   { return userPresets.contains (name); }
    juce::Result saveUserPreset (const juce::String& name) override
    {
        userPresets.addIfNotAlreadyThere (name);
        userPresets.sort (true);
        presetName = name;
        modified = false;
        return juce::Result::ok();
    }

    bool deleteUserPreset (const juce::String& name) override      { userPresets.removeString (name); initPatch(); return true; }
    juce::File getUserPresetFolder() const override                { return juce::File::getSpecialLocation (juce::File::tempDirectory); }
    void revealUserPresetFolder() override                         {}

    int getActiveSlot() const override                             { return slot; }
    void setActiveSlot (int newSlot) override                      { slot = newSlot; }
    void copyActiveSlotToOther() override                          {}

private:
    void set (const juce::String& paramId, float plainValue)
    {
        if (auto* p = params.getParameter (paramId))
            p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        else
            std::cerr << "preview: unknown parameter " << paramId << "\n";
    }

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboardState;
    juce::ChangeBroadcaster broadcaster;

    Status status;
    SampleDisplay sample;
    std::array<WaveShape, 3> waves {};
    int view = trailerView;
    std::vector<MacroMapping> mappings;
    std::vector<float> scope;
    float editorScale = 1.0f;

    juce::String presetName { "Init" };
    juce::StringArray userPresets { "Morning Reed", "Soft Lead" };
    bool modified = false;
    int slot = 0;
};

} // namespace

//==============================================================================
int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: skweepy_ui_preview <out.png> [scale=1] [state=init|bassist|sample|custom|mapping|list|sampler|celestial|celestial-<state>|celestial-waves|celestial-off|celestial-bench] [pixelDensity=1]\n";
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI gui;

    const float scale = argc > 2 ? juce::jlimit (0.6f, 2.0f, juce::String (argv[2]).getFloatValue()) : 1.0f;
    const juce::String state = argc > 3 ? juce::String (argv[3]) : juce::String ("init");
    const float density = argc > 4 ? juce::jlimit (0.5f, 4.0f, juce::String (argv[4]).getFloatValue()) : 1.0f;
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    int exitCode = 0;

    {
        StubProcessor processor;
        StubHost host (processor);

        if (! host.applyState (state))
        {
            std::cerr << "unknown state \"" << state << "\"\n";
            return 2;
        }

        host.setEditorScale (scale);
        skweepy::SkweepyEditor editor (processor, host);

        const bool celestial = state.startsWith ("celestial");
        editor.previewShowView (celestial ? skweepy::EditorHost::celestialView : skweepy::EditorHost::trailerView);

        if (state.endsWith ("-page"))
            editor.previewOpenSoundPage();
        if (state == "mapping")
            editor.previewEnterMapMode (0);
        else if (state == "list")
            editor.previewShowMacroTargets (0);
        else if (state == "sample")
        {
            // a plucked, slightly nasal tone: what a recorded note might look like
            const double rate = 44100.0;
            juce::AudioBuffer<float> rec (1, (int) rate * 2);
            for (int i = 0; i < rec.getNumSamples(); ++i)
            {
                const double t = i / rate, f = 2.0 * juce::MathConstants<double>::pi * 146.83 * t;
                const double env = juce::jmin (1.0, t / 0.01) * std::exp (-t * 0.8);
                rec.setSample (0, i, (float) (env * (0.55 * std::sin (f) + 0.35 * std::sin (2 * f + 1.1) + 0.28 * std::sin (3 * f + 0.4)
                                                     + 0.18 * std::sin (5 * f + 2.0) + 0.08 * std::sin (8 * f))));
            }
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Clarinet D3.wav");
            file.deleteFile();
            juce::WavAudioFormat wav;
            auto fileStream = std::make_unique<juce::FileOutputStream> (file);
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (fileStream.get(), rate, 1u, 16, juce::StringPairArray(), 0));
            if (writer != nullptr)
            {
                fileStream.release();                 // the writer owns it now
                writer->writeFromAudioSampleBuffer (rec, 0, rec.getNumSamples());
                writer.reset();
                editor.previewDropSample (1, file);
            }
            file.deleteFile();
        }

        editor.previewRefresh();

        auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, density);

        if (state == "celestial-bench")
        {
            // three seconds of animation with a colourway change every half second, then the timings;
            // each tick repaints the three beings' squares, as the plug-in does
            const int waveCycle[] = { 2, 3, 4, 0, 1, 2 };
            const juce::Rectangle<int> beingAreas[] = { { 339, 0, 562, 531 }, { 0, 52, 396, 412 }, { 844, 52, 396, 412 } };
            double paintMs = 0.0, worstPaintMs = 0.0;

            for (int i = 0; i < 90; ++i)
            {
                if (i % 15 == 0)
                    if (auto* p = host.getParameters().getParameter ("osc1Wave"))
                        p->setValueNotifyingHost (p->convertTo0to1 ((float) waveCycle[(i / 15) % 6]));

                editor.previewRefresh();
                const auto start = juce::Time::getMillisecondCounterHiRes();

                for (const auto& area : beingAreas)
                    image = editor.createComponentSnapshot ((area.toFloat() * scale).getSmallestIntegerContainer(), true, density);

                const auto elapsed = juce::Time::getMillisecondCounterHiRes() - start;
                paintMs += elapsed;
                worstPaintMs = juce::jmax (worstPaintMs, elapsed);
                juce::Thread::sleep (20);
            }

            std::cout << "worst case (breathing hard: frames and halos change every tick, the three beings' squares repaint): average "
                      << juce::String (paintMs / 90.0, 2) << " ms per tick, worst " << juce::String (worstPaintMs, 2) << " ms\n";

            // at rest the halos turn slowly, so most ticks repaint only the beings' own squares (frames blending)
            const juce::Rectangle<int> beingOnly[] = { { 370, 0, 500, 500 }, { 14, 82, 352, 352 }, { 874, 82, 352, 352 } };
            double restMs = 0.0;

            for (int i = 0; i < 60; ++i)
            {
                editor.previewRefresh();
                const auto start = juce::Time::getMillisecondCounterHiRes();

                for (const auto& area : beingOnly)
                    image = editor.createComponentSnapshot ((area.toFloat() * scale).getSmallestIntegerContainer(), true, density);

                restMs += juce::Time::getMillisecondCounterHiRes() - start;
                juce::Thread::sleep (20);
            }

            std::cout << "typical tick (only the beings' own squares): average " << juce::String (restMs / 60.0, 2) << " ms\n";
            image = editor.createComponentSnapshot (editor.getLocalBounds(), true, density);
        }

        if (celestial)
            std::cout << editor.previewMeasurements() << "\n";

        out.deleteFile();
        juce::FileOutputStream stream (out);

        if (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream))
        {
            std::cout << "wrote " << out.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ", state " << state << ")\n";
        }
        else
        {
            std::cerr << "could not write " << out.getFullPathName() << "\n";
            exitCode = 1;
        }
    }

    return exitCode;
}
