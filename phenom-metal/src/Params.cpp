#include "Params.h"

namespace pm
{
#define PM_SPEC(id, name, kind, lo, hi, def, curve, unit) { #id, name, kind, (float) (lo), (float) (hi), (float) (def), curve, unit },
const Spec specs[numParams] = { PM_PARAMS (PM_SPEC) };
#undef PM_SPEC

const double divisionBeats[] = { 4, 2, 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.25 };
const double stepBeats[] = { 1, 0.5, 0.25, 0.125, 1.0 / 3, 1.0 / 6 };
const int takeBars[] = { 1, 2, 4, 8 };
const int lowNotes[] = { 40, 38, 36, 35, 34, 33, 32, 31, 28 };
const Chord chordTypes[] = {
    { "Single note", "", 1, { 0 } }, { "Octave", " oct", 2, { 0, 12 } }, { "Power chord", "5", 3, { 0, 7, 12 } }, { "Big power chord", "5", 4, { 0, 7, 12, 19 } },
    { "Flat five", "(b5)", 3, { 0, 6, 12 } }, { "Flat nine", "5(b9)", 3, { 0, 7, 13 } }, { "Flat six", "(b6)", 3, { 0, 8, 12 } }, { "Fourth", "/4", 3, { 0, 5, 12 } },
    { "Minor", "m", 4, { 0, 7, 12, 15 } }, { "Minor add nine", "m(add9)", 4, { 0, 7, 14, 15 } }, { "Minor seven", "m7", 4, { 0, 7, 10, 15 } }, { "Sus two", "sus2", 3, { 0, 7, 14 } }, { "Sus four", "sus4", 4, { 0, 7, 12, 17 } },
    { "Keys I hold", "", 3, { 0, 7, 12 } } };
const int numChords = (int) std::size (chordTypes);

int findParam (const juce::String& id) { for (int p = 0; p < numParams; ++p) if (id == specs[p].id) return p; return -1; }

const char* const noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
juce::String noteName (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 5); }
static const struct { const char* name; int mask; } scales[] = { { "All notes", 0xfff }, { "Major", 0xab5 }, { "Minor", 0x5ad }, { "Harmonic minor", 0x9ad }, { "Phrygian", 0x5ab }, { "Phrygian dominant", 0x5b3 },
    { "Locrian", 0x56b }, { "Minor pentatonic", 0x4a9 }, { "Blues", 0x4e9 }, { "Dorian", 0x6ad }, { "Half-whole", 0x6db }, { "My notes", 0 } };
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
    if (id == "rhythm")         return { "Follow my sound", "Riff while I play", "Riff all the time" };
    if (id == "rate")           return { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" };
    if (id == "chord")          { juce::StringArray s; for (auto& c : chordTypes) s.add (c.name); return s; }
    if (id == "tuning")         return { "E standard", "Drop D", "Drop C", "Drop B", "Drop A#", "Drop A", "Drop G#", "Drop G", "Drop E" };
    if (id == "amp")            return { "Scooped", "Tight", "Wall", "Rust", "Half clean" };
    if (id == "cab")            return { "4x12 cabinet", "Dark cabinet", "Bright cabinet", "No cabinet" };
    if (id.endsWith ("_hit"))   return { "Rest", "Chug", "Open", "Hold", "Squeal", "Dead", "Scratch" };
    if (id.endsWith ("_div"))   return { "1 bar", "1/2", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16" };
    if (id == "take")           return { "1 bar", "2 bars", "4 bars", "8 bars" };
    if (id == "key")            return juce::StringArray (noteNames, 12);
    if (id == "scale")          { juce::StringArray s; for (auto& x : scales) s.add (x.name); return s; }
    jassertfalse; return { "?" };
}

juce::String formatValue (int p, float v)
{
    const auto& s = specs[p]; const juce::String u (s.unit);
    if (s.kind == C) return choicesFor (p)[juce::roundToInt (v)];
    if (s.kind == B) return v > 0.5f ? "On" : "Off";
    if (s.kind == I) return ((s.lo < 0 && v > 0) ? "+" : "") + juce::String (juce::roundToInt (v));
    if (u == "%")  return juce::String (juce::roundToInt (v * 100)) + "%";
    if (u == "s")  return v < 1 ? juce::String (v * 1000, 0) + " ms" : juce::String (v, 2) + " s";
    if (u == "dB") return juce::String (v, 1) + " dB";
    return juce::String (v, 2);
}

float parseValue (int p, const juce::String& text)
{
    const auto& s = specs[p]; const juce::String u (s.unit), t = text.trim().toLowerCase();
    float v = t.getFloatValue();
    if (u == "%")  v /= 100;
    if (u == "s" && t.contains ("ms")) v /= 1000;
    return juce::jlimit (s.lo, s.hi, v);
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < numParams; ++p)
    {
        const auto& s = specs[p]; const juce::ParameterID id { s.id, 1 };
        if (s.kind == B) layout.add (std::make_unique<juce::AudioParameterBool> (id, s.name, s.def > 0.5f));
        else if (s.kind == I) layout.add (std::make_unique<juce::AudioParameterInt> (id, s.name, (int) s.lo, (int) s.hi, (int) s.def));
        else if (s.kind == C) layout.add (std::make_unique<juce::AudioParameterChoice> (id, s.name, choicesFor (p), (int) s.def));
        else
        {
            juce::NormalisableRange<float> range (s.lo, s.hi, [p] (float, float, float n) { return fromNorm (specs[p], n); }, [p] (float, float, float v) { return toNorm (specs[p], v); },
                [] (float lo, float hi, float v) { return juce::jlimit (lo, hi, v); });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, s.name, range, s.def, juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([p] (float v, int) { return formatValue (p, v); }).withValueFromStringFunction ([p] (const juce::String& t) { return parseValue (p, t); })));
        }
    }
    return layout;
}
}
