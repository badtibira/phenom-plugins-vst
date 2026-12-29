#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace pm
{
// Listens to the incoming sound: when something is struck, and which note it is.
// Single notes are found from their repeating cycle, chords from their spectrum (as the chord's root).
class Tracker
{
public:
    struct Event { juce::int64 at; float note; float level; bool strike; };      // note is -1 when there was no clear pitch

    void prepare (double rate);
    void reset();
    void process (const float* x, int n, float sensitivity, std::vector<Event>& out);   // appends; out must have room

    float note = -1;            // what is heard now, as a MIDI note with cents, or -1
    juce::int64 time = 0;       // samples heard so far
    static constexpr double settle = 0.085;     // seconds after a strike by which its note is known

private:
    float single (int span, float& clear);
    int chordRoot (int span);
    void look (std::vector<Event>&);
    double sr = 44100, r = 11025; int down = 4, downAt = 0; float downSum = 0, lp[2] {};
    std::vector<float> ring, w, spec; int at = 0, sinceLook = 0;
    juce::dsp::FFT fft { 12 };
    float hp = 0, hpIn = 0, fast[2] {}, slow[2] {}, level = 0, floor = 0.001f; juce::int64 struck = -1000000; bool open = false;
    int same = 0, candidate = -1, current = -1;
};
}
