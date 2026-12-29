#include "Sampler.h"

namespace pc
{
void Sampler::prepare (double rate) { sr = rate; reset(); }
void Sampler::reset() { for (auto& v : voices) v.active = false; juce::zeromem (dc, sizeof (dc)); }
void Sampler::setSound (int p, const Sound* s) { if (sounds[p] == s) return; sounds[p] = s; for (auto& v : voices) if (v.active && v.part == p) v.dying = true; }

void Sampler::noteOn (int part, int note, float velocity, double samples, bool live)
{
    const auto* s = sounds[part]; if (s == nullptr || (s->table == nullptr && s->zones.empty())) return;
    for (auto& v : voices) if (v.active && ! v.dying && v.part == part && v.note == note) v.dying = true;    // the same key again
    Voice* best = nullptr;
    for (auto& v : voices) if (! v.active) { best = &v; break; }
    if (best == nullptr) { best = &voices[0]; for (auto& v : voices) if ((v.dying || v.released) != (best->dying || best->released) ? (v.dying || v.released) : v.age < best->age) best = &v; }
    auto& v = *best; v = Voice(); v.active = true; v.live = live; v.part = part; v.note = note; v.velocity = velocity; v.left = samples; v.age = ++clock; v.sound = s;
    if (s->table != nullptr)
    {
        juce::Random r ((int) clock * 77 + note); const int n = juce::jlimit (1, 5, s->unison);
        for (int i = 0; i < n; ++i)
        {
            const float place = n > 1 ? 2.0f * (float) i / (float) (n - 1) - 1 : 0.0f; v.phase[i] = r.nextFloat(); v.spread[i] = place;
            v.step[i] = (float) (440 * std::exp2 ((note + place * s->detune - 69) / 12.0) / sr);
        }
    }
    else { v.zone = &s->zoneFor ((float) note); v.inc = std::exp2 ((note - v.zone->root) / 12.0) * v.zone->rate / sr; if (! s->pitched) v.inc = v.zone->rate / sr; }
}
void Sampler::noteOff (int part, int note) { for (auto& v : voices) if (v.active && v.live && v.part == part && v.note == note) v.released = true; }
void Sampler::releaseSong() { for (auto& v : voices) if (v.active && ! v.live) v.released = true; }

void Sampler::renderVoice (Voice& v, float* outL, float* outR, int n)
{
    const auto& p = parts[v.part]; float l[maxBlock] {}, r[maxBlock] {};
    if (v.sound->table != nullptr)
    {
        const auto& t = *v.sound->table; const int voicesN = juce::jlimit (1, 5, v.sound->unison);
        const float f = juce::jlimit (0.0f, 1.0f, v.sound->morph + 0.12f * (float) std::sin (v.time * 1.7)) * (float) (t.numFrames - 1); const int k = juce::jmin ((int) f, t.numFrames - 1), k2 = juce::jmin (k + 1, t.numFrames - 1); const float m = f - (float) k;
        const float g = 0.62f / std::sqrt ((float) voicesN);
        for (int u = 0; u < voicesN; ++u)
        {
            const auto& level = t.levelFor (v.step[u]); const float* a = level.frame (k); const float* b = level.frame (k2); float ph = v.phase[u]; const float gl = g * std::sqrt (0.5f - 0.4f * v.spread[u]) * 1.41f, gr = g * std::sqrt (0.5f + 0.4f * v.spread[u]) * 1.41f;
            for (int i = 0; i < n; ++i)
            {
                const float x = ph * (float) level.size; const int s = (int) x; const float q = x - (float) s;
                const float y = (a[s] + (a[s + 1] - a[s]) * q) * (1 - m) + (b[s] + (b[s + 1] - b[s]) * q) * m; l[i] += y * gl; r[i] += y * gr;
                ph += v.step[u]; if (ph >= 1) ph -= std::floor (ph);
            }
            v.phase[u] = ph;
        }
    }
    else
    {
        const auto& z = *v.zone; const float* a = z.left(); const float* b = z.right();
        for (int i = 0; i < n; ++i)
        {
            if (z.loopStart >= 0) { while (v.pos >= z.length) v.pos -= z.length - z.loopStart; } else if (v.pos >= z.length - 1) { v.dying = true; v.dieGain = 0; break; }
            const int k = (int) v.pos; const float t = (float) (v.pos - k); const int back = k > 0 ? k - 1 : 0;
            auto cubic = [&] (const float* d) { const float x0 = d[back], x1 = d[k], x2 = d[k + 1], x3 = d[k + 2]; const float c1 = 0.5f * (x2 - x0), c2 = x0 - 2.5f * x1 + 2 * x2 - 0.5f * x3, c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2); return ((c3 * t + c2) * t + c1) * t + x1; };
            l[i] = cubic (a); r[i] = z.stereo ? cubic (b) : l[i]; v.pos += v.inc;
        }
        if (z.decay > 0) { const float goal = z.sustain, c = std::exp (-(float) n * 4.0f / (z.decay * (float) sr)); v.fall = goal + (v.fall - goal) * c; }
    }

