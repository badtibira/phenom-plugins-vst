#include "Processor.h"

namespace pv
{
// The first group changes the voice, the second sets up the wavetable synth as well, for playing your voice.
const std::vector<FactoryPreset> factoryPresets
{
    { "Voice", "Clean Voice", "" },
    { "Voice", "Gentle Giant", "pitch=-5,size=-4,drive=0.12,rev_mix=0.18" },
    { "Voice", "Cave Monster", "pitch=-12,size=-7,drive=0.35,flt_type=Low pass,flt_cut=3200,rev_mix=0.35,rev_size=0.75,voice>drive=0.25" },
    { "Voice", "Tiny Choir", "pitch=7,size=6,cho_mix=0.7,rev_mix=0.35,rev_size=0.6" },
    { "Voice", "Helium", "pitch=9,size=9" },
    { "Voice", "Bigger Body", "size=-4,drive=0.1" },
    { "Voice", "Steel Robot", "robot=1,ring=0.15,ring_hz=110,crush=0.2" },
    { "Voice", "Ghost Whisper", "whisper=1,size=-1,dly_mix=0.35,dly_div=1/4,rev_mix=0.5,rev_size=0.85,rev_shim=0.25" },
    { "Voice", "Half Awake", "whisper=0.6,pitch=-3,rev_mix=0.4,rev_size=0.7,lfo1_sync=0,lfo1_rate=0.3,lfo1>whisper=0.3" },
    { "Voice", "Old Telephone", "flt_type=Phone,flt_cut=1400,drive=0.4,crush=0.12,rev_mix=0" },
    { "Voice", "Alien Radio", "ring=0.8,ring_hz=420,flt_type=Phone,flt_cut=1700,dly_mix=0.25,dly_div=1/8,lfo1_sync=0,lfo1_rate=0.4,lfo1>ring_hz=0.12" },
    { "Voice", "Broken Tape", "crush=0.45,drive=0.25,lfo1_sync=0,lfo1_rate=4.5,lfo1>pitch=0.012,flt_type=Low pass,flt_cut=4500" },
    { "Rhythm", "Gated Chop", "chop=1,chop_div=1/16,dly_mix=0.2,dly_div=1/8.,rev_mix=0.2" },
    { "Rhythm", "Wobble Mouth", "flt_type=Low pass,flt_cut=700,flt_res=0.6,drive=0.35,lfo1_div=1/8T,lfo1>flt_cut=0.3" },
    { "Rhythm", "Shape Shifter", "lfo1_shape=Steps,lfo1_div=1/8,lfo1>size=0.35,dly_mix=0.2,rev_mix=0.2" },
    { "Rhythm", "Octave Steps", "lfo1_shape=Square,lfo1_div=1/4,lfo1>pitch=0.25,rev_mix=0.2" },
    { "Rhythm", "Loud Opens Up", "flt_type=Low pass,flt_cut=350,flt_res=0.45,drive=0.2,voice>flt_cut=0.55,dly_mix=0.15" },
    { "Synth", "Speaking Keys", "tab_move=Speak once,syn_uni=3,syn_det=0.15,rev_mix=0.25" },
    { "Synth", "Vowel Pad", "tab_move=Back and forth,tab_speed=0.25,syn_uni=7,syn_det=0.35,syn_a=0.7,syn_r=1.8,syn_s=1,syn_cut=5000,cho_mix=0.4,rev_mix=0.45,rev_size=0.8" },
    { "Synth", "Throat Bass", "tab_move=Hold still,tab_pos=0.2,tab_style=Gritty,syn_oct=-1,syn_mono=1,syn_glide=0.06,syn_sub=0.7,syn_cut=700,syn_res=0.35,syn_d=0.5,syn_s=0.6,env>syn_cut=0.25,lfo1_div=1/8,lfo1>tab_pos=0.25,rev_mix=0" },
    { "Synth", "Choir Lead", "tab_move=Hold still,tab_pos=0.35,syn_uni=5,syn_det=0.2,syn_mono=1,syn_glide=0.08,syn_a=0.04,lfo2_sync=0,lfo2_rate=5.3,lfo2>tab_pos=0.06,dly_mix=0.25,rev_mix=0.3" },
    { "Synth", "Stuttered Words", "tab_move=Speak on repeat,tab_speed=2,syn_uni=3,syn_cut=9000,dly_mix=0.25,dly_div=1/8.,rev_mix=0.25" },
    { "Synth", "Plucked Syllable", "tab_move=Speak once,tab_speed=2.5,syn_d=0.35,syn_s=0,syn_r=0.4,syn_cut=2500,env>syn_cut=0.25,dly_mix=0.3,rev_mix=0.3" },
    { "Synth", "Glass Breath", "tab_move=Back and forth,tab_speed=0.15,tab_style=Natural,syn_oct=1,syn_uni=5,syn_det=0.3,syn_a=1.2,syn_r=2.5,syn_level=0.55,rev_mix=0.6,rev_size=0.9,rev_shim=0.5" },
    { "Talk", "Talking Synth", "vocode=1,tab_move=Hold still,tab_pos=0.3,syn_uni=5,syn_det=0.25,syn_s=1,syn_level=0.85,rev_mix=0.2" },
    { "Talk", "Talking Organ", "vocode=0.85,tab_move=Hold still,tab_style=Gritty,syn_sub=0.4,syn_s=1,syn_a=0.02,syn_level=0.85,cho_mix=0.5,rev_mix=0.25" },
    { "Talk", "Robot On Your Keys", "robot=1,syn_level=0,size=-2,drive=0.15,dly_mix=0.15" },
};
}
