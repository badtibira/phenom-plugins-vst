#include "Voice.h"

namespace pv
{
static constexpr float pi = juce::MathConstants<float>::pi;

float findPeriod (const float* x, int n, int minLag, int maxLag, float& clarity)
{
    clarity = 0; const int w = n - maxLag - 1; float energy = 0;
    for (int i = 0; i < n; ++i) energy += x[i] * x[i];
    if (energy / (float) n < 1.0e-7f || w < maxLag / 2) return 0;
    float d[512]; maxLag = juce::jmin (maxLag, 510); float sum = 0; d[0] = 1;
    for (int k = 1; k <= maxLag + 1; ++k)       // the difference between the voice and itself k samples later
    {
        float s = 0; for (int i = 0; i < w; ++i) { const float e = x[i] - x[i + k]; s += e * e; }
        sum += s; d[k] = sum > 0 ? s * (float) k / sum : 1;
    }
    int best = 0;
    for (int k = minLag; k <= maxLag; ++k) if (d[k] < 0.14f && d[k] <= d[k + 1] && d[k] <= d[k - 1]) { best = k; break; }
    if (best == 0) { best = minLag; for (int k = minLag; k <= maxLag; ++k) if (d[k] < d[best]) best = k; }
    clarity = 1 - d[best]; if (best <= minLag && d[best] > 0.14f) { clarity = 0; return 0; }
    const float a = d[best - 1], b = d[best], c = d[best + 1], q = a - 2 * b + c;
    return (float) best + (std::abs (q) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / q) : 0.0f);
}

