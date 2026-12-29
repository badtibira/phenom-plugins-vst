#include "Sounds.h"
#include <juce_dsp/juce_dsp.h>
#include <functional>

extern "C" { extern const char phenom_chords_content[]; extern const char phenom_chords_content_end[]; }

namespace pc
{
static constexpr float twoPi = juce::MathConstants<float>::twoPi;
static constexpr double genRate = 44100;

//==============================================================================
void Zone::finish()
{
    for (int c = 0; c < (stereo ? 2 : 1); ++c)
    {
        auto& d = data[c];
        length = (int) d.size();
        d.resize ((size_t) length + 4);
        for (int i = 0; i < 4; ++i) d[(size_t) (length + i)] = loopStart >= 0 ? d[(size_t) (loopStart + i)] : 0.0f;
    }
}

const Zone& Sound::zoneFor (float note) const
{
    const Zone* best = nullptr;
    // Prefer zones that say they cover this key, then take the one recorded closest to it.
    for (auto& z : zones) if (z.low <= (int) std::lround (note) && (int) std::lround (note) <= z.high && (best == nullptr || std::abs (z.root - note) < std::abs (best->root - note))) best = &z;
    if (best != nullptr) return *best;
    best = &zones[0];
    for (auto& z : zones) if (std::abs (z.root - note) < std::abs (best->root - note)) best = &z;
    return *best;
}

void Sound::finish()
{
    std::sort (zones.begin(), zones.end(), [] (const Zone& x, const Zone& y) { return x.root < y.root; });
    if (zones.empty()) return;
    const auto& z = zoneFor (60);
    overview.assign (400, 0.0f);
    float top = 1.0e-6f;
    for (int i = 0; i < 400; ++i)
    {
        const auto from = (juce::int64) i * z.length / 400, to = juce::jmax (from + 1, (juce::int64) (i + 1) * z.length / 400);
        float m = 0;
        for (auto k = from; k < to && k < z.length; ++k) m = juce::jmax (m, std::abs (z.left()[k]), std::abs (z.right()[k]));
        overview[(size_t) i] = m; top = juce::jmax (top, m);
    }
    for (auto& x : overview) x /= top;
}

// Evens out loudness: a target level over the loudest stretch, without letting peaks clip.
static void normalise (Zone& z, float target = 0.2f)
{
    float peak = 1.0e-6f; double loudest = 1.0e-12, sum = 0; int count = 0;
    const int channels = z.stereo ? 2 : 1, n = (int) z.data[0].size();
    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < channels; ++c) { const float x = z.data[c][(size_t) i]; peak = juce::jmax (peak, std::abs (x)); sum += x * x / channels; }
        if (++count == 8192 || i == n - 1) { loudest = juce::jmax (loudest, sum / juce::jmax (count, 4096)); sum = 0; count = 0; }
    }
    const float g = juce::jmin (0.95f / peak, target / (float) std::sqrt (loudest));
    for (int c = 0; c < channels; ++c) for (auto& x : z.data[c]) x *= g;
}

