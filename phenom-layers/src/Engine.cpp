#include "Engine.h"

namespace pl
{
static constexpr float pi = juce::MathConstants<float>::pi;

float lfoShapeValue (int shape, float p)
{
    switch (shape)
    {
        case lfoSine:     return std::sin (2 * pi * p);
        case lfoTriangle: return p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4;
        case lfoRampDown: return 1 - 2 * p;
        case lfoRampUp:   return 2 * p - 1;
        case lfoSquare:   return p < 0.5f ? 1.0f : -1.0f;
        default: return 0;
    }
}
float lfoStepValue (juce::int64 step, int seed) { return juce::Random (step * 7919 + seed).nextFloat() * 2 - 1; }

static inline float cubic (const float* d, float t) noexcept     // between d[1] and d[2]
{
    const float a = d[0], b = d[1], c = d[2], e = d[3];
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
}
static inline float wrap (float p) noexcept { p -= std::floor (p); return p < 1.0f ? p : 0.0f; }
static inline float softClip (float x) noexcept
{
    x = juce::jlimit (-3.0f, 3.0f, x);
    return x * (27 + x * x) / (27 + 9 * x * x);
}
static inline float hzOf (float note) { return 440 * std::exp2 ((note - 69) / 12); }

// Reads one channel of a zone anywhere, continuing the loop when there is one.
static inline float readZone (const float* d, int length, int loopStart, double pos) noexcept
{
    if (loopStart >= 0) { const int len = length - loopStart; while (pos >= length) pos -= len; }
    else if (pos >= length - 1) return 0;
    if (pos < 1) { if (pos < 0) return 0; const float t = (float) pos; return d[0] + (d[1] - d[0]) * t; }
    const int i = (int) pos;
    return cubic (d + i - 1, (float) (pos - i));
}

//==============================================================================
void Voice::stepEnv (const Shared& s, LayerVoice::Env& e, int base, int n, float* out)
{
    const float sr = (float) s.sampleRate, sustain = s.v[base + 2];
    const float attack = 1.0f / juce::jmax (1.0f, s.v[base] * sr + 0.0008f * sr);
    const float decay = 1 - std::exp (-5.0f / (s.v[base + 1] * sr)), rel = 1 - std::exp (-5.0f / (s.v[base + 3] * sr));
    for (int i = 0; i < n; ++i)
    {
        if (e.stage == 1) { e.value += attack; if (e.value >= 1) { e.value = 1; e.stage = 2; } }
        else if (e.stage == 2) e.value += (sustain - e.value) * decay;
        else if (e.stage == 3) { e.value -= e.value * rel; if (e.value < 1.0e-4f) { e.value = 0; e.stage = 0; } }
        if (out != nullptr) out[i] = e.value;
    }
}

float Voice::lfo (const Shared& s, int i, int n)
{
    const int base = lfo1_shape + i * lfoStride, shape = (int) s.v[base], mode = (int) s.v[base + 4];
    double p = lfoPhase[i];
    if (mode == 1) p = s.lfoCycles[i];
    if (mode == 2) p = juce::jmin (p, 0.99999);
    lfoPhase[i] = p + s.lfoInc[i] * n;
    const double cycle = std::floor (p); const float x = (float) (p - cycle); const int seed = mode == 1 ? i : lfoSeed + i;
    if (shape == lfoRandom) return lfoStepValue ((juce::int64) cycle, seed);
    if (shape == lfoSmooth)
    {
        const float a = lfoStepValue ((juce::int64) cycle, seed), b = lfoStepValue ((juce::int64) cycle + 1, seed);
        return a + (b - a) * x * x * (3 - 2 * x);
    }
    return lfoShapeValue (shape, x);
}

float Voice::layerPitch (const Shared& s, int l) const
{
    return pitch + s.bendSemis + 12 * s.v[lp (l, a_oct)] + modValue[ld (l, dSemi)] + 0.01f * modValue[ld (l, dFine)];
}

void Voice::start (const Shared& s, int newNote, float vel, float fromPitch, int mask, bool retrigger, juce::Random& rng)
{
    const bool wasActive = active;
    note = newNote; velocity = vel; held = true; sustained = false; target = (float) newNote;
    if (fromPitch >= 0 && s.v[glide] > 0.001f) pitch = fromPitch; else pitch = target;
    if (! retrigger && active && ! dying)
    {
        bool sounding = false; for (auto& l : layers) sounding = sounding || (l.active && l.amp.stage != 3);
        if (sounding) return;       // legato: only the pitch moves
    }
    active = true; dying = false; dieGain = 1;
    randomSource = rng.nextFloat() * 2 - 1; lfoSeed = rng.nextInt (1 << 20);
    for (int i = 0; i < numLfos; ++i) lfoPhase[i] = (int) s.v[lfo1_mode + i * lfoStride] == 1 ? s.lfoCycles[i] : 0;
    for (auto& e : env) { e.stage = 1; if (! wasActive) e.value = 0; }
    std::copy_n (s.value, numDests, modValue);
    for (int l = 0; l < numLayers; ++l)
    {
        auto& v = layers[l]; const bool on = (mask >> l) & 1;
        if (! on) { if (! wasActive) v.active = false; else if (v.active) v.amp.stage = v.filter.stage = 3; continue; }
        if (! v.active) { v.amp.value = v.filter.value = 0; }
        v.amp.stage = v.filter.stage = 1;
        // A mono retrigger of a sustaining sound keeps its phase, so it does not click; anything struck starts again.
        const bool keep = v.active && v.sound == s.sound[l] && v.sound != nullptr && (v.sound->table != nullptr || v.sound->free);
        v.active = true;
        if (! keep) beginLayer (s, l, rng);
    }
}

void Voice::beginLayer (const Shared& s, int l, juce::Random& rng)
{
    auto& v = layers[l];
    v.sound = s.sound[l]; v.zone = nullptr; v.fresh = true; v.playedOut = false; v.untilGrain = 0; v.fmPhase = 0;
    juce::zeromem (v.ic, sizeof (v.ic));
    for (auto& c : v.comb) std::fill (c.begin(), c.end(), 0.0f);
    v.combLow[0] = v.combLow[1] = 0;
    for (auto& g : v.grains) g.length = 0;
    for (int u = 0; u < maxUnison; ++u) { v.phase[u] = u == 0 ? 0.0f : rng.nextFloat(); v.drift[u] = v.driftGoal[u] = 0; }
    if (v.sound == nullptr || v.sound->table != nullptr) return;

    const float want = v.sound->pitched ? target + 12 * s.v[lp (l, a_oct)] + s.v[lp (l, a_semi)] : 60.0f;
    v.zone = &v.sound->zoneFor (want);
    const auto& z = *v.zone; const float from = modValue[ld (l, dPos)];
    const bool reverse = (int) s.v[lp (l, a_mode)] == playReverse;
    for (int u = 0; u < maxUnison; ++u)
    {
        if (v.sound->free) v.pos[u] = rng.nextFloat() * (float) z.length;
        else if (reverse) v.pos[u] = juce::jmax (2.0, juce::jmin (1.0 - from, 1.0) * juce::jmin ((double) z.length - 2, 6 * z.rate));
        else v.pos[u] = from * 0.98 * z.length + (u == 0 ? 0.0 : rng.nextFloat() * 0.012 * z.rate);
    }
}

void Voice::release()
{
    held = sustained = false;
    for (auto& e : env) if (e.stage != 0) e.stage = 3;
    for (auto& l : layers) if (l.active) { if (l.amp.stage != 0) l.amp.stage = 3; if (l.filter.stage != 0) l.filter.stage = 3; }
}

//==============================================================================
void Voice::samples (const Shared& s, int layer, int n, float* outL, float* outR, juce::Random&)
{
    auto& v = layers[layer]; const auto& z = *v.zone; const float* m = modValue + ld (layer, 0);
    const bool reverse = (int) s.v[lp (layer, a_mode)] == playReverse;
    const int uni = (int) s.v[lp (layer, a_uni)];
    const float note = v.sound->pitched ? layerPitch (s, layer) : 60 + 12 * s.v[lp (layer, a_oct)] + m[dSemi] + 0.01f * m[dFine];
    const double base = std::exp2 ((note - z.root) / 12) * z.rate / s.sampleRate;
    const float det = m[dDet], width = m[dWidth], pan = m[dPan], step = 1.0f / (float) n, norm = 1 / std::sqrt ((float) uni);

    // FM moves the read point back and forth by up to a couple of cycles of the note.
    const float fm1 = m[dFm] * m[dFm] * 1.5f, fm0 = v.fresh ? fm1 : v.lastFm; v.lastFm = fm1;
    const double cycle = z.rate / hzOf (z.root); const float fmInc = juce::jmin (0.45f, hzOf (note) * fmRatios[(int) s.v[lp (layer, a_ratio)]] / (float) s.sampleRate);
    const bool useFm = fm0 > 1.0e-5f || fm1 > 1.0e-5f;
    double shift[chunkSize];
    if (useFm) for (int i = 0; i < n; ++i)
    {
        shift[i] = (1 + std::sin (2 * pi * v.fmPhase)) * cycle * 0.5 * (fm0 + (fm1 - fm0) * (float) i * step);
        v.fmPhase += fmInc; if (v.fmPhase >= 1) v.fmPhase -= 1;
    }

    bool done = z.loopStart < 0 || reverse;
    for (int u = 0; u < uni; ++u)
    {
        const float x = uni == 1 ? 0.0f : 2.0f * (float) u / (float) (uni - 1) - 1, place = ((u & 1) ? -x : x) * width;
        const double inc = base * std::exp2 (x * det * det * 0.6f / 12) * (reverse ? -1 : 1);
        const float p = juce::jlimit (-1.0f, 1.0f, pan + place);
        const float gl = norm * std::cos ((p + 1) * pi / 4) * 1.41421f, gr = norm * std::sin ((p + 1) * pi / 4) * 1.41421f;
        float l = v.fresh ? gl : v.gainL[u], r = v.fresh ? gr : v.gainR[u];
        const float dl = (gl - l) * step, dr = (gr - r) * step;
        const float* a = z.left(); const float* b = z.right(); double at = v.pos[u];
        for (int i = 0; i < n; ++i)
        {
            l += dl; r += dr;
            const double q = useFm ? at + shift[i] : at;
            const float y = readZone (a, z.length, z.loopStart, q);
            outL[i] += y * l; outR[i] += (z.stereo ? readZone (b, z.length, z.loopStart, q) : y) * r;
            at += inc;
            if (reverse) { if (v.sound->free && at < 0) at += z.length; }
            else if (z.loopStart >= 0 && at >= z.length) at -= z.length - z.loopStart;
        }
        v.pos[u] = at; v.gainL[u] = gl; v.gainR[u] = gr;
        done = done && (reverse ? at < -4 * std::abs (inc) && ! v.sound->free : at >= z.length);
    }
    for (int u = uni; u < maxUnison; ++u) v.gainL[u] = v.gainR[u] = 0;
    if (done) v.playedOut = true;
}

void Voice::cloud (const Shared& s, int layer, int n, float* outL, float* outR, juce::Random& rng)
{
    auto& v = layers[layer]; const auto& z = *v.zone; const float* m = modValue + ld (layer, 0);
    const float note = v.sound->pitched ? layerPitch (s, layer) : 60 + 12 * s.v[lp (layer, a_oct)] + m[dSemi] + 0.01f * m[dFine];
    const float seconds = 0.018f * std::pow (32.0f, m[dSize]), overlap = 2.5f + 0.9f * s.v[lp (layer, a_uni)];
    const int length = juce::jmax (64, (int) (seconds * (float) s.sampleRate));
    const float gap = (float) length / overlap, norm = 1 / std::sqrt (overlap * 0.375f);

    for (int i = 0; i < n;)
    {
        if (v.untilGrain <= 0)
        {
            for (auto& g : v.grains)
                if (g.length == 0)
                {
                    const float bend = (rng.nextFloat() * 2 - 1) * m[dDet] * m[dDet] * 1.2f;
                    g.zone = &z; g.inc = std::exp2 ((note + bend - z.root) / 12) * z.rate / s.sampleRate;
                    const double span = length * g.inc, last = z.loopStart >= 0 && v.sound->free ? z.length : juce::jmax (1.0, z.length - span - 2);
                    g.pos = m[dPos] * last + (rng.nextFloat() - 0.5) * m[dSpray] * z.length;
                    if (v.sound->free) { g.pos = std::fmod (g.pos, z.length); if (g.pos < 0) g.pos += z.length; }
                    else g.pos = juce::jlimit (0.0, last, g.pos);
                    const float p = juce::jlimit (-1.0f, 1.0f, m[dPan] + (rng.nextFloat() * 2 - 1) * m[dWidth]);
                    g.l = norm * std::cos ((p + 1) * pi / 4) * 1.41421f; g.r = norm * std::sin ((p + 1) * pi / 4) * 1.41421f;
                    g.age = 0; g.length = length;
                    break;
                }
            v.untilGrain += gap * (0.75f + 0.5f * rng.nextFloat());
        }
        const int len = juce::jlimit (1, n - i, (int) std::ceil (v.untilGrain));
        for (auto& g : v.grains)
        {
            if (g.length == 0) continue;
            const int count = juce::jmin (len, g.length - g.age); const float w = 2 * pi / (float) g.length;
            for (int k = 0; k < count; ++k)
            {
                const float e = 0.5f - 0.5f * std::cos (w * (float) (g.age + k));
                const float y = readZone (z.left(), z.length, z.loopStart, g.pos);
                outL[i + k] += y * e * g.l; outR[i + k] += (z.stereo ? readZone (z.right(), z.length, z.loopStart, g.pos) : y) * e * g.r;
                g.pos += g.inc;
            }
            g.age += count; if (g.age >= g.length) g.length = 0;
        }
        v.untilGrain -= (float) len; i += len;
    }
}

void Voice::wave (const Shared& s, int layer, int n, float* outL, float* outR, juce::Random& rng)
{
    auto& v = layers[layer]; const auto& table = *v.sound->table; const float* m = modValue + ld (layer, 0);
    const int uni = (int) s.v[lp (layer, a_uni)]; const float step = 1.0f / (float) n, norm = 0.45f / std::sqrt ((float) uni);
    const float note = layerPitch (s, layer), cps = juce::jmin (0.45f, hzOf (note) / (float) s.sampleRate);

    const float sync1 = 1 + 7 * m[dSize] * m[dSize], fm1 = m[dFm] * m[dFm] * 1.2f, pos1 = m[dPos] * (float) (table.numFrames - 1);
    if (v.fresh) { v.lastSync = sync1; v.lastFm = fm1; v.lastWave = pos1; }
    const float ratio = fmRatios[(int) s.v[lp (layer, a_ratio)]];
    const auto& level = table.levelFor (cps * juce::jmax (1.0f, sync1) * (1 + 3 * fm1 * juce::jmin (4.0f, ratio)));
    const float* w0[chunkSize]; const float* w1[chunkSize]; float morph[chunkSize], sync[chunkSize], shift[chunkSize];
    const float fmInc = juce::jmin (0.45f, cps * ratio);
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) * step, f = v.lastWave + (pos1 - v.lastWave) * t; const int k = juce::jlimit (0, table.numFrames - 1, (int) f);
        w0[i] = level.frame (k); w1[i] = level.frame (juce::jmin (k + 1, table.numFrames - 1)); morph[i] = f - (float) k;
        sync[i] = v.lastSync + (sync1 - v.lastSync) * t;
        shift[i] = std::sin (2 * pi * v.fmPhase) * (v.lastFm + (fm1 - v.lastFm) * t);
        v.fmPhase += fmInc; if (v.fmPhase >= 1) v.fmPhase -= 1;
    }
    v.lastSync = sync1; v.lastFm = fm1; v.lastWave = pos1;
    const bool synced = sync1 > 1.001f || sync[0] > 1.001f; const float size = (float) level.size;

    for (int u = 0; u < uni; ++u)
    {
        // Spray makes each unison voice wander gently in pitch, like an old analog oscillator.
        if (rng.nextInt (1 + (int) (0.12 * s.sampleRate / n)) == 0) v.driftGoal[u] = rng.nextFloat() * 2 - 1;
        v.drift[u] += (v.driftGoal[u] - v.drift[u]) * (float) n * 4 / (float) s.sampleRate;
        const float x = uni == 1 ? 0.0f : 2.0f * (float) u / (float) (uni - 1) - 1;
        const float inc = juce::jmin (0.49f, cps * std::exp2 ((x * m[dDet] * m[dDet] * 0.9f + v.drift[u] * m[dSpray] * m[dSpray] * 0.7f) / 12));
        const float p = juce::jlimit (-1.0f, 1.0f, m[dPan] + ((u & 1) ? -x : x) * m[dWidth]);
        const float gl = norm * std::cos ((p + 1) * pi / 4) * 1.41421f, gr = norm * std::sin ((p + 1) * pi / 4) * 1.41421f;
        float l = v.fresh ? gl : v.gainL[u], r = v.fresh ? gr : v.gainR[u]; const float dl = (gl - l) * step, dr = (gr - r) * step;
        float ph = v.phase[u];
        for (int i = 0; i < n; ++i)
        {
            float q = wrap (ph + shift[i]), win = 1;
            if (synced)     // a window hides the jump at the end of each synced cycle
            {
                const float tail = juce::jmin (1.0f, (1 - q) * 8) , mixIn = juce::jmin (1.0f, (sync[i] - 1) * 4);
                win = 1 + (tail - 1) * mixIn; q = wrap (q * sync[i]);
            }
            const float at = q * size; const int k = (int) at; const float t = at - (float) k;
            const float a = cubic (w0[i] + k - 1, t), y = (a + (cubic (w1[i] + k - 1, t) - a) * morph[i]) * win;
            l += dl; r += dr; outL[i] += y * l; outR[i] += y * r;
            ph += inc; if (ph >= 1) ph -= 1;
        }
        v.phase[u] = ph; v.gainL[u] = gl; v.gainR[u] = gr;
    }
    for (int u = uni; u < maxUnison; ++u) v.gainL[u] = v.gainR[u] = 0;
}

