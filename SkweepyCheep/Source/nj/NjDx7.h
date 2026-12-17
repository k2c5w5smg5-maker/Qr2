// Nightjar: reading Yamaha DX7 patches. A bank (a .syx of 32 voices, 4104 bytes) or a single voice (163 bytes) becomes
// Nightjar presets: the six operators A-F as DX7 operators 1-6, the algorithm as the matrix, the DX7's envelopes as 5-point envelopes,
// its LFO as LFO 1 with the pitch and amplitude modulation put in the mod matrix. No patches come with it: you bring your own.
#pragma once

#include <juce_core/juce_core.h>

#include <cmath>
#include <utility>
#include <vector>

#include "NjEngine.h"

namespace skweepy::nj
{

using ValueList = std::vector<std::pair<juce::String, float>>;

struct Algorithm { std::vector<std::pair<int, int>> edges;  int fbFrom = 5, fbTo = 5; };     // 0-based ops; edges are (modulator, modulated)

// the DX7's 32 algorithms, in its own numbering (1..32)
inline Algorithm dxAlgorithm (int number)
{
    // each: the edges as "ab" pairs (a modulates b, ops 1-6), then the feedback as "ff" (an op on itself) or a loop "ab"
    static const char* table[32][2] = {
        { "21 65 54 43", "66" },          { "21 65 54 43", "22" },          { "32 21 65 54", "66" },          { "32 21 65 54", "46" },
        { "21 43 65", "66" },             { "21 43 65", "56" },             { "21 43 53 65", "66" },          { "21 43 53 65", "44" },
        { "21 43 53 65", "22" },          { "32 21 54 64", "33" },          { "32 21 54 64", "66" },          { "21 43 53 63", "22" },
        { "21 43 53 63", "66" },          { "21 43 54 64", "66" },          { "21 43 54 64", "22" },          { "21 31 43 51 65", "66" },
        { "21 31 43 51 65", "22" },       { "21 31 41 54 65", "33" },       { "32 21 64 65", "66" },          { "31 32 54 64", "33" },
        { "31 32 64 65", "33" },          { "21 63 64 65", "66" },          { "32 64 65", "66" },             { "63 64 65", "66" },
        { "64 65", "66" },                { "32 54 64", "66" },             { "32 54 64", "33" },             { "21 54 43", "55" },
        { "43 65", "66" },                { "54 43", "55" },                { "65", "66" },                   { "", "66" } };
    Algorithm a;
    const int n = std::clamp (number, 1, 32) - 1;
    for (auto t : juce::StringArray::fromTokens (table[n][0], " ", ""))
        if (t.length() == 2) a.edges.push_back ({ t[0] - '1', t[1] - '1' });
    const juce::String fb (table[n][1]);
    a.fbFrom = fb[0] - '1';  a.fbTo = fb[1] - '1';
    return a;
}

inline bool isCarrier (const Algorithm& a, int op)
{
    for (auto& e : a.edges) if (e.first == op) return false;
    return true;
}

// sets the matrix and the outputs of A-F to an algorithm: every link at depth `depth`, the carriers at `out`, feedback `fb` (0..1)
inline void addAlgorithm (ValueList& v, int number, float depth, float out, float fb);

namespace dx
{
    inline float levelGain (int l)                   { return l <= 0 ? 0.0f : std::pow (2.0f, (float) (std::clamp (l, 0, 99) - 99) * 0.75f / 6.02f); }
    inline float outGain (int ol)                    { return ol <= 0 ? 0.0f : std::pow (2.0f, (float) (std::clamp (ol, 0, 99) - 99) / 8.0f); }
    // the time a DX7 envelope takes at rate r over a change of `span` levels (0..99)
    inline float rateMs (int r, int span, bool rising)
    {
        const float full = 41000.0f * std::exp (-0.105f * (float) std::clamp (r, 0, 99));
        const float t = full * std::max (0.03f, (float) std::abs (span) / 99.0f) * (rising ? 0.35f : 1.0f);
        return std::clamp (t, 0.5f, 20000.0f);
    }

