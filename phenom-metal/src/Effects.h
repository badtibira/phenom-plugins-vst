#pragma once
#include "Params.h"

namespace pm
{
// Echo and reverb over the whole mix, then volume and a limiter.
class Effects
{
public:
    void prepare (double rate);
    void reset();
    template <typename Values> void process (float* l, float* r, int n, double bpm, Values&& value)
    {
        const float d = value (dly_mix), v = value (rev_mix);
        float a[2][64];
        for (int i = 0; i < n; ++i) { a[0][i] = l[i] * (sendD + (d - sendD) * (float) (i + 1) / (float) n); a[1][i] = r[i] * (sendD + (d - sendD) * (float) (i + 1) / (float) n); }
        sendD = d; float w[2][64] {};
        delay (a[0], a[1], w[0], w[1], n, (float) (divisionBeats[(int) value (dly_div)] * 60 / bpm), value (dly_fb), 6000, 0.8f);
        for (int i = 0; i < n; ++i)
        {
            const float g = sendR + (v - sendR) * (float) (i + 1) / (float) n;
            l[i] += w[0][i]; r[i] += w[1][i]; a[0][i] = l[i] * g; a[1][i] = r[i] * g;
        }
        sendR = v;
        reverb (a[0], a[1], l, r, n, value (rev_size), 0.45f, 0.7f);
        const float g = juce::Decibels::decibelsToGain (value (master)); finish (l, r, n, gainNow < 0 ? g : gainNow, g); gainNow = g;
    }

private:
    void delay (const float*, const float*, float*, float*, int, float seconds, float feedback, float tone, float level);
    void reverb (const float*, const float*, float*, float*, int, float size, float damp, float level);
    void finish (float*, float*, int, float gain0, float gain1);

    struct Tape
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
    float sendD = 0, sendR = 0;
    Tape dly[2]; float dlyNow = 0, dlyLow[2] {}, dlyHigh[2] {};
    Tape pre[2], fdn[8]; float fdnLow[8] {}, fdnPhase = 0;
    float limit = 1, gainNow = -1;
};
}
