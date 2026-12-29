#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

// One table describes every parameter. X(id, display name, kind, min, max, default, curve, unit)
// kind: F float, I int, B on/off, C choice.  curve: 0 linear, 1 logarithmic, 2 cubic.
namespace tf
{
enum Kind { F, I, B, C };
enum Curve { Lin, Log, Cub };

#define TF_OSC(p, P, onDef, tableDef, X) \
    X(p##_on,      P " On",           B, 0, 1, onDef, Lin, "")      \
    X(p##_table,   P " Table",        C, 0, 0, tableDef, Lin, "")   \
    X(p##_pos,     P " Position",     F, 0, 1, 0, Lin, "%")         \
    X(p##_oct,     P " Octave",       I, -4, 4, 0, Lin, "")         \
    X(p##_semi,    P " Semitone",     I, -12, 12, 0, Lin, "")       \
    X(p##_fine,    P " Fine",         F, -100, 100, 0, Lin, "ct")   \
    X(p##_uni,     P " Unison",       I, 1, 16, 1, Lin, "")         \
    X(p##_det,     P " Detune",       F, 0, 1, 0.3f, Lin, "%")      \
    X(p##_blend,   P " Blend",        F, 0, 1, 0.75f, Lin, "%")     \
    X(p##_width,   P " Width",        F, 0, 1, 0.8f, Lin, "%")      \
    X(p##_phase,   P " Phase",        F, 0, 1, 0, Lin, "%")         \
    X(p##_rand,    P " Phase Random", F, 0, 1, 1, Lin, "%")         \
    X(p##_warp,    P " Warp Mode",    C, 0, 0, 0, Lin, "")          \
    X(p##_warpamt, P " Warp",         F, 0, 1, 0, Lin, "%")         \
    X(p##_level,   P " Level",        F, 0, 1, 0.75f, Lin, "%")     \
    X(p##_pan,     P " Pan",          F, -1, 1, 0, Lin, "pan")      \
    X(p##_filt,    P " To Filter",    B, 0, 1, 1, Lin, "")

#define TF_ENV(n, X) \
    X(env##n##_a, "Env " #n " Attack",  F, 0, 10, 0.002f, Cub, "s") \
    X(env##n##_d, "Env " #n " Decay",   F, 0.005f, 15, 0.5f, Cub, "s") \
    X(env##n##_s, "Env " #n " Sustain", F, 0, 1, (n == 1 ? 1.0f : 0.0f), Lin, "%") \
    X(env##n##_r, "Env " #n " Release", F, 0.005f, 15, 0.12f, Cub, "s")

#define TF_LFO(n, X) \
    X(lfo##n##_shape, "LFO " #n " Shape", C, 0, 0, 0, Lin, "") \
    X(lfo##n##_rate,  "LFO " #n " Rate",  F, 0.02f, 40, 2, Log, "Hz") \
    X(lfo##n##_sync,  "LFO " #n " Sync",  B, 0, 1, 1, Lin, "") \
    X(lfo##n##_div,   "LFO " #n " Division", C, 0, 0, 9, Lin, "") \
    X(lfo##n##_mode,  "LFO " #n " Mode",  C, 0, 0, 0, Lin, "")

#define TF_SLOT(n, X) \
    X(mod##n##_src, "Mod " #n " Source", C, 0, 0, 0, Lin, "") \
    X(mod##n##_dst, "Mod " #n " Target", C, 0, 0, 0, Lin, "") \
    X(mod##n##_amt, "Mod " #n " Amount", F, -1, 1, 0, Lin, "%")

#define TF_PARAMS(X) \
    TF_OSC(a, "A", 1, 1, X) \
    TF_OSC(b, "B", 0, 2, X) \
    X(sub_on, "Sub On", B, 0, 1, 0, Lin, "") \
    X(sub_shape, "Sub Shape", C, 0, 0, 0, Lin, "") \
    X(sub_oct, "Sub Octave", I, -4, 0, -1, Lin, "") \
    X(sub_level, "Sub Level", F, 0, 1, 0.6f, Lin, "%") \
    X(sub_filt, "Sub To Filter", B, 0, 1, 0, Lin, "") \
    X(noise_on, "Noise On", B, 0, 1, 0, Lin, "") \
    X(noise_color, "Noise Color", F, 0, 1, 1, Lin, "%") \
    X(noise_level, "Noise Level", F, 0, 1, 0.3f, Lin, "%") \
    X(noise_filt, "Noise To Filter", B, 0, 1, 1, Lin, "") \
    X(flt_on, "Filter On", B, 0, 1, 0, Lin, "") \
    X(flt_type, "Filter Type", C, 0, 0, 1, Lin, "") \
    X(flt_cut, "Cutoff", F, 20, 20000, 1200, Log, "Hz") \
    X(flt_res, "Resonance", F, 0, 1, 0.15f, Lin, "%") \
    X(flt_drive, "Drive", F, 0, 1, 0, Lin, "%") \
    X(flt_key, "Key Track", F, 0, 1, 0, Lin, "%") \
    X(flt_mix, "Filter Mix", F, 0, 1, 1, Lin, "%") \
    TF_ENV(1, X) TF_ENV(2, X) TF_ENV(3, X) \
    TF_LFO(1, X) TF_LFO(2, X) TF_LFO(3, X) \
    X(macro1, "Macro 1", F, 0, 1, 0, Lin, "%") \
    X(macro2, "Macro 2", F, 0, 1, 0, Lin, "%") \
    X(macro3, "Macro 3", F, 0, 1, 0, Lin, "%") \
    X(macro4, "Macro 4", F, 0, 1, 0, Lin, "%") \
    X(voice_mode, "Voice Mode", C, 0, 0, 0, Lin, "") \
    X(glide, "Glide", F, 0, 2, 0, Cub, "s") \
    X(bend, "Bend Range", I, 1, 24, 2, Lin, "") \
    X(master, "Master", F, -36, 6, -3, Lin, "dB") \
    X(dist_on, "Distortion On", B, 0, 1, 0, Lin, "") \
    X(dist_mode, "Distortion Mode", C, 0, 0, 0, Lin, "") \
    X(dist_drive, "Distortion Drive", F, 0, 1, 0.3f, Lin, "%") \
    X(dist_mix, "Distortion Mix", F, 0, 1, 1, Lin, "%") \
    X(cho_on, "Chorus On", B, 0, 1, 0, Lin, "") \
    X(cho_rate, "Chorus Rate", F, 0.05f, 8, 0.6f, Log, "Hz") \
    X(cho_depth, "Chorus Depth", F, 0, 1, 0.4f, Lin, "%") \
    X(cho_mix, "Chorus Mix", F, 0, 1, 0.5f, Lin, "%") \
    X(dly_on, "Delay On", B, 0, 1, 0, Lin, "") \
    X(dly_sync, "Delay Sync", B, 0, 1, 1, Lin, "") \
    X(dly_time, "Delay Time", F, 0.01f, 2, 0.35f, Log, "s") \
    X(dly_div, "Delay Division", C, 0, 0, 11, Lin, "") \
    X(dly_fb, "Delay Feedback", F, 0, 0.95f, 0.4f, Lin, "%") \
    X(dly_tone, "Delay Tone", F, 400, 18000, 6000, Log, "Hz") \
    X(dly_mix, "Delay Mix", F, 0, 1, 0.25f, Lin, "%") \
    X(rev_on, "Reverb On", B, 0, 1, 0, Lin, "") \
    X(rev_size, "Reverb Size", F, 0, 1, 0.5f, Lin, "%") \
    X(rev_damp, "Reverb Damp", F, 0, 1, 0.4f, Lin, "%") \
    X(rev_mix, "Reverb Mix", F, 0, 1, 0.25f, Lin, "%") \
    TF_SLOT(1, X) TF_SLOT(2, X) TF_SLOT(3, X) TF_SLOT(4, X) \
    TF_SLOT(5, X) TF_SLOT(6, X) TF_SLOT(7, X) TF_SLOT(8, X) \
    TF_SLOT(9, X) TF_SLOT(10, X) TF_SLOT(11, X) TF_SLOT(12, X) \
    TF_SLOT(13, X) TF_SLOT(14, X) TF_SLOT(15, X) TF_SLOT(16, X) \
    X(mot_on, "Motion On", B, 0, 1, 0, Lin, "") \
    X(mot_mode, "Motion Mode", C, 0, 0, 0, Lin, "") \
    X(mot_shape, "Motion Shape", C, 0, 0, 0, Lin, "") \
    X(mot_sync, "Motion Sync", B, 0, 1, 1, Lin, "") \
    X(mot_div, "Motion Division", C, 0, 0, 3, Lin, "") \
    X(mot_rate, "Motion Rate", F, 0.02f, 40, 0.5f, Log, "Hz") \
    X(mot_amt, "Motion Amount", F, 0, 1, 0.6f, Lin, "%")

#define TF_ENUM(id, name, kind, lo, hi, def, curve, unit) id,
enum ParamIndex { TF_PARAMS(TF_ENUM) numParams };
#undef TF_ENUM

struct Spec { const char* id; const char* name; Kind kind; float lo, hi, def; Curve curve; const char* unit; };
extern const Spec specs[numParams];

constexpr int oscStride = b_on - a_on;
constexpr int numSlots = 16, slotStride = 3, numLfos = 3, numEnvs = 3;
constexpr int envStride = env2_a - env1_a, lfoStride = lfo2_shape - lfo1_shape;

// Modulation sources and targets are saved by position. Only ever append to these.
enum Source { srcNone, srcEnv1, srcEnv2, srcEnv3, srcLfo1, srcLfo2, srcLfo3, srcMacro1, srcMacro2, srcMacro3, srcMacro4,
              srcVelocity, srcKey, srcWheel, srcPressure, srcRandom, numSources };
extern const char* const sourceNames[numSources];
constexpr int destParams[] = { -1,
    a_pos, a_semi, a_fine, a_det, a_blend, a_width, a_warpamt, a_level, a_pan,
    b_pos, b_semi, b_fine, b_det, b_blend, b_width, b_warpamt, b_level, b_pan,
    sub_level, noise_color, noise_level, flt_cut, flt_res, flt_drive, flt_mix,
    dist_drive, dist_mix, cho_rate, cho_depth, cho_mix, dly_fb, dly_tone, dly_mix, rev_size, rev_damp, rev_mix, mot_amt };
constexpr int numDests = (int) std::size (destParams);
// 0 when the parameter is not a modulation target.
extern const std::array<int, numParams> destTable;
inline int destForParam (int param) { return destTable[(size_t) param]; }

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

// Motion sweeps both wavetables from one shared cycle. The value m runs from -1 to 1.
enum MotionMode { motTogether, motOpposite, motMorph };
float motionValue (int shape, double cycles);
// The sweep keeps its full width near the ends of a table: its centre moves inward instead of clipping.
inline float motionPosition (float base, float amount, float m)
{
    return juce::jlimit (0.0f, 1.0f, juce::jlimit (amount / 2, 1 - amount / 2, base) + amount / 2 * m);
}

juce::StringArray choicesFor (int param);
juce::String formatValue (int param, float value);
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

extern const double divisionBeats[];   // length of each tempo division, in quarter notes
}
