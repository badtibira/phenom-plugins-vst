#include "Wavetable.h"
#include <complex>
#include <functional>

namespace pc
{
using juce::MathConstants;
static constexpr int N = Wavetable::frameSize;
static constexpr float twoPi = MathConstants<float>::twoPi;

Wavetable::Ptr Wavetable::build (const juce::String& name, std::vector<float> frames)
{
    Ptr t = new Wavetable();
    t->name = name;
    t->numFrames = juce::jlimit (1, maxFrames, (int) (frames.size() / N));
    frames.resize ((size_t) t->numFrames * N);

    for (float h = N / 2; ; h /= MathConstants<float>::sqrt2)
    {
        Level l;
        l.harmonics = juce::jmax (1, juce::roundToInt (h));
        l.size = juce::jlimit (256, N, juce::nextPowerOfTwo (l.harmonics * 8));
        l.data.resize ((size_t) t->numFrames * (size_t) (l.size + 4));
        t->levels.push_back (std::move (l));
        if (h <= 1.0f) break;
    }

    std::map<int, std::unique_ptr<juce::dsp::FFT>> ffts;
    auto fft = [&ffts] (int size) -> juce::dsp::FFT&
    {
        auto& f = ffts[size];
        if (! f) f = std::make_unique<juce::dsp::FFT> (juce::roundToInt (std::log2 (size)));
        return *f;
    };

    std::vector<float> spectrum ((size_t) N * 2), work ((size_t) N * 2);
    for (int f = 0; f < t->numFrames; ++f)
    {
        std::fill (spectrum.begin(), spectrum.end(), 0.0f);
        std::copy_n (frames.data() + (size_t) f * N, N, spectrum.begin());
        fft (N).performRealOnlyForwardTransform (spectrum.data(), true);

        for (auto& l : t->levels)
        {
            std::fill (work.begin(), work.end(), 0.0f);
            const int top = juce::jmin (l.harmonics, l.size / 2 - 1);
            std::copy_n (spectrum.begin() + 2, top * 2, work.begin() + 2);   // skips bin 0, which removes DC
            fft (l.size).performRealOnlyInverseTransform (work.data());

            const float scale = (float) l.size / N;
            float* out = l.data.data() + (size_t) f * (size_t) (l.size + 4) + 1;
            for (int i = -1; i < l.size + 3; ++i)
                out[i] = work[(size_t) ((i + l.size) % l.size)] * scale;
        }
    }
    t->source = std::move (frames);
    return t;
}

Wavetable::Ptr Wavetable::fromAudioFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 16) { error = "That file could not be read as audio."; return {}; }

    const int length = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) N * maxFrames);
    juce::AudioBuffer<float> audio (1, length);
    audio.clear();
    reader->read (&audio, 0, length, 0, true, false);
    const float* in = audio.getReadPointer (0);

    std::vector<float> frames;
    if (length < N * 2 && length != N)
    {
        // A short file is one cycle of any length: stretch it to a full frame.
        frames.resize (N);
        for (int i = 0; i < N; ++i)
        {
            const float x = (float) i * (float) length / N;
            const int k = (int) x;
            frames[(size_t) i] = in[k] + (x - (float) k) * (in[(k + 1) % length] - in[k]);
        }
    }
    else
        frames.assign (in, in + (length / N) * N);   // the usual 2048-sample frames

    float peak = 0;
    for (float x : frames) peak = juce::jmax (peak, std::abs (x));
    if (peak < 1.0e-5f) { error = "That file is silent."; return {}; }
    for (float& x : frames) x /= peak;
    return build (file.getFileNameWithoutExtension(), std::move (frames));
}

