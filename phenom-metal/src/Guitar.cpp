#include "Guitar.h"

namespace pm
{
void Biquad::set (Type t, double hz, double q, double dB, double rate)
{
    const double w = juce::MathConstants<double>::twoPi * juce::jmin (hz, rate * 0.45) / rate, c = std::cos (w), s = std::sin (w), al = s / (2 * q), A = std::pow (10.0, dB / 40), r = 2 * std::sqrt (A) * al; double x0, x1, x2, y0, y1, y2;
    switch (t)
    {
        case LowPass:  x1 = 1 - c; x0 = x2 = x1 / 2; y0 = 1 + al; y1 = -2 * c; y2 = 1 - al; break;
        case HighPass: x1 = -(1 + c); x0 = x2 = -x1 / 2; y0 = 1 + al; y1 = -2 * c; y2 = 1 - al; break;
        case BandPass: x0 = al; x1 = 0; x2 = -al; y0 = 1 + al; y1 = -2 * c; y2 = 1 - al; break;
        case Peak:     x0 = 1 + al * A; x1 = -2 * c; x2 = 1 - al * A; y0 = 1 + al / A; y1 = -2 * c; y2 = 1 - al / A; break;
        case LowShelf: x0 = A * ((A + 1) - (A - 1) * c + r); x1 = 2 * A * ((A - 1) - (A + 1) * c); x2 = A * ((A + 1) - (A - 1) * c - r); y0 = (A + 1) + (A - 1) * c + r; y1 = -2 * ((A - 1) + (A + 1) * c); y2 = (A + 1) + (A - 1) * c - r; break;
        default:       x0 = A * ((A + 1) + (A - 1) * c + r); x1 = -2 * A * ((A - 1) + (A + 1) * c); x2 = A * ((A + 1) + (A - 1) * c - r); y0 = (A + 1) - (A - 1) * c + r; y1 = 2 * ((A - 1) - (A + 1) * c); y2 = (A + 1) - (A - 1) * c - r; break;
    }
    b0 = (float) (x0 / y0); b1 = (float) (x1 / y0); b2 = (float) (x2 / y0); a1 = (float) (y1 / y0); a2 = (float) (y2 / y0);
}

//==============================================================================
void String::prepare (double rate, int seed) { sr = rate; d.assign ((size_t) juce::nextPowerOfTwo ((int) (rate / 18) + 8), 0.0f); kick.assign ((size_t) (rate / 18) + 8, 0.0f); random.setSeed (seed); clear(); }
void String::clear() { std::fill (d.begin(), d.end(), 0.0f); lp = loud = dc = dcIn = 0; wait = -1; kickAt = kickSize = 0; bent = 1; }
double String::length (float note) const { return sr / (440 * std::exp2 ((note - 69) / 12.0)); }
void String::tune()
{
    hz = (float) (sr / goal); const float cut = juce::jmin (0.45f * (float) sr, 400 * std::pow (30.0f, tone)); a = 1 - std::exp (-6.2831853f * cut / (float) sr);
    // The tone filter also takes a little off the fundamental, which is given back so the decay time is right.
    const float b = 1 - a, w0 = 6.2831853f * hz / (float) sr, loss = a / std::sqrt (1 - 2 * b * std::cos (w0) + b * b); g = juce::jmin (0.99995f, std::pow (10.0f, -3 / (hz * decay)) / loss);
}
void String::pluck (float note, float velocity, float hardness, float seconds, float bright, int delay) { next_ = { note, velocity, hardness, seconds, bright }; wait = delay; if (delay <= 0) strike(); }
void String::strike()
{
    wait = -1; const bool silent = loud < 1.0e-4f; goal = length (next_.note); if (silent || std::abs (goal - len) > 0.5) len = goal; decay = next_.seconds; tone = next_.bright; bent = 1; tune();
    // The pick pushes the string one way here and the other way a little further along; that makes the hollow, bright attack.
    kickSize = juce::jmin ((int) kick.size() - 1, (int) len); const int gap = (int) (len * (0.09 + 0.05 * (1 - next_.hardness))), wide = juce::jmax (2, (int) (sr * (0.0006 - 0.00045 * next_.hardness)));
    std::fill_n (kick.begin(), kickSize + 1, 0.0f); const float v = next_.velocity;
    for (int i = 0; i < wide * 2 && i < kickSize; ++i) { const float s = 0.5f - 0.5f * std::cos (3.14159265f * (float) i / (float) wide); kick[(size_t) i] += v * s; if (i + gap < kickSize) kick[(size_t) (i + gap)] -= v * s; }
    float n = 0; const float soft = 0.15f + 0.6f * next_.hardness; for (int i = 0; i < kickSize; ++i) { n += ((random.nextFloat() * 2 - 1) - n) * soft; kick[(size_t) i] += v * n * 0.22f * (1 - (float) i / (float) kickSize); }
    kickAt = 0;
    const float keep = 0.25f; for (auto& x : d) x *= keep; lp *= keep;       // the pick stops most of the old vibration
}
float String::next()
{
    if (wait >= 0 && --wait < 0) strike();
    len += (goal - len) * (1 / (0.006 * sr));
    const float b = 1 - a, w0 = 6.2831853f / (float) len, lagBy = std::atan2 (b * std::sin (w0), 1 - b * std::cos (w0)) / w0;     // the tone filter's own delay
    const double back = juce::jlimit (2.0, (double) d.size() - 4, len * bent - 1 - lagBy); const int k = (int) back, mask = (int) d.size() - 1; const float t = (float) (back - k);
    const float e = d[(size_t) ((w - k + 1) & mask)], f = d[(size_t) ((w - k) & mask)], h = d[(size_t) ((w - k - 1) & mask)], q = d[(size_t) ((w - k - 2) & mask)];
    const float y = f + 0.5f * t * (h - e + t * (2 * e - 5 * f + 4 * h - q + t * (3 * (f - h) + q - e)));
    lp += (y - lp) * a; float x = lp * g; if (kickAt < kickSize) x += kick[(size_t) kickAt++];
    dc = 0.9995f * (dc + x - dcIn); dcIn = x; w = (w + 1) & mask; d[(size_t) w] = x; loud = juce::jmax (std::abs (x), loud * 0.9997f); return dc;
}

//==============================================================================
void Amps::prepare (double rate)
{
    sr = rate; over = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) count, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false); over->initProcessing (64); ready = false; reset();
}
void Amps::reset() { over->reset(); for (auto& c : ch) { for (auto* f : { &c.hp, &c.boost, &c.mid, &c.lp, &c.low, &c.body, &c.tone, &c.top, &c.thump, &c.dip, &c.bite, &c.roll1, &c.roll2, &c.floor }) f->clear(); c.env = c.open = c.hold = c.sag = 0; } }

