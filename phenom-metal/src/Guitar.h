#pragma once
#include "Params.h"
#include <juce_dsp/juce_dsp.h>

namespace pm
{
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float operator() (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void clear() { z1 = z2 = 0; }
    enum Type { LowPass, HighPass, Peak, LowShelf, HighShelf, BandPass };
    void set (Type, double hz, double q, double dB, double rate);
};

// One plucked string: a loop as long as one cycle, struck by a pick.
class String
{
public:
    void prepare (double rate, int seed);
    void clear();
    void pluck (float note, float velocity, float hardness, float seconds, float bright, int delay);     // delay in samples, for strums
    void slide (float note) { goal = length (note); }
    void damp (float seconds, float bright) { decay = seconds; tone = bright; tune(); }
    void bend (float ratio) { bent = ratio; }
    float next();
    float energy() const { return loud; }
private:
    double length (float note) const;
    void tune();
    double sr = 44100, len = 100, goal = 100; std::vector<float> d, kick; int w = 0, kickAt = 0, kickSize = 0, wait = -1, restAt = 0;
    float decay = 1, tone = 1, g = 0.99f, a = 0.9f, lp = 0, bent = 1, loud = 0, hz = 100, dc = 0, dcIn = 0;
    struct { float note, velocity, hardness, seconds, bright; } next_ {};
    juce::Random random;
    void strike();
};

// Everything is worked out four times faster than the sound card runs, so heavy distortion does not whistle.
class Amps
{
public:
    static constexpr int count = 5;     // chords left and right, wave left and right, bass
    struct Settings { int model = 0, cab = 0; float gain = 0, tight = 0, gate = 0, low = 0, mid = 0, high = 0, grit = 0, rip = 0; bool operator== (const Settings& o) const { return std::memcmp (this, &o, sizeof (*this)) == 0; } };
    void prepare (double rate);
    void reset();
    void process (float* const* x, int n, const Settings&);      // count channels, at most 64 samples
private:
    void design (const Settings&);
    double sr = 44100; Settings now; bool ready = false;
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    struct Channel { Biquad hp, boost, mid, lp, low, body, tone, top, thump, dip, bite, roll1, roll2, floor; float env = 0, open = 0, hold = 0, sag = 0; } ch[count];
    float drive1 = 1, drive2 = 1, bias = 0, makeup = 1, clean = 0, bassDrive = 1;
};
}
