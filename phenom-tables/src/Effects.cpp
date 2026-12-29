#include "Effects.h"

namespace tf
{
static constexpr float twoPi = juce::MathConstants<float>::twoPi;
static const float fdnTimes[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0683f, 0.0797f };

void Effects::prepare (double rate, int maxBlock)
{
    sr = rate;
    over = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    over->initProcessing ((size_t) maxBlock);
    for (auto& l : cho) l.resize ((int) (0.05 * rate));
    for (auto& l : dly) l.resize ((int) (20.5 * rate));     // long enough for eight bars at 100 BPM
    for (auto& l : pre) l.resize ((int) (0.1 * rate));
    for (int i = 0; i < 8; ++i) fdn[i].resize ((int) (fdnTimes[i] * 1.6 * rate) + 64);
    reset();
}

void Effects::reset()
{
    if (over) over->reset();
    for (auto& l : cho) l.clear();
    for (auto& l : dly) l.clear();
    for (auto& l : pre) l.clear();
    for (auto& l : fdn) l.clear();
    juce::zeromem (fdnLow, sizeof (fdnLow));
    dlyLow[0] = dlyLow[1] = dlyHigh[0] = dlyHigh[1] = dlyNow = 0;
}

void Effects::distortion (juce::AudioBuffer<float>& b, int mode, float drive, float mix)
{
    juce::dsp::AudioBlock<float> block (b);
    auto up = over->processSamplesUp (block);
    const int n = (int) up.getNumSamples();
    const float d0 = driveNow; driveNow = drive;
    const float hold = 1 + drive * drive * 40 * 4;          // crush: samples each value is held for

    for (int i = 0; i < n; ++i)
    {
        const float d = d0 + (drive - d0) * (float) (i + 1) / (float) n;
        const float gain = std::exp2 (d * 6), makeup = 1 / std::exp2 (d * 2.6f);
        bool sample = false;
        if (mode == 3 && ++crushCount >= hold) { crushCount -= hold; sample = true; }
        for (int c = 0; c < 2; ++c)
        {
            float& s = up.getChannelPointer ((size_t) c)[i];
            const float x = s * gain; float y;
            if (mode == 0)      y = std::tanh (x + 0.15f * d) - std::tanh (0.15f * d);
            else if (mode == 1) y = juce::jlimit (-0.8f, 0.8f, x);
            else if (mode == 2) y = std::sin (x * 1.6f) * 0.85f;
            else
            {
                if (sample) crushHold[c] = std::round (s * std::exp2 (10 - 7 * d)) / std::exp2 (10 - 7 * d);
                y = crushHold[c];
            }
            s += ((mode == 3 ? y : y * makeup) - s) * mix;
        }
    }
    over->processSamplesDown (block);
}

void Effects::chorus (float* l, float* r, int n, float rate, float depth, float mix, bool clear)
{
    if (clear) for (auto& x : cho) x.clear();
    for (int i = 0; i < n; ++i)
    {
        choPhase += rate / (float) sr; if (choPhase >= 1) choPhase -= 1;
        float* ch[2] = { l + i, r + i };
        for (int c = 0; c < 2; ++c)
        {
            cho[c].push (*ch[c]);
            float wet = 0;
            for (int v = 0; v < 3; ++v)
            {
                const float m = std::sin (twoPi * (choPhase + (float) v / 3 + (float) c * 0.25f));
                wet += cho[c].read ((0.012f + 0.004f * (float) v + 0.005f * depth * m) * (float) sr);
            }
            *ch[c] = *ch[c] * (1 - 0.5f * mix) + wet * 0.5f * mix;
        }
    }
}

void Effects::delay (float* l, float* r, int n, float seconds, float fb, float tone, float mix, bool clear)
{
    const float target = juce::jlimit (32.0f, (float) (20.0 * sr), seconds * (float) sr);
    if (clear) { for (auto& x : dly) x.clear(); dlyNow = 0; }
    if (dlyNow <= 0) dlyNow = target;
    const float glide = 1 - std::exp (-1 / (0.08f * (float) sr));
    const float a = 1 - std::exp (-twoPi * tone / (float) sr), h = 1 - std::exp (-twoPi * 90 / (float) sr);
    for (int i = 0; i < n; ++i)
    {
        dlyNow += (target - dlyNow) * glide;
        float wet[2];
        for (int c = 0; c < 2; ++c)
        {
            const float y = dly[c].read (dlyNow - 1);
            dlyLow[c] += (y - dlyLow[c]) * a;
            dlyHigh[c] += (dlyLow[c] - dlyHigh[c]) * h;
            wet[c] = dlyLow[c] - dlyHigh[c];
        }
        // Ping-pong: the input enters on the left and each repeat changes side.
        dly[0].push (0.5f * (l[i] + r[i]) * 1.2f + wet[1] * fb);
        dly[1].push (wet[0] * (fb > 0.05f ? 1.0f : fb * 20));
        l[i] += wet[0] * mix; r[i] += wet[1] * mix;
    }
}

void Effects::reverb (float* l, float* r, int n, float size, float damp, float mix, bool clear)
{
    if (clear) { for (auto& x : fdn) x.clear(); for (auto& x : pre) x.clear(); juce::zeromem (fdnLow, sizeof (fdnLow)); }
    const float scale = 0.6f + 0.9f * size, rt = 0.4f * std::pow (25.0f, size);
    float len[8], g[8];
    for (int i = 0; i < 8; ++i)
    {
        len[i] = fdnTimes[i] * scale * (float) sr;
        g[i] = std::pow (10.0f, -3 * fdnTimes[i] * scale / rt);
    }
    const float a = 1 - std::exp (-twoPi * (14000 * std::pow (0.08f, damp)) / (float) sr);
    for (int i = 0; i < n; ++i)
    {
        fdnPhase += 0.37f / (float) sr; if (fdnPhase >= 1) fdnPhase -= 1;
        pre[0].push (l[i]); pre[1].push (r[i]);
        // A few short taps thicken the onset before the late field builds up.
        const float sf = (float) sr;
        const float inL = pre[0].read (0.011f * sf) + 0.6f * pre[1].read (0.0191f * sf) - 0.5f * pre[0].read (0.0313f * sf) + 0.4f * pre[1].read (0.0431f * sf);
        const float inR = pre[1].read (0.013f * sf) - 0.6f * pre[0].read (0.0177f * sf) + 0.5f * pre[1].read (0.0297f * sf) + 0.4f * pre[0].read (0.0457f * sf);

        float x[8], sum = 0;
        const float wob = std::sin (twoPi * fdnPhase) * 0.0002f * sf;
        for (int k = 0; k < 8; ++k)
        {
            const float y = fdn[k].read (len[k] + (k & 1 ? wob : -wob) + 0.0003f * sf);
            fdnLow[k] += (y - fdnLow[k]) * a;
            x[k] = fdnLow[k] * g[k];
            sum += x[k];
        }
        for (int k = 0; k < 8; ++k)         // Householder feedback: energy-preserving mix of all lines
            fdn[k].push (x[k] - 0.25f * sum + (k & 1 ? inR : inL) * 0.4f);
        const float wetL = (x[0] - x[2] + x[4] - x[6] + 0.5f * (x[1] + x[5])) * 0.5f;
        const float wetR = (x[1] - x[3] + x[5] - x[7] + 0.5f * (x[2] + x[6])) * 0.5f;
        l[i] = l[i] * (1 - 0.4f * mix) + wetL * mix; r[i] = r[i] * (1 - 0.4f * mix) + wetR * mix;
    }
}
}
