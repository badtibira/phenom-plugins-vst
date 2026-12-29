#pragma once
#include "Params.h"
#include <juce_dsp/juce_dsp.h>

namespace pl
{
// Distortion, chorus and phaser act on the whole sound. Delay and reverb receive whatever each
// layer sends them. Tone, volume and a limiter come last.
class Effects
{
public:
    void prepare (double rate, int maxBlock);
    void reset();
    // value (p) gives the current, modulated value of a parameter.
    template <typename Values> void process (juce::AudioBuffer<float>& b, juce::AudioBuffer<float>& sends, double bpm, Values&& value)
    {
        const int n = b.getNumSamples();
        float* l = b.getWritePointer (0); float* r = b.getWritePointer (1);
        const bool on[3] = { value (dist_on) > 0.5f, value (cho_on) > 0.5f, value (pha_on) > 0.5f };
        if (on[0]) distortion (b, (int) value (dist_mode), value (dist_drive), value (dist_mix));
        if (on[1]) chorus (l, r, n, value (cho_rate), value (cho_depth), value (cho_mix), ! was[1]);
        if (on[2]) phaser (l, r, n, value (pha_rate), value (pha_depth), value (pha_fb), value (pha_mix));
        std::copy_n (on, 3, was);
        const float t = value (dly_sync) > 0.5f ? (float) (divisionBeats[(int) value (dly_div)] * 60 / bpm) : value (dly_time);
        delay (sends.getReadPointer (0), sends.getReadPointer (1), l, r, n, t, value (dly_fb), value (dly_tone), value (dly_level));
        reverb (sends.getReadPointer (2), sends.getReadPointer (3), l, r, n, value (rev_size), value (rev_damp), value (rev_shim), value (rev_level));
        const float g = juce::Decibels::decibelsToGain (value (master));
        finish (l, r, n, value (eq_low), value (eq_high), gainNow < 0 ? g : gainNow, g); gainNow = g;
    }

private:
    void distortion (juce::AudioBuffer<float>&, int mode, float drive, float mix);
    void chorus (float*, float*, int, float rate, float depth, float mix, bool clear);
    void phaser (float*, float*, int, float rate, float depth, float feedback, float mix);
    void delay (const float*, const float*, float*, float*, int, float seconds, float feedback, float tone, float level);
    void reverb (const float*, const float*, float*, float*, int, float size, float damp, float shimmer, float level);
    void finish (float*, float*, int, float low, float high, float gain0, float gain1);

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
    bool was[3] {};
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    float driveNow = 0, crushHold[2] {}, crushCount = 0;
    Line cho[2]; float choPhase = 0;
    Line dly[2]; float dlyNow = 0, dlyLow[2] {}, dlyHigh[2] {};
    Line pre[2], fdn[8]; float fdnLow[8] {}, fdnPhase = 0;
    Line shift[2]; float shiftPhase = 0, shiftLow[2] {};
    float ap[2][7] {}, phaPhase = 0, shelf[2][2] {}, limit = 1, gainNow = -1;
};
}
