#include "Processor.h"

namespace pm
{
const std::vector<Riff> riffs
{
    { "Straight chug",    "1/16 x . x . x . x . x . x . x . x ." },
    { "Bounce",           "1/16 O - . x . . x . O1 - . x . x . ." },
    { "Jump",             "1/16 x x . x . . O - x x . x . O3 - ." },
    { "Gallop",           "1/16 x . x x x . x x x . x x x . x x" },
    { "Break away",   "1/16 O - - . x x . O1 - - . x O3 - O1 -" },
    { "Creeping",         "1/8 O - x . O1 - x . O - x . O6 - O5 -" },
    { "Stop and start",   "1/16 x . . x . . x . . . O - . . x x" },
    { "Half time crush",  "1/16 O - - - . . x . . . O1 - . . x ." },
    { "Machine",          "1/16 x x . x x . x x . x x . x . x ." },
    { "Triplet stomp",    "1/8T x . x x . x O - . x O1 -" },
    { "Squeal answer",    "1/16 x x . x . x . . s - - - x . x ." },
    { "Scratch answer",   "1/16 O - . x . x . . x . O1 - @ - @ -" },
    { "Dead funk",        "1/16 x d . x d . O - . d x d O3 - d d" },
    { "Low slide",        "1/8 O - - O1 - - O3 O1" },
    { "Drone",            "1/4 O - - -" },
    { "Seven",            "1/16 x . x . O - . x . x O1 - . ." },
    { "Dive",             "1/8 O6 O5 O3 O1 O - x x" },
    { "Double time",      "1/16 x x x x O - x x x x O1 - x x O3 -" },
};

// Category, name, riff, and the settings that differ from a fresh start.
const std::vector<FactoryPreset> factoryPresets
{
    { "Turn my sound into metal", "Nu-Metalize", "Bounce", "" },
    { "Turn my sound into metal", "Just The Chords", "Bounce", "wave=0,chords=0.9,bass=0.55" },
    { "Turn my sound into metal", "Just The Wave", "Bounce", "chords=0,bass=0.3,wave=0.9,wave_rip=0.35,gain=0.7" },
    { "Turn my sound into metal", "Heavy Shadow", "Bounce", "dry=0.8,chords=0.6,wave=0.35,bass=0.45" },
    { "Turn my sound into metal", "Haunted House", "Bounce", "chord=Flat nine,creep=0.6,rev_mix=0.25,rev_size=0.6,dly_mix=0.15" },
    { "Turn my sound into metal", "Rusted Robot", "Bounce", "amp=Rust,wave=0.85,wave_rip=0.7,chords=0.55,cab=Bright cabinet" },
    { "Turn my sound into metal", "Sludge Wave", "Bounce", "amp=Wall,cab=Dark cabinet,wave_oct=-2,bass=0.7,ring=0.9,mid=1,high=-1" },
    { "Turn my sound into metal", "Boombox Intro", "Bounce", "radio=1,bass=0,wave=0.6,rev_mix=0" },
    { "Riff while I play", "Baggy Bounce", "Bounce", "rhythm=Riff while I play" },
    { "Riff while I play", "Pit Opener", "Jump", "rhythm=Riff while I play,gain=0.75,mute=0.65,amp=Tight" },
    { "Riff while I play", "Basement Gallop", "Gallop", "rhythm=Riff while I play,amp=Tight,mute=0.75,gate=0.6" },
    { "Riff while I play", "Break The Floor", "Break away", "rhythm=Riff while I play,chord=Big power chord,bass=0.6" },
    { "Riff while I play", "Clown Nightmare", "Creeping", "rhythm=Riff while I play,chord=Flat nine,creep=0.7,amp=Scooped,rev_mix=0.2,rev_size=0.6,wave=0.3" },
    { "Riff while I play", "Turntable Trouble", "Scratch answer", "rhythm=Riff while I play,chords=0.85" },
    { "Riff while I play", "Steel Press", "Machine", "rhythm=Riff while I play,amp=Rust,gate=0.7,mute=0.7,wave=0.65,wave_rip=0.5" },
    { "Riff while I play", "Pinch And Punch", "Squeal answer", "rhythm=Riff while I play,gain=0.8,amp=Tight,dly_mix=0.15,dly_div=1/8." },
    { "Riff while I play", "Stomp In Three", "Triplet stomp", "rhythm=Riff while I play,bass=0.65,amp=Scooped" },
    { "Riff while I play", "Slap Alley", "Dead funk", "rhythm=Riff while I play,bass=0.85,grit=0.55,chords=0.65,wave=0.3,mute=0.4" },
    { "Riff while I play", "Seven String Limp", "Seven", "rhythm=Riff while I play,chord=Octave,bass=0.65" },
    { "Riff while I play", "Falling Down", "Dive", "rhythm=Riff while I play,chord=Power chord,amp=Wall" },
    { "Riff while I play", "Double Kick", "Double time", "rhythm=Riff while I play,amp=Tight,tight=0.6,gate=0.65,mute=0.7" },
    { "Big and slow", "Drop Everything", "Half time crush", "rhythm=Riff while I play,amp=Wall,bass=0.7,ring=0.85,rev_mix=0.12" },
    { "Big and slow", "Grey Sky Verse", "Low slide", "rhythm=Riff while I play,amp=Half clean,chord=Minor add nine,strum=0.035,gain=0.4,gate=0.1,wave=0.2,flange=0.35,rev_mix=0.35,rev_size=0.7,dly_mix=0.25,ring=0.9" },
    { "Big and slow", "Drowning Chorus", "Drone", "rhythm=Riff while I play,amp=Wall,chord=Sus two,wave=0.6,rev_mix=0.3,rev_size=0.75,ring=1,gate=0.15,flange=0.2" },
    { "Big and slow", "Wah Wall", "Drone", "rhythm=Riff while I play,wah=0.8,wah_div=1/4,amp=Scooped,ring=0.9,gate=0.2" },
    { "Big and slow", "Jet Engine", "Stop and start", "rhythm=Riff while I play,flange=0.85,amp=Rust,wave=0.6" },
};
}
