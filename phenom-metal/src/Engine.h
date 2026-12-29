#pragma once
#include "Guitar.h"
#include "Tracker.h"
#include "Effects.h"

namespace pm
{
// Moves a sound to another pitch by reading it back slower or faster through two crossfading taps.
class Shifter
{
public:
    void prepare (double rate) { sr = rate; reset(); }
    void reset() { phase = 0.5f; window = (float) (0.04 * sr); }
    void process (const std::vector<float>* tape, juce::int64 end, float* l, float* r, int n, float ratio, float period, float early);
    static constexpr double maxSeconds = 0.06;
private:
    double sr = 44100; float phase = 0.5f, window = 2000;
};

// Two guitars, a bass and the metalized input, played by strikes and rhythm steps.
class Engine
{
public:
    void prepare (double rate);
    void reset();

    struct Live     // what the interface shows
    {
        std::atomic<int> root { -1 }, count { 0 }, notes[4], step { -1 }, hit { 0 }, strikes { 0 }; std::atomic<float> ringing { 0 }, heard { -1 };
    } show;

    struct Clock { bool playing = false; double ppq = 0, bpm = 120, bar = 4; };
    // Notes from the keys, in time order within the block.
    void noteOn (int note, float velocity, int offset) { keyEvent ({ time + offset, note, velocity }); }
    void noteOff (int note, int offset) { keyEvent ({ time + offset, note, 0 }); }
    // A song's chord roots: they pick the chord while the incoming sound still picks the moment.
    void guideOn (int note, int offset) { keyEvent ({ time + offset, note, -1 }); }
    void guideOff (int note, int offset) { keyEvent ({ time + offset, note, -2 }); }
    void allOff() { keyEvent ({ time, -1, 0 }); }
    void process (const float* inL, const float* inR, float* l, float* r, int n, const float* values, const Clock&, bool instrument);
    void setDelay (int samples) { if (samples != delay) { delay = samples; reset(); } }

    std::vector<juce::int64> bars; std::atomic<int> barCount { 0 };      // where the last bars began in the output, for capturing
    juce::int64 time = 0;

private:
    struct KeyEvent { juce::int64 at; int note; float velocity; };
    void keyEvent (KeyEvent e) { if (keys.size() < keys.capacity()) keys.push_back (e); }
    void part (int from, int n, float* l, float* r);
    void keyPressed (const KeyEvent&);
    void hit (int kind, float velocity, double seconds);
    void release();
    int fold (float note, bool fromKeys) const;
    void setRoot (int root, bool retune);
    int chordNotes (int* out) const;
    float value (int p) const { return v[p]; }

    double sr = 44100; const float* v = nullptr; int delay = 0; bool synth = false; Clock clock;
    Tracker tracker; std::vector<Tracker::Event> found, strikes; std::vector<KeyEvent> keys;
    std::vector<float> tape[2]; const float* in[2] {};
    String strings[2][4], bassString, creepString[2]; Amps amps; Effects effects; juce::Random random { 7 };
    Shifter shiftRoot, shiftFifth;
    int guide = -1, root = -1, lastPlayed = -1, stepAt = -1, kind = hitRest, offset = 0, creepAt = 0; float struckNote = -1, heardNote = -1; bool down = true;
    struct Held { int note; float velocity; juce::int64 at; } held[16]; int numHeld = 0; juce::int64 lastKey = -100000; juce::int64 lastStrike = -100000, sinceHit = 0;
    double freeBeat = 0; bool active = false; juce::int64 quietSince = 0;
    float inEnv = 0, aheadEnv = 0, hush = 0, inTop = 0, gateWave = 0, gateGoal = 0, waveCut = 1, waveLp[2] {}; juce::int64 gateUntil = 0;
    double oscPhase[2][3] {}; float oscEnv = 0, oscLp[2] {}, oscNote = 40;
    float ratioNow[2] { 1, 1 }, mixNow[5] {}; bool fresh = true;
    std::vector<float> dirt[2]; juce::int64 dirtAt = 0, scratchFrom = 0; int scratchT = -1, scratchLen = 1; float scratchMix = 0;
    double wahPhase = 0, flangePhase = 0; Biquad wahBand[2], radioHigh[2], radioLow[2]; std::vector<float> flangeLine[2]; int flangeAt = 0; float radioHold[2] {}; int radioCount = 0; bool radioSet = false;
};
}