//==============================================================================
namespace
{
float bump (float x, float centre, float width) { const float d = (x - centre) / width; return std::exp (-d * d); }
float vowelAah (float hz) { return bump (hz, 730, 130) + 0.55f * bump (hz, 1150, 140) + 0.28f * bump (hz, 2700, 260) + 0.16f * bump (hz, 3400, 320); }
float vowelOoh (float hz) { return bump (hz, 340, 90) + 0.4f * bump (hz, 850, 120) + 0.1f * bump (hz, 2500, 250); }
float vowelEee (float hz) { return bump (hz, 290, 80) + 0.5f * bump (hz, 2250, 220) + 0.4f * bump (hz, 3000, 260); }

// Pads: every partial is smeared into a narrow band of noise with random phases, and one inverse
// transform turns that into a rich sound that loops with no seam at all.
struct Pad { const char* name; int partials; float spread, spreadPower; std::function<float (int k, float hz)> amp; std::function<float (int k)> ratio; };
float harmonic (int k) { return (float) k; }

const std::vector<Pad>& pads()
{
    static const std::vector<Pad> p
    {
        { "Silk Swarm", 160, 38, 0.6f, [] (int k, float) { return 1.0f / std::pow ((float) k, 1.08f); }, harmonic },
        { "Night Choir", 120, 30, 0.7f, [] (int k, float hz) { return (0.02f + vowelAah (hz)) / std::pow ((float) k, 0.45f); }, harmonic },
        { "Glass Air", 90, 9, 0.8f, [] (int k, float) { return k == 1 ? 0.8f : (k % 5 == 2 || k % 7 == 3) ? 0.75f / std::pow ((float) k, 0.55f) : 0.02f / (float) k; }, harmonic },
        { "Hollow Reed", 80, 24, 0.9f, [] (int k, float) { return (k & 1) ? 1.0f / std::pow ((float) k, 1.2f) : 0.05f / (float) k; }, harmonic },
        { "Bronze Bowl", 22, 7, 0.6f, [] (int k, float) { return std::pow (0.8f, (float) k) * (k % 3 == 0 ? 1.2f : 0.8f); }, [] (int k) { return k == 1 ? 1.0f : 0.72f * std::pow ((float) k + 0.35f, 1.42f); } },
        { "Aurora", 9, 20, 0.7f, [] (int k, float) { const float a[] = { 1, 0.7f, 0.5f, 0.55f, 0.35f, 0.35f, 0.2f, 0.2f, 0.12f }; return a[k - 1]; }, [] (int k) { const float r[] = { 1, 2, 3, 4, 6, 8, 12, 16, 24 }; return r[k - 1]; } },
        { "Deep Current", 60, 16, 0.6f, [] (int k, float) { return k == 1 ? 1.0f : 1.4f / std::pow ((float) k, 1.9f); }, harmonic },
        { "Frost Strings", 140, 52, 0.35f, [] (int k, float hz) { return (0.35f + std::abs (std::sin ((float) k * 0.61f))) / (float) k * (0.5f + 0.9f * bump (hz, 2800, 1700)); }, harmonic },
        { "Cathedral Air", 7, 13, 0.6f, [] (int k, float) { const float a[] = { 0.7f, 1, 0.45f, 0.65f, 0.28f, 0.33f, 0.14f }; return a[k - 1]; }, [] (int k) { const float r[] = { 0.5f, 1, 1.5f, 2, 3, 4, 6 }; return r[k - 1]; } },
        { "Ghost Ooh", 80, 26, 0.7f, [] (int k, float hz) { return (0.01f + vowelOoh (hz)) / std::pow ((float) k, 0.3f); }, harmonic },
        { "Rust Drone", 70, 34, 0.5f, [] (int k, float) { return (0.4f + 0.6f * std::abs (std::sin ((float) k * 1.7f))) / std::pow ((float) k, 0.85f); }, [] (int k) { return (float) k * (1 + 0.0065f * std::sin ((float) k * 2.3f)); } },
        { "Halo Fifths", 100, 28, 0.6f, [] (int k, float) { return (k % 2 == 0 ? 1.0f : k % 3 == 0 ? 0.8f : 0.0f) / std::pow ((float) k * 0.5f, 1.15f); }, [] (int k) { return (float) k * 0.5f; } },
        { "Bright Vowel", 140, 26, 0.6f, [] (int k, float hz) { return (0.03f + vowelEee (hz)) / std::pow ((float) k, 0.25f); }, harmonic },
        { "Solar Wind", 40, 210, 0.25f, [] (int k, float) { return 1.0f / std::pow ((float) k, 0.9f); }, harmonic },
    };
    return p;
}

Sound::Ptr makePad (const Pad& p)
{
    Sound::Ptr s = new Sound(); s->name = p.name; s->free = true;
    std::vector<Zone> zones (9);
    for (int z = 0; z < 9; ++z)
    {
        const float root = 28 + 8.0f * (float) z, f0 = 440 * std::exp2 ((root - 69) / 12);
        const int order = z < 5 ? 18 : 17, n = 1 << order; const double bin = genRate / n;
        std::vector<float> mag ((size_t) n / 2, 0.0f);
        for (int k = 1; k <= p.partials; ++k)
        {
            const float ratio = p.ratio (k), f = f0 * ratio;
            if (f > 19000) break;
            const float a = p.amp (k, f); if (a < 1.0e-5f) continue;
            const float width = (float) juce::jmax (1.5, f * (std::exp2 (p.spread / 1200.0f * std::pow (ratio, p.spreadPower - 1)) - 1) / bin);
            const float centre = f / (float) bin, g = a / std::sqrt (width);
            for (int i = juce::jmax (1, (int) (centre - 3 * width)); i <= juce::jmin (n / 2 - 1, (int) (centre + 3 * width)); ++i)
                mag[(size_t) i] += g * bump ((float) i, centre, width);
        }
        auto& zone = zones[(size_t) z]; zone.root = root; zone.rate = genRate; zone.stereo = true; zone.loopStart = 0;
        juce::dsp::FFT fft (order); juce::Random rng (1000 + z);
        std::vector<float> work ((size_t) n * 2);
        for (int c = 0; c < 2; ++c)
        {
            std::fill (work.begin(), work.end(), 0.0f);
            for (int i = 1; i < n / 2; ++i)
            {
                const float ph = rng.nextFloat() * twoPi;
                if (mag[(size_t) i] > 0) { work[(size_t) i * 2] = mag[(size_t) i] * std::cos (ph); work[(size_t) i * 2 + 1] = mag[(size_t) i] * std::sin (ph); }
            }
            fft.performRealOnlyInverseTransform (work.data());
            zone.data[c].assign (work.begin(), work.begin() + n);
        }
        normalise (zone, 0.16f); zone.finish();
    }
    s->zones = std::move (zones); s->finish();
    return s;
}

// Struck and plucked bodies: a set of ringing partials, each with its own decay, plus a contact noise.
struct Body { const char* name; float seconds; int partials; float attack, noise, noiseHz; std::function<void (int k, float f0, float& ratio, float& amp, float& decay)> mode; };

const std::vector<Body>& bodies()
{
    static const std::vector<Body> b
    {
        { "Crystal Bell", 5, 9, 0.0008f, 0.05f, 6000, [] (int k, float, float& r, float& a, float& d) { const float q[] = { 1, 2.01f, 2.76f, 4.02f, 5.4f, 6.8f, 8.93f, 11.3f, 13.6f }; r = q[k]; a = k == 0 ? 1.0f : 0.6f / (1 + 0.5f * (float) k); d = 3.6f / (1 + 0.7f * (float) k); } },
        { "Bronze Gong", 7, 34, 0.02f, 0.03f, 900, [] (int k, float, float& r, float& a, float& d) { r = 0.5f + 0.36f * (float) k + 0.17f * std::sin ((float) k * 5.1f); a = (0.5f + 0.5f * std::abs (std::sin ((float) k * 1.3f))) / (1 + 0.12f * (float) k); d = 5.5f / (1 + 0.09f * (float) k); } },
        { "Glass Drops", 2.2f, 5, 0.0004f, 0.02f, 9000, [] (int k, float, float& r, float& a, float& d) { const float q[] = { 1, 2.32f, 4.25f, 6.63f, 9.38f }; r = q[k]; a = 1.0f / (1 + 1.3f * (float) k); d = 1.1f / (1 + 0.9f * (float) k); } },
        { "Thumb Tines", 2.6f, 6, 0.0006f, 0.16f, 2200, [] (int k, float, float& r, float& a, float& d) { const float q[] = { 1, 2, 5.95f, 6.3f, 12.1f, 17.5f }; r = q[k]; a = k == 0 ? 1.0f : k == 1 ? 0.12f : 0.26f / (float) k; d = k < 2 ? 1.5f : 0.22f / (float) k; } },
        { "Wood Moon", 1.6f, 5, 0.0005f, 0.22f, 1500, [] (int k, float, float& r, float& a, float& d) { const float q[] = { 1, 3.93f, 9.2f, 10.1f, 16.7f }; r = q[k]; a = k == 0 ? 1.0f : 0.4f / (float) k; d = k == 0 ? 0.7f : 0.16f / (float) k; } },
        { "Frozen Wire", 8, 44, 0.0015f, 0.1f, 3000, [] (int k, float f0, float& r, float& a, float& d) { const float n = (float) k + 1; r = n * std::sqrt (1 + 0.0002f * n * n); a = std::abs (std::sin (n * 0.42f)) / std::pow (n, 0.8f); d = 6.5f / (1 + 0.16f * n + f0 * 0.0008f); } },
        { "Steel Petals", 4.5f, 10, 0.0006f, 0.06f, 5000, [] (int k, float, float& r, float& a, float& d) { const float q[] = { 1, 2, 3.01f, 4.1f, 5.43f, 6.79f, 8.21f, 10.2f, 12.6f, 15.1f }; r = q[k]; a = k == 0 ? 1.0f : (k == 1 ? 0.9f : 0.7f / (float) k); d = 2.8f / (1 + 0.45f * (float) k); } },
        { "Felt Harp", 4.5f, 26, 0.004f, 0.08f, 700, [] (int k, float f0, float& r, float& a, float& d) { const float n = (float) k + 1; r = n * std::sqrt (1 + 0.0002f * n * n); a = std::exp (-n * f0 / 1300.0f) * (0.3f + std::abs (std::sin (n * 1.05f))); d = 3.2f / (0.7f + 0.3f * n); } },
    };
    return b;
}

Sound::Ptr makeBody (const Body& b)
{
    Sound::Ptr s = new Sound(); s->name = b.name;
    std::vector<Zone> zones (9);
    for (int z = 0; z < 9; ++z)
    {
        auto& zone = zones[(size_t) z]; zone.root = 28 + 8.0f * (float) z; zone.rate = genRate; zone.stereo = true;
        const float f0 = 440 * std::exp2 ((zone.root - 69) / 12), shorter = std::exp2 (-((float) zone.root - 52) / 34);
        const int n = (int) (b.seconds * juce::jlimit (0.35f, 1.3f, shorter) * genRate);
        juce::Random rng (77 + z);
        for (auto& d : zone.data) d.assign ((size_t) n, 0.0f);
        for (int k = 0; k < b.partials; ++k)
        {
            float ratio = 1, amp = 0, decay = 1; b.mode (k, f0, ratio, amp, decay);
            decay *= juce::jlimit (0.35f, 1.3f, shorter);
            for (int c = 0; c < 2; ++c)     // the two sides beat very slightly against each other
            {
                const double f = f0 * ratio * (1 + (c == 0 ? -1 : 1) * (k == 0 ? 0.00012 : 0.0005 + 0.0004 * rng.nextFloat())), w = juce::MathConstants<double>::twoPi * f / genRate;
                if (f > 19500) continue;
                const double r = std::exp (-4.6 / (decay * genRate)), ph = rng.nextFloat() * 0.8 * (k > 0);
                double y1 = amp * std::sin (ph - w) / r, y2 = amp * std::sin (ph - 2 * w) / (r * r); const double c1 = 2 * r * std::cos (w), c2 = r * r;
                float* out = zone.data[c].data();
                for (int i = 0; i < n; ++i) { const double y = c1 * y1 - c2 * y2; y2 = y1; y1 = y; out[i] += (float) y; }
            }
        }
        const float a = 1 - std::exp (-twoPi * b.noiseHz / (float) genRate), rel = std::exp (-1 / (0.018f * (float) genRate));
        for (int c = 0; c < 2; ++c)
        {
            float low = 0, low2 = 0, env = b.noise * 6;
            for (int i = 0; i < juce::jmin (n, 9000); ++i) { low += (rng.nextFloat() * 2 - 1 - low) * a; low2 += (low - low2) * a * 0.3f; zone.data[c][(size_t) i] += (low - low2) * env; env *= rel; }
            const int at = (int) (b.attack * genRate) + 1, fade = n / 4;
            for (int i = 0; i < at; ++i) zone.data[c][(size_t) i] *= (float) i / (float) at;
            for (int i = 0; i < fade; ++i) zone.data[c][(size_t) (n - 1 - i)] *= 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / (float) fade);
        }
        normalise (zone); zone.finish();
    }
    s->zones = std::move (zones); s->finish();
    return s;
}

