#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace pc
{
struct Scale { const char* name; std::vector<int> steps; int parent; bool minorish; };     // parent: the 7-note scale its chords come from
extern const std::vector<Scale> scales;     // saved by index: only append
enum { scMajor, scMinor, scDorian, scMixolydian, scLydian, scPhrygian, scHarmonicMinor, scMelodicMinor, scPhrygianDominant, scMajorPent, scMinorPent, scBlues };
constexpr int numSevenNote = 9;

struct Quality { const char* suffix; std::vector<int> tones; };
extern const std::vector<Quality> qualities;    // saved by index: only append
enum { qMaj, qMin, qDim, qAug, q5, qSus2, qSus4, q6, qMin6, q7, qMaj7, qMin7, qHalfDim, qDim7, qMinMaj7, q9, qMaj9, qMin9, qAdd9, qMinAdd9, q11, qMin11, q13, q7sus4, q7b9 };

inline int wrap12 (int x) { return ((x % 12) + 12) % 12; }
inline bool has (int mask, int pc) { return (mask >> wrap12 (pc)) & 1; }
int count (int mask);
int scaleMask (int root, int scale);
int chordMask (int root, int quality, int shape = 0);
bool prefersFlats (int root, int scale);
juce::String noteName (int pc, bool flats);
juce::String keyName (int root, int scale);
}
