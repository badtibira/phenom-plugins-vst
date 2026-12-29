#pragma once
#include "Params.h"
#include "Sounds.h"
#include <atomic>

namespace pl
{
constexpr int chunkSize = 32;           // modulation is updated once per chunk
constexpr int maxGrains = 12, combSize = 4096;

float lfoShapeValue (int shape, float phase);   // the plain shapes, -1..1
float lfoStepValue (juce::int64 step, int seed);

// Everything voices share for the length of one chunk.
struct Shared
{
    float v[numParams] {};
    float norm[numDests] {}, goal[numDests] {}, value[numDests] {};    // modulation targets, smoothed
    struct Slot { int src, dst; float amt; };
    Slot slots[numSlots]; int activeSlots = 0;
    bool modulated[numDests] {};
    const Sound* sound[numLayers] {};
    double sampleRate = 44100, bpm = 120;
    double lfoCycles[numLfos] {}, lfoInc[numLfos] {};   // free-running position, and cycles per sample
    double orbCycles = 0, orbInc = 0;
    bool playing = false; double ppq = 0;
    float bendSemis = 0, wheel = 0, pressure = 0;
    float orbX = 0.5f, orbY = 0.5f;                     // where the orb is now, including its own motion
};

struct Buses { float* main[2]; float* delay[2]; float* reverb[2]; };

struct LayerVoice
{
    bool active = false; const Sound* sound = nullptr;
    struct Env { int stage = 0; float value = 0; };     // 0 idle, 1 attack, 2 decay, 3 release
    Env amp, filter;
    struct Grain { double pos = 0, inc = 0; int age = 0, length = 0; float l = 0, r = 0; const Zone* zone = nullptr; };

    // How far through the sound the first voice is, 0..1, or -1.
    float place() const { return active && sound != nullptr && zone != nullptr && ! playedOut ? (float) juce::jlimit (0.0, 1.0, pos[0] / zone->length) : -1.0f; }

private:
    friend struct Voice; friend class Engine;
    const Zone* zone = nullptr; bool fresh = true, playedOut = false;
    double pos[maxUnison] {}; float phase[maxUnison] {}, drift[maxUnison] {}, driftGoal[maxUnison] {};
    float gainL[maxUnison] {}, gainR[maxUnison] {};
    Grain grains[maxGrains]; float untilGrain = 0;
    float fmPhase = 0, lastFm = 0, lastWave = 0, lastSync = 0;
    float g = 0, k = 0, drive = 0, sendD = 0, sendR = 0, level = 0;
    float ic[2][3][2] {};
    float vowelG[3] {};
    std::vector<float> comb[2]; int combAt = 0; float combDelay = 0, combLow[2] {};
};

struct Voice
{
    bool active = false, held = false, sustained = false, dying = false, arp = false;
    int note = 0; float velocity = 0; juce::uint32 age = 0;
    float modValue[numDests] {};
    float envOut[numEnvs] {}; double lfoPhase[numLfos] {};
    float pitch = 60;
    LayerVoice layers[numLayers];

    void start (const Shared&, int note, float velocity, float fromPitch, int layerMask, bool retrigger, juce::Random&);
    void release();
    void kill() { dying = true; }
    void render (const Shared&, int n, Buses&, juce::Random&);

private:
    void beginLayer (const Shared&, int layer, juce::Random&);
    static void stepEnv (const Shared&, LayerVoice::Env&, int base, int n, float* out);
    float lfo (const Shared&, int index, int n);
    void samples (const Shared&, int layer, int n, float* l, float* r, juce::Random&);
    void cloud (const Shared&, int layer, int n, float* l, float* r, juce::Random&);
    void wave (const Shared&, int layer, int n, float* l, float* r, juce::Random&);
    void filter (const Shared&, int layer, int n, float cutoffNorm, float* l, float* r);
    float layerPitch (const Shared&, int layer) const;

    LayerVoice::Env env[numEnvs];
    float target = 60, randomSource = 0, dieGain = 1;
    int lfoSeed = 0;
};

class Engine
{
public:
    static constexpr int maxVoices = 24, polyphony = 16;

    Engine();
    void prepare (double rate);
    void reset();
    void midi (const juce::MidiMessage&);
    void render (Buses, int n);         // adds to the buffers

    Shared shared;
    Voice voices[maxVoices];
    const Voice* newest() const { return newestVoice; }
    int arpStep = -1;                   // the step now sounding, for the display

private:
    void noteOn (int note, float velocity);
    void noteOff (int note);
    Voice& freeVoice();
    int layerMask (int note, bool forArp) const;
    void runArp (int n);
    void arpFire (int step);
    void arpStop();

    juce::Random random;
    const Voice* newestVoice = nullptr;
    juce::uint32 clock = 0;
    float lastPitch = -1;
    bool pedal = false;
    struct Held { int note; float velocity; bool down; };
    Held stack[128]; int stackSize = 0;                 // held keys, for mono modes
    Held arpKeys[128]; int arpCount = 0, arpIndex = 0, arpDirection = 1;
    double arpBeats = 0; juce::int64 lastStep = -1; double gateLeft = 0; bool arpWasOn = false;
};
}
