#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

// One table describes every parameter. X(id, display name, kind, min, max, default, curve, unit)
// kind: F float, I int, B on/off, C choice.  curve: 0 linear, 1 logarithmic, 2 cubic.
// Saved projects depend on the ids and on the order of all choices. Only append.
namespace pm
{
enum Kind { F, I, B, C };
enum Curve { Lin, Log, Cub };

#define PM_STEP(n, X) \
    X(s##n##_hit,  "Step " #n " Hit",  C, 0, 0, 0, Lin, "") \
    X(s##n##_note, "Step " #n " Note", I, -12, 12, 0, Lin, "st")

#define PM_PARAMS(X) \
    X(in_gain, "Input", F, -24, 24, 0, Lin, "dB") \
    X(sens, "Catch", F, 0, 1, 0.5f, Lin, "%") \
    X(live, "Live", B, 0, 1, 0, Lin, "") \
    X(rhythm, "Rhythm", C, 0, 0, 0, Lin, "") \
    X(rate, "Step Length", C, 0, 0, 2, Lin, "") \
    X(steps, "Steps", I, 2, 16, 16, Lin, "") \
    X(chord, "Chord", C, 0, 0, 2, Lin, "") \
    X(tuning, "Tuning", C, 0, 0, 2, Lin, "") \
    X(strum, "Strum", F, 0, 0.06f, 0.006f, Lin, "s") \
    X(mute, "Palm Mute", F, 0, 1, 0.5f, Lin, "%") \
    X(ring, "Ring Out", F, 0, 1, 0.6f, Lin, "%") \
    X(pick, "Pick", F, 0, 1, 0.55f, Lin, "%") \
    X(creep, "Creep", F, 0, 1, 0, Lin, "%") \
    X(chords, "Chords Level", F, 0, 1, 0.8f, Lin, "%") \
    X(wave, "Wave Level", F, 0, 1, 0.5f, Lin, "%") \
    X(wave_oct, "Wave Octave", I, -2, 1, -1, Lin, "") \
    X(wave_fifth, "Wave Fifth", F, 0, 1, 0.5f, Lin, "%") \
    X(wave_rip, "Wave Rip", F, 0, 1, 0.2f, Lin, "%") \
    X(bass, "Bass Level", F, 0, 1, 0.5f, Lin, "%") \
    X(grit, "Bass Grit", F, 0, 1, 0.4f, Lin, "%") \
    X(dry, "Original Level", F, 0, 1, 0, Lin, "%") \
    X(amp, "Amp", C, 0, 0, 0, Lin, "") \
    X(gain, "Gain", F, 0, 1, 0.65f, Lin, "%") \
    X(tight, "Tight", F, 0, 1, 0.45f, Lin, "%") \
    X(gate, "Gate", F, 0, 1, 0.45f, Lin, "%") \
    X(low, "Low", F, -12, 12, 2, Lin, "dB") \
    X(mid, "Mid", F, -12, 12, -3, Lin, "dB") \
    X(high, "High", F, -12, 12, 1, Lin, "dB") \
    X(wide, "Wide", F, 0, 1, 0.85f, Lin, "%") \
    X(cab, "Cabinet", C, 0, 0, 0, Lin, "") \
    X(wah, "Wah", F, 0, 1, 0, Lin, "%") \
    X(wah_div, "Wah Speed", C, 0, 0, 5, Lin, "") \
    X(flange, "Flange", F, 0, 1, 0, Lin, "%") \
    X(radio, "Radio", F, 0, 1, 0, Lin, "%") \
    X(dly_mix, "Echo", F, 0, 1, 0, Lin, "%") \
    X(dly_div, "Echo Division", C, 0, 0, 6, Lin, "") \
    X(dly_fb, "Echo Repeats", F, 0, 0.95f, 0.35f, Lin, "%") \
    X(rev_mix, "Reverb", F, 0, 1, 0.06f, Lin, "%") \
    X(rev_size, "Reverb Size", F, 0, 1, 0.35f, Lin, "%") \
    X(master, "Master", F, -36, 6, -4, Lin, "dB") \
    X(key, "Key", C, 0, 0, 0, Lin, "") \
    X(scale, "Scale", C, 0, 0, 0, Lin, "") \
    X(note0, "Note C", B, 0, 1, 1, Lin, "") X(note1, "Note C#", B, 0, 1, 1, Lin, "") X(note2, "Note D", B, 0, 1, 1, Lin, "") \
    X(note3, "Note D#", B, 0, 1, 1, Lin, "") X(note4, "Note E", B, 0, 1, 1, Lin, "") X(note5, "Note F", B, 0, 1, 1, Lin, "") \
    X(note6, "Note F#", B, 0, 1, 1, Lin, "") X(note7, "Note G", B, 0, 1, 1, Lin, "") X(note8, "Note G#", B, 0, 1, 1, Lin, "") \
    X(note9, "Note A", B, 0, 1, 1, Lin, "") X(note10, "Note A#", B, 0, 1, 1, Lin, "") X(note11, "Note B", B, 0, 1, 1, Lin, "") \
    PM_STEP(1, X) PM_STEP(2, X) PM_STEP(3, X) PM_STEP(4, X) PM_STEP(5, X) PM_STEP(6, X) PM_STEP(7, X) PM_STEP(8, X) \
    PM_STEP(9, X) PM_STEP(10, X) PM_STEP(11, X) PM_STEP(12, X) PM_STEP(13, X) PM_STEP(14, X) PM_STEP(15, X) PM_STEP(16, X) \
    X(take, "Capture Length", C, 0, 0, 2, Lin, "")

#define PM_ENUM(id, name, kind, lo, hi, def, curve, unit) id,
enum ParamIndex { PM_PARAMS(PM_ENUM) numParams };
#undef PM_ENUM

struct Spec { const char* id; const char* name; Kind kind; float lo, hi, def; Curve curve; const char* unit; };
extern const Spec specs[numParams];

enum Hit { hitRest, hitChug, hitOpen, hitHold, hitSqueal, hitDead, hitScratch, numHits };
enum Rhythm { rhythmFollow, rhythmRiff, rhythmAlways };
constexpr int numSteps = 16;

inline float fromNorm (const Spec& s, float n)
{
    n = juce::jlimit (0.0f, 1.0f, n);
    if (s.curve == Log) return s.lo * std::pow (s.hi / s.lo, n);
    if (s.curve == Cub) return s.lo + (s.hi - s.lo) * n * n * n;
    return s.lo + (s.hi - s.lo) * n;
}
inline float toNorm (const Spec& s, float v)
{
    v = juce::jlimit (s.lo, s.hi, v);
    if (s.curve == Log) return std::log (v / s.lo) / std::log (s.hi / s.lo);
    if (s.curve == Cub) return std::cbrt ((v - s.lo) / (s.hi - s.lo));
    return (v - s.lo) / (s.hi - s.lo);
}

constexpr int scaleCustom = 11;
int noteMask (int key, int scale, int custom);
int snapNote (int note, int mask);      // the nearest allowed note
extern const char* const noteNames[12];
juce::String noteName (int note);       // FL Studio's octave numbers

struct Chord { const char* name; const char* suffix; int count; int notes[4]; };
extern const Chord chordTypes[];
extern const int numChords;             // the last one takes the notes held on the keys
extern const int lowNotes[];            // the lowest string of each tuning

juce::StringArray choicesFor (int param);
juce::String formatValue (int param, float value);
float parseValue (int param, const juce::String&);
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
int findParam (const juce::String& id);
extern const double divisionBeats[];    // echo and wah
extern const double stepBeats[];        // rate
extern const int takeBars[];
}
