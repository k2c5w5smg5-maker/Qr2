// Magpipes: the plug-in's parameters. One table says what each is (id, name, range, default) and where its value goes in the
// engine's Params; the layout and the binding are both made from it.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

#include "StarParams.h"

namespace skweepy::star
{

namespace pid
{
    inline juce::String osc (int k, const char* what)    { return "o" + juce::String (k + 1) + "_" + what; }
    inline juce::String pm (int k, const char* what)     { return "pm" + juce::String (k + 1) + "_" + what; }
    inline juce::String noise (int k, const char* what)  { return "n" + juce::String (k + 1) + "_" + what; }
    inline juce::String ins (int k, const char* what)    { return juce::String ("ins") + (char) ('A' + k) + "_" + what; }
    inline juce::String fil (const char* what)           { return juce::String ("fil_") + what; }
    inline juce::String amp (const char* what)           { return juce::String ("amp_") + what; }
    inline juce::String mod (int i, const char* what)    { return "mod" + juce::String (i + 1) + "_" + what; }
    inline juce::String perf (int i, const char* what)   { return "perf" + juce::String (i + 1) + "_" + what; }
    inline juce::String track (int i, const char* what)  { return "trk" + juce::String (i + 1) + "_" + what; }
    inline juce::String macro (int i)                    { return "macro" + juce::String (i + 1); }
    inline juce::String slot (int s, const char* what)   { return "m" + juce::String (s + 1).paddedLeft ('0', 2) + "_" + what; }
    inline juce::String fx (int k, const char* what)     { return juce::String ("fx") + (char) ('X' + k) + "_" + what; }
    inline juce::String routeIn (int dst)                { static const char* n[] = { "rt_insA", "rt_insB", "rt_insC", "rt_filter", "rt_feedback", "rt_out" }; return n[dst < 0 || dst > 5 ? 0 : dst]; }
    inline juce::String modAudio (int k)                 { return "rt_mod" + juce::String (k + 1); }
}

struct ParamDef
{
    enum Kind { real, whole, toggle, choice };
    juce::String id, name;
    Kind kind = real;
    juce::NormalisableRange<float> range;
    float def = 0.0f;
    juce::StringArray choices;
    juce::String (*text) (float, int) = nullptr;
    std::function<void (Params&, float)> set;
};
const std::vector<ParamDef>& paramDefs();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// the real value of every parameter, written into the engine's Params
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState& state);
    void read (Params& p) const;                                  // once per block, on the audio thread

private:
    std::vector<const std::atomic<float>*> values;
};

// the performers' drawn patterns: not parameters (there are 1152 numbers), kept beside them
inline constexpr int perfCells = numPerf * perfPatterns * perfSteps;
inline int perfCell (int perf, int pattern, int step)   { return (perf * perfPatterns + pattern) * perfSteps + step; }
float defaultPerfValue (int pattern, int step);
float defaultPerfSlope (int pattern, int step);

} // namespace skweepy::star
