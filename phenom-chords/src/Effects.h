#pragma once
#include <juce_dsp/juce_dsp.h>

namespace pc
{
// Echo and reverb take whatever each part sends them. Volume and a limiter come last.
class Effects
{
public:
    void prepare (double rate);
    void reset();
    // sends: echo left and right, then reverb left and right
    void process (juce::AudioBuffer<float>& b, juce::AudioBuffer<float>& sends, float seconds, float feedback, float size, float gain)
    {
        const int n = b.getNumSamples(); float* l = b.getWritePointer (0); float* r = b.getWritePointer (1);
        delay (sends.getReadPointer (0), sends.getReadPointer (1), l, r, n, seconds, feedback, 5200, 0.8f);
        reverb (sends.getReadPointer (2), sends.getReadPointer (3), l, r, n, size, 0.4f, 0, 0.75f);
        finish (l, r, n, 0, 0, gainNow < 0 ? gain : gainNow, gain); gainNow = gain;
    }

private:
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
    Line dly[2]; float dlyNow = 0, dlyLow[2] {}, dlyHigh[2] {};
    Line pre[2], fdn[8]; float fdnLow[8] {}, fdnPhase = 0;
    Line shift[2]; float shiftPhase = 0, shiftLow[2] {};
    float shelf[2][2] {}, limit = 1, gainNow = -1;
};
}