//==============================================================================
void Voice::filter (const Shared& s, int layer, int n, float cutNorm, float* l, float* r)
{
    auto& v = layers[layer]; const float* m = modValue + ld (layer, 0);
    const int type = (int) s.v[lp (layer, a_ftype)]; const float sr = (float) s.sampleRate; float* ch[2] = { l, r };
    const float hz = juce::jlimit (16.0f, juce::jmin (20000.0f, sr * 0.45f), fromNorm (specs[a_cut], cutNorm) * std::exp2 (s.v[lp (layer, a_fkey)] * (pitch - 60) / 12));
    const float res = m[dRes], drive1 = m[dDrv];

    if (v.fresh) v.drive = drive1;
    if (drive1 > 0.001f || v.drive > 0.001f)
        for (int i = 0; i < n; ++i)
        {
            const float d = v.drive + (drive1 - v.drive) * (float) (i + 1) / (float) n, pre = 1 + 14 * d * d, post = 1 / std::pow (pre, 0.55f);
            for (auto* c : ch) c[i] += (softClip (c[i] * pre * 1.5f) * post / 1.5f * 1.2f - c[i]) * juce::jmin (1.0f, d * 8);
        }
    v.drive = drive1;
    if (type == fltOff) return;

    if (type == fltComb)
    {
        const float delay1 = juce::jlimit (4.0f, (float) combSize - 8, sr / hz), fb = 0.97f * std::sqrt (res);
        if (v.fresh || v.combDelay <= 0) v.combDelay = delay1;
        for (int i = 0; i < n; ++i)
        {
            const float d = v.combDelay + (delay1 - v.combDelay) * (float) (i + 1) / (float) n; const int k = (int) d; const float t = d - (float) k;
            v.combAt = (v.combAt + 1) & (combSize - 1);
            for (int c = 0; c < 2; ++c)
            {
                auto& b = v.comb[c]; const float x = b[(size_t) ((v.combAt - k) & (combSize - 1))], y = b[(size_t) ((v.combAt - k - 1) & (combSize - 1))];
                v.combLow[c] += (x + (y - x) * t - v.combLow[c]) * 0.7f;
                const float out = ch[c][i] + softClip (v.combLow[c] * fb);
                b[(size_t) v.combAt] = out; ch[c][i] = out * (1 - 0.45f * fb);
            }
        }
        v.combDelay = delay1; return;
    }
    if (type == fltVowel)
    {
        // Cutoff glides through oo, oh, ah, eh, ee; resonance makes the vowel clearer.
        static const float f[5][3] = { { 320, 800, 2300 }, { 480, 900, 2500 }, { 740, 1180, 2650 }, { 540, 1800, 2550 }, { 290, 2250, 3050 } };
        const float x = juce::jlimit (0.0f, 3.999f, cutNorm * 4); const int a = (int) x; const float t = x - (float) a, q = 0.35f - 0.27f * res;
        static const float gain[3] = { 1.0f, 0.75f, 0.5f }; const float dry = 0.35f * (1 - res);
        float in[2][chunkSize];
        for (int c = 0; c < 2; ++c) { std::copy_n (ch[c], n, in[c]); for (int i = 0; i < n; ++i) ch[c][i] *= dry; }
        for (int b = 0; b < 3; ++b)
        {
            const float g1 = std::tan (pi * juce::jmin (0.4f * sr, f[a][b] + (f[a + 1][b] - f[a][b]) * t) / sr);
            v.vowelG[b] = v.fresh ? g1 : v.vowelG[b] + (g1 - v.vowelG[b]) * 0.5f;
            const float g = v.vowelG[b], den = 1 / (1 + g * (g + q)), amount = std::sqrt (q) * gain[b] * 1.9f;
            for (int c = 0; c < 2; ++c)
            {
                float z0 = v.ic[c][b][0], z1 = v.ic[c][b][1];
                for (int i = 0; i < n; ++i)
                {
                    const float hp = (in[c][i] - (q + g) * z0 - z1) * den, bp = g * hp + z0, lp = g * bp + z1;
                    z0 = g * hp + bp; z1 = g * bp + lp; ch[c][i] += bp * amount;
                }
                v.ic[c][b][0] = z0; v.ic[c][b][1] = z1;
            }
        }
        return;
    }

    const float g1 = std::tan (pi * hz / sr), k1 = 2 - 1.93f * std::sqrt (res);
    if (v.fresh) { v.g = g1; v.k = k1; }
    const bool steep = type == fltLow24 || type == fltHigh24;
    const int shape = type <= fltLow24 ? 0 : type <= fltHigh24 ? 1 : type == fltBand ? 2 : 3;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) / (float) n, g = v.g + (g1 - v.g) * t, k = v.k + (k1 - v.k) * t;
        for (int c = 0; c < 2; ++c)
        {
            float x = ch[c][i];
            for (int st = 0; st < (steep ? 2 : 1); ++st)
            {
                const float q = st == 0 ? k : 1.3f + 0.35f * k; float* z = v.ic[c][st];
                const float hp = (x - (q + g) * z[0] - z[1]) / (1 + g * (g + q)), bp = g * hp + z[0], lp = g * bp + z[1];
                z[0] = g * hp + bp; z[1] = g * bp + lp;
                // Soft limiting inside the loop keeps high resonance musical rather than explosive.
                if (std::abs (z[0]) > 1.5f) z[0] = (z[0] > 0 ? 1.0f : -1.0f) * (1.5f + softClip (std::abs (z[0]) - 1.5f));
                x = shape == 0 ? lp : shape == 1 ? hp : shape == 2 ? bp * q : hp + lp;
            }
            ch[c][i] = x;
        }
    }
    v.g = g1; v.k = k1;
}