void Amps::design (const Settings& s)
{
    struct Model { float cut, push, pushHz, drive, bias, scoop, scoopHz, bass, treble, clean; };
    static const Model models[] = { { 66, 5, 850, 1.0f, 0.12f, -5, 480, 3, 2, 0 }, { 95, 9, 950, 0.9f, 0.06f, -1, 600, 0, 1, 0 }, { 48, 2, 600, 1.8f, 0.25f, -2, 420, 4, -1, 0 }, { 65, 7, 1400, 3.0f, 0.5f, 2, 800, 1, 3, 0 }, { 60, 2, 1200, 0.05f, 0.1f, -3, 500, 1, 3, 1 } };
    const auto& m = models[s.model]; const double r4 = sr * 4;
    drive1 = std::pow (10.0f, (8 + 34 * s.gain) / 20) * m.drive; drive2 = 2.2f + 3 * s.gain; bias = m.bias; clean = m.clean;
    bassDrive = std::pow (10.0f, (2 + 30 * s.grit) / 20);
    for (int i = 0; i < count; ++i)
    {
        auto& c = ch[i]; const bool low = i == 4, wave = i == 2 || i == 3;
        c.hp.set (Biquad::HighPass, low ? 28 : m.cut * std::pow (2.6f, s.tight) * (wave ? 0.8f : 1.0f), 0.7, 0, r4); c.boost.set (Biquad::Peak, m.pushHz, 0.6, low ? 0 : m.push, r4);
        c.mid.set (Biquad::HighPass, low ? 20 : 35, 0.7, 0, r4); c.lp.set (Biquad::LowPass, low ? 3200 : 7500, 0.7, 0, r4);
        c.low.set (Biquad::LowShelf, 130, 0.8, s.low + (low ? 1 : m.bass), sr); c.body.set (Biquad::Peak, m.scoopHz, 0.7, low ? -3 : m.scoop, sr); c.tone.set (Biquad::Peak, 650, 0.6, low ? 0 : s.mid, sr); c.top.set (Biquad::HighShelf, 2600, 0.7, (low ? 0.5f : 1.0f) * s.high + (low ? -4 : m.treble), sr);
        // The speaker: a thump at the bottom, a bite near 3 kHz and a steep fall above it.
        const bool dark = s.cab == 1, bright = s.cab == 2; c.floor.set (Biquad::HighPass, low ? 30 : 74, 0.75, 0, sr); c.thump.set (Biquad::Peak, low ? 75 : 92, 0.8, dark ? 6.5 : 5, sr); c.dip.set (Biquad::Peak, 390, 1.0, -3.5, sr);
        c.bite.set (Biquad::Peak, dark ? 1900 : bright ? 3300 : 2600, 1.1, low ? 0 : dark ? 3 : 5, sr); const double edge = low ? 3500 : dark ? 3300 : bright ? 6000 : 4600; c.roll1.set (Biquad::LowPass, edge, 0.62, 0, sr); c.roll2.set (Biquad::LowPass, edge * 1.12, 1.1, 0, sr);
    }
    makeup = clean > 0 ? 1.1f * std::pow (10.0f, (2 + 26 * (1 - s.gain)) / 20) : 0.5f;
}

