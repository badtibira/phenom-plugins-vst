#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

// One table describes every parameter. X(id, display name, kind, min, max, default, curve, unit)
// kind: F float, I int, B on/off, C choice.  curve: 0 linear, 1 logarithmic, 2 cubic.
namespace pl
{
enum Kind { F, I, B, C };
enum Curve { Lin, Log, Cub };

#define PL_LAYER(p, P, onDef, srcDef, X) \
    X(p##_on,    P " On",            B, 0, 1, onDef, Lin, "")      \
    X(p##_src,   P " Sound",         C, 0, 0, srcDef, Lin, "")     \
    X(p##_mode,  P " Play Mode",     C, 0, 0, 0, Lin, "")          \
    X(p##_pos,   P " Position",      F, 0, 1, 0, Lin, "%")         \
    X(p##_size,  P " Size",          F, 0, 1, 0.5f, Lin, "%")      \
    X(p##_spray, P " Spray",         F, 0, 1, 0.1f, Lin, "%")      \
    X(p##_oct,   P " Octave",        I, -4, 4, 0, Lin, "")         \
    X(p##_semi,  P " Semitone",      F, -24, 24, 0, Lin, "st")     \
    X(p##_fine,  P " Fine",          F, -100, 100, 0, Lin, "ct")   \
    X(p##_uni,   P " Unison",        I, 1, 8, 1, Lin, "")          \
    X(p##_det,   P " Detune",        F, 0, 1, 0.3f, Lin, "%")      \
    X(p##_width, P " Width",         F, 0, 1, 0.8f, Lin, "%")      \
    X(p##_level, P " Level",         F, 0, 1, 0.75f, Lin, "%")     \
    X(p##_pan,   P " Pan",           F, -1, 1, 0, Lin, "pan")      \
    X(p##_fm,    P " FM",            F, 0, 1, 0, Lin, "%")         \
    X(p##_ratio, P " FM Ratio",      C, 0, 0, 2, Lin, "")          \
    X(p##_ftype, P " Filter Type",   C, 0, 0, 0, Lin, "")          \
    X(p##_cut,   P " Cutoff",        F, 20, 20000, 20000, Log, "Hz") \
    X(p##_res,   P " Resonance",     F, 0, 1, 0.15f, Lin, "%")     \
    X(p##_drv,   P " Drive",         F, 0, 1, 0, Lin, "%")         \
    X(p##_fenv,  P " Filter Env",    F, -1, 1, 0, Lin, "%")        \
    X(p##_fkey,  P " Key Track",     F, 0, 1, 0, Lin, "%")         \
    X(p##_aa,    P " Amp Attack",    F, 0, 10, 0.002f, Cub, "s")   \
    X(p##_ad,    P " Amp Decay",     F, 0.005f, 15, 0.8f, Cub, "s") \
    X(p##_as,    P " Amp Sustain",   F, 0, 1, 1, Lin, "%")         \
    X(p##_ar,    P " Amp Release",   F, 0.005f, 15, 0.25f, Cub, "s") \
    X(p##_fa,    P " Filter Attack", F, 0, 10, 0.002f, Cub, "s")   \
    X(p##_fd,    P " Filter Decay",  F, 0.005f, 15, 0.6f, Cub, "s") \
    X(p##_fs,    P " Filter Sustain", F, 0, 1, 0, Lin, "%")        \
    X(p##_fr,    P " Filter Release", F, 0.005f, 15, 0.4f, Cub, "s") \
    X(p##_klo,   P " Lowest Key",    I, 0, 127, 0, Lin, "key")     \
    X(p##_khi,   P " Highest Key",   I, 0, 127, 127, Lin, "key")   \
    X(p##_arp,   P " Follows Arp",   B, 0, 1, 1, Lin, "")          \
    X(p##_dly,   P " Delay Send",    F, 0, 1, 0, Lin, "%")         \
    X(p##_rev,   P " Reverb Send",   F, 0, 1, 0.2f, Lin, "%")

#define PL_ENV(n, X) \
    X(env##n##_a, "Env " #n " Attack",  F, 0, 10, 0.002f, Cub, "s") \
    X(env##n##_d, "Env " #n " Decay",   F, 0.005f, 15, 0.8f, Cub, "s") \
    X(env##n##_s, "Env " #n " Sustain", F, 0, 1, 0, Lin, "%") \
    X(env##n##_r, "Env " #n " Release", F, 0.005f, 15, 0.4f, Cub, "s")

#define PL_LFO(n, X) \
    X(lfo##n##_shape, "LFO " #n " Shape", C, 0, 0, 0, Lin, "") \
    X(lfo##n##_rate,  "LFO " #n " Rate",  F, 0.02f, 40, 0.5f, Log, "Hz") \
    X(lfo##n##_sync,  "LFO " #n " Sync",  B, 0, 1, 0, Lin, "") \
    X(lfo##n##_div,   "LFO " #n " Division", C, 0, 0, 3, Lin, "") \
    X(lfo##n##_mode,  "LFO " #n " Mode",  C, 0, 0, 1, Lin, "")

#define PL_STEP(n, X) X(st##n, "Arp Step " #n, F, 0, 1, 0.8f, Lin, "%")

#define PL_SLOT(n, X) \
    X(mod##n##_src, "Mod " #n " Source", C, 0, 0, 0, Lin, "") \
    X(mod##n##_dst, "Mod " #n " Target", C, 0, 0, 0, Lin, "") \
    X(mod##n##_amt, "Mod " #n " Amount", F, -1, 1, 0, Lin, "%")

#define PL_PARAMS(X) \
    PL_LAYER(a, "A", 1, 37, X) PL_LAYER(b, "B", 0, 26, X) PL_LAYER(c, "C", 0, 2, X) PL_LAYER(d, "D", 0, 59, X) \
    X(orb_x, "Orb X", F, 0, 1, 0.5f, Lin, "%") \
    X(orb_y, "Orb Y", F, 0, 1, 0.5f, Lin, "%") \
    X(orb_blend, "Orb Blend", F, 0, 1, 1, Lin, "%") \
    X(orb_on, "Orb Motion On", B, 0, 1, 0, Lin, "") \
    X(orb_path, "Orb Path", C, 0, 0, 0, Lin, "") \
    X(orb_sync, "Orb Sync", B, 0, 1, 1, Lin, "") \
    X(orb_div, "Orb Division", C, 0, 0, 1, Lin, "") \
    X(orb_rate, "Orb Rate", F, 0.02f, 10, 0.15f, Log, "Hz") \
    X(orb_depth, "Orb Depth", F, 0, 1, 0.7f, Lin, "%") \
    PL_ENV(1, X) PL_ENV(2, X) \
    PL_LFO(1, X) PL_LFO(2, X) PL_LFO(3, X) PL_LFO(4, X) \
    X(macro1, "Macro 1", F, 0, 1, 0, Lin, "%") \
    X(macro2, "Macro 2", F, 0, 1, 0, Lin, "%") \
    X(macro3, "Macro 3", F, 0, 1, 0, Lin, "%") \
    X(macro4, "Macro 4", F, 0, 1, 0, Lin, "%") \
    X(voice_mode, "Voice Mode", C, 0, 0, 0, Lin, "") \
    X(glide, "Glide", F, 0, 2, 0, Cub, "s") \
    X(bend, "Bend Range", I, 1, 24, 2, Lin, "") \
    X(vel_sens, "Velocity Sensitivity", F, 0, 1, 0.65f, Lin, "%") \
    X(master, "Master", F, -36, 6, -3, Lin, "dB") \
    X(arp_on, "Arp On", B, 0, 1, 0, Lin, "") \
    X(arp_mode, "Arp Pattern", C, 0, 0, 0, Lin, "") \
    X(arp_div, "Arp Division", C, 0, 0, 14, Lin, "") \
    X(arp_oct, "Arp Octaves", I, 1, 4, 1, Lin, "") \
    X(arp_gate, "Arp Gate", F, 0.05f, 1, 0.6f, Lin, "%") \
    X(arp_swing, "Arp Swing", F, 0, 1, 0, Lin, "%") \
    X(arp_len, "Arp Steps", I, 1, 16, 16, Lin, "") \
    X(arp_latch, "Arp Latch", B, 0, 1, 0, Lin, "") \
    PL_STEP(1, X) PL_STEP(2, X) PL_STEP(3, X) PL_STEP(4, X) PL_STEP(5, X) PL_STEP(6, X) PL_STEP(7, X) PL_STEP(8, X) \
    PL_STEP(9, X) PL_STEP(10, X) PL_STEP(11, X) PL_STEP(12, X) PL_STEP(13, X) PL_STEP(14, X) PL_STEP(15, X) PL_STEP(16, X) \
    X(dist_on, "Distortion On", B, 0, 1, 0, Lin, "") \
    X(dist_mode, "Distortion Mode", C, 0, 0, 0, Lin, "") \
    X(dist_drive, "Distortion Drive", F, 0, 1, 0.3f, Lin, "%") \
    X(dist_mix, "Distortion Mix", F, 0, 1, 1, Lin, "%") \
    X(cho_on, "Chorus On", B, 0, 1, 0, Lin, "") \
    X(cho_rate, "Chorus Rate", F, 0.05f, 8, 0.6f, Log, "Hz") \
    X(cho_depth, "Chorus Depth", F, 0, 1, 0.4f, Lin, "%") \
    X(cho_mix, "Chorus Mix", F, 0, 1, 0.5f, Lin, "%") \
    X(pha_on, "Phaser On", B, 0, 1, 0, Lin, "") \
    X(pha_rate, "Phaser Rate", F, 0.02f, 8, 0.2f, Log, "Hz") \
    X(pha_depth, "Phaser Depth", F, 0, 1, 0.7f, Lin, "%") \
    X(pha_fb, "Phaser Feedback", F, 0, 0.9f, 0.4f, Lin, "%") \
    X(pha_mix, "Phaser Mix", F, 0, 1, 0.5f, Lin, "%") \
    X(dly_sync, "Delay Sync", B, 0, 1, 1, Lin, "") \
    X(dly_time, "Delay Time", F, 0.01f, 2, 0.35f, Log, "s") \
    X(dly_div, "Delay Division", C, 0, 0, 10, Lin, "") \
    X(dly_fb, "Delay Feedback", F, 0, 0.95f, 0.4f, Lin, "%") \
    X(dly_tone, "Delay Tone", F, 400, 18000, 6000, Log, "Hz") \
    X(dly_level, "Delay Return", F, 0, 1, 0.7f, Lin, "%") \
    X(rev_size, "Reverb Size", F, 0, 1, 0.6f, Lin, "%") \
    X(rev_damp, "Reverb Damp", F, 0, 1, 0.4f, Lin, "%") \
    X(rev_shim, "Reverb Shimmer", F, 0, 1, 0, Lin, "%") \
    X(rev_level, "Reverb Return", F, 0, 1, 0.7f, Lin, "%") \
    X(eq_low, "Low Shelf", F, -12, 12, 0, Lin, "dB") \
    X(eq_high, "High Shelf", F, -12, 12, 0, Lin, "dB") \
    PL_SLOT(1, X) PL_SLOT(2, X) PL_SLOT(3, X) PL_SLOT(4, X) PL_SLOT(5, X) PL_SLOT(6, X) \
    PL_SLOT(7, X) PL_SLOT(8, X) PL_SLOT(9, X) PL_SLOT(10, X) PL_SLOT(11, X) PL_SLOT(12, X) \
    PL_SLOT(13, X) PL_SLOT(14, X) PL_SLOT(15, X) PL_SLOT(16, X) PL_SLOT(17, X) PL_SLOT(18, X) \
    PL_SLOT(19, X) PL_SLOT(20, X) PL_SLOT(21, X) PL_SLOT(22, X) PL_SLOT(23, X) PL_SLOT(24, X)

#define PL_ENUM(id, name, kind, lo, hi, def, curve, unit) id,
enum ParamIndex { PL_PARAMS(PL_ENUM) numParams };
#undef PL_ENUM

struct Spec { const char* id; const char* name; Kind kind; float lo, hi, def; Curve curve; const char* unit; };
extern const Spec specs[numParams];

constexpr int numLayers = 4, layerStride = b_on - a_on, maxUnison = 8;
constexpr int numSlots = 24, slotStride = 3, numLfos = 4, numEnvs = 2, numSteps = 16;
constexpr int envStride = env2_a - env1_a, lfoStride = lfo2_shape - lfo1_shape;
// Index of a layer's parameter, given the matching one of layer A.
constexpr int lp (int layer, int param) { return param + layer * layerStride; }

enum FilterType { fltOff, fltLow12, fltLow24, fltHigh12, fltHigh24, fltBand, fltNotch, fltComb, fltVowel };
enum PlayMode { playNormal, playReverse, playGrains };
enum LfoShape { lfoSine, lfoTriangle, lfoRampDown, lfoRampUp, lfoSquare, lfoRandom, lfoSmooth };

// Modulation sources and targets are saved by position. Only ever append to these.
enum Source { srcNone, srcEnv1, srcEnv2, srcLfo1, srcLfo2, srcLfo3, srcLfo4, srcMacro1, srcMacro2, srcMacro3, srcMacro4,
              srcVelocity, srcKey, srcWheel, srcPressure, srcRandom, srcOrbX, srcOrbY, numSources };
extern const char* const sourceNames[numSources];
extern const char* const sourceIds[numSources];     // used in preset text

#define PL_LAYER_DESTS(p) p##_pos, p##_size, p##_spray, p##_semi, p##_fine, p##_det, p##_width, p##_level, p##_pan, \
    p##_fm, p##_cut, p##_res, p##_drv, p##_dly, p##_rev
constexpr int layerDests = 15;
constexpr int destParams[] = { -1, PL_LAYER_DESTS(a), PL_LAYER_DESTS(b), PL_LAYER_DESTS(c), PL_LAYER_DESTS(d),
    orb_x, orb_y, orb_blend, orb_depth, dist_drive, dist_mix, cho_rate, cho_depth, cho_mix, pha_rate, pha_depth, pha_fb, pha_mix,
    dly_fb, dly_tone, dly_level, rev_size, rev_damp, rev_shim, rev_level, eq_low, eq_high };
constexpr int numDests = (int) std::size (destParams);
enum LayerDest { dPos, dSize, dSpray, dSemi, dFine, dDet, dWidth, dLevel, dPan, dFm, dCut, dRes, dDrv, dDly, dRev };
constexpr int ld (int layer, int which) { return 1 + layer * layerDests + which; }
constexpr int destOrbX = 1 + numLayers * layerDests, destOrbY = destOrbX + 1, destOrbBlend = destOrbX + 2, destOrbDepth = destOrbX + 3;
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

// Where the orb's path is at a point in its cycle: x and y from -1 to 1.
juce::Point<float> orbPath (int path, double cycles);
// How loud each layer is for an orb position. All four are 1 in the middle.
inline float orbGain (int layer, float x, float y, float blend)
{
    const float w = ((layer & 1) ? x : 1 - x) * ((layer & 2) ? 1 - y : y);
    return 1 - blend + blend * juce::jmin (1.6f, 2 * std::sqrt (w));
}

juce::StringArray choicesFor (int param);
juce::String formatValue (int param, float value);
float parseValue (int param, const juce::String&);
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
int findParam (const juce::String& id);

extern const double divisionBeats[];   // length of each tempo division, in quarter notes
extern const float fmRatios[];
}
