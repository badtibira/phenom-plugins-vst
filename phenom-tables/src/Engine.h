#pragma once
#include "Params.h"
#include "Wavetable.h"
#include <array>
#include <atomic>

namespace tf
{
constexpr int chunkSize = 16;       // modulation is updated once per chunk
constexpr int lfoTableSize = 512;

float lfoShapeValue (int shape, float phase);   // the built-in shapes, -1..1
enum { lfoRandom = 5, lfoDrawn = 6 };

using DrawnLfo = std::array<std::atomic<float>, lfoTableSize + 1>;

// Everything voices share for the length of one audio block.
struct Shared
{
    float v[numParams] {}, norm[numParams] {};
    struct Slot { int src, dst; float amt; };
    Slot slots[numSlots]; int activeSlots = 0;
    bool modulated[numDests] {};
    const Wavetable* table[2] {};
    const DrawnLfo* drawn = nullptr;
    double sampleRate = 44100, bpm = 120;
    double lfoCycles[numLfos] {};   // position of the free-running LFOs
    double lfoInc[numLfos] {};      // cycles per sample
    double motionCycles = 0, motionInc = 0; float motion = -1; bool playing = false;
    float bendSemis = 0, wheel = 0, pressure = 0;
};

struct Voice
{
    bool active = false, held = false, sustained = false, dying = false;
    int note = 0; float velocity = 0; juce::uint32 age = 0;

    void start (const Shared&, int note, float velocity, float fromPitch, bool retrigger, juce::Random&);
    void release();
    void kill() { dying = true; }
    // Adds n (at most chunkSize) samples to the filtered and unfiltered buses.
    void render (const Shared&, int n, float* left, float* right, juce::Random&);

    float modValue[numDests] {};    // current values of the modulated parameters
    float envOut[numEnvs] {}; double lfoPhase[numLfos] {};
    float pitch = 60;

private:
    struct Env { int stage = 0; float value = 0; };   // 0 idle, 1 attack, 2 decay, 3 release
    void stepEnv (const Shared&, int index, int n, float* out);
    float lfo (const Shared&, int index, int n);
    void oscillator (const Shared&, int index, int n, float motionGain, float* mono, float* l, float* r, const float* other);
    void filter (const Shared&, int n, float* l, float* r);

    Env env[numEnvs];
    float target = 60, randomSource = 0, dieGain = 1;
    float phase[2][16] {}, subPhase = 0;
    int lfoSeed = 0;
    bool fresh = true;              // no previous chunk to ramp from
    float lastPos[2] {}, lastGainL[2][16] {}, lastGainR[2][16] {}, lastWarp[2] {}, lastSub = 0, lastNoise = 0;
    float lastG = 0, lastK = 0, lastDrive = 0, lastMix = 0;
    float history[2][chunkSize] {}; // the previous chunk of each oscillator, for FM and ring
    float ic[2][2][2] {};           // filter state: channel, stage, integrator
    float noiseLow[2] {};
};

class Engine
{
public:
    static constexpr int maxVoices = 24, polyphony = 16;

    Engine() { reset(); }
    void reset();
    void midi (const juce::MidiMessage&);
    void render (float* left, float* right, int n);    // adds to the buffers

    Shared shared;
    Voice voices[maxVoices];
    const Voice* newest() const { return newestVoice; }

private:
    void noteOn (int note, float velocity);
    void noteOff (int note);
    Voice& freeVoice();

    juce::Random random;
    const Voice* newestVoice = nullptr;
    juce::uint32 clock = 0;
    float lastPitch = -1;
    bool pedal = false;
    struct Held { int note; float velocity; };
    Held stack[128]; int stackSize = 0;                 // held keys, for mono modes
};
}
