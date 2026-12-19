// The loudness stage as every Skweepy plug-in carries it: its parameters (all named lufs_...), the processing at the very end
// of processBlock, the readings the screen shows, and keeping the player's loudness settings when a preset is loaded.
//
//   lufs_auto      Auto level on/off               lufs_target   the loudness to aim for, LUFS (-36 .. -6, default -14)
//   lufs_speed     Slow / Medium / Fast            lufs_boost    the most the auto level may turn up, dB (0 .. 24)
//   lufs_trim      Output trim, dB (-24 .. +24)    lufs_limit    True-peak limiter on/off
//   lufs_ceiling   the limiter's ceiling, dBTP (-12 .. 0, default -1)
//
// Everything is off by default, so the sound of a plug-in does not change until the player asks for it; the meter always reads.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

#include <atomic>

#include "ErrorLog.h"
#include "ModMap.h"
#include "dsp/Loudness.h"

namespace skweepy
{

class LoudnessControl final : private juce::AsyncUpdater
{
public:
    static bool isOwnId (const juce::String& id)    { return id.startsWith ("lufs_"); }
    static juce::StringArray speedNames()            { return { "Slow", "Medium", "Fast" }; }

    template <typename Layout>
    static void addParameters (Layout& l)
    {
        using namespace juce;
        auto db = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
        auto lufs = [] (float v, int) { return String (v, 1) + " LUFS"; };
        auto dbtp = [] (float v, int) { return String (v, 1) + " dBTP"; };
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "lufs_auto", 1 }, "Loudness Auto Level", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lufs_target", 1 }, "Loudness Target", NormalisableRange<float> (-36.0f, -6.0f, 0.5f), -14.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (lufs).withLabel ("LUFS")));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lufs_speed", 1 }, "Loudness Speed", speedNames(), 1));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lufs_boost", 1 }, "Loudness Max Boost", NormalisableRange<float> (0.0f, 24.0f, 0.5f), 12.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (db).withLabel ("dB")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lufs_trim", 1 }, "Output Trim", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (db).withLabel ("dB")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "lufs_limit", 1 }, "True Peak Limiter", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lufs_ceiling", 1 }, "Limiter Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -1.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (dbtp).withLabel ("dBTP")));
    }

    // call once, from the processor's constructor, after its parameters exist
    void attach (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state)
    {
        processor = &p;  apvts = &state;
        autoLevel = map::raw (state, "lufs_auto");
        target    = map::raw (state, "lufs_target");
        speed     = map::raw (state, "lufs_speed");
        boost     = map::raw (state, "lufs_boost");
        trim      = map::raw (state, "lufs_trim");
        limit     = state.getRawParameterValue ("lufs_limit");      // not through MAP: a modulated switch would keep changing the delay the host is told
        ceiling   = map::raw (state, "lufs_ceiling");
        jassert (autoLevel && target && speed && boost && trim && limit && ceiling);
        log.open (p.getName(), &p);
    }
    bool isAttached() const    { return ceiling != nullptr; }

    void prepare (double sampleRate, int channels, int maxBlock)
    {
        stage.prepare (sampleRate, channels, maxBlock);
        latencyNow = -1;
        log.setExpectedBlock (maxBlock);
        log.info ("prepared: " + juce::String (sampleRate, 0) + " Hz, blocks up to " + juce::String (maxBlock) + " samples, " + juce::String (channels) + " channels");
    }
    void reset()   { stage.reset(); }

    // the very last thing in processBlock: the first two channels, in place. A plug-in that adds a sound of its own after the
    // stage (Magpipes' From Audio preview) passes readNow false, adds it, then calls readOutput: the meter reads the sum, and
    // the auto level, trim and limiter work on the plug-in's own sound alone, exactly as they would without it.
    void process (juce::AudioBuffer<float>& buffer, bool readNow = true)
    {
        if (! isAttached()) return;
        log.checkAudio (buffer);                     // NaN or infinity from the sound: silenced here and written to the error log
        if (resetPending.exchange (false)) stage.resetReadings();
        const int n = buffer.getNumSamples(), c = std::min (2, buffer.getNumChannels());
        if (c == 0 || n == 0) return;
        loud::LoudnessSettings s;
        s.autoLevel = autoLevel->load() > 0.5f;
        s.target = target->load();
        s.speed = juce::jlimit (0, 2, (int) std::lround (speed->load()));
        s.maxBoost = boost->load();
        s.trim = trim->load();
        s.limit = limit->load() > 0.5f;
        s.ceiling = ceiling->load();
        float* ch[2] = { buffer.getWritePointer (0), c > 1 ? buffer.getWritePointer (1) : nullptr };
        stage.process (ch, c, n, s, readNow);
        lastTrim = s.trim;  lastLimit = s.limit;  lastCeiling = s.ceiling;
        if (readNow) publishReadings();

        // the limiter looks ahead: while it is on the host is told about the delay, so the track still lines up
        const int want = s.limit ? stage.latency() : 0;
        if (want != latencyNow) { latencyNow = want;  latencyWanted.store (want);  triggerAsyncUpdate(); }
    }
    // after process (buffer, false) and whatever was added: the meter and the true peak read what goes out now
    void readOutput (const juce::AudioBuffer<float>& buffer)
    {
        if (! isAttached()) return;
        const int n = buffer.getNumSamples(), c = std::min (2, buffer.getNumChannels());
        if (c == 0 || n == 0) return;
        const float* ch[2] = { buffer.getReadPointer (0), c > 1 ? buffer.getReadPointer (1) : nullptr };
        stage.readOutput (ch, c, n);
        publishReadings();
    }
    // the loudness the player aims for (lufs_target, LUFS), whether or not the auto level is on
    float targetLufs() const   { return target != nullptr ? target->load() : -14.0f; }
    // Audio thread, after process: the plug-in's own sound as it leaves the stage, short-term (the last 3 s), from the input
    // meter and the gain the stage gave it (auto level and trim; not the limiter). Nothing added after the stage counts.
    // silentLufs when the sound has been under -70 LUFS.
    float ownShortTermLufs() const
    {
        const float in = stage.inputShortTerm();
        return in > -70.0f ? in + stage.autoGainDb() + lastTrim : loud::silentLufs;
    }
    // Audio thread, after process: the most a sample may reach on the way out (linear): the limiter's ceiling while it is on,
    // else -1 dBFS
    float outputCeiling() const   { return loud::dbToGain (lastLimit ? lastCeiling : -1.0f); }

