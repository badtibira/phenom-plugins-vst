#include "Effects.h"

namespace pl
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
    for (auto& l : shift) l.resize ((int) (0.2 * rate));
    reset();
}

void Effects::reset()
{
    if (over) over->reset();
    for (auto& l : cho) l.clear();
    for (auto& l : dly) l.clear();
    for (auto& l : pre) l.clear();
    for (auto& l : fdn) l.clear();
    for (auto& l : shift) l.clear();
    juce::zeromem (ap, sizeof (ap)); juce::zeromem (shelf, sizeof (shelf));
    limit = 1;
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

void Effects::phaser (float* l, float* r, int n, float rate, float depth, float fb, float mix)
{
    float* ch[2] = { l, r };
    for (int i = 0; i < n; i += 16)
    {
        const int len = juce::jmin (16, n - i);
        phaPhase += rate * (float) len / (float) sr; phaPhase -= std::floor (phaPhase);
        for (int c = 0; c < 2; ++c)
        {
            const float m = std::sin (twoPi * (phaPhase + 0.2f * (float) c)), hz = 900 * std::exp2 (2.4f * depth * m);
            const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, (float) sr * 0.4f) / (float) sr), a = (t - 1) / (t + 1);
            for (int k = i; k < i + len; ++k)
            {
                const float in = ch[c][k]; float x = in + ap[c][6] * fb;
                for (int s = 0; s < 6; ++s) { const float y = a * x + ap[c][s]; ap[c][s] = x - a * y; x = y; }
                ap[c][6] = x; ch[c][k] = in + (x - in) * 0.5f * mix;
            }
        }
    }
}

// Both of these take what the layers send them and add their echo to the main output.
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

void Effects::finish (float* l, float* r, int n, float low, float high, float gain0, float gain1)
{
    const float a = 1 - std::exp (-twoPi * 220 / (float) sr), b = 1 - std::exp (-twoPi * 4500 / (float) sr);
    const float gl = juce::Decibels::decibelsToGain (low) - 1, gh = juce::Decibels::decibelsToGain (high) - 1;
    const float back = 1 - std::exp (-1 / (0.12f * (float) sr)), fall = 1 - std::exp (-1 / (0.0012f * (float) sr));
    float* ch[2] = { l, r };
    for (int i = 0; i < n; ++i)
    {
        const float g = gain0 + (gain1 - gain0) * (float) (i + 1) / (float) n; float top = 0;
        for (int c = 0; c < 2; ++c)
        {
            float& x = ch[c][i];
            shelf[c][0] += (x - shelf[c][0]) * a; shelf[c][1] += (x - shelf[c][1]) * b;
            x = (x + shelf[c][0] * gl + (x - shelf[c][1]) * gh) * g; top = juce::jmax (top, std::abs (x));
        }
        // Big chords through four layers can add up, so the output is held just below full scale.
        const float want = top > 0.89f ? 0.89f / top : 1.0f;
        limit += (want - limit) * (want < limit ? fall : back);
        for (auto* c : ch) { const float x = c[i] * limit, m = std::abs (x); c[i] = m <= 0.85f ? x : (x > 0 ? 1.0f : -1.0f) * (0.85f + 0.13f * std::tanh ((m - 0.85f) / 0.13f)); }
    }
}
}
