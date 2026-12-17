// Bittern: the stutter. Woodpecker's beat repeater (stut::StutEngine), built in after the synth and before the Kick Room.
// It grabs a piece of the bass and repeats it in time with the song: STUTTER is how long the piece is, REFRESH how often a new
// piece is grabbed. Off by default, so every preset and project made before it sounds as it did. It belongs to the sound:
// presets set it (the Stutter group uses it), and Init leaves it off.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <string>
#include <vector>

#include "../stut/StutEngine.h"

namespace skweepy::bass
{

struct Stutter
{
    static bool isOwnId (const juce::String& id)          { return id.startsWith ("stut_"); }

    static const std::vector<std::string>& lengthNames()
    {
        static const std::vector<std::string> n = [] { std::vector<std::string> v;  for (int i = 0; i < stut::numStutterDivs; ++i) v.push_back (stut::stutterName (i));  return v; }();
        return n;
    }
    static const std::vector<std::string>& refreshNames()
    {
        static const std::vector<std::string> n = [] { std::vector<std::string> v;  for (int i = 0; i < stut::numRefreshDivs; ++i) v.push_back (stut::refreshName (i));  return v; }();
        return n;
    }
    static const std::vector<std::string>& followNames()  { static const std::vector<std::string> n { "Beat", "Note" };  return n; }

    static void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
    {
        using namespace juce;
        auto attr = [] (String (*f) (float, int)) { return AudioParameterFloatAttributes().withStringFromValueFunction (f); };
        auto choices = [] (const std::vector<std::string>& v) { StringArray a;  for (const auto& s : v) a.add (String (s));  return a; };
        const NormalisableRange<float> unit (0.0f, 1.0f);
        String (*percent) (float, int) = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };
        String (*roll) (float, int) = [] (float v, int) { const int p = roundToInt (std::abs (v) * 100.0f);  return p == 0 ? String ("off") : (v > 0.0f ? "faster " : "slower ") + String (p) + " %"; };
        String (*semis) (float, int) = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " st"; };
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "stut_on", 1 }, "Stutter On", false));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stut_follow", 1 }, "Stutter Follows", choices (followNames()), 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stut_len", 1 }, "Stutter Length", choices (lengthNames()), 4));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stut_refresh", 1 }, "Stutter Refresh", choices (refreshNames()), 3));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_depth", 1 }, "Stutter Depth", unit, 1.0f, attr (percent)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_swing", 1 }, "Stutter Swing", unit, 0.0f, attr (percent)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_roll", 1 }, "Stutter Roll", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, attr (roll)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_pitch", 1 }, "Stutter Pitch", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, attr (semis)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_reverse", 1 }, "Stutter Reverse", unit, 0.0f, attr (percent)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_stop", 1 }, "Stutter Tape Stop", unit, 0.0f, attr (percent)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_gate", 1 }, "Stutter Gate", unit, 0.0f, attr (percent)));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "stut_freeze", 1 }, "Stutter Freeze", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stut_mix", 1 }, "Stutter Mix", unit, 1.0f, attr (percent)));
    }

    // the parameters, read once a block into Woodpecker's settings
    class Reader
    {
    public:
        void attach (juce::AudioProcessorValueTreeState& s)
        {
            on = s.getRawParameterValue ("stut_on");  follow = s.getRawParameterValue ("stut_follow");  len = s.getRawParameterValue ("stut_len");
            refresh = s.getRawParameterValue ("stut_refresh");  depth = s.getRawParameterValue ("stut_depth");  swing = s.getRawParameterValue ("stut_swing");
            roll = s.getRawParameterValue ("stut_roll");  pitch = s.getRawParameterValue ("stut_pitch");  reverse = s.getRawParameterValue ("stut_reverse");
            stop = s.getRawParameterValue ("stut_stop");  gate = s.getRawParameterValue ("stut_gate");  freeze = s.getRawParameterValue ("stut_freeze");
            mix = s.getRawParameterValue ("stut_mix");
        }
        bool isOn() const                                  { return on != nullptr && on->load (std::memory_order_relaxed) > 0.5f; }
        void read (stut::Params& p) const
        {
            auto v = [] (const std::atomic<float>* a) { return a->load (std::memory_order_relaxed); };
            p.on = isOn();
            p.trigger = v (follow) > 0.5f ? 1 : 0;                         // Note: the repeats start again with every note, and only while it is held
            p.stutterSync = true;  p.stutterDiv = juce::jlimit (0, stut::numStutterDivs - 1, (int) std::lround (v (len)));
            p.refreshSync = true;  p.refreshDiv = juce::jlimit (0, stut::numRefreshDivs - 1, (int) std::lround (v (refresh)));
            p.depth = v (depth);  p.swing = v (swing);  p.roll = v (roll);  p.pitch = v (pitch);  p.reverse = v (reverse);  p.stop = v (stop);
            p.freeze = v (freeze) > 0.5f;  p.mix = v (mix);  p.volumeDb = 0.0f;
            const float g = v (gate);
            p.modOn.fill (false);
            p.modOn[(size_t) stut::modGate] = g > 0.001f;  p.amt[(size_t) stut::modGate] = g;
        }
    private:
        const std::atomic<float>* on = nullptr; const std::atomic<float>* follow = nullptr; const std::atomic<float>* len = nullptr;
        const std::atomic<float>* refresh = nullptr; const std::atomic<float>* depth = nullptr; const std::atomic<float>* swing = nullptr;
        const std::atomic<float>* roll = nullptr; const std::atomic<float>* pitch = nullptr; const std::atomic<float>* reverse = nullptr;
        const std::atomic<float>* stop = nullptr; const std::atomic<float>* gate = nullptr; const std::atomic<float>* freeze = nullptr;
        const std::atomic<float>* mix = nullptr;
    };
};

} // namespace skweepy::bass