//==============================================================================
void Voice::render (const Shared& s, int n, Buses& out, juce::Random& rng)
{
    for (int i = 0; i < numEnvs; ++i) { stepEnv (s, env[i], env1_a + i * envStride, n, nullptr); envOut[i] = env[i].value; }
    if (s.v[glide] > 0.001f) pitch += (target - pitch) * (1 - std::exp (-4.0f * (float) n / (s.v[glide] * (float) s.sampleRate)));
    else pitch = target;

    const float src[numSources] = { 0, envOut[0], envOut[1], lfo (s, 0, n), lfo (s, 1, n), lfo (s, 2, n), lfo (s, 3, n),
        s.v[macro1], s.v[macro2], s.v[macro3], s.v[macro4], velocity, (pitch - 60) / 60, s.wheel, s.pressure, randomSource, s.orbX * 2 - 1, s.orbY * 2 - 1 };
    std::copy_n (s.value, numDests, modValue);
    float cutNorm[numLayers]; for (int l = 0; l < numLayers; ++l) cutNorm[l] = s.norm[ld (l, dCut)];
    if (s.activeSlots > 0)
    {
        float offset[numDests] {};
        for (int i = 0; i < s.activeSlots; ++i) offset[s.slots[i].dst] += src[s.slots[i].src] * s.slots[i].amt;
        for (int d = 1; d < numDests; ++d) if (s.modulated[d]) modValue[d] = fromNorm (specs[destParams[d]], s.norm[d] + offset[d]);
        for (int l = 0; l < numLayers; ++l) cutNorm[l] += offset[ld (l, dCut)];
    }

    const float die = 1 / (0.004f * (float) s.sampleRate); const float dieFrom = dieGain;
    if (dying) dieGain = juce::jmax (0.0f, dieGain - die * (float) n);
    const float vs = s.v[vel_sens], loud = 0.8f * (1 - vs + vs * velocity * velocity);
    const float ox = modValue[destOrbX] - s.value[destOrbX], oy = modValue[destOrbY] - s.value[destOrbY];
    const float x = juce::jlimit (0.0f, 1.0f, s.orbX + ox), y = juce::jlimit (0.0f, 1.0f, s.orbY + oy);

    bool any = false;
    for (int l = 0; l < numLayers; ++l)
    {
        auto& v = layers[l]; if (! v.active) continue;
        // A sound that was swapped or has just finished loading comes in here.
        if (v.sound != s.sound[l]) { beginLayer (s, l, rng); if (v.amp.stage != 3) { v.amp.stage = 1; v.amp.value = 0; } }
        float amp[chunkSize];
        stepEnv (s, v.amp, lp (l, a_aa), n, amp);
        stepEnv (s, v.filter, lp (l, a_fa), n, nullptr);
        if (v.amp.stage == 0) { v.active = false; continue; }
        any = true;
        if (v.sound == nullptr) continue;

        const float* m = modValue + ld (l, 0);
        const float level1 = s.v[lp (l, a_on)] > 0.5f ? m[dLevel] * m[dLevel] * 1.5f * orbGain (l, x, y, modValue[destOrbBlend]) : 0.0f;
        if (v.fresh) { v.level = level1; v.sendD = m[dDly]; v.sendR = m[dRev]; }
        float bl[chunkSize] {}, br[chunkSize] {};
        if (v.sound->table != nullptr) wave (s, l, n, bl, br, rng);
        else if ((int) s.v[lp (l, a_mode)] == playGrains) cloud (s, l, n, bl, br, rng);
        else if (! v.playedOut) samples (s, l, n, bl, br, rng);
        filter (s, l, n, cutNorm[l] + s.v[lp (l, a_fenv)] * v.filter.value, bl, br);
        v.fresh = false;

        const float step = 1.0f / (float) n; const float d1 = m[dDly], r1 = m[dRev];
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) * step, g = amp[i] * loud * (v.level + (level1 - v.level) * t) * (dieFrom + (dieGain - dieFrom) * t);
            const float yl = bl[i] * g, yr = br[i] * g, sd = v.sendD + (d1 - v.sendD) * t, sr = v.sendR + (r1 - v.sendR) * t;
            out.main[0][i] += yl; out.main[1][i] += yr;
            out.delay[0][i] += yl * sd; out.delay[1][i] += yr * sd;
            out.reverb[0][i] += yl * sr; out.reverb[1][i] += yr * sr;
        }
        v.level = level1; v.sendD = d1; v.sendR = r1;
        if (v.playedOut && (int) s.v[lp (l, a_ftype)] != fltComb && v.sound->table == nullptr && (int) s.v[lp (l, a_mode)] != playGrains) v.active = false;
    }
    if (! any || (dying && dieGain <= 0)) { active = held = sustained = false; for (auto& l : layers) l.active = false; }
}