    struct Op { int r[4], l[4], bp, ld, rd, lc, rc, rs, ams, kvs, ol, mode, coarse, fine, detune; };
    struct Voice
    {
        Op op[6];                       // op[0] is the DX7's operator 1
        int pr[4], pl[4], algo, fb, oks, lfoSpeed, lfoDelay, pmd, amd, lfoSync, lfoWave, pms, transpose;
        juce::String name;
    };

    // the bank format: 128 bytes a voice, packed
    inline Voice unpackBank (const juce::uint8* b)
    {
        Voice v {};
        for (int i = 0; i < 6; ++i)
        {
            const juce::uint8* o = b + (5 - i) * 17;        // stored operator 6 first
            Op& op = v.op[i];
            for (int k = 0; k < 4; ++k) { op.r[k] = o[k] & 127;  op.l[k] = o[4 + k] & 127; }
            op.bp = o[8] & 127;  op.ld = o[9] & 127;  op.rd = o[10] & 127;  op.lc = o[11] & 3;  op.rc = (o[11] >> 2) & 3;
            op.rs = o[12] & 7;  op.detune = (o[12] >> 3) & 15;  op.ams = o[13] & 3;  op.kvs = (o[13] >> 2) & 7;  op.ol = o[14] & 127;
            op.mode = o[15] & 1;  op.coarse = (o[15] >> 1) & 31;  op.fine = o[16] & 127;
        }
        for (int k = 0; k < 4; ++k) { v.pr[k] = b[102 + k] & 127;  v.pl[k] = b[106 + k] & 127; }
        v.algo = b[110] & 31;  v.fb = b[111] & 7;  v.oks = (b[111] >> 3) & 1;
        v.lfoSpeed = b[112] & 127;  v.lfoDelay = b[113] & 127;  v.pmd = b[114] & 127;  v.amd = b[115] & 127;
        v.lfoSync = b[116] & 1;  v.lfoWave = (b[116] >> 1) & 7;  v.pms = (b[116] >> 4) & 7;  v.transpose = b[117] & 63;
        for (int k = 0; k < 10; ++k) v.name += (juce::juce_wchar) juce::jlimit (32, 126, (int) b[118 + k]);
        v.name = v.name.trim();
        return v;
    }
    // the single-voice format: 155 bytes, one value a byte
    inline Voice unpackSingle (const juce::uint8* b)
    {
        Voice v {};
        for (int i = 0; i < 6; ++i)
        {
            const juce::uint8* o = b + (5 - i) * 21;
            Op& op = v.op[i];
            for (int k = 0; k < 4; ++k) { op.r[k] = o[k] & 127;  op.l[k] = o[4 + k] & 127; }
            op.bp = o[8];  op.ld = o[9];  op.rd = o[10];  op.lc = o[11] & 3;  op.rc = o[12] & 3;  op.rs = o[13] & 7;  op.ams = o[14] & 3;
            op.kvs = o[15] & 7;  op.ol = o[16] & 127;  op.mode = o[17] & 1;  op.coarse = o[18] & 31;  op.fine = o[19] & 127;  op.detune = o[20] & 15;
        }
        for (int k = 0; k < 4; ++k) { v.pr[k] = b[126 + k] & 127;  v.pl[k] = b[130 + k] & 127; }
        v.algo = b[134] & 31;  v.fb = b[135] & 7;  v.oks = b[136] & 1;  v.lfoSpeed = b[137];  v.lfoDelay = b[138];  v.pmd = b[139];  v.amd = b[140];
        v.lfoSync = b[141] & 1;  v.lfoWave = b[142] % 6;  v.pms = b[143] & 7;  v.transpose = b[144] & 63;
        for (int k = 0; k < 10; ++k) v.name += (juce::juce_wchar) juce::jlimit (32, 126, (int) b[145 + k]);
        v.name = v.name.trim();
        return v;
    }

    // a DX7 envelope (rates R1-R4 to levels L1-L4, held at L3) as a Nightjar envelope; level() turns a DX7 level into ours
    template <typename LevelFn>
    void envelope (ValueList& out, const juce::String& p, const int* r, const int* l, LevelFn level)
    {
        out.push_back ({ p + "_points", 5.0f });  out.push_back ({ p + "_sus", 3.0f });  out.push_back ({ p + "_loop", -1.0f });
        out.push_back ({ p + "_l0", level (l[3]) });
        int prev = l[3];
        for (int k = 0; k < 4; ++k)
        {
            out.push_back ({ p + "_t" + juce::String (k + 1), rateMs (r[k], l[k] - prev, l[k] > prev) });
            out.push_back ({ p + "_l" + juce::String (k + 1), level (l[k]) });
            out.push_back ({ p + "_c" + juce::String (k + 1), 0.0f });
            prev = l[k];
        }
    }