void Amps::process (float* const* x, int n, const Settings& s)
{
    if (! ready || ! (s == now)) { design (s); now = s; ready = true; }
    // The gate listens to the clean strings, so it can shut hard between hits.
    const float shut = s.gate > 0.001f ? 0.0006f * std::pow (60.0f, s.gate) : 0.0f, up = 1 - std::exp (-1 / (0.0007f * (float) sr)), down = 1 - std::exp (-1 / ((0.05f - 0.042f * s.gate) * (float) sr)), leak = std::exp (-1 / (0.012f * (float) sr));
    for (int c = 0; c < 4; ++c)
    {
        auto& k = ch[c]; const float rip = c >= 2 ? s.rip : 0;
        for (int i = 0; i < n; ++i)
        {
            float v = x[c][i]; k.env = juce::jmax (std::abs (v), k.env * leak); const float goal = k.env > (k.open > 0.5f ? shut * 0.6f : shut) || shut == 0 ? 1.0f : 0.0f; k.open += (goal - k.open) * (goal > k.open ? up : down);
            if (rip > 0.001f) { const float f = std::sin (v * (3 + 14 * rip)) * 0.4f; v += (f - v) * juce::jmin (1.0f, rip * 1.4f); }      // folds the wave back on itself
            x[c][i] = v * k.open;
        }
    }
    juce::dsp::AudioBlock<float> block (x, (size_t) count, (size_t) n); auto fine = over->processSamplesUp (block); const int m = (int) fine.getNumSamples();
    for (int c = 0; c < count; ++c)
    {
        auto& k = ch[c]; float* d = fine.getChannelPointer ((size_t) c); const bool low = c == 4;
        for (int i = 0; i < m; ++i)
        {
            float v = k.hp (d[i]);
            if (low) { const float y = std::tanh (v * bassDrive + 0.1f) - 0.0997f; d[i] = k.lp (k.mid (y)); continue; }
            v = k.boost (v) * drive1;
            const float stage = std::tanh (v + bias) - bias;
            v = k.lp (k.mid (stage)); 
            if (clean > 0) { d[i] = std::tanh (v * 0.9f); continue; }
            v *= drive2; d[i] = v > 0 ? std::tanh (v) : 0.92f * std::tanh (v * 1.15f);
        }
    }
    over->processSamplesDown (block);
    for (int c = 0; c < count; ++c)
    {
        auto& k = ch[c]; const bool box = s.cab != 3 || c == 4;
        for (int i = 0; i < n; ++i) { float v = k.top (k.tone (k.body (k.low (x[c][i])))); if (box) v = k.roll2 (k.roll1 (k.bite (k.dip (k.thump (k.floor (v)))))); x[c][i] = v * (c < 4 ? makeup * (0.3f + 0.7f * k.open) : 0.6f); }
    }
}
}