private:
    float lastTrim = 0.0f;                           // what the last process used (audio thread), for the readings
    bool lastLimit = false;
    float lastCeiling = -1.0f;
    void publishReadings()
    {
        rMomentary.store (stage.momentary(), std::memory_order_relaxed);
        rShort.store (stage.shortTerm(), std::memory_order_relaxed);
        rIntegrated.store (stage.integrated(), std::memory_order_relaxed);
        rPeak.store (stage.truePeakDb(), std::memory_order_relaxed);
        rPeakMax.store (stage.truePeakMaxDb(), std::memory_order_relaxed);
        rGain.store (stage.autoGainDb() + lastTrim, std::memory_order_relaxed);
        rLimiting.store (lastLimit ? stage.limitingDb() : 0.0f, std::memory_order_relaxed);
        rInput.store (stage.inputShortTerm(), std::memory_order_relaxed);
    }

public:
    // Every plug-in carries this stage, so it also carries the plug-in's error log (see ErrorLog.h): proc.loudness.log
    ErrorLog log;

    // ---- for the screen ----
    struct Readings { float momentary, shortTerm, integrated, truePeak, truePeakMax, gain, limiting, inputShortTerm; };
    Readings read() const
    {
        return { rMomentary.load (std::memory_order_relaxed), rShort.load (std::memory_order_relaxed), rIntegrated.load (std::memory_order_relaxed),
                 rPeak.load (std::memory_order_relaxed), rPeakMax.load (std::memory_order_relaxed), rGain.load (std::memory_order_relaxed),
                 rLimiting.load (std::memory_order_relaxed), rInput.load (std::memory_order_relaxed) };
    }
    void resetReadings()   { resetPending.store (true); }
    void passLatencyOnNow()  { handleUpdateNowIfNeeded(); }      // what the message thread would do next (for the checks)
    juce::AudioProcessorValueTreeState* getState() const    { return apvts; }

    // ---- presets: the loudness settings belong to the player, not to the sound. Hold one of these across a preset load. ----
    class Keep
    {
    public:
        explicit Keep (juce::AudioProcessorValueTreeState& s) : state (s)
        {
            for (auto* p : state.processor.getParameters())
                if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (p); w != nullptr && isOwnId (w->paramID))
                    saved.add ({ w, p->getValue() });
        }
        ~Keep()
        {
            for (auto& [p, v] : saved)
                if (! juce::exactlyEqual (p->getValue(), v)) p->setValueNotifyingHost (v);
        }
    private:
        juce::AudioProcessorValueTreeState& state;
        juce::Array<std::pair<juce::AudioProcessorParameter*, float>> saved;
    };

private:
    void handleAsyncUpdate() override
    {
        if (processor != nullptr) processor->setLatencySamples (latencyWanted.load());
    }

    juce::AudioProcessor* processor = nullptr;
    juce::AudioProcessorValueTreeState* apvts = nullptr;
    std::atomic<float>* autoLevel = nullptr, *target = nullptr, *speed = nullptr, *boost = nullptr, *trim = nullptr, *limit = nullptr, *ceiling = nullptr;
    loud::LoudnessStage stage;
    int latencyNow = -1;
    std::atomic<int> latencyWanted { 0 };
    std::atomic<bool> resetPending { false };
    std::atomic<float> rMomentary { loud::silentLufs }, rShort { loud::silentLufs }, rIntegrated { loud::silentLufs },
                       rPeak { -180.0f }, rPeakMax { -180.0f }, rGain { 0.0f }, rLimiting { 0.0f },
                       rInput { loud::silentLufs };
};

} // namespace skweepy
