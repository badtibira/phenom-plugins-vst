#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

// One table describes every parameter. X(id, display name, kind, min, max, default, curve, unit)
// kind: F float, I int, B on/off, C choice.  curve: 0 linear, 1 logarithmic, 2 cubic.
// Saved projects depend on the ids and on the order of the modulation lists. Only append.
namespace pv
{
enum Kind { F, I, B, C };
enum Curve { Lin, Log, Cub };

#define PV_LOOP(p, n, X) \
    X(p##_rec,   "Loop " n " Record", B, 0, 1, 0, Lin, "") \
    X(p##_play,  "Loop " n " Play",   B, 0, 1, 1, Lin, "") \
    X(p##_level, "Loop " n " Level",  F, 0, 1, 0.8f, Lin, "%") \
    X(p##_pan,   "Loop " n " Pan",    F, -1, 1, 0, Lin, "pan") \
    X(p##_way,   "Loop " n " Playback", C, 0, 0, 0, Lin, "") \
    X(p##_fx,    "Loop " n " Voice Changer", B, 0, 1, 0, Lin, "") \
    X(p##_from,  "Loop " n " Table Start", F, 0, 1, 0, Lin, "%") \
    X(p##_to,    "Loop " n " Table End",   F, 0, 1, 1, Lin, "%")

#define PV_LFO(n, rateDef, X) \
    X(lfo##n##_shape, "LFO " #n " Shape", C, 0, 0, 0, Lin, "") \
    X(lfo##n##_rate,  "LFO " #n " Rate",  F, 0.02f, 40, rateDef, Log, "Hz") \
    X(lfo##n##_sync,  "LFO " #n " Sync",  B, 0, 1, 1, Lin, "") \
    X(lfo##n##_div,   "LFO " #n " Division", C, 0, 0, 9, Lin, "")

#define PV_SLOT(n, X) \
    X(mod##n##_src, "Mod " #n " Source", C, 0, 0, 0, Lin, "") \
    X(mod##n##_dst, "Mod " #n " Target", C, 0, 0, 0, Lin, "") \
    X(mod##n##_amt, "Mod " #n " Amount", F, -1, 1, 0, Lin, "%")

#define PV_PARAMS(X) \
    PV_LOOP(l1, "1", X) PV_LOOP(l2, "2", X) PV_LOOP(l3, "3", X) PV_LOOP(l4, "4", X) \
    X(hear, "Hear Yourself", B, 0, 1, 0, Lin, "") \
    X(in_gain, "Mic Gain", F, -24, 24, 0, Lin, "dB") \
    X(in_from, "Mic Input", C, 0, 0, 0, Lin, "") \
    X(rec_len, "Loop Length", C, 0, 0, 2, Lin, "") \
    X(rec_start, "Loop Start", C, 0, 0, 0, Lin, "") \
    X(rec_print, "Record Changed Voice", B, 0, 1, 1, Lin, "") \
    X(timing, "Timing", F, 0, 0.5f, 0, Lin, "s") \
    X(chr_on, "Voice Changer On", B, 0, 1, 1, Lin, "") \
    X(pitch, "Pitch", F, -24, 24, 0, Lin, "st") \
    X(size, "Formant", F, -12, 12, 0, Lin, "st") \
    X(robot, "Robot", F, 0, 1, 0, Lin, "%") \
    X(robot_note, "Robot Note", I, 24, 72, 45, Lin, "key") \
    X(whisper, "Whisper", F, 0, 1, 0, Lin, "%") \
    X(ring, "Ring", F, 0, 1, 0, Lin, "%") \
    X(ring_hz, "Ring Tone", F, 10, 3000, 90, Log, "Hz") \
    X(drive, "Drive", F, 0, 1, 0, Lin, "%") \
    X(crush, "Crush", F, 0, 1, 0, Lin, "%") \
    X(flt_type, "Voice Filter", C, 0, 0, 0, Lin, "") \
    X(flt_cut, "Voice Filter Cutoff", F, 60, 16000, 1500, Log, "Hz") \
    X(flt_res, "Voice Filter Resonance", F, 0, 1, 0.2f, Lin, "%") \
    X(chop, "Chop", F, 0, 1, 0, Lin, "%") \
    X(chop_div, "Chop Division", C, 0, 0, 14, Lin, "") \
    X(vocode, "Talk Through Synth", F, 0, 1, 0, Lin, "%") \
    X(tab_src, "Wavetable From", C, 0, 0, 0, Lin, "") \
    X(tab_style, "Wavetable Style", C, 0, 0, 0, Lin, "") \
    X(tab_pos, "Wave Position", F, 0, 1, 0, Lin, "%") \
    X(tab_move, "Wave Movement", C, 0, 0, 1, Lin, "") \
    X(tab_speed, "Wave Speed", F, 0.05f, 4, 1, Log, "x") \
    X(syn_oct, "Synth Octave", I, -3, 3, 0, Lin, "") \
    X(syn_uni, "Unison", I, 1, 9, 1, Lin, "") \
    X(syn_det, "Detune", F, 0, 1, 0.25f, Lin, "%") \
    X(syn_sub, "Sub", F, 0, 1, 0, Lin, "%") \
    X(syn_glide, "Glide", F, 0, 2, 0, Cub, "s") \
    X(syn_mono, "One Note At A Time", B, 0, 1, 0, Lin, "") \
    X(syn_hold, "Hold Notes", B, 0, 1, 0, Lin, "") \
    X(syn_cut, "Synth Cutoff", F, 60, 20000, 20000, Log, "Hz") \
    X(syn_res, "Synth Resonance", F, 0, 1, 0.1f, Lin, "%") \
    X(syn_a, "Attack", F, 0, 10, 0.01f, Cub, "s") \
    X(syn_d, "Decay", F, 0.005f, 15, 0.6f, Cub, "s") \
    X(syn_s, "Sustain", F, 0, 1, 0.8f, Lin, "%") \
    X(syn_r, "Release", F, 0.005f, 15, 0.25f, Cub, "s") \
    X(syn_level, "Synth Level", F, 0, 1, 0.7f, Lin, "%") \
    X(bend, "Bend Range", I, 1, 24, 2, Lin, "") \
    X(cho_mix, "Chorus", F, 0, 1, 0, Lin, "%") \
    X(dly_mix, "Echo", F, 0, 1, 0, Lin, "%") \
    X(dly_div, "Echo Division", C, 0, 0, 11, Lin, "") \
    X(dly_fb, "Echo Feedback", F, 0, 0.95f, 0.4f, Lin, "%") \
    X(rev_mix, "Reverb", F, 0, 1, 0.12f, Lin, "%") \
    X(rev_size, "Reverb Size", F, 0, 1, 0.5f, Lin, "%") \
    X(rev_shim, "Shimmer", F, 0, 1, 0, Lin, "%") \
    X(master, "Master", F, -36, 6, -2, Lin, "dB") \
    PV_LFO(1, 1, X) PV_LFO(2, 5, X) \
    PV_SLOT(1, X) PV_SLOT(2, X) PV_SLOT(3, X) PV_SLOT(4, X) PV_SLOT(5, X) PV_SLOT(6, X) PV_SLOT(7, X) PV_SLOT(8, X) \
    X(key, "Key", C, 0, 0, 0, Lin, "") \
    X(scale, "Scale", C, 0, 0, 0, Lin, "") \
    X(in_key, "Keys Stay In Key", B, 0, 1, 1, Lin, "") \
    X(note0, "Note C", B, 0, 1, 1, Lin, "") X(note1, "Note C#", B, 0, 1, 1, Lin, "") X(note2, "Note D", B, 0, 1, 1, Lin, "") \
    X(note3, "Note D#", B, 0, 1, 1, Lin, "") X(note4, "Note E", B, 0, 1, 1, Lin, "") X(note5, "Note F", B, 0, 1, 1, Lin, "") \
    X(note6, "Note F#", B, 0, 1, 1, Lin, "") X(note7, "Note G", B, 0, 1, 1, Lin, "") X(note8, "Note G#", B, 0, 1, 1, Lin, "") \
    X(note9, "Note A", B, 0, 1, 1, Lin, "") X(note10, "Note A#", B, 0, 1, 1, Lin, "") X(note11, "Note B", B, 0, 1, 1, Lin, "") \
    X(tune1, "Loop 1 Note", C, 0, 0, 0, Lin, "") X(tune2, "Loop 2 Note", C, 0, 0, 0, Lin, "") \
    X(tune3, "Loop 3 Note", C, 0, 0, 0, Lin, "") X(tune4, "Loop 4 Note", C, 0, 0, 0, Lin, "")

#define PV_ENUM(id, name, kind, lo, hi, def, curve, unit) id,
enum ParamIndex { PV_PARAMS(PV_ENUM) numParams };
#undef PV_ENUM

struct Spec { const char* id; const char* name; Kind kind; float lo, hi, def; Curve curve; const char* unit; };
extern const Spec specs[numParams];

constexpr int numLoops = 4, loopStride = l2_rec - l1_rec, numSlots = 8, slotStride = 3, numLfos = 2, lfoStride = lfo2_shape - lfo1_shape;
constexpr int lp (int loop, int param) { return param + loop * loopStride; }     // param is one of the l1_ values

enum Way { wayForward, wayReverse, wayHalf, wayDouble };
enum Start { startBar, startNow, startVoice };
enum Move { moveStill, moveSpeak, moveLoop, moveBackForth };
enum FilterType { fltOff, fltLow, fltHigh, fltBand };

enum Source { srcNone, srcLfo1, srcLfo2, srcVoice, srcVoicePitch, srcEnv, srcVelocity, srcWheel, srcRandom, numSources };
extern const char* const sourceNames[numSources];
extern const char* const sourceIds[numSources];     // used in preset text
constexpr int destParams[] = { -1, pitch, size, robot, whisper, ring, ring_hz, drive, crush, flt_cut, flt_res, chop, vocode,
    tab_pos, tab_speed, syn_det, syn_sub, syn_cut, syn_res, syn_level, cho_mix, dly_mix, dly_fb, rev_mix, rev_size, rev_shim,
    l1_level, l1_pan, l2_level, l2_pan, l3_level, l3_pan, l4_level, l4_pan };
constexpr int numDests = (int) std::size (destParams);
extern const std::array<int, numParams> destTable;
inline int destForParam (int param) { return destTable[(size_t) param]; }     // 0 when it is not a target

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

// Which of the twelve notes are allowed, one bit each. "My notes" uses the note switches.
constexpr int scaleCustom = 11;
int noteMask (int key, int scale, int custom);
int snapNote (int note, int mask);      // the nearest allowed note
extern const char* const noteNames[12];

juce::StringArray choicesFor (int param);
juce::String formatValue (int param, float value);
float parseValue (int param, const juce::String&);
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
int findParam (const juce::String& id);
extern const double divisionBeats[];    // length of each tempo division, in quarter notes
extern const int loopBars[];            // choices of rec_len; 0 is free
}
