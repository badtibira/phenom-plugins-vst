#pragma once
#include "Params.h"
#include <juce_dsp/juce_dsp.h>

namespace tf
{
// The effects run in series on the summed output: distortion, chorus, delay, reverb.
class Effects
{
public:
    void prepare (double rate, int maxBlock);
    void reset();
    // value (p) gives the current, modulated value of a parameter.
    template <typename Values> void process (juce::AudioBuffer<float>& b, double bpm, Values&& value)
    {
        const bool on[4] = { value (dist_on) > 0.5f, value (cho_on) > 0.5f, value (dly_on) > 0.5f, value (rev_on) > 0.5f };
        const int n = b.getNumSamples();
        float* l = b.getWritePointer (0); float* r = b.getWritePointer (1);
        if (on[0]) distortion (b, (int) value (dist_mode), value (dist_drive), value (dist_mix));
        if (on[1]) chorus (l, r, n, value (cho_rate), value (cho_depth), value (cho_mix), ! was[1]);
        if (on[2])
        {
            const float t = value (dly_sync) > 0.5f ? (float) (divisionBeats[(int) value (dly_div)] * 60 / bpm) : value (dly_time);
            delay (l, r, n, t, value (dly_fb), value (dly_tone), value (dly_mix), ! was[2]);
        }
        if (on[3]) reverb (l, r, n, value (rev_size), value (rev_damp), value (rev_mix), ! was[3]);
        std::copy_n (on, 4, was);
    }

private:
    void distortion (juce::AudioBuffer<float>&, int mode, float drive, float mix);
    void chorus (float*, float*, int, float rate, float depth, float mix, bool clear);
    void delay (float*, float*, int, float seconds, float feedback, float tone, float mix, bool clear);
    void reverb (float*, float*, int, float size, float damp, float mix, bool clear);

    struct Line
    {
        std::vector<float> d; int w = 0;
        void resize (int n) { d.assign ((size_t) juce::nextPowerOfTwo (n + 4), 0.0f); w = 0; }
        void clear() { std::fill (d.begin(), d.end(), 0.0f); }
        void push (float x) { w = (w + 1) & ((int) d.size() - 1); d[(size_t) w] = x; }
        float read (float delay) const      // delay 0 is the sample pushed last
        {
            const int mask = (int) d.size() - 1, k = (int) delay; const float t = delay - (float) k;
            const float a = d[(size_t) ((w - k) & mask)], b = d[(size_t) ((w - k - 1) & mask)];
            return a + (b - a) * t;
        }
    };

    double sr = 44100;
    bool was[4] {};
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    float driveNow = 0, crushHold[2] {}, crushCount = 0;
    Line cho[2]; float choPhase = 0;
    Line dly[2]; float dlyNow = 0, dlyLow[2] {}, dlyHigh[2] {};
    Line pre[2], fdn[8]; float fdnLow[8] {}, fdnPhase = 0;
};
}
