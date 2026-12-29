#pragma once
#include "Params.h"
#include "Wavetable.h"

namespace pv
{
// Plays the wavetable made from a loop. Values are read through v[param], already modulated.
class Synth
{
public:
    void prepare (double rate) { sr = rate; reset(); }
    void reset();
    void midi (const juce::MidiMessage&, const float* v, int mask);     // mask: allowed notes
    void render (float* l, float* r, int n, const float* v, const Wavetable* table);    // adds, n at most 64
    void releaseAll();
    bool active() const { for (auto& x : voices) if (x.stage) return true; return false; }
    int heldNote() const { return stackSize > 0 ? stack[stackSize - 1].snapped : -1; }

    float env = 0, velocity = 0, wheel = 0, place = -1, random = 0;      // of the newest note

private:
    struct Voice { int stage = 0, note = -1, snapped = 60; bool held = false; float vel = 0, env = 0, pitch = 60, phase[9] {}, sub = 0, z[2][4] {}, pos = -1, gl[9] {}, gr[9] {}, gain = 0; double time = 0; juce::uint32 age = 0; };
    void start (Voice&, int note, int snapped, float vel, float from);
    void noteOn (int note, int snapped, float vel, const float* v);
    void noteOff (int note, const float* v);
    Voice voices[12]; int newest = 0; juce::uint32 clock = 0; double sr = 48000; float bendSt = 0, lastPitch = -1, lastG = 0; bool pedal = false, wasHold = false;
    struct Key { int note, snapped; float vel; }; Key stack[128]; int stackSize = 0; juce::Random rng;
};
}