//==============================================================================
Engine::Engine()
{
    for (auto& v : voices) for (auto& l : v.layers) for (auto& c : l.comb) c.assign ((size_t) combSize, 0.0f);
    newestVoice = &voices[0];
}
void Engine::prepare (double rate) { shared.sampleRate = rate; reset(); }

void Engine::reset()
{
    for (auto& v : voices)
    {
        v.active = v.held = v.sustained = v.dying = false;
        for (auto& l : v.layers) { l.active = false; l.sound = nullptr; }
    }
    newestVoice = &voices[0]; stackSize = 0; pedal = false; lastPitch = -1;
    arpCount = 0; lastStep = -2; gateLeft = 0; arpStep = -1;
}

Voice& Engine::freeVoice()
{
    int sounding = 0;
    for (auto& v : voices) sounding += v.active && ! v.dying;
    if (sounding >= polyphony)
    {
        // Fade out the oldest released note, or the oldest note if every key is still down.
        Voice* victim = nullptr;
        for (auto& v : voices)
            if (v.active && ! v.dying && (victim == nullptr || std::make_pair (v.held, v.age) < std::make_pair (victim->held, victim->age))) victim = &v;
        victim->kill();
    }
    for (auto& v : voices) if (! v.active) return v;
    Voice* oldest = &voices[0];
    for (auto& v : voices) if (v.age < oldest->age) oldest = &v;
    oldest->active = false; for (auto& l : oldest->layers) l.active = false;
    return *oldest;
}

