#include "Effects.h"

namespace pv
{
static constexpr float twoPi = juce::MathConstants<float>::twoPi;
static const float fdnTimes[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0683f, 0.0797f };

void Effects::prepare (double rate)
{
    sr = rate;
    for (auto& l : cho) l.resize ((int) (0.05 * rate));
    for (auto& l : dly) l.resize ((int) (20.5 * rate));     // long enough for eight bars at 100 BPM
    for (auto& l : pre) l.resize ((int) (0.1 * rate));
    for (int i = 0; i < 8; ++i) fdn[i].resize ((int) (fdnTimes[i] * 1.6 * rate) + 64);
    for (auto& l : shift) l.resize ((int) (0.2 * rate));
    reset();
}

void Effects::reset()
{
    for (auto& l : cho) l.clear();
    for (auto& l : dly) l.clear();
    for (auto& l : pre) l.clear();
    for (auto& l : fdn) l.clear();
    for (auto& l : shift) l.clear();
    limit = 1;
    juce::zeromem (fdnLow, sizeof (fdnLow));
    dlyLow[0] = dlyLow[1] = dlyHigh[0] = dlyHigh[1] = dlyNow = 0;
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

// Both of these take a send and add their echo to the main output.
void Effects::delay (const float* inL, const float* inR, float* l, float* r, int n, float seconds, float fb, float tone, float level)
{
    const float target = juce::jlimit (32.0f, (float) (20.0 * sr), seconds * (float) sr);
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
            dlyLow[c] += (y - dlyLow[c]) * a; dlyHigh[c] += (dlyLow[c] - dlyHigh[c]) * h;
            wet[c] = dlyLow[c] - dlyHigh[c];
        }
        // Ping-pong: the input enters on the left and each repeat changes side.
        dly[0].push (0.6f * (inL[i] + inR[i]) + wet[1] * fb);
        dly[1].push (wet[0] * (fb > 0.05f ? 1.0f : fb * 20));
        l[i] += wet[0] * level; r[i] += wet[1] * level;
    }
}

void Effects::reverb (const float* inL, const float* inR, float* l, float* r, int n, float size, float damp, float shimmer, float level)
{
    const float scale = 0.6f + 0.9f * size, rt = 0.4f * std::pow (40.0f, size), sf = (float) sr;
    float len[8], g[8];
    for (int i = 0; i < 8; ++i) { len[i] = fdnTimes[i] * scale * sf; g[i] = std::pow (10.0f, -3 * fdnTimes[i] * scale / rt); }
    const float a = 1 - std::exp (-twoPi * (14000 * std::pow (0.08f, damp)) / sf), window = 0.09f * sf;
    for (int i = 0; i < n; ++i)
    {
        fdnPhase += 0.37f / sf; if (fdnPhase >= 1) fdnPhase -= 1;
        // Shimmer: the tail is raised an octave by two crossfading taps and fed back in.
        float up[2] { 0, 0 };
        if (shimmer > 0.001f)
        {
            shiftPhase += 1 / window; if (shiftPhase >= 1) shiftPhase -= 1;
            for (int t = 0; t < 2; ++t)
            {
                float p = shiftPhase + 0.5f * (float) t; if (p >= 1) p -= 1;
                const float w = 0.5f - 0.5f * std::cos (twoPi * p), d = (1 - p) * window + 4;
                up[0] += shift[0].read (d) * w; up[1] += shift[1].read (d) * w;
            }
            for (int c = 0; c < 2; ++c) { shiftLow[c] += (up[c] - shiftLow[c]) * 0.35f; up[c] = shiftLow[c] * shimmer * 0.75f; }
        }
        pre[0].push (inL[i] + up[0]); pre[1].push (inR[i] + up[1]);
        // A few short taps thicken the onset before the late field builds up.
        const float xL = pre[0].read (0.011f * sf) + 0.6f * pre[1].read (0.0191f * sf) - 0.5f * pre[0].read (0.0313f * sf) + 0.4f * pre[1].read (0.0431f * sf);
        const float xR = pre[1].read (0.013f * sf) - 0.6f * pre[0].read (0.0177f * sf) + 0.5f * pre[1].read (0.0297f * sf) + 0.4f * pre[0].read (0.0457f * sf);
        float x[8], sum = 0; const float wob = std::sin (twoPi * fdnPhase) * 0.0002f * sf;
        for (int k = 0; k < 8; ++k)
        {
            const float y = fdn[k].read (len[k] + (k & 1 ? wob : -wob) + 0.0003f * sf);
            fdnLow[k] += (y - fdnLow[k]) * a; x[k] = fdnLow[k] * g[k]; sum += x[k];
        }
        for (int k = 0; k < 8; ++k) fdn[k].push (x[k] - 0.25f * sum + (k & 1 ? xR : xL) * 0.4f);    // energy-preserving mix of all lines
        const float wetL = (x[0] - x[2] + x[4] - x[6] + 0.5f * (x[1] + x[5])) * 0.5f, wetR = (x[1] - x[3] + x[5] - x[7] + 0.5f * (x[2] + x[6])) * 0.5f;
        shift[0].push (std::tanh (wetL)); shift[1].push (std::tanh (wetR));
        l[i] += wetL * level * 1.3f; r[i] += wetR * level * 1.3f;
    }
}

void Effects::finish (float* l, float* r, int n, float gain0, float gain1)
{
    const float back = 1 - std::exp (-1 / (0.12f * (float) sr)), fall = 1 - std::exp (-1 / (0.0012f * (float) sr));
    float* ch[2] = { l, r };
    for (int i = 0; i < n; ++i)
    {
        const float g = gain0 + (gain1 - gain0) * (float) (i + 1) / (float) n; float top = 0;
        for (auto* c : ch) { c[i] *= g; top = juce::jmax (top, std::abs (c[i])); }
        const float want = top > 0.89f ? 0.89f / top : 1.0f;        // held just below full scale
        limit += (want - limit) * (want < limit ? fall : back);
        for (auto* c : ch) { const float x = c[i] * limit, m = std::abs (x); c[i] = m <= 0.85f ? x : (x > 0 ? 1.0f : -1.0f) * (0.85f + 0.13f * std::tanh ((m - 0.85f) / 0.13f)); }
    }
}
}
