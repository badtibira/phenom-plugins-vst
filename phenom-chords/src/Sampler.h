#pragma once
#include "Params.h"
#include "Sounds.h"

namespace pc
{
struct PartSettings { bool on = true; float gain = 0.5f, pan = 0, tone = 1, attack = 0.002f, release = 0.3f, drive = 0, delay = 0, reverb = 0; };

// Plays the notes of all four parts, each with its own sound.
class Sampler
{
public:
    static constexpr int maxVoices = 72, maxBlock = 64;
    void prepare (double rate);
    void reset();
    void setSound (int part, const Sound*);         // notes still ringing on the old one fade out at once
    // samples: how long the note is held; negative means until noteOff
    void noteOn (int part, int note, float velocity, double samples, bool live = false);
    void noteOff (int part, int note);              // live notes only
    void releaseSong();                             // lets go of everything the song is playing
    void render (float* const out[2], juce::AudioBuffer<float>& sends, int n);
    PartSettings parts[numParts];
    int sounding (int part) const { int c = 0; for (auto& v : voices) c += v.active && v.part == part; return c; }

private:
    struct Voice
    {
        bool active = false, live = false, released = false, dying = false; int part = 0, note = 0; float velocity = 0; double left = 0; juce::uint32 age = 0;
        const Sound* sound = nullptr; const Zone* zone = nullptr;
        double pos = 0, inc = 0; float env = 0, fall = 1; float phase[5] {}, step[5] {}, spread[5] {}; float low[2][2] {}; float dieGain = 1; double time = 0;
    };
    void renderVoice (Voice&, float* l, float* r, int n);
    Voice voices[maxVoices]; const Sound* sounds[numParts] {}; double sr = 44100; juce::uint32 clock = 0;
    float dc[numParts][2][2] {}, gainNow[numParts][2] {};
};
}