int Engine::layerMask (int note, bool forArp) const
{
    const bool arpOn = shared.v[arp_on] > 0.5f; int mask = 0;
    for (int l = 0; l < numLayers; ++l)
    {
        const bool arped = arpOn && shared.v[lp (l, a_arp)] > 0.5f;
        if (shared.v[lp (l, a_on)] > 0.5f && arped == forArp && note >= (int) shared.v[lp (l, a_klo)] && note <= (int) shared.v[lp (l, a_khi)]) mask |= 1 << l;
    }
    return mask;
}

void Engine::noteOn (int note, float velocity)
{
    if (shared.v[arp_on] > 0.5f && arpCount < 128)
    {
        bool anyDown = false; for (int i = 0; i < arpCount; ++i) anyDown = anyDown || arpKeys[i].down;
        if (! anyDown) arpCount = 0;                    // a latched chord gives way to the next one
        bool found = false; for (int i = 0; i < arpCount; ++i) if (arpKeys[i].note == note) { arpKeys[i].down = found = true; }
        if (! found) arpKeys[arpCount++] = { note, velocity, true };
        if (arpCount == 1 && ! anyDown)
        {
            arpIndex = 0; arpDirection = 1;
            if (! shared.playing) { arpBeats = 0; lastStep = -1; }
            else
            {
                const double pos = shared.ppq / divisionBeats[(int) shared.v[arp_div]];     // just after a beat still counts as on it
                if (pos - std::floor (pos) < 0.25) lastStep = -1;
            }
        }
    }

    const int mask = layerMask (note, false); if (mask == 0) return;
    const int mode = (int) shared.v[voice_mode]; const auto from = lastPitch;
    if (mode == 0)
    {
        for (auto& v : voices) if (v.active && ! v.dying && ! v.arp && v.note == note && (v.held || v.sustained)) v.release();
        auto& v = freeVoice(); v.arp = false;
        v.start (shared, note, velocity, from, mask, true, random); v.age = ++clock; newestVoice = &v;
    }
    else
    {
        const bool overlapping = stackSize > 0;
        if (stackSize < 128) stack[stackSize++] = { note, velocity, true };
        Voice* v = nullptr;
        for (auto& q : voices) if (q.active && ! q.dying && ! q.arp) { if (v == nullptr) v = &q; else q.kill(); }
        const float start = v != nullptr ? v->pitch : from;
        if (v == nullptr) { v = &freeVoice(); v->arp = false; }
        v->start (shared, note, velocity, mode == 2 && ! overlapping ? -1.0f : start, mask, mode == 1 || ! overlapping, random);
        v->age = ++clock; newestVoice = v;
    }
    lastPitch = (float) note;
}

