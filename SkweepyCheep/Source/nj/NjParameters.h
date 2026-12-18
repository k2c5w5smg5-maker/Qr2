// Nightjar: the parameters. One table holds every one of them: its id, name, range and where it goes in the engine's settings.
// The same table makes the host's parameters, blends the four morph corners, and reads presets and DX7 patches.
//
//   a_..f_   the six FM operators          x_  the saturator / noise operator     z_  the filter operator
//   ea_..ez_ each operator's envelope      ep_ pitch envelope                     em_ mod envelope
//   m_ab     the matrix: how much A modulates B (m_aa: A's feedback)
//   lfo1_ lfo2_  mod1_..mod12_  arp_  easy_ (easy macros: bright, feedback, attack ...)  voice and master  fx1_..fx8_ (Lyrebird units)
//   morph_on, morph_x, morph_y   lufs_...
//   then what came later: envelope points 8-15 and each envelope's _sync, the key-level curves a_kc1..z_kc7, arp steps 17-32, fx5_..fx8_,
//   and wind (a wind controller: Auto / Off / On) and wind_bright (how much its breath brightens the sound)
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <map>
#include <vector>

#include "NjEngine.h"

namespace skweepy::nj
{

struct ParamDef
{
    juce::String id, name;
    enum Kind { real, integer, toggle, choice } kind = real;
    float lo = 0, hi = 1, def = 0, step = 0, centre = 0;          // centre > 0: the range is skewed to put this value in the middle
    juce::StringArray choices;
    juce::String unit;                                            // shown after the value
    bool morphs = true;                                           // false: the morph leaves it alone
    std::function<void (Settings&, float)> apply;
};

const std::vector<ParamDef>& paramDefs();
int paramIndex (const juce::String& id);                          // -1 if there is none
juce::String opPrefix (int op);                                   // "a" ... "f", "x", "z"
juce::String envPrefix (int env);                                 // "ea" ... "ef", "ex", "ez", "ep", "em"
juce::String matrixId (int from, int to);                         // "m_ab"
juce::String fxKnobId (int slot, int knob);                       // "fx1_a"
juce::String keyCurveId (int op, int point);                      // "a_kc1": operator A's key curve at C1
juce::String valueText (const ParamDef&, float);

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// every value of the table at once, as real values in the table's order
using Values = std::vector<float>;
Values defaultValues();
void toSettings (const Values&, Settings&);

// reads the parameters (cheap: once a block)
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState&);
    void read (Values&) const;
    float get (int index) const                                   { return ptr[(size_t) index]->load(); }

private:
    std::vector<std::atomic<float>*> ptr;
};

} // namespace skweepy::nj
