#include "Params.h"

namespace pv
{
#define PV_SPEC(id, name, kind, lo, hi, def, curve, unit) { #id, name, kind, (float) (lo), (float) (hi), (float) (def), curve, unit },
const Spec specs[numParams] = { PV_PARAMS (PV_SPEC) };
#undef PV_SPEC

const char* const sourceNames[numSources] = { "None", "LFO 1", "LFO 2", "Voice level", "Voice pitch", "Note shape", "Velocity", "Mod wheel", "Random" };
const char* const sourceIds[numSources] = { "none", "lfo1", "lfo2", "voice", "voicepitch", "env", "velocity", "wheel", "random" };

static const juce::StringArray divisionNames { "8 bar", "4 bar", "2 bar", "1 bar", "1/2.", "1/2", "1/2T", "1/4.", "1/4T", "1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32" };
const double divisionBeats[] = { 32, 16, 8, 4, 3, 2, 4.0 / 3, 1.5, 2.0 / 3, 1, 0.75, 0.5, 1.0 / 3, 0.375, 0.25, 1.0 / 6, 0.125 };
const int loopBars[] = { 0, 1, 2, 4, 8 };

const std::array<int, numParams> destTable = []
{
    std::array<int, numParams> t {};
    for (int d = 1; d < numDests; ++d) t[(size_t) destParams[d]] = d;
    return t;
}();

int findParam (const juce::String& id) { for (int p = 0; p < numParams; ++p) if (id == specs[p].id) return p; return -1; }

const char* const noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const struct { const char* name; int mask; } scales[] = { { "All notes", 0xfff }, { "Major", 0xab5 }, { "Minor", 0x5ad }, { "Harmonic minor", 0x9ad }, { "Major pentatonic", 0x295 },
    { "Minor pentatonic", 0x4a9 }, { "Blues", 0x4e9 }, { "Dorian", 0x6ad }, { "Phrygian", 0x5ab }, { "Lydian", 0xad5 }, { "Mixolydian", 0x6b5 }, { "My notes", 0 } };
int noteMask (int root, int which, int custom)
{
    if (which == scaleCustom) return custom != 0 ? custom : 0xfff;
    const int m = scales[which].mask; return ((m << root) | (m >> (12 - root))) & 0xfff;
}
int snapNote (int note, int mask)
{
    for (int d = 0; d < 12; ++d) { if (mask >> ((note - d + 120) % 12) & 1) return note - d; if (mask >> ((note + d) % 12) & 1) return note + d; }
    return note;
}

juce::StringArray choicesFor (int p)
{
    const juce::String id (specs[p].id);
    if (id.endsWith ("_way"))    return { "Forward", "Backward", "Half speed", "Double speed" };
    if (id == "key")             return juce::StringArray (noteNames, 12);
    if (id == "scale")           { juce::StringArray s; for (auto& x : scales) s.add (x.name); return s; }
    if (id.startsWith ("tune"))  { juce::StringArray s (noteNames, 12); s.insert (0, "As sung"); return s; }
    if (id == "in_from")         return { "Auto", "Left", "Right" };
    if (id == "rec_len")         return { "Free length", "1 bar", "2 bars", "4 bars", "8 bars" };
    if (id == "rec_start")       return { "On the next bar", "Right away", "When I sing" };
    if (id == "flt_type")        return { "Filter off", "Low pass", "High pass", "Phone" };
    if (id == "tab_src")         return { "Loop 1", "Loop 2", "Loop 3", "Loop 4" };
    if (id == "tab_style")       return { "Smooth", "Natural", "Gritty" };
    if (id == "tab_move")        return { "Hold still", "Speak once", "Speak on repeat", "Back and forth" };
    if (id.endsWith ("_shape"))  return { "Sine", "Triangle", "Ramp down", "Ramp up", "Square", "Steps" };
    if (id.endsWith ("_div"))    return divisionNames;
    if (id.endsWith ("_src"))    { juce::StringArray s; for (auto* n : sourceNames) s.add (n); return s; }
    if (id.endsWith ("_dst"))    { juce::StringArray s { "None" }; for (int d = 1; d < numDests; ++d) s.add (specs[destParams[d]].name); return s; }
    jassertfalse; return { "?" };
}

juce::String formatValue (int p, float v)
{
    const auto& s = specs[p]; const juce::String u (s.unit);
    if (s.kind == C) return choicesFor (p)[juce::roundToInt (v)];
    if (s.kind == B) return v > 0.5f ? "On" : "Off";
    if (u == "key") return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 5);   // FL Studio calls middle C "C5"
    if (s.kind == I) return ((s.lo < 0 && v > 0) ? "+" : "") + juce::String (juce::roundToInt (v));
    if (u == "%")  return juce::String (juce::roundToInt (v * 100)) + "%";
    if (u == "st") return (v > 0.005f ? "+" : "") + (std::abs (v - std::round (v)) < 0.005f ? juce::String (juce::roundToInt (v)) : juce::String (v, 2)) + " st";
    if (u == "pan")
    {
        const int n = juce::roundToInt (std::abs (v) * 100);
        return n == 0 ? juce::String ("Center") : juce::String (n) + (v < 0 ? " L" : " R");
    }
    if (u == "Hz") return v >= 1000 ? juce::String (v / 1000, 2) + " kHz" : juce::String (v, v < 20 ? 2 : 0) + " Hz";
    if (u == "s")  return v < 1 ? juce::String (v * 1000, v < 0.01f ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
    if (u == "dB") return juce::String (v, 1) + " dB";
    if (u == "x")  return juce::String (v, 2) + "x";
    if (u == "ct") return juce::String (juce::roundToInt (v)) + " ct";
    return juce::String (v, 2);
}

float parseValue (int p, const juce::String& text)
{
    const auto& s = specs[p];
    const juce::String u (s.unit), t = text.trim().toLowerCase();
    float v = t.getFloatValue();
    if (u == "%")  v /= 100;
    if (u == "pan") v = (t.contains ("l") ? -std::abs (v) : v) / 100;
    if (u == "Hz" && t.contains ("k")) v *= 1000;
    if (u == "s" && t.contains ("ms")) v /= 1000;
    if (u == "key" && ! t.containsOnly ("0123456789"))
        for (int k = 0; k < 128; ++k) if (formatValue (p, (float) k).toLowerCase() == t) v = (float) k;
    return juce::jlimit (s.lo, s.hi, v);
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < numParams; ++p)
    {
        const auto& s = specs[p];
        const juce::ParameterID id { s.id, 1 };
        if (s.kind == B) layout.add (std::make_unique<juce::AudioParameterBool> (id, s.name, s.def > 0.5f));
        else if (s.kind == I) layout.add (std::make_unique<juce::AudioParameterInt> (id, s.name, (int) s.lo, (int) s.hi, (int) s.def));
        else if (s.kind == C) layout.add (std::make_unique<juce::AudioParameterChoice> (id, s.name, choicesFor (p), (int) s.def));
        else
        {
            juce::NormalisableRange<float> range (s.lo, s.hi,
                [p] (float, float, float n) { return fromNorm (specs[p], n); },
                [p] (float, float, float v) { return toNorm (specs[p], v); },
                [] (float lo, float hi, float v) { return juce::jlimit (lo, hi, v); });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, s.name, range, s.def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([p] (float v, int) { return formatValue (p, v); })
                    .withValueFromStringFunction ([p] (const juce::String& t) { return parseValue (p, t); })));
        }
    }
    return layout;
}
}