void Engine::noteOff (int note)
{
    const bool latch = shared.v[arp_latch] > 0.5f;
    for (int i = 0; i < arpCount; ++i) if (arpKeys[i].note == note) arpKeys[i].down = false;
    if (! latch && ! pedal) { int k = 0; for (int i = 0; i < arpCount; ++i) if (arpKeys[i].down) arpKeys[k++] = arpKeys[i]; arpCount = k; }

    if ((int) shared.v[voice_mode] != 0 && stackSize > 0)
    {
        const bool wasTop = stack[stackSize - 1].note == note; int k = 0;
        for (int i = 0; i < stackSize; ++i) if (stack[i].note != note) stack[k++] = stack[i];
        stackSize = k;
        if (stackSize > 0)
        {
            if (wasTop)
                for (auto& v : voices)
                    if (v.active && v.held && ! v.dying && ! v.arp)
                    {
                        const auto& back = stack[stackSize - 1];
                        v.start (shared, back.note, back.velocity, v.pitch, layerMask (back.note, false), false, random); lastPitch = (float) back.note;
                    }
            return;
        }
        for (auto& v : voices) if (v.active && v.held && ! v.arp) { if (pedal) { v.held = false; v.sustained = true; } else v.release(); }
        return;
    }
    for (auto& v : voices) if (v.active && v.held && ! v.arp && v.note == note) { if (pedal) { v.held = false; v.sustained = true; } else v.release(); }
}

