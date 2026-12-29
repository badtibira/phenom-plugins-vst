#pragma once
#include "Params.h"
#include <atomic>

namespace pv
{
enum LoopState { loopEmpty, loopWaiting, loopRecording, loopReady };

// One loop. Everything runs on the audio thread except where noted.
struct Loop
{
    static constexpr int seam = 256;
    std::vector<float> data, undo;      // full size from the start, so recording never allocates
    float pre[seam] {};                 // what was sung just before the loop, blended into its end
    std::atomic<int> state { loopEmpty }; std::atomic<bool> layering { false }, canUndo { false };
    std::atomic<int> version { 0 };     // goes up whenever the finished audio changes
    std::atomic<int> length { 0 }, written { 0 }; std::atomic<float> place { 0 };
    double len = 0, beats = 0, anchor = 0, freeAt = 0;      // beats is 0 for a loop of free length
    // Recording
    double target = 0; int recT = 0, lag = 0, tail = 0; bool print = false;
    int layerCount = 0, layerFrom = 0, layerLast = -1, layerLag = 0; float layerGain = 0; bool layerPrint = false;
    // Playing
    double at = -1; float gain = 0; double oldAt = 0; int fade = 0; int seenWay = 0;

    float read (double p) const;
    void clear();
};

class Looper
{
public:
    void prepare (double rate);
    void press (int loop);              // the Record button
    void clear (int loop) { loops[loop].clear(); }
    void undoLayer (int loop);

    struct Settings { int lengthChoice, startChoice; float timing; bool print; int printLatency; };
    // Moves the shared clock. Call once at the start of each block.
    void clock (bool hostPlaying, double ppq, double bpm, double beatsPerBar);
    void record (const float* clean, const float* changed, int n, const Settings&);     // n is at most 64
    void play (int loop, float* out, int n, bool on, int way, int ahead);
    void advance (int n);
    double beat() const { return run; }
    double beatsPerSample() const { return bps; }

    Loop loops[numLoops];
    double sr = 48000; int maxLength = 0;

private:
    static constexpr int historySize = 1 << 14;
    void begin (Loop&, int offset, const Settings&);
    void write (Loop&, int index, float x);
    void finish (Loop&);
    bool sounding() const;
    std::vector<float> history[2]; juce::int64 now = 0;
    double run = 0, offset = 0, bps = 2.0 / 48000, bar = 4; bool playing = false; float level = 0;
};
}
