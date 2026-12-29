#pragma once
#include "Theory.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <map>

namespace pc
{
enum Part { pChords, pRuns, pBass, pMelody, numParts };
extern const char* const partNames[numParts];

// What a chord does with its time. Saved by index: only append.
enum Play { plHeld, plRhythm, plStrum, plUp, plDown, plUpDown, plRandom, plBroken, plScaleUp, plScaleDown, plScaleWave, plThirds, plPhrase, numPlays };
extern const char* const playNames[numPlays];
inline bool isWhole (int play) { return play <= plStrum; }

constexpr int numGrids = 7;
extern const char* const gridNames[numGrids];       // 1/2, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
extern const double gridBeats[numGrids];
inline bool isTriplet (int grid) { return grid == 3 || grid == 5; }

struct Meter { const char* name; double beats; int top; double pulse; };    // beats are quarter notes
constexpr int numMeters = 7;
extern const Meter meters[numMeters];

enum Kind { kIntro, kVerse, kPre, kChorus, kDrop, kBridge, kSolo, kOutro, numKinds };
extern const char* const kindNames[numKinds];

struct SongType
{
    const char* category; const char* name;
    int bpm, meter;
    const char* modes;              // scale letters, repeated for weight: M major, m minor, d dorian, x mixolydian, l lydian, p phrygian, h harmonic minor
    const char* pool;               // which family of progressions
    int richness;                   // 0 triads, 1 some sevenths, 2 sevenths, 3 ninths, -1 power chords
    double swing; double barsPerChord;
    int whole;                      // held, rhythm or strum
    const char* rhythms; const char* basses;    // one-bar patterns separated by spaces
    int grid; const char* breaks;   // the usual ways to break a chord down: letters a = up ... see breakLetters
    const char* form;               // sections in order: i v p c d b s o
    const char* sounds[numParts];   // choices separated by commas
};
extern const std::vector<SongType> songTypes;
extern const std::vector<const char*> typeCategories;
int findType (const juce::String& name);

struct Chord
{
    int root = 0, quality = 0, shape = 0;
    double start = 0, length = 1;   // in bars
    int inversion = -1;             // -1 picks the smoothest one
    bool locked = false;
    int play = plHeld, grid = 2, seed = 1;
    bool under = false;             // keep the whole chord sounding under its broken notes
    int mask() const { return chordMask (root, quality, shape); }
};
struct Block
{
    int bars = 0;
    std::vector<Chord> chords;
    juce::String rhythm, bass;
    int melodySeed = 1;
};

// A sound for one part: a built-in one by name, your own sample, or a SoundFont preset.
struct SoundRef
{
    int source = 0;                 // 0 built in, 1 audio file, 2 SoundFont
    juce::String name, file; int preset = 0;
    bool operator== (const SoundRef& o) const { return source == o.source && name == o.name && file == o.file && preset == o.preset; }
};

struct Song
{
    // What you choose
    int notes = 0;                  // selected notes, one bit per pitch class
    int keyChoice = -1, scaleChoice = -1, meterChoice = -1, richChoice = -1;    // -1 lets the song type decide
    bool onlyNotes = false, keepSounds = false;
    int type = 0;
    float swing = 0, human = 0.3f, gaps = 0;

    // What was made
    int madeFrom = 0;               // the selected notes when the chords were last written
    int root = 0, scale = 0, meter = 0;
    Block blocks[numKinds];
    std::vector<int> order;
    SoundRef sounds[numParts];

    double barBeats() const { return meters[meter].beats; }
    double beatsAt (double bars) const;         // chord boundaries land on an eighth note in every meter
    int totalBars() const { int n = 0; for (int k : order) n += blocks[k].bars; return n; }
    double startOf (int index) const { int n = 0; for (int i = 0; i < index; ++i) n += blocks[order[(size_t) i]].bars; return n * barBeats(); }
    juce::String chordName (const Chord&) const;
    int allowed() const { return onlyNotes && notes != 0 ? notes : scaleMask (root, scale); }
    int leftOut() const { return notes & ~scaleMask (root, scales[(size_t) scale].parent); }

    std::unique_ptr<juce::XmlElement> toXml() const;
    static Song fromXml (const juce::XmlElement&);
};

struct Note { double beat, length; int note; float velocity; int part; };
struct Sequence : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Sequence>;
    std::vector<Note> notes; double length = 4;
};

// Making and revising songs. Everything random comes from the generator passed in.
using Rng = juce::Random;
void newSong (Song&, Rng&);                             // everything from scratch, keeping only your choices
void restyle (Song&, int type, Rng&);                   // same chords and sections, played as another type
void newChords (Song&, int kind, Rng&);                 // one section; locked chords stay
void vary (Song&, int kind, Rng&);                      // changes a few unlocked chords; kind -1 is the whole song
void swapChord (Song&, int kind, int index, Rng&);      // one other chord that fits
void newSounds (Song&, Rng&, const char* set = nullptr);
void breakDown (Song&, int kind, Rng&);                 // breaks a section's chords the way the song type likes
void obeyNotes (Song&, Rng&);                           // replaces unlocked chords that use other notes than yours
void fitMeter (Song&, int meterChoice);
void setKeyChoice (Song&, Rng&);                        // moves the song to the chosen key
void addSection (Song&, int position, int kind, Rng&);
void setBars (Song&, int kind, int bars);
bool splitChord (Song&, int kind, int index, Rng&);
bool joinChord (Song&, int kind, int index);

struct Option { Chord chord; int group; };              // 0 fits your notes, 1 same key, 2 outside the key
std::vector<Option> options (const Song&, int kind, int index);

struct InstrumentSet { const char* name; const char* sounds[numParts]; };
extern const std::vector<InstrumentSet> instrumentSets;

std::vector<int> voicing (const Song&, const Chord&, const std::vector<int>& previous);
Sequence::Ptr compile (const Song&, int octaves[numParts]);
// part -1 is every part on its own track; from and to in beats, to <= from is the whole song.
juce::MidiFile toMidi (const Sequence&, int part, double from, double to);
}