void Engine::midi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) shared.bendSemis = (float) (m.getPitchWheelValue() - 8192) / 8192 * shared.v[bend];
    else if (m.isControllerOfType (1)) shared.wheel = (float) m.getControllerValue() / 127;
    else if (m.isChannelPressure()) shared.pressure = (float) m.getChannelPressureValue() / 127;
    else if (m.isControllerOfType (64))
    {
        pedal = m.getControllerValue() >= 64;
        if (! pedal)
        {
            for (auto& v : voices) if (v.active && v.sustained) v.release();
            if (shared.v[arp_latch] < 0.5f) { int k = 0; for (int i = 0; i < arpCount; ++i) if (arpKeys[i].down) arpKeys[k++] = arpKeys[i]; arpCount = k; }
        }
    }
    else if (m.isAllNotesOff()) { stackSize = arpCount = 0; for (auto& v : voices) if (v.active) v.release(); }
    else if (m.isAllSoundOff()) { stackSize = arpCount = 0; for (auto& v : voices) if (v.active) v.kill(); }
}

//==============================================================================
void Engine::arpStop() { for (auto& v : voices) if (v.active && v.arp && v.held) v.release(); gateLeft = 0; }

void Engine::runArp (int n)
{
    const bool on = shared.v[arp_on] > 0.5f;
    if (! on) { if (arpWasOn) { arpStop(); arpCount = 0; arpStep = -1; } arpWasOn = false; return; }
    arpWasOn = true;
    const double beatsPerSample = shared.bpm / 60 / shared.sampleRate, length = divisionBeats[(int) shared.v[arp_div]];
    if (gateLeft > 0) { gateLeft -= beatsPerSample * n; if (gateLeft <= 0) arpStop(); }
    if (arpCount == 0) { arpStep = -1; if (shared.playing) lastStep = -2; arpBeats = 0; if (gateLeft > 0) arpStop(); return; }

    const double pos = (shared.playing ? shared.ppq : arpBeats) / length + 1.0e-6;
    auto step = (juce::int64) std::floor (pos);
    if ((step & 1) != 0 && pos - (double) step < shared.v[arp_swing] * 0.6) --step;    // swing holds back every second step
    if (step != lastStep)
    {
        // A key pressed well into a step waits for the next one (-2 marks an arp that was idle).
        const bool late = lastStep == -2 && pos - std::floor (pos) > 0.25;
        lastStep = step;
        if (! late) arpFire ((int) (((step % 65536) + 65536) % 65536));
    }
    arpBeats += beatsPerSample * n;
}