    // Soft notes are a little darker, as on real instruments. Tone turns the whole part down further.
    const float open = p.tone * (0.82f + 0.18f * v.velocity), hz = juce::jmin ((float) sr * 0.45f, 180.0f * std::exp2 (open * 7.0f)); const float c = 1 - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sr); const bool filter = open < 0.985f;
    const float up = 1 / juce::jmax (8.0f, p.attack * (float) sr), down = std::exp (-4.0f / juce::jmax (64.0f, p.release * (float) sr)), die = 1 / (0.006f * (float) sr), g = v.velocity * (0.45f + 0.55f * v.velocity) * v.fall;
    for (int i = 0; i < n; ++i)
    {
        if (! v.live && ! v.released && (v.left -= 1) <= 0) v.released = true;
        if (v.released) v.env *= down; else v.env = juce::jmin (1.0f, v.env + up);
        if (v.dying) { v.dieGain -= die; if (v.dieGain <= 0) { v.active = false; break; } }
        float x[2] { l[i], r[i] };
        if (filter) for (int k = 0; k < 2; ++k) { v.low[k][0] += (x[k] - v.low[k][0]) * c; v.low[k][1] += (v.low[k][0] - v.low[k][1]) * c; x[k] = v.low[k][1]; }
        const float e = v.env * v.dieGain * g; outL[i] += x[0] * e; outR[i] += x[1] * e;
    }
    v.time += n / sr; if (v.released && v.env < 2.0e-4f) v.active = false;
}

void Sampler::render (float* const out[2], juce::AudioBuffer<float>& sends, int n)
{
    for (int p = 0; p < numParts; ++p)
    {
        const auto& s = parts[p]; float bus[2][maxBlock] {}; bool any = false;
        for (auto& v : voices) if (v.active && v.part == p) { renderVoice (v, bus[0], bus[1], n); any = true; }
        const float level = s.on ? s.gain : 0.0f, side[2] { level * std::cos ((s.pan + 1) * juce::MathConstants<float>::pi / 4) * 1.414f, level * std::sin ((s.pan + 1) * juce::MathConstants<float>::pi / 4) * 1.414f };
        const float amount = juce::jmax (s.drive, sounds[p] != nullptr ? sounds[p]->drive : 0.0f), push = std::exp2 (amount * 6.5f), pull = 1 / (1 + amount * 5.0f);
        for (int c = 0; c < 2; ++c)
        {
            const float g0 = gainNow[p][c], step = (side[c] - g0) / (float) n; gainNow[p][c] = side[c]; if (! any && dc[p][c][1] == 0) continue;
            for (int i = 0; i < n; ++i)
            {
                float x = bus[c][i];
                if (amount > 0.001f)
                {
                    // Lopsided clipping for warmth, with the offset it causes taken out again
                    const float y = std::tanh (x * push + 0.25f * amount) * pull; dc[p][c][1] = y - dc[p][c][0] + 0.9985f * dc[p][c][1]; dc[p][c][0] = y; x = dc[p][c][1];
                }
                x *= g0 + step * (float) (i + 1); out[c][i] += x; sends.addSample (c, i, x * s.delay); sends.addSample (2 + c, i, x * s.reverb);
            }
            if (std::abs (dc[p][c][1]) < 1.0e-6f || amount <= 0.001f) dc[p][c][1] = dc[p][c][0] = 0;
        }
    }
}
}
