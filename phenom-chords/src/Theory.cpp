#include "Theory.h"

namespace pc
{
const std::vector<Scale> scales
{
    { "Major", { 0, 2, 4, 5, 7, 9, 11 }, 0, false }, { "Minor", { 0, 2, 3, 5, 7, 8, 10 }, 1, true },
    { "Dorian", { 0, 2, 3, 5, 7, 9, 10 }, 2, true }, { "Mixolydian", { 0, 2, 4, 5, 7, 9, 10 }, 3, false },
    { "Lydian", { 0, 2, 4, 6, 7, 9, 11 }, 4, false }, { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 }, 5, true },
    { "Harmonic minor", { 0, 2, 3, 5, 7, 8, 11 }, 6, true }, { "Melodic minor", { 0, 2, 3, 5, 7, 9, 11 }, 7, true },
    { "Phrygian dominant", { 0, 1, 4, 5, 7, 8, 10 }, 8, false },
    { "Major pentatonic", { 0, 2, 4, 7, 9 }, 0, false }, { "Minor pentatonic", { 0, 3, 5, 7, 10 }, 1, true }, { "Blues", { 0, 3, 5, 6, 7, 10 }, 1, true },
};
const std::vector<Quality> qualities
{
    { "", { 0, 4, 7 } }, { "m", { 0, 3, 7 } }, { "dim", { 0, 3, 6 } }, { "aug", { 0, 4, 8 } }, { "5", { 0, 7 } }, { "sus2", { 0, 2, 7 } }, { "sus4", { 0, 5, 7 } },
    { "6", { 0, 4, 7, 9 } }, { "m6", { 0, 3, 7, 9 } }, { "7", { 0, 4, 7, 10 } }, { "maj7", { 0, 4, 7, 11 } }, { "m7", { 0, 3, 7, 10 } }, { "m7b5", { 0, 3, 6, 10 } },
    { "dim7", { 0, 3, 6, 9 } }, { "m(maj7)", { 0, 3, 7, 11 } }, { "9", { 0, 4, 7, 10, 14 } }, { "maj9", { 0, 4, 7, 11, 14 } }, { "m9", { 0, 3, 7, 10, 14 } },
    { "add9", { 0, 4, 7, 14 } }, { "m(add9)", { 0, 3, 7, 14 } }, { "11", { 0, 7, 10, 14, 17 } }, { "m11", { 0, 3, 7, 10, 17 } }, { "13", { 0, 4, 10, 14, 21 } },
    { "7sus4", { 0, 5, 7, 10 } }, { "7b9", { 0, 4, 7, 10, 13 } },
};

int count (int mask) { int n = 0; for (int i = 0; i < 12; ++i) n += (mask >> i) & 1; return n; }
int scaleMask (int root, int scale) { int m = 0; for (int s : scales[(size_t) scale].steps) m |= 1 << wrap12 (root + s); return m; }
// shape is only used for chords that have no usual name: the notes themselves, as a mask.
int chordMask (int root, int quality, int shape)
{
    if (quality < 0) return shape;
    int m = 0; for (int s : qualities[(size_t) quality].tones) m |= 1 << wrap12 (root + s); return m;
}
bool prefersFlats (int root, int scale)
{
    // Flats when the relative major is F, Bb, Eb, Ab or Db.
    static const int up[] = { 0, 3, 10, 5, 7, 8, 3, 3, 8 };
    const int major = wrap12 (root + up[scales[(size_t) scale].parent]);
    return major == 5 || major == 10 || major == 3 || major == 8 || major == 1;
}
juce::String noteName (int pc, bool flats)
{
    static const char* const sharp[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* const flat[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    return (flats ? flat : sharp)[wrap12 (pc)];
}
juce::String keyName (int root, int scale) { return noteName (root, prefersFlats (root, scale)) + " " + juce::String (scales[(size_t) scale].name).toLowerCase(); }
}