//==============================================================================
namespace
{
constexpr int F = 64;
using Shape = std::function<float (float phase, float morph)>;            // time domain
using Partial = std::function<std::complex<float> (int harmonic, float morph)>;   // spectrum

void level (float* w)
{
    float mean = 0, peak = 0, power = 0;
    for (int i = 0; i < N; ++i) mean += w[i] / N;
    for (int i = 0; i < N; ++i) { w[i] -= mean; peak = juce::jmax (peak, std::abs (w[i])); power += w[i] * w[i] / N; }
    if (peak < 1.0e-6f) return;
    const float g = juce::jmin (1.0f / peak, 0.5f / std::sqrt (power));   // even loudness across the morph
    for (int i = 0; i < N; ++i) w[i] *= g;
}

std::vector<float> fromShape (const Shape& s)
{
    std::vector<float> d ((size_t) F * N);
    for (int f = 0; f < F; ++f)
    {
        float* w = d.data() + f * N;
        for (int i = 0; i < N; ++i)
        {
            float sum = 0;      // average eight points per sample so hard edges stay clean
            for (int k = 0; k < 8; ++k) sum += s (((float) i + (float) k / 8) / N, (float) f / (F - 1));
            w[i] = sum / 8;
        }
        level (w);
    }
    return d;
}

std::vector<float> fromPartials (const Partial& p)
{
    std::vector<float> d ((size_t) F * N), work ((size_t) N * 2);
    juce::dsp::FFT fft (11);
    for (int f = 0; f < F; ++f)
    {
        std::fill (work.begin(), work.end(), 0.0f);
        for (int h = 1; h < N / 2; ++h)
        {
            const auto c = p (h, (float) f / (F - 1)) * std::complex<float> (0, -1);   // sine phase
            work[(size_t) h * 2] = c.real(); work[(size_t) h * 2 + 1] = c.imag();
        }
        fft.performRealOnlyInverseTransform (work.data());
        std::copy_n (work.begin(), N, d.begin() + f * N);
        level (d.data() + f * N);
    }
    return d;
}

float hash (int a, int b = 0)
{
    auto x = (juce::uint32) (a * 374761393 + b * 668265263);
    x = (x ^ (x >> 13)) * 1274126177u;
    return (float) ((x ^ (x >> 16)) & 0xffffff) / (float) 0xffffff;
}
float bump (float x, float centre, float width) { const float d = (x - centre) / width; return std::exp (-d * d); }
float mix (float a, float b, float t) { return a + (b - a) * t; }

float formants (float hz, float m)
{
    static const float v[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
    const float x = m * 4; const int i = juce::jmin (3, (int) x); const float t = x - (float) i;
    float sum = 0;
    static const float gain[3] = { 1.0f, 0.65f, 0.4f };
    for (int k = 0; k < 3; ++k) sum += gain[k] * bump (hz, mix (v[i][k], v[i + 1][k], t), 90.0f + 45.0f * (float) k);
    return sum;
}

struct Entry { const char* name; std::vector<float> (*make)(); };
const Entry entries[] =
{
    { "First Shapes", [] { return fromPartials ([] (int h, float m) -> std::complex<float>
        {
            const float n = (float) h; const bool odd = (h & 1) != 0;
            const float s[4] = { h == 1 ? 1.0f : 0.0f, odd ? ((h / 2) & 1 ? -1.0f : 1.0f) * 0.81f / (n * n) : 0.0f, 0.64f / n, odd ? 1.0f / n : 0.0f };
            const float x = m * 3; const int i = juce::jmin (2, (int) x);
            return mix (s[i], s[i + 1], x - (float) i);
        }); } },
    { "Pulse Thin", [] { return fromShape ([] (float p, float m) { return p < mix (0.5f, 0.02f, m) ? 1.0f : -1.0f; }); } },
    { "Stairwell", [] { return fromPartials ([] (int h, float m) -> std::complex<float>
        {
            const float top = std::pow (2.0f, m * 7.0f);
            return juce::jlimit (0.0f, 1.0f, top - (float) h + 1.0f) / std::pow ((float) h, 0.7f);
        }); } },
    { "Vowels", [] { return fromPartials ([] (int h, float m) -> std::complex<float>
            { return (0.03f + formants ((float) h * 90.0f, m)) / std::pow ((float) h, 0.35f); }); } },
    { "Origami", [] { return fromShape ([] (float p, float m)
            { return std::sin (mix (1.0f, 9.5f, m) * std::sin (twoPi * p) + m * 0.7f); }); } },
    { "Bronze", [] { return fromShape ([] (float p, float m)
            { return std::sin (twoPi * p + m * 4.0f * std::sin (twoPi * 7 * p) + m * 1.4f * std::sin (twoPi * 3 * p)); }); } },
    { "Slipstream", [] { return fromShape ([] (float p, float m)
            { const float x = p * mix (1.0f, 7.0f, m); return (1 - 2 * (x - std::floor (x))) * std::sqrt (1 - p); }); } },
    { "Undertow", [] { return fromPartials ([] (int h, float m) -> std::complex<float>
            { return std::pow (std::abs (std::cos ((float) h * mix (0.08f, 0.55f, m))), 1.5f) / (float) h; }); } },
    { "Gravel", [] { return fromShape ([] (float p, float m)
            {
                const float steps = std::pow (2.0f, mix (6.0f, 1.6f, m)), q = std::floor (p * steps) / steps;
                return std::round ((std::sin (twoPi * q) + 0.6f * std::sin (twoPi * 5 * q + m * 4)) * mix (8, 2, m)) / 8;
            }); } },
    { "Icicle", [] { return fromPartials ([] (int h, float m) -> std::complex<float>
            {
                if (h == 1) return 0.6f;
                const float x = std::log2 ((float) h);
                return h < 90 && hash (h, 7) > 0.72f ? bump (x, mix (1.5f, 6.0f, m), 1.1f) * (0.3f + hash (h, 9)) : 0.0f;
            }); } },
    { "Bulldozer", [] { return fromShape ([] (float p, float m)
            {
                const float a = std::sin (twoPi * p + 2.5f * std::sin (twoPi * 2 * p + m * twoPi));
                const float b = std::sin (twoPi * p * 1.0f + 5.0f * a * std::sin (juce::MathConstants<float>::pi * m) + m * 3);
                return std::tanh (2.2f * (0.6f * a + b));
            }); } },
    { "Cathedral", [] { return fromPartials ([] (int h, float m) -> std::complex<float>
            {
                const float amp = (0.15f + formants ((float) h * 130.0f, 0.2f + 0.6f * m)) / std::pow ((float) h, 0.6f);
                return std::polar (amp * (h > 160 ? 0.0f : 1.0f), twoPi * (hash (h, 3) + m * (hash (h, 4) - 0.5f) * 2));
            }); } },
    // Plain waves for song parts, where the sound should sit back behind the notes
    { "Saw Stack", [] { return fromPartials ([] (int h, float m) -> std::complex<float> { return std::polar (1.0f / std::pow ((float) h, 1.05f), m * 0.4f * hash (h, 5)); }); } },
    { "Fuzz Saw", [] { return fromPartials ([] (int h, float m) -> std::complex<float> { return (h & 1 ? 1.0f : mix (0.5f, 0.9f, m)) / std::pow ((float) h, 1.25f); }); } },
    { "Pulse Width", [] { return fromShape ([] (float p, float m) { return p < mix (0.25f, 0.5f, m) ? 1.0f : -1.0f; }); } },
    { "Basic Shapes", [] { return fromPartials ([] (int h, float m) -> std::complex<float> { return (h & 1) ? mix (((h / 2) & 1 ? -1.0f : 1.0f) * 0.81f / (float) (h * h), 1.0f / (float) h, m) : 0.0f; }); } },
};
constexpr int numEntries = (int) std::size (entries);
}

juce::StringArray waveNames()
{
    juce::StringArray s;
    for (auto& e : entries) s.add (e.name);
    return s;
}

Wavetable::Ptr buildWave (int index)
{
    const auto& e = entries[juce::jlimit (0, numEntries - 1, index)];
    return Wavetable::build (e.name, e.make());
}
}