//==============================================================================
void Character::prepare (double rate)
{
    sr = rate; down = juce::jmax (1, juce::roundToInt (rate / 12000)); delay = juce::roundToInt (0.030 * rate);
    ring.assign (ringSize, 0); small.assign (smallSize, 0); reset();
}
void Character::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f); std::fill (small.begin(), small.end(), 0.0f);
    now = ringSize; smallAt = downCount = sinceLook = 0; downSum = 0; period = (float) (0.006 * sr); voiced = false; voicedRun = 0; hz = 0;
    markCount = 1; marks[0] = { (double) (now - 2 * delay), period, false }; grainCount = 0; nextGrain = nextNoise = (double) now;
}
float Character::read (double at) const
{
    const auto i = (juce::int64) std::floor (at); const float t = (float) (at - (double) i);
    const float a = ring[(size_t) ((i - 1) & mask)], b = ring[(size_t) (i & mask)], c = ring[(size_t) ((i + 1) & mask)], e = ring[(size_t) ((i + 2) & mask)];
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
}
void Character::analyse()
{
    const double r = sr / down; const int maxLag = (int) (r / 72), minLag = juce::jmax (4, (int) (r / 950)), n = juce::jmin (smallSize, maxLag * 2 + maxLag / 4);
    float x[smallSize]; for (int i = 0; i < n; ++i) x[i] = small[(size_t) ((smallAt - n + i) & (smallSize - 1))];
    float clear = 0; const float p = findPeriod (x, n, minLag, maxLag, clear) * (float) down;
    const bool good = p > 0 && clear > (voiced ? 0.62f : 0.78f);
    if (good)
    {
        // A lone jump by an octave is nearly always a mistake, so it has to repeat before it is believed.
        const float ratio = p / period; if (voiced && (ratio > 1.7f || ratio < 0.6f) && voicedRun > 0) voicedRun = 0; else { period = p; voicedRun = juce::jmin (8, voicedRun + 1); }
        voiced = true; hz = (float) sr / period;
    }
    else if (voicedRun > 2) voicedRun = 2; else if (--voicedRun <= 0) { voicedRun = 0; voiced = false; hz = 0; }
}
void Character::addMarks()
{
    for (;;)
    {
        const auto& last = marks[markCount - 1]; const float p = voiced ? period : (float) (0.006 * sr); double at = last.at + (double) p;
        if (at + (double) p * 1.2 > (double) now) return;
        if (at < (double) now - ringSize / 2) at = (double) (now - ringSize / 2);
        if (voiced)
        {
            const int reach = (int) (p * (last.voiced ? 0.12f : 0.5f)), step = juce::jmax (1, (int) (p / 60)); float best = -1.0e9f; int shift = 0;
            const auto c = (juce::int64) at, o = (juce::int64) last.at; const int half = (int) (p * 0.5f), hop = juce::jmax (1, reach / 24);
            for (int d = -reach; d <= reach; d += hop)
            {
                float score = 0;
                if (last.voiced) { float e = 1.0e-9f; for (int i = -half; i < half; i += step) { const float a = ring[(size_t) ((c + d + i) & mask)]; score += a * ring[(size_t) ((o + i) & mask)]; e += a * a; } score /= std::sqrt (e); }
                else for (int i = -3 * step; i <= 3 * step; i += step) score += std::abs (ring[(size_t) ((c + d + i) & mask)]);      // the loudest moment of the first cycle
                if (score > best) { best = score; shift = d; }
            }
            at += shift;
        }
        if (markCount == 64) { std::copy (marks + 32, marks + 64, marks); markCount = 32; }
        marks[markCount++] = { at, p, voiced };
    }
}
const Character::Mark& Character::markFor (double time, double latest) const
{
    int best = 0; for (int i = markCount; --i >= 0;) if (marks[i].at <= latest) { best = i; break; }
    while (best > 0 && std::abs (marks[best - 1].at - time) < std::abs (marks[best].at - time)) --best;
    return marks[best];
}
void Character::spawn (const Mark& m, float formant, float gain, int offset)
{
    if (grainCount == 96) return;
    const int half = juce::jlimit (8, ringSize / 6, (int) (m.period / formant));
    grains[grainCount++] = { m.at - (double) half * (double) formant, formant, -offset, half, gain };
}
void Character::process (const float* in, float* wet, float* late, int n, float pitchSt, float sizeSt, float robotMix, float robotNote, float whisperMix)
{
    const float formant = std::exp2 (sizeSt / 12), ratio = std::exp2 (-pitchSt / 12), robotPeriod = (float) sr / (440 * std::exp2 ((robotNote - 69) / 12));
    for (int i = 0; i < n; ++i)
    {
        ring[(size_t) (now & mask)] = in[i]; late[i] = ring[(size_t) ((now - delay) & mask)]; ++now;
        downSum += in[i]; if (++downCount >= down) { small[(size_t) smallAt] = downSum / (float) down; smallAt = (smallAt + 1) & (smallSize - 1); downSum = 0; downCount = 0; }
        if (++sinceLook >= (int) (0.006 * sr)) { sinceLook = 0; analyse(); }
    }
    addMarks();
    std::fill_n (wet, n, 0.0f);
    const double begin = (double) (now - n); const float tone = std::cos (whisperMix * pi / 2), air = std::sin (whisperMix * pi / 2);
    nextGrain = juce::jmax (nextGrain, begin); nextNoise = juce::jmax (nextNoise, begin);
    while (nextGrain < (double) now)
    {
        // nextGrain is when the grain starts to sound; its middle comes half a grain later.
        const auto& guess = marks[markCount - 1]; const double half = (double) (guess.period / formant);
        const auto& m = markFor (nextGrain + half - delay, nextGrain + juce::jmin (0.0, (double) guess.period * (2.0 / (double) formant - 1)));
        float space = m.period;
        if (m.voiced) { space *= ratio; if (robotMix > 0.001f) space = std::exp (std::log (space) + (std::log (robotPeriod) - std::log (space)) * robotMix); }
        else space *= 0.8f + 0.4f * random.nextFloat();
        const float grainHalf = m.period / formant;
        if (tone > 0.01f) spawn (m, formant, tone * std::pow (juce::jlimit (0.1f, 1.3f, space / grainHalf), 0.5f), (int) (nextGrain - begin));
        nextGrain += (double) juce::jmax (16.0f, space);
    }
    while (nextNoise < (double) now)        // whisper: the same cycles at random moments and signs, so only the mouth shape is left
    {
        const auto& g = marks[markCount - 1]; const auto& m = markFor (nextNoise + (double) (g.period / formant) - delay, nextNoise + juce::jmin (0.0, (double) g.period * (2.0 / (double) formant - 1)));
        if (air > 0.01f) spawn (m, formant, air * 0.62f * (random.nextBool() ? 1.0f : -1.0f), (int) (nextNoise - begin));
        nextNoise += (double) (m.period / formant) * (0.1 + 0.5 * random.nextDouble());
    }
    for (int k = 0; k < grainCount;)
    {
        auto& g = grains[k]; const int len = g.half * 2; int age = g.age; const float w = pi / (float) g.half;
        const int from = juce::jmax (0, -age); age += from;
        // The window is a rotating phasor, which avoids a cosine per sample.
        float c = std::cos (w * (float) age), s = std::sin (w * (float) age); const float cw = std::cos (w), sw = std::sin (w);
        for (int i = from; i < n && age < len; ++i, ++age) { wet[i] += read (g.at + (double) age * (double) g.speed) * (0.5f - 0.5f * c) * g.gain; const float t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
        g.age = age; if (age >= len) g = grains[--grainCount]; else ++k;
    }
}

//==============================================================================
void Chain::reset() { character.reset(); wet = late = ringPhase = held = holdCount = 0; juce::zeromem (z, sizeof (z)); gate = 1; fresh = true; }

void Chain::process (const float* in, float* out, int n, const Settings& s, bool steady)
{
    float w[64], d[64]; jassert (n <= 64);
    character.process (in, w, d, n, s.pitch, s.size, s.robot, s.robotNote, s.whisper);
    const float wetGoal = changesPitch (s) ? 1.0f : 0.0f, lateGoal = steady ? 1.0f : 0.0f, step = 1 / (0.012f * (float) sr);
    if (fresh) { wet = wetGoal; late = lateGoal; }
    for (int i = 0; i < n; ++i)
    {
        wet += juce::jlimit (-step, step, wetGoal - wet); late += juce::jlimit (-step, step, lateGoal - late);
        const float dry = in[i] + (d[i] - in[i]) * late; out[i] = dry + (w[i] - dry) * wet;
    }
    const float goal[6] = { s.on ? s.ring : 0, s.on ? s.drive : 0, s.on ? s.crush : 0, s.cut, s.res, s.on ? s.chop : 0 };
    if (fresh) std::copy_n (goal, 6, last);
    const bool filter = s.on && s.filter != fltOff; if (! filter) juce::zeromem (z, sizeof (z));
    const float ringInc = s.ringHz / (float) sr; double chopAt = s.chopPhase;
    const float g0 = std::tan (pi * juce::jmin (last[3], (float) sr * 0.42f) / (float) sr), g1 = std::tan (pi * juce::jmin (goal[3], (float) sr * 0.42f) / (float) sr);
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) / (float) n; auto v = [&] (int k) { return last[k] + (goal[k] - last[k]) * t; }; float x = out[i];
        if (const float r = v (0); r > 0) { x += (x * std::sin (2 * pi * ringPhase) * 1.4f - x) * r; ringPhase += ringInc; ringPhase -= std::floor (ringPhase); }
        if (const float a = v (1); a > 0) { const float gain = std::exp2 (a * 5.5f); x += (std::tanh (x * gain + 0.12f * a) - std::tanh (0.12f * a)) * juce::jmin (1.0f, a * 6) / std::exp2 (a * 2.6f) - x * juce::jmin (1.0f, a * 6); }
        if (const float a = v (2); a > 0)
        {
            const float len = 1 + a * a * 34 * (float) (sr / 48000), q = std::exp2 (11 - 8 * a);
            if (++holdCount >= len) { holdCount -= len; held = std::round (x * q) / q; }
            x += (held - x) * juce::jmin (1.0f, a * 6);
        }
        if (filter)
        {
            const float g = g0 + (g1 - g0) * t, k = 2 - 1.85f * std::sqrt (v (4));
            auto svf = [] (float in1, float gg, float kk, float* st, float& lo, float& hi) { hi = (in1 - (kk + gg) * st[0] - st[1]) / (1 + gg * (gg + kk)); const float bp = gg * hi + st[0]; lo = gg * bp + st[1]; st[0] = juce::jlimit (-4.0f, 4.0f, gg * hi + bp); st[1] = juce::jlimit (-4.0f, 4.0f, gg * bp + lo); };
            float lo, hi;
            if (s.filter == fltBand) { svf (x, g * 0.45f, 1.3f, z, lo, hi); svf (hi, juce::jmin (g * 1.8f, 6.0f), k, z + 2, lo, hi); x = lo * 1.5f; }
            else { const bool low = s.filter == fltLow; svf (x, g, k, z, lo, hi); x = low ? lo : hi; svf (x, g, 1.4f, z + 2, lo, hi); x = low ? lo : hi; }
        }
        const float a = v (5), open = chopAt - std::floor (chopAt) < 0.5 ? 1.0f : 1 - a; chopAt += s.chopInc;
        gate += (open - gate) * (1 - std::exp (-1 / (0.002f * (float) sr))); if (std::abs (gate - 1) > 1.0e-5f) x *= gate;
        out[i] = x;
    }
    std::copy_n (goal, 6, last); fresh = false;
}