    inline ValueList toValues (const Voice& v)
    {
        ValueList out;
        const Algorithm alg = dxAlgorithm (v.algo + 1);
        int carriers = 0;
        for (int i = 0; i < 6; ++i) carriers += isCarrier (alg, i) ? 1 : 0;
        const float carrierTrim = 1.0f / std::sqrt ((float) std::max (1, carriers));
        for (int i = 0; i < 6; ++i)
        {
            const Op& o = v.op[i];
            const juce::String p = juce::String (opName (i)).toLowerCase();
            out.push_back ({ p + "_on", 1.0f });
            out.push_back ({ p + "_wave", 0.0f });
            if (o.mode == 0)
            {
                const float coarse = o.coarse == 0 ? 0.5f : (float) o.coarse;
                out.push_back ({ p + "_ratio", coarse * (1.0f + (float) o.fine / 100.0f) });
                out.push_back ({ p + "_fixed", 0.0f });
            }
            else
            {
                out.push_back ({ p + "_fixed", 1.0f });
                out.push_back ({ p + "_hz", std::pow (10.0f, (float) (o.coarse & 3)) * std::exp (std::log (10.0f) * (float) o.fine / 100.0f) });
            }
            out.push_back ({ p + "_cents", (float) (o.detune - 7) * 1.4f });
            out.push_back ({ p + "_vel", (float) o.kvs / 7.0f });
            out.push_back ({ p + "_rate", (float) o.rs / 7.0f });
            out.push_back ({ p + "_kbreak", (float) juce::jlimit (0, 127, o.bp + 21) });
            // the DX7's curves: 0 and 1 turn down away from the break point, 2 and 3 turn up; depth 99 is about 1 dB a semitone at most
            auto ks = [] (int depth, int curve) { return (curve <= 1 ? -1.0f : 1.0f) * (float) depth / 99.0f * (curve == 0 || curve == 3 ? 0.6f : 1.0f); };
            out.push_back ({ p + "_ksl", ks (o.ld, o.lc) });
            out.push_back ({ p + "_ksr", ks (o.rd, o.rc) });
            out.push_back ({ p + "_out", isCarrier (alg, i) ? outGain (o.ol) * carrierTrim : 0.0f });
            envelope (out, "e" + p, o.r, o.l, [] (int l) { return levelGain (l); });
            for (int j = 0; j < 6; ++j)
            {
                float m = 0.0f;
                for (auto& e : alg.edges) if (e.first == i && e.second == j) m = outGain (o.ol);
                if (i == alg.fbFrom && j == alg.fbTo) m = (float) v.fb / 7.0f * (alg.fbFrom == alg.fbTo ? 1.0f : outGain (o.ol));
                out.push_back ({ "m_" + p + juce::String (opName (j)).toLowerCase(), m });
            }
        }
        // the pitch envelope: level 50 is the note itself; the DX7 reaches four octaves either way
        envelope (out, "ep", v.pr, v.pl, [] (int l) { return juce::jlimit (-1.0f, 1.0f, (float) (l - 50) / 50.0f); });
        out.push_back ({ "ep_range", 48.0f });
        // the LFO: DX7 waves are triangle, saw down, saw up, square, sine, sample and hold
        static const int waveMap[6] = { 1, 3, 2, 4, 0, 5 };
        out.push_back ({ "lfo1_wave", (float) waveMap[juce::jlimit (0, 5, v.lfoWave)] });
        out.push_back ({ "lfo1_rate", juce::jlimit (0.01f, 40.0f, 0.062f * std::exp (0.0675f * (float) v.lfoSpeed)) });
        out.push_back ({ "lfo1_sync", 0.0f });
        out.push_back ({ "lfo1_delay", (float) v.lfoDelay * 30.0f });
        out.push_back ({ "lfo1_fade", (float) v.lfoDelay * 20.0f });
        out.push_back ({ "lfo1_retrig", (float) v.lfoSync });
        int slot = 1;
        static const float pmsSemis[8] = { 0.0f, 0.45f, 0.9f, 1.6f, 2.7f, 4.5f, 7.8f, 12.0f };
        if (v.pms > 0)
        {
            const juce::String m = "mod" + juce::String (slot++);
            out.push_back ({ m + "_src", (float) srcLfo1 });  out.push_back ({ m + "_dst", (float) dstPitch });
            out.push_back ({ m + "_amt", juce::jlimit (-1.0f, 1.0f, pmsSemis[v.pms] / 24.0f * (float) v.pmd / 99.0f) });
            // the wheel brings in vibrato too, as on the DX7
            const juce::String w = "mod" + juce::String (slot++);
            out.push_back ({ w + "_src", (float) srcWheel });  out.push_back ({ w + "_dst", (float) dstPitch });
            out.push_back ({ w + "_amt", pmsSemis[v.pms] / 24.0f * 0.25f });
        }
        static const float amsDepth[4] = { 0.0f, 0.3f, 0.6f, 1.0f };
        for (int i = 0; i < 6 && slot <= numModSlots; ++i)
            if (v.op[i].ams > 0 && v.amd > 0)
            {
                const juce::String m = "mod" + juce::String (slot++);
                out.push_back ({ m + "_src", (float) srcLfo1 });  out.push_back ({ m + "_dst", (float) (dstOpA + i) });
                out.push_back ({ m + "_amt", -amsDepth[v.op[i].ams] * (float) v.amd / 99.0f });
            }
        out.push_back ({ "transpose", (float) juce::jlimit (-48, 48, v.transpose - 24) });
        out.push_back ({ "drift", 0.0f });
        return out;
    }
} // namespace dx

struct ImportedPatch { juce::String name;  ValueList values; };

// reads a .syx file's bytes: a 32-voice bank, a single voice, or a bare 4096-byte bank without its header
inline std::vector<ImportedPatch> readDx7 (const juce::MemoryBlock& data, juce::String& error)
{
    std::vector<ImportedPatch> out;
    const auto* b = static_cast<const juce::uint8*> (data.getData());
    const size_t n = data.getSize();
    auto add = [&out] (const dx::Voice& v) { out.push_back ({ v.name.isEmpty() ? juce::String ("DX7 Voice") : v.name, dx::toValues (v) }); };
    // look for the sysex messages in the file: a file can hold several
    for (size_t i = 0; i + 6 <= n; ++i)
    {
        if (b[i] != 0xF0 || b[i + 1] != 0x43) continue;
        const int format = b[i + 3];
        if (format == 9 && i + 6 + 4096 <= n)
        {
            for (int k = 0; k < 32; ++k) add (dx::unpackBank (b + i + 6 + (size_t) k * 128));
            i += 6 + 4096;
        }
        else if (format == 0 && i + 6 + 155 <= n)
        {
            add (dx::unpackSingle (b + i + 6));
            i += 6 + 155;
        }
    }
    if (out.empty() && n == 4096)
        for (int k = 0; k < 32; ++k) add (dx::unpackBank (b + (size_t) k * 128));
    if (out.empty()) error = "This is not a DX7 patch file: no 32-voice bank (4104 bytes) or single voice (163 bytes) in it.";
    return out;
}

inline void addAlgorithm (ValueList& v, int number, float depth, float out, float fb)
{
    const Algorithm a = dxAlgorithm (number);
    for (int i = 0; i < numFm; ++i)
    {
        const juce::String p = juce::String (opName (i)).toLowerCase();
        v.push_back ({ p + "_on", 1.0f });
        v.push_back ({ p + "_out", isCarrier (a, i) ? out : 0.0f });
        for (int j = 0; j < numFm; ++j)
        {
            float m = 0.0f;
            for (auto& e : a.edges) if (e.first == i && e.second == j) m = depth;
            if (i == a.fbFrom && j == a.fbTo) m = fb;
            v.push_back ({ "m_" + p + juce::String (opName (j)).toLowerCase(), m });
        }
    }
}

} // namespace skweepy::nj
