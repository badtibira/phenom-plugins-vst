#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>

namespace pl
{
// A morphable stack of single-cycle waves. Each wave is stored at several bandwidths, half an
// octave apart, so the oscillator can always pick one that does not alias at the current pitch.
struct Wavetable : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Wavetable>;
    static constexpr int frameSize = 2048, maxFrames = 256;

    struct Level
    {
        int size = 0, harmonics = 0;
        std::vector<float> data;    // frames * (size + 4); one guard sample before, three after
        const float* frame (int f) const noexcept { return data.data() + (size_t) f * (size_t) (size + 4) + 1; }
    };

    juce::String name;
    int numFrames = 0;
    std::vector<Level> levels;
    std::vector<float> source;      // the original frames, kept for saving imported tables

    // cyclesPerSample is the playback frequency divided by the sample rate.
    const Level& levelFor (float cyclesPerSample) const noexcept
    {
        for (auto& l : levels)
            if ((float) l.harmonics * cyclesPerSample < 0.5f) return l;
        return levels.back();
    }

    static Ptr build (const juce::String& name, std::vector<float> frames);
    static Ptr fromAudioFile (const juce::File&, juce::String& error);
};

juce::StringArray waveNames();
Wavetable::Ptr buildWave (int index);

}
