#pragma once
#include "Params.h"

namespace pv
{
// Finds the length of one cycle of a voice, in samples of x, or 0 when there is no clear pitch.
// x holds n samples; n must be more than twice maxLag.
float findPeriod (const float* x, int n, int minLag, int maxLag, float& clarity);

// Changes pitch, formant, robot and whisper by cutting the voice into single cycles and laying
// them out again. Pitch is moved by a fixed amount and never pulled to notes.
class Character
{
public:
    void prepare (double rate);
    void reset();
    int latency() const { return delay; }
    // wet receives the changed voice and late the untouched voice, both delayed by latency().
    void process (const float* in, float* wet, float* late, int n, float pitchSt, float sizeSt, float robotMix, float robotNote, float whisperMix);
    float hz = 0;       // the pitch being sung, or 0

private:
    static constexpr int ringSize = 1 << 14, mask = ringSize - 1, smallSize = 1 << 10;
    struct Mark { double at; float period; bool voiced; };
    struct Grain { double at; float speed; int age, half; float gain; };
    void analyse();
    void addMarks();
    const Mark& markFor (double time, double latest) const;
    void spawn (const Mark&, float formant, float gain, int offset);
    float read (double at) const;

    double sr = 48000; int delay = 0, down = 4;
    std::vector<float> ring, small; juce::int64 now = 0;
    int smallAt = 0, downCount = 0, sinceLook = 0; float downSum = 0, period = 200; bool voiced = false; int voicedRun = 0;
    Mark marks[64]; int markCount = 0; Grain grains[96]; int grainCount = 0;
    double nextGrain = 0, nextNoise = 0; juce::Random random { 5 };
};

struct Settings { float pitch, size, robot, robotNote, whisper, ring, ringHz, drive, crush, cut, res, chop; int filter; bool on; double chopPhase, chopInc; };

// The whole voice changer for one source: character, then ring, drive, crush, filter and chop.
class Chain
{
public:
    void prepare (double rate) { sr = rate; character.prepare (rate); reset(); }
    void reset();
    // steady keeps the delay constant, which loops rely on; otherwise an unchanged voice is not delayed.
    void process (const float* in, float* out, int n, const Settings&, bool steady);
    static bool changesPitch (const Settings& s) { return s.on && (std::abs (s.pitch) > 0.005f || std::abs (s.size) > 0.005f || s.robot > 0.001f || s.whisper > 0.001f); }
    int latency() const { return character.latency(); }
    Character character;
private:
    double sr = 48000; float wet = 0, late = 0, ringPhase = 0, held = 0, holdCount = 0, z[4] {}, gate = 1, last[6] {}; bool fresh = true;
};

// Lets the voice shape the synth: the classic talking-synth effect.
class Vocoder
{
public:
    void prepare (double rate);
    void reset();
    void process (const float* voice, float* l, float* r, int n);     // l and r hold the synth and receive the result
private:
    static constexpr int bands = 22;
    struct Band { float b0, a1, a2, s[3][2][2], env; } band[bands];
    float attack = 0, release = 0, hiss = 0, hissCoef = 0;
};
}