// Textures: shaped noise that loops with no seam, with small events scattered around the loop.
struct Texture { const char* name; std::function<float (float hz)> tone; std::function<void (std::vector<float>*, int n, juce::Random&)> events; };

void grain (std::vector<float>& d, int at, float hz, float amp, float seconds, float bend = 0)
{
    const int n = (int) d.size(), len = (int) (seconds * 6 * genRate); double ph = 0;
    for (int i = 0; i < len; ++i)
    {
        const float t = (float) i / (float) genRate;
        ph += hz * std::exp2 (bend * t / seconds) / genRate;
        d[(size_t) ((at + i) % n)] += amp * std::exp (-t / seconds) * juce::jmin (1.0f, (float) i / 12) * std::sin (twoPi * (float) (ph - std::floor (ph)));
    }
}
void swell (std::vector<float>* d, int n, int cycles, float depth, float power)
{
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
        d[c][(size_t) i] *= 1 - depth + depth * std::pow (0.5f - 0.5f * std::cos (twoPi * (float) (cycles * (double) i / n) - 0.5f * (float) c), power);
}
const std::vector<Texture>& textures()
{
    static const std::vector<Texture> t
    {
        { "Soft Rain", [] (float hz) { return hz < 300 ? 0.02f : 0.25f / std::sqrt (hz / 300) * (0.4f + bump (hz, 7000, 5000)); }, [] (std::vector<float>* d, int n, juce::Random& r)
            { for (int i = 0; i < 900; ++i) grain (d[r.nextInt (2)], r.nextInt (n), 1800 + 5200 * r.nextFloat(), 0.05f + 0.35f * std::pow (r.nextFloat(), 4.0f), 0.0015f + 0.004f * r.nextFloat(), 0.5f); } },
        { "Ocean Swell", [] (float hz) { return 1.0f / std::pow (juce::jmax (60.0f, hz) / 60, 0.85f); }, [] (std::vector<float>* d, int n, juce::Random&) { swell (d, n, 1, 0.9f, 2.0f); } },
        { "Vinyl Dust", [] (float hz) { return hz < 60 ? 0.6f : 0.06f / std::pow (hz / 60, 0.3f); }, [] (std::vector<float>* d, int n, juce::Random& r)
            { for (int i = 0; i < 170; ++i) { const int at = r.nextInt (n); const float a = 0.2f + 1.6f * std::pow (r.nextFloat(), 6.0f); grain (d[0], at, 1500 + 3000 * r.nextFloat(), a, 0.0004f); grain (d[1], at, 1500 + 3000 * r.nextFloat(), a, 0.0004f); } } },
        { "Hollow Wind", [] (float hz) { return bump (std::log2 (hz), 8.9f, 0.22f) + 0.5f * bump (std::log2 (hz), 9.7f, 0.15f) + 0.02f; }, [] (std::vector<float>* d, int n, juce::Random&) { swell (d, n, 2, 0.65f, 1.0f); swell (d, n, 3, 0.4f, 1.0f); } },
        { "Machine Room", [] (float hz) { float a = 0.03f / std::pow (juce::jmax (hz, 50.0f) / 50, 0.7f); for (int k = 1; k < 24; ++k) a += 0.8f / (float) k * bump (hz, 58.27f * (float) k, 0.6f); return a; }, [] (std::vector<float>* d, int n, juce::Random&) { swell (d, n, 16, 0.35f, 1.0f); } },
        { "Night Insects", [] (float hz) { return 0.05f / std::sqrt (juce::jmax (hz, 200.0f) / 200); }, [] (std::vector<float>* d, int n, juce::Random& r)
            {
                for (int voice = 0; voice < 7; ++voice)
                {
                    const float hz = 3600 + 2600 * r.nextFloat(), pan = r.nextFloat(), amp = 0.05f + 0.13f * r.nextFloat(); const int calls = 9 + r.nextInt (12), offset = r.nextInt (n);
                    for (int k = 0; k < calls; ++k) for (int p = 0; p < 6; ++p)
                    { const int at = (offset + (int) ((juce::int64) k * n / calls) + p * 1050) % n; grain (d[0], at, hz, amp * (1 - pan), 0.006f); grain (d[1], at, hz, amp * pan, 0.006f); }
                }
            } },
    };
    return t;
}