//==============================================================================
void Vocoder::prepare (double rate)
{
    for (int i = 0; i < bands; ++i)
    {
        const float hz = juce::jmin (110 * std::pow (8500.0f / 110, (float) i / (bands - 1)), (float) rate * 0.44f), w = 2 * pi * hz / (float) rate, q = 4.6f, al = std::sin (w) / (2 * q), a0 = 1 + al;
        band[i].b0 = al / a0; band[i].a1 = -2 * std::cos (w) / a0; band[i].a2 = (1 - al) / a0;
    }
    attack = 1 - std::exp (-1 / (0.002f * (float) rate)); release = 1 - std::exp (-1 / (0.018f * (float) rate)); hissCoef = 1 - std::exp (-2 * pi * 6000 / (float) rate); reset();
}
void Vocoder::reset() { for (auto& b : band) { juce::zeromem (b.s, sizeof (b.s)); b.env = 0; } hiss = 0; }
void Vocoder::process (const float* voice, float* l, float* r, int n)
{
    float outL[64] {}, outR[64] {};
    for (auto& b : band)
    {
        // Two passes per signal make each band steep enough to keep words clear.
        auto pass = [&b] (float x, float (&s)[2]) { const float y = b.b0 * x + s[0]; s[0] = s[1] - b.a1 * y; s[1] = -b.b0 * x - b.a2 * y; return y; };
        for (int i = 0; i < n; ++i)
        {
            const float v = std::abs (pass (pass (voice[i], b.s[0][0]), b.s[0][1])); b.env += (v - b.env) * (v > b.env ? attack : release);
            const float g = b.env * 100; outL[i] += pass (pass (l[i], b.s[1][0]), b.s[1][1]) * g; outR[i] += pass (pass (r[i], b.s[2][0]), b.s[2][1]) * g;
        }
    }
    for (int i = 0; i < n; ++i) { hiss += (voice[i] - hiss) * hissCoef; const float h = (voice[i] - hiss) * 0.35f; l[i] = std::tanh (outL[i]) * 0.8f + h; r[i] = std::tanh (outR[i]) * 0.8f + h; }
}
}
