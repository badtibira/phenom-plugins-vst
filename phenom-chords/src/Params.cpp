#include "Params.h"

namespace pc
{
const std::vector<Spec>& specs()
{
    static const std::vector<Spec> all = []
    {
        std::vector<Spec> v; const char* ids[] = { "chords", "runs", "bass", "melody" }; const float level[] = { 0.62f, 0.62f, 0.66f, 0.55f }, reverb[] = { 0.25f, 0.3f, 0.03f, 0.35f }, tone[] = { 1, 1, 0.8f, 1 }, release[] = { 0.35f, 0.4f, 0.12f, 0.35f };
        for (int p = 0; p < numParts; ++p)
        {
            const juce::String i (ids[p]), n (partNames[p]);
            v.push_back ({ i + "_on", n + " on", B, 0, 1, p == pMelody ? 0.0f : 1.0f, 0, "" });
            v.push_back ({ i + "_level", n + " level", F, 0, 1, level[p], 0, "%" });
            v.push_back ({ i + "_pan", n + " pan", F, -1, 1, 0, 0, "pan" });
            v.push_back ({ i + "_octave", n + " octave", I, -3, 3, 0, 0, "" });
            v.push_back ({ i + "_tone", n + " tone", F, 0, 1, tone[p], 0, "%" });
            v.push_back ({ i + "_attack", n + " attack", F, 0.001f, 4, 0.002f, 0.25f, "s" });
            v.push_back ({ i + "_release", n + " release", F, 0.01f, 6, release[p], 0.6f, "s" });
            v.push_back ({ i + "_drive", n + " drive", F, 0, 1, 0, 0, "%" });
            v.push_back ({ i + "_delay", n + " echo", F, 0, 1, p == pRuns || p == pMelody ? 0.15f : 0.0f, 0, "%" });
            v.push_back ({ i + "_reverb", n + " reverb", F, 0, 1, reverb[p], 0, "%" });
        }
        v.push_back ({ "master", "Master", F, -36, 6, 0, -9, "dB" }); v.push_back ({ "room", "Reverb size", F, 0, 1, 0.45f, 0, "%" });
        v.push_back ({ "echo_time", "Echo time", C, 0, 5, 2, 0, "" }); v.push_back ({ "echo_feedback", "Echo repeats", F, 0, 0.9f, 0.35f, 0, "%" });
        v.push_back ({ "follow", "Plays with FL Studio", B, 0, 1, 1, 0, "" }); v.push_back ({ "midi_out", "Send MIDI out", B, 0, 1, 0, 0, "" });
        return v;
    }();
    return all;
}
static const char* const echoNames[] = { "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
juce::String formatValue (int p, float v)
{
    const auto& s = specs()[(size_t) p]; const juce::String u (s.unit);
    if (s.kind == C) return echoNames[juce::jlimit (0, 5, (int) v)];
    if (s.kind == B) return v > 0.5f ? "On" : "Off";
    if (s.kind == I) return (v > 0 ? "+" : "") + juce::String ((int) v);
    if (u == "%") return juce::String (juce::roundToInt (v * 100)) + "%";
    if (u == "pan") return std::abs (v) < 0.005f ? juce::String ("Centre") : juce::String (juce::roundToInt (std::abs (v) * 100)) + (v < 0 ? " left" : " right");
    if (u == "s") return v < 1 ? juce::String (juce::roundToInt (v * 1000)) + " ms" : juce::String (v, 2) + " s";
    return juce::String (v, 1) + " " + u;
}
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int p = 0; p < numParams; ++p)
    {
        const auto& s = specs()[(size_t) p]; const juce::ParameterID id (s.id, 1); auto text = [p] (float v, int) { return formatValue (p, v); };
        if (s.kind == B) l.add (std::make_unique<juce::AudioParameterBool> (id, s.name, s.def > 0.5f));
        else if (s.kind == I) l.add (std::make_unique<juce::AudioParameterInt> (id, s.name, (int) s.lo, (int) s.hi, (int) s.def));
        else if (s.kind == C) { juce::StringArray a; for (auto* e : echoNames) a.add (e); l.add (std::make_unique<juce::AudioParameterChoice> (id, s.name, a, (int) s.def)); }
        else { juce::NormalisableRange<float> r (s.lo, s.hi); if (s.middle != 0) r.setSkewForCentre (s.middle); l.add (std::make_unique<juce::AudioParameterFloat> (id, s.name, r, s.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction (text))); }
    }
    return l;
}
}