Sound::Ptr makeTexture (const Texture& t)
{
    Sound::Ptr s = new Sound(); s->name = t.name; s->free = true; s->pitched = false;
    constexpr int order = 19, n = 1 << order;
    Zone z; z.stereo = true; z.loopStart = 0; z.rate = genRate; z.root = 60;
    juce::dsp::FFT fft (order); juce::Random rng (5); std::vector<float> work ((size_t) n * 2);
    for (auto& d : z.data)
    {
        std::fill (work.begin(), work.end(), 0.0f);
        for (int i = 8; i < n / 2; ++i)
        {
            const float a = t.tone ((float) (i * genRate / n)) * 500, ph = rng.nextFloat() * twoPi;     // brings the noise to a workable level
            work[(size_t) i * 2] = a * std::cos (ph); work[(size_t) i * 2 + 1] = a * std::sin (ph);
        }
        fft.performRealOnlyInverseTransform (work.data());
        d.assign (work.begin(), work.begin() + n);
    }
    t.events (z.data, n, rng);
    normalise (z, 0.14f); z.finish();
    s->zones.push_back (std::move (z)); s->finish();
    return s;
}
}

//==============================================================================
template <typename T> static T readAs (const char* p) { T v; std::memcpy (&v, p, sizeof (T)); return v; }

