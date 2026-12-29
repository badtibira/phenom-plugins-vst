#include "Tracker.h"

namespace pm
{
static constexpr int size = 4096;       // of the slowed-down history

void Tracker::prepare (double rate)
{
    sr = rate; down = juce::jmax (1, juce::roundToInt (rate / 12000)); r = rate / down;
    ring.assign (size, 0.0f); w.assign (size, 0.0f); spec.assign (size * 2, 0.0f); reset();
}
void Tracker::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f); at = downAt = sinceLook = same = 0; downSum = lp[0] = lp[1] = hp = hpIn = level = 0; fast[0] = fast[1] = slow[0] = slow[1] = 0;
    note = -1; candidate = current = -1; time = 0; struck = -1000000; open = false;
}

// The repeating cycle: a normalised difference between the sound and itself a little earlier.
float Tracker::single (int span, float& clear)
{
    const int most = (int) (r / 38), least = juce::jmax (4, (int) (r / 1300)), n = juce::jmin (span, size - 1); const int window = juce::jmax (n / 2, n - most), top = juce::jmin (most, n - window); clear = 0;
    if (window < 60 || top <= least + 2) return -1;
    for (int i = 0; i < n; ++i) w[(size_t) i] = ring[(size_t) ((at - n + i + size) & (size - 1))];
    float sum = 0, best = 1, d[1024]; int lag = -1;
    for (int k = 1; k <= top; ++k)
    {
        float e = 0; const float* a = w.data() + n - window; const float* b = a - k; for (int i = 0; i < window; ++i) { const float q = a[i] - b[i]; e += q * q; }
        sum += e; d[k] = sum > 1.0e-12f ? e * (float) k / sum : 1.0f;
    }
    for (int k = least; k < top; ++k) if (d[k] < 0.12f && d[k] <= d[k + 1] && d[k] <= d[k - 1]) { lag = k; best = d[k]; break; }
    if (lag < 0) return -1;
    const float den = d[lag - 1] - 2 * d[lag] + d[lag + 1], p = (float) lag + (den > 1.0e-9f ? 0.5f * (d[lag - 1] - d[lag + 1]) / den : 0.0f);
    clear = 1 - best; return (float) (69 + 12 * std::log2 (r / p / 440));
}

int Tracker::chordRoot (int span)
{
    const int n = juce::jmin (span, size / 2); if (n < 500) return -1;
    std::fill (spec.begin(), spec.end(), 0.0f); for (int i = 0; i < n; ++i) spec[(size_t) i] = ring[(size_t) ((at - n + i + size) & (size - 1))] * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) n));
    fft.performFrequencyOnlyForwardTransform (spec.data(), true);
    const int lo = (int) (60 * size / r), hi = (int) (1500 * size / r); float top = 0, all = 0, logs = 0; for (int k = lo; k < hi; ++k) { const float q = spec[(size_t) k]; top = juce::jmax (top, q); all += q * q; logs += std::log (q * q + 1.0e-12f); }
    if (top < 1.0e-4f || std::exp (logs / (float) (hi - lo)) > 0.25f * all / (float) (hi - lo)) return -1;      // a flat spectrum is noise
    float c[12] {}, sum = 0, peaks = 0; int lowest = -1;
    for (int k = lo; k < hi; ++k)
    {
        const float a = spec[(size_t) k - 1], b = spec[(size_t) k], d = spec[(size_t) k + 1]; if (b < top * 0.06f || b < a || b <= d) continue;
        const float f = ((float) k + 0.5f * (a - d) / (a - 2 * b + d)) * (float) r / size, m = 69 + 12 * std::log2 (f / 440); const int note = juce::roundToInt (m), pc = note % 12;
        // Overtones of strong lower notes count for less the higher they are.
        const float weight = std::sqrt (b / top) * juce::jlimit (0.15f, 1.0f, 1.4f - std::log2 (f / 110) * 0.3f); c[pc] += weight; sum += weight; for (int j = -4; j <= 4; ++j) peaks += spec[(size_t) (k + j)] * spec[(size_t) (k + j)];
        if (lowest < 0 && b > top * 0.25f) lowest = pc;
    }
    if (sum <= 0 || peaks < all * 0.45f) return -1;        // more noise than notes
    int root = -1; float best = 0;
    for (int k = 0; k < 12; ++k)
    {
        const float third = juce::jmax (c[(k + 3) % 12], c[(k + 4) % 12]), score = (c[k] + 0.65f * c[(k + 7) % 12] + 0.5f * third + 0.15f * c[(k + 10) % 12]) / sum + (k == lowest ? 0.28f : 0.0f);
        if (score > best) { best = score; root = k; }
    }
    return root;
}

void Tracker::look (std::vector<Event>& out)
{
    const double since = (double) (time - struck) / sr; const bool audible = level > floor; if (since < 0.028) return;
    // Right after a strike, only the new sound is looked at, never the note before it.
    const int span = (int) (juce::jmin (since, 0.17) * r); float clear = 0; float n = audible ? single (juce::jmin (span, 1100), clear) : -1; if (audible && n < 0 && since > 0.05) { const int c = chordRoot (span); if (c >= 0) n = (float) (48 + c); }
    note = n; const int now = n >= 0 ? juce::roundToInt (n) : -1;
    if (now < 0) { same = 0; return; }
    if (since < settle) { out.push_back ({ struck, n, level, false }); current = now; same = 0; return; }
    if (now % 12 == current % 12 && current >= 0) { same = 0; return; }
    if (now == candidate) ++same; else { candidate = now; same = 1; }
    // The note changed without a new strike, as in a slide or a legato line.
    if (same >= 5) { current = now; same = 0; out.push_back ({ time - (juce::int64) (0.05 * sr), n, level, true }); }
}

void Tracker::process (const float* x, int n, float sensitivity, std::vector<Event>& out)
{
    const float up = 1 - std::exp (-1 / (0.0015f * (float) sr)), fall = 1 - std::exp (-1 / (0.03f * (float) sr)), lag = 1 - std::exp (-1 / (0.045f * (float) sr)), a = 1 - std::exp (-6.2831853f * 3000 / (float) sr), h = std::exp (-6.2831853f * 1500 / (float) sr);
    const float least = 0.03f * std::pow (0.02f, sensitivity), jump = 2.6f - 1.3f * sensitivity; floor = least * 0.4f;
    for (int i = 0; i < n; ++i, ++time)
    {
        const float v = x[i]; hp = h * (hp + v - hpIn); hpIn = v; const float band[2] = { std::abs (v), std::abs (hp) * 2 }; bool hit = false;
        for (int b = 0; b < 2; ++b)
        {
            fast[b] += (band[b] - fast[b]) * (band[b] > fast[b] ? up : fall); slow[b] += (fast[b] - slow[b]) * lag;
            hit = hit || (fast[b] > least && fast[b] > slow[b] * jump + least * 0.3f);
        }
        level = fast[0];
        if (hit && time - struck > (juce::int64) (0.075 * sr)) { struck = time; slow[0] = fast[0]; slow[1] = fast[1]; out.push_back ({ time, -1, level, true }); same = 0; }
        lp[0] += (v - lp[0]) * a; lp[1] += (lp[0] - lp[1]) * a; downSum += lp[1];
        if (++downAt == down)
        {
            downAt = 0; ring[(size_t) at] = downSum / (float) down; downSum = 0; at = (at + 1) & (size - 1);
            if (++sinceLook >= (int) (r * 0.006)) { sinceLook = 0; look (out); }
        }
    }
}
}
