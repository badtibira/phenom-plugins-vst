#include "Params.h"
#include "Sounds.h"

namespace pl
{
#define PL_SPEC(id, name, kind, lo, hi, def, curve, unit) { #id, name, kind, (float) (lo), (float) (hi), (float) (def), curve, unit },
const Spec specs[numParams] = { PL_PARAMS (PL_SPEC) };
#undef PL_SPEC

const char* const sourceNames[numSources] = { "None", "Env 1", "Env 2", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
    "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Velocity", "Key", "Mod Wheel", "Pressure", "Random", "Orb X", "Orb Y" };
const char* const sourceIds[numSources] = { "", "env1", "env2", "lfo1", "lfo2", "lfo3", "lfo4",
    "macro1", "macro2", "macro3", "macro4", "vel", "key", "wheel", "press", "rand", "orbx", "orby" };

static const juce::StringArray divisionNames { "8 bar", "4 bar", "2 bar", "1 bar", "1/2.", "1/2", "1/2T", "1/4.", "1/4T", "1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32" };
const double divisionBeats[] = { 32, 16, 8, 4, 3, 2, 4.0 / 3, 1.5, 2.0 / 3, 1, 0.75, 0.5, 1.0 / 3, 0.375, 0.25, 1.0 / 6, 0.125 };
const float fmRatios[] = { 0.25f, 0.5f, 1, 1.5f, 2, 3, 3.5f, 4, 5, 7, 11, 14 };

const std::array<int, numParams> destTable = []
{
    std::array<int, numParams> t {};
    for (int d = 1; d < numDests; ++d) t[(size_t) destParams[d]] = d;
    return t;
}();

int findParam (const juce::String& id)
{
    static const std::map<juce::String, int> all = [] { std::map<juce::String, int> m; for (int p = 0; p < numParams; ++p) m[specs[p].id] = p; return m; }();
    const auto it = all.find (id);
    return it == all.end() ? -1 : it->second;
}

juce::Point<float> orbPath (int path, double cycles)
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    const float p = (float) (cycles - std::floor (cycles)), a = twoPi * p;
    switch (path)
    {
        case 0: return { std::sin (a), std::cos (a) };                          // circle
        case 1: return { std::sin (a), std::sin (2 * a) };                      // figure 8
        case 2:                                                                 // square, visiting each layer in turn
        {
            const float q = p * 4; const int side = (int) q; float t = q - (float) side; t = t * t * (3 - 2 * t);
            const juce::Point<float> c[5] { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 }, { -1, 1 } };
            return c[side] + (c[side + 1] - c[side]) * t;
        }
        case 3: return { std::sin (a), 0 };                                     // side to side
        case 4: return { 0, std::sin (a) };                                     // up and down
        default:                                                                // wander: slow and never quite repeating
        {
            const double t = cycles * juce::MathConstants<double>::twoPi;
            return { (float) (0.6 * std::sin (t) + 0.4 * std::sin (t * 0.618 + 1.3)), (float) (0.6 * std::sin (t * 0.794 + 2.1) + 0.4 * std::sin (t * 1.272)) };
        }
    }
}

juce::StringArray choicesFor (int p)
{
    const juce::String id (specs[p].id);
    if (id.startsWith ("mod") && id.endsWith ("_src")) { juce::StringArray s; for (auto* n : sourceNames) s.add (n); return s; }
    if (id.endsWith ("_dst"))
    {
        juce::StringArray s { "None" };
        for (int d = 1; d < numDests; ++d) s.add (specs[destParams[d]].name);
        return s;
    }
    if (id.endsWith ("_src"))     { static const auto n = Library::names(); return n; }
    if (id.endsWith ("_ratio"))   return { "1/4", "1/2", "1", "1.5", "2", "3", "3.5", "4", "5", "7", "11", "14" };
    if (id.endsWith ("_ftype"))   return { "Filter off", "Low 12", "Low 24", "High 12", "High 24", "Band", "Notch", "Comb", "Vowel" };
    if (id == "orb_path")         return { "Circle", "Figure 8", "Square", "Side to side", "Up and down", "Wander" };
    if (id == "voice_mode")       return { "Poly", "Mono", "Legato" };
    if (id == "arp_mode")         return { "Up", "Down", "Up and down", "As played", "Random", "Chord" };
    if (id == "dist_mode")        return { "Warm", "Hard", "Fold", "Crush" };
    if (id.endsWith ("_shape"))   return { "Sine", "Triangle", "Ramp down", "Ramp up", "Square", "Steps", "Drift" };
    if (id.startsWith ("lfo"))    { if (id.endsWith ("_mode")) return { "Each note", "Free", "One shot" }; }
    else if (id.endsWith ("_mode")) return { "Play", "Reverse", "Grains" };
    if (id.endsWith ("_div"))     return divisionNames;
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
