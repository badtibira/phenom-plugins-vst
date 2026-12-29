#include "Params.h"
#include "Wavetable.h"

namespace tf
{
#define TF_SPEC(id, name, kind, lo, hi, def, curve, unit) { #id, name, kind, (float) (lo), (float) (hi), (float) (def), curve, unit },
const Spec specs[numParams] = { TF_PARAMS (TF_SPEC) };
#undef TF_SPEC

const char* const sourceNames[numSources] = { "None", "Env 1", "Env 2", "Env 3", "LFO 1", "LFO 2", "LFO 3",
    "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Velocity", "Key", "Mod Wheel", "Pressure", "Random" };

static const juce::StringArray divisionNames { "8 bar", "4 bar", "2 bar", "1 bar", "1/2.", "1/2", "1/2T", "1/4.", "1/4T", "1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32" };
const double divisionBeats[] = { 32, 16, 8, 4, 3, 2, 4.0 / 3, 1.5, 2.0 / 3, 1, 0.75, 0.5, 1.0 / 3, 0.375, 0.25, 1.0 / 6, 0.125 };

const std::array<int, numParams> destTable = []
{
    std::array<int, numParams> t {};
    for (int d = 1; d < numDests; ++d) t[(size_t) destParams[d]] = d;
    return t;
}();

float motionValue (int shape, double cycles)
{
    const float p = (float) (cycles - std::floor (cycles));
    if (shape == 0) return -std::cos (juce::MathConstants<float>::twoPi * p);
    if (shape == 1) return p < 0.5f ? 4 * p - 1 : 3 - 4 * p;
    return shape == 2 ? 2 * p - 1 : 1 - 2 * p;
}

juce::StringArray choicesFor (int p)
{
    const juce::String id (specs[p].id);
    if (id.endsWith ("_table"))   return tableNames();
    if (id.endsWith ("_warp"))    return { "No warp", "Sync", "Skew", "Squeeze", "Mirror", "Steps", "FM", "Ring" };
    if (id == "mot_mode")         return { "Together", "Opposite", "A to B" };
    if (id == "mot_shape")        return { "Smooth", "Triangle", "Ramp up", "Ramp down" };
    if (id == "sub_shape")        return { "Sine", "Triangle", "Saw", "Square" };
    if (id == "flt_type")         return { "Low 12", "Low 24", "High 12", "High 24", "Band 12", "Band 24", "Notch" };
    if (id.endsWith ("_shape"))   return { "Sine", "Triangle", "Ramp down", "Ramp up", "Square", "Random", "Drawn" };
    if (id.endsWith ("_div"))     return divisionNames;
    if (id.startsWith ("lfo"))    return { "Retrigger", "Free", "One shot" };
    if (id == "voice_mode")       return { "Poly", "Mono", "Legato" };
    if (id == "dist_mode")        return { "Warm", "Clip", "Fold", "Crush" };
    if (id.endsWith ("_src"))     return juce::StringArray (sourceNames, numSources);
    if (id.endsWith ("_dst"))
    {
        juce::StringArray s { "None" };
        for (int d = 1; d < numDests; ++d) s.add (specs[destParams[d]].name);
        return s;
    }
    jassertfalse;
    return { "?" };
}

juce::String formatValue (int p, float v)
{
    const auto& s = specs[p];
    const juce::String u (s.unit);
    if (s.kind == C) return choicesFor (p)[juce::roundToInt (v)];
    if (s.kind == B) return v > 0.5f ? "On" : "Off";
    if (s.kind == I) return ((s.lo < 0 && v > 0) ? "+" : "") + juce::String (juce::roundToInt (v));
    if (u == "%")  return juce::String (juce::roundToInt (v * 100)) + "%";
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

static float parseValue (int p, const juce::String& text)
{
    const auto& s = specs[p];
    const juce::String u (s.unit), t = text.trim().toLowerCase();
    float v = t.getFloatValue();
    if (u == "%")  v /= 100;
    if (u == "pan") v = (t.contains ("l") ? -std::abs (v) : v) / 100;
    if (u == "Hz" && t.contains ("k")) v *= 1000;
    if (u == "s" && t.contains ("ms")) v /= 1000;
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