void Engine::arpFire (int step)
{
    arpStop();
    arpStep = step % juce::jmax (1, (int) shared.v[arp_len]);
    const float accent = shared.v[st1 + arpStep];
    if (accent < 0.02f) return;

    int order[128]; for (int i = 0; i < arpCount; ++i) order[i] = i;
    const int pattern = (int) shared.v[arp_mode], octaves = (int) shared.v[arp_oct], total = arpCount * octaves;
    if (pattern != 3) std::sort (order, order + arpCount, [this] (int x, int y) { return arpKeys[x].note < arpKeys[y].note; });
    auto play = [&] (int index)
    {
        const auto& k = arpKeys[order[index % arpCount]]; const int note = juce::jmin (127, k.note + 12 * (index / arpCount));
        const int mask = layerMask (k.note, true); if (mask == 0) return;
        auto& v = freeVoice(); v.arp = true;
        v.start (shared, note, juce::jlimit (0.02f, 1.0f, k.velocity * (0.2f + accent)), -1, mask, true, random);
        v.age = ++clock; newestVoice = &v;
    };
    switch (pattern)
    {
        case 1: play (total - 1 - arpIndex % total); ++arpIndex; break;
        case 2: { const int span = juce::jmax (1, 2 * total - 2), i = arpIndex % span; play (i < total ? i : span - i); ++arpIndex; break; }
        case 4: play (random.nextInt (total)); break;
        case 5: { const int o = arpIndex % octaves; for (int i = 0; i < juce::jmin (8, arpCount); ++i) play (o * arpCount + i); ++arpIndex; break; }
        default: play (arpIndex % total); ++arpIndex; break;
    }
    gateLeft = juce::jmax (0.02, (double) shared.v[arp_gate]) * divisionBeats[(int) shared.v[arp_div]] * 0.98;
}

//==============================================================================
void Engine::render (Buses out, int n)
{
    auto& s = shared;
    while (n > 0)
    {
        const int len = juce::jmin (n, chunkSize);
        const float glideK = 1 - std::exp (-(float) len / (0.006f * (float) s.sampleRate));
        for (int d = 1; d < numDests; ++d)
            if (s.norm[d] != s.goal[d])
            {
                s.norm[d] += (s.goal[d] - s.norm[d]) * glideK;
                if (std::abs (s.goal[d] - s.norm[d]) < 1.0e-5f) s.norm[d] = s.goal[d];
                s.value[d] = fromNorm (specs[destParams[d]], s.norm[d]);
            }

        float x = s.value[destOrbX], y = s.value[destOrbY];
        if (s.v[orb_on] > 0.5f)
        {
            const auto p = orbPath ((int) s.v[orb_path], s.orbCycles); const float depth = s.value[destOrbDepth] * 0.5f;
            x = juce::jlimit (0.0f, 1.0f, x + depth * p.x); y = juce::jlimit (0.0f, 1.0f, y + depth * p.y);
        }
        s.orbX += (x - s.orbX) * glideK; s.orbY += (y - s.orbY) * glideK;

        runArp (len);
        for (auto& v : voices) if (v.active) v.render (s, len, out, random);
        for (int i = 0; i < numLfos; ++i) s.lfoCycles[i] += s.lfoInc[i] * len;
        s.orbCycles += s.orbInc * len; s.ppq += s.bpm / 60 / s.sampleRate * len;
        for (auto* p : { &out.main, &out.delay, &out.reverb }) { (*p)[0] += len; (*p)[1] += len; }
        n -= len;
    }
}
}
