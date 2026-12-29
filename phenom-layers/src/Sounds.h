#pragma once
#include "Wavetable.h"
#include <atomic>

namespace pl
{
// A recording or generated sample for part of the keyboard.
struct Zone
{
    float root = 60;                    // the MIDI note this sounds at when played at its own rate
    double rate = 44100;
    int length = 0;                     // playable samples; a loop always ends here
    int loopStart = -1;                 // -1 when it does not loop
    bool stereo = false;
    std::vector<float> data[2];         // length + 4 samples; the extra ones continue the loop

    void finish();                      // fills in the extra samples
    const float* left() const { return data[0].data(); }
    const float* right() const { return data[stereo ? 1 : 0].data(); }
};

struct Sound : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Sound>;
    juce::String name;
    std::vector<Zone> zones;            // sorted by root; empty for wavetables
    bool free = false;                  // evenly textured all the way through, so notes may start anywhere
    bool pitched = true;                // unpitched textures play at their own speed on middle C
    Wavetable::Ptr table;
    std::vector<float> overview;        // 0..1 outline for the display

    const Zone& zoneFor (float note) const;
    void finish();
    // Reads an audio file, finds its pitch, and trims it to at most 30 seconds.
    static Ptr fromFile (const juce::File&, juce::String& error);
    static Ptr fromAudio (const juce::String& name, juce::AudioBuffer<float>, double rate, float root);
    static float detectNote (const float*, int n, double rate);     // -1 when no clear pitch is found
};

constexpr int userSound = 0;
struct SoundInfo { juce::String name, category; };

// All built-in sounds. They are decoded or generated the first time they are used, then shared
// between every copy of the plugin in the project.
class Library
{
public:
    Library();
    const std::vector<SoundInfo>& list() const { return infos; }
    Sound::Ptr get (int index);         // slow; never call on the audio thread
    static juce::StringArray names();
private:
    struct Packed { float root; int loopStart, loopEnd; juce::uint32 offset, size; };
    struct Instrument { std::vector<Packed> zones; };
    Sound::Ptr make (int index);
    Sound::Ptr unpack (int instrument);
    std::vector<SoundInfo> infos;
    std::vector<Instrument> instruments;
    const char* blob = nullptr;
    int firstPad = 0, firstStruck = 0, firstTexture = 0, firstWave = 0;
    juce::CriticalSection lock;
    std::map<int, Sound::Ptr> cache;
    std::vector<int> recent;
};
}