Library::Library()
{
    infos.push_back ({ "Your own sample", "Yours" });
    const char* p = phenom_chords_content;
    jassert (std::memcmp (p, "PLYR", 4) == 0);
    const int count = (int) readAs<juce::uint32> (p + 4); blob = p + 12 + readAs<juce::uint32> (p + 8); p += 12;
    for (int i = 0; i < count; ++i)
    {
        infos.push_back ({ juce::String (juce::CharPointer_UTF8 (p)), juce::String (juce::CharPointer_UTF8 (p + 32)) });
        Instrument inst; inst.zones.resize (readAs<juce::uint32> (p + 48)); p += 52;
        for (auto& z : inst.zones) { z = { readAs<float> (p), readAs<int> (p + 4), readAs<int> (p + 8), readAs<juce::uint32> (p + 12), readAs<juce::uint32> (p + 16) }; p += 20; }
        instruments.push_back (std::move (inst));
    }
    firstPad = (int) infos.size();     for (auto& x : pads()) infos.push_back ({ x.name, "Pads" });
    firstStruck = (int) infos.size();  for (auto& x : bodies()) infos.push_back ({ x.name, "Struck" });
    firstTexture = (int) infos.size(); for (auto& x : textures()) infos.push_back ({ x.name, "Textures" });
    firstWave = (int) infos.size();    for (auto& x : waveNames()) infos.push_back ({ x, "Wavetables" });
}

int Library::find (const juce::String& name) const { for (size_t i = 1; i < infos.size(); ++i) if (infos[i].name == name) return (int) i; return -1; }

juce::StringArray Library::names()
{
    juce::SharedResourcePointer<Library> lib; juce::StringArray s;
    for (auto& i : lib->infos) s.add (i.name);
    return s;
}

Sound::Ptr Library::unpack (int index)
{
    Sound::Ptr s = new Sound(); s->name = infos[(size_t) index + 1].name;
    juce::OggVorbisAudioFormat ogg;
    for (auto& q : instruments[(size_t) index].zones)
    {
        std::unique_ptr<juce::AudioFormatReader> r (ogg.createReaderFor (new juce::MemoryInputStream (blob + q.offset, q.size, false), true));
        if (r == nullptr) { jassertfalse; continue; }
        Zone z; z.root = q.root; z.rate = r->sampleRate; z.loopStart = q.loopStart; z.stereo = r->numChannels > 1;
        const int n = q.loopEnd > 0 ? juce::jmin (q.loopEnd, (int) r->lengthInSamples) : (int) r->lengthInSamples;
        juce::AudioBuffer<float> b ((int) r->numChannels, n);
        r->read (&b, 0, n, 0, true, true);
        for (int c = 0; c < b.getNumChannels(); ++c) z.data[c].assign (b.getReadPointer (c), b.getReadPointer (c) + n);
        z.finish(); s->zones.push_back (std::move (z));
    }
    s->finish();
    return s;
}

Sound::Ptr Library::make (int i)
{
    if (i >= firstWave)    { Sound::Ptr s = new Sound(); s->table = buildWave (i - firstWave); s->name = infos[(size_t) i].name; if (s->name == "Saw Stack") { s->unison = 5; s->detune = 0.16f; } if (s->name == "Fuzz Saw") { s->unison = 2; s->detune = 0.07f; s->drive = 0.5f; } if (s->name == "Pulse Width" || s->name == "Basic Shapes") { s->unison = 1; s->morph = 0.45f; } return s; }
    if (i >= firstTexture) return makeTexture (textures()[(size_t) (i - firstTexture)]);
    if (i >= firstStruck)  return makeBody (bodies()[(size_t) (i - firstStruck)]);
    if (i >= firstPad)     return makePad (pads()[(size_t) (i - firstPad)]);
    return unpack (i - 1);
}

Sound::Ptr Library::get (int index)
{
    if (index <= 0 || index >= (int) infos.size()) return {};
    const juce::ScopedLock sl (lock);
    auto& s = cache[index];
    if (s == nullptr) s = make (index);
    auto result = s;
    recent.erase (std::remove (recent.begin(), recent.end(), index), recent.end()); recent.push_back (index);
    // Keep a few recent sounds ready for quick browsing and let go of older ones nobody is playing.
    for (size_t k = 0; k + 10 < recent.size();)
    {
        const auto it = cache.find (recent[k]);
        if (it != cache.end() && it->second->getReferenceCount() == 1) { cache.erase (it); recent.erase (recent.begin() + (long) k); }
        else ++k;
    }
    return result;
}

//==============================================================================
float Sound::detectNote (const float* x, int n, double rate)
{
    // Difference function over a window taken just after the loudest point, where pitch has settled.
    int top = 0; for (int i = 0; i < n; ++i) if (std::abs (x[i]) > std::abs (x[top])) top = i;
    const int maxLag = (int) (rate / 32), minLag = juce::jmax (2, (int) (rate / 2500)), window = maxLag * 2;
    if (n < maxLag * 3 + 8) return -1;
    std::vector<float> notes;
    for (int k = 0; k < 5; ++k)
    {
        const int at = juce::jmin (top + (int) (rate * (0.05 + 0.08 * k)), n - window - maxLag - 1);
        if (at < 0) continue;
        std::vector<float> d ((size_t) maxLag + 1); double total = 0, power = 0; int best = -1;
        for (int i = 0; i < window; i += 2) power += x[at + i] * x[at + i];
        if (power < 1.0e-6) continue;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            double sum = 0; for (int i = 0; i < window; i += 2) { const double e = x[at + i] - x[at + i + lag]; sum += e * e; }
            total += sum; d[(size_t) lag] = total > 0 ? (float) (sum * lag / total) : 1.0f;
        }
        for (int lag = minLag; lag < maxLag; ++lag)
            if (d[(size_t) lag] < 0.15f) { while (lag + 1 < maxLag && d[(size_t) lag + 1] < d[(size_t) lag]) ++lag; best = lag; break; }
        if (best < 0) continue;
        const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1], den = a - 2 * b + c;
        const float lag = (float) best + (std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f);
        notes.push_back (69 + 12 * std::log2 ((float) rate / lag / 440));
    }
    if (notes.size() < 3) return -1;
    std::sort (notes.begin(), notes.end());
    const float mid = notes[notes.size() / 2];
    return std::count_if (notes.begin(), notes.end(), [mid] (float q) { return std::abs (q - mid) < 0.5f; }) >= 3 ? mid : -1;
}

Sound::Ptr Sound::fromAudio (const juce::String& name, juce::AudioBuffer<float> b, double rate, float root)
{
    Ptr s = new Sound(); s->name = name;
    Zone z; z.root = root; z.rate = rate; z.stereo = b.getNumChannels() > 1;
    for (int c = 0; c < (z.stereo ? 2 : 1); ++c) z.data[c].assign (b.getReadPointer (c), b.getReadPointer (c) + b.getNumSamples());
    z.finish(); s->zones.push_back (std::move (z)); s->finish();
    return s;
}

Sound::Ptr Sound::fromFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats; formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
    if (r == nullptr || r->lengthInSamples < 64 || r->numChannels == 0) { error = "That file could not be read as audio."; return {}; }
    const int n = (int) juce::jmin (r->lengthInSamples, (juce::int64) (30 * r->sampleRate));
    juce::AudioBuffer<float> b (juce::jmin (2, (int) r->numChannels), n);
    r->read (&b, 0, n, 0, true, true);
    const float peak = b.getMagnitude (0, n);
    if (! (peak > 1.0e-5f)) { error = "That file is silent."; return {}; }
    b.applyGain (0.9f / peak);
    const int fade = juce::jmin (n / 4, 400); b.applyGainRamp (n - fade, fade, 1, 0);

    // Many files store a root note of 60 without meaning it, so a clearly detected pitch wins.
    float root = detectNote (b.getReadPointer (0), n, r->sampleRate);
    if (root <= 0) root = (float) r->metadataValues["MidiUnityNote"].getIntValue();
    return fromAudio (file.getFileNameWithoutExtension(), std::move (b), r->sampleRate, root > 0 ? root : 60.0f);
}
}
