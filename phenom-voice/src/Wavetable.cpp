#include "Wavetable.h"
#include "Voice.h"

namespace pv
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


VoiceTrack trackPitch (const float* x, int length, double rate)
{
    VoiceTrack t; const int down = juce::jmax (1, juce::roundToInt (rate / 12000)), n = length / down; t.hop = 0.010; if (n < 200) return t;
    std::vector<float> d ((size_t) n); for (int i = 0; i < n; ++i) { float s = 0; for (int k = 0; k < down; ++k) s += x[i * down + k]; d[(size_t) i] = s / (float) down; }
    const double r = rate / down; const int maxLag = (int) (r / 72), minLag = juce::jmax (4, (int) (r / 950)), window = maxLag * 5 / 2, half = window / 2;
    std::vector<float> w ((size_t) window), raw;
    for (double at = 0; at < length / rate; at += t.hop)
    {
        const int c = (int) (at * r); float e = 0, clear = 0;
        for (int i = 0; i < window; ++i) { const int k = c - half + i; w[(size_t) i] = k >= 0 && k < n ? d[(size_t) k] : 0.0f; e += w[(size_t) i] * w[(size_t) i]; }
        const float p = findPeriod (w.data(), window, minLag, maxLag, clear);
        t.level.push_back (std::sqrt (e / (float) window)); raw.push_back (p > 0 && clear > 0.7f ? (float) (r / p) : 0.0f);
    }
    const float loud = *std::max_element (t.level.begin(), t.level.end());
    for (int i = 0; i < (int) raw.size(); ++i)      // the middle of five neighbours, which removes stray octave jumps
    {
        float v[5]; int k = 0; for (int j = i - 2; j <= i + 2; ++j) if (j >= 0 && j < (int) raw.size() && raw[(size_t) j] > 0) v[k++] = raw[(size_t) j];
        std::sort (v, v + k); t.hz.push_back (k >= 3 && raw[(size_t) i] > 0 && t.level[(size_t) i] > loud * 0.02f ? v[k / 2] : 0.0f);
    }
    std::vector<std::pair<float, float>> notes; float total = 0;        // the loudness-weighted middle pitch
    for (size_t i = 0; i < t.hz.size(); ++i) if (t.hz[i] > 0) { notes.push_back ({ 69 + 12 * std::log2 (t.hz[i] / 440), t.level[i] }); total += t.level[i]; }
    std::sort (notes.begin(), notes.end()); float sum = 0; if (notes.size() >= 8) for (auto& p : notes) if ((sum += p.second) >= total / 2) { t.note = p.first; break; }
    return t;
}

Wavetable::Ptr Wavetable::fromVoice (const juce::String& name, const float* x, int length, double rate, const VoiceTrack& track, float from, float to, int style)
{
    if (length < 2000 || track.hz.empty()) return {};
    if (from > to) std::swap (from, to);
    int a = (int) (from * (float) length), b = (int) (to * (float) length);
    // Start on the voice itself: leave out silence at either end.
    const int last = (int) track.level.size() - 1; auto cell = [&] (int s) { return juce::jlimit (0, last, (int) std::round (s / rate / track.hop)); };
    float loud = 0; for (int i = cell (a); i <= cell (b); ++i) loud = juce::jmax (loud, track.level[(size_t) i]); if (loud < 1.0e-4f) return {};
    const int hop = (int) (track.hop * rate); while (a < b - hop * 4 && track.level[(size_t) cell (a)] < loud * 0.05f) a += hop; while (b > a + hop * 4 && track.level[(size_t) cell (b)] < loud * 0.05f) b -= hop;
    const double seconds = juce::jmax (0.02, (b - a) / rate); const int frames = style == 2 ? juce::jlimit (4, 32, (int) (seconds / 0.08)) : juce::jlimit (8, maxFrames, (int) (seconds / 0.02));

    std::vector<float> out ((size_t) frames * N, 0.0f), work (8192); juce::dsp::FFT fft (12), back (11);
    float fallback = 0; { std::vector<float> v; for (int i = cell (a); i <= cell (b); ++i) if (track.hz[(size_t) i] > 0) v.push_back (track.hz[(size_t) i]); if (! v.empty()) { std::nth_element (v.begin(), v.begin() + (int) v.size() / 2, v.end()); fallback = v[v.size() / 2]; } }
    if (fallback <= 0) fallback = 150;      // nothing sung here, such as a hiss or a tap
    auto at = [&] (double p) { const int i = (int) std::floor (p); const float t = (float) (p - i); auto s = [&] (int k) { return k >= 0 && k < length ? x[k] : 0.0f; };
        const float e = s (i - 1), f = s (i), g = s (i + 1), h = s (i + 2); return f + 0.5f * t * (g - e + t * (2 * e - 5 * f + 4 * g - h + t * (3 * (f - g) + h - e))); };
    std::vector<float> loudness ((size_t) frames); float hz = fallback;
    for (int f = 0; f < frames; ++f)
    {
        const double centre = a + (b - a) * ((double) f + 0.5) / frames; const int c = cell ((int) centre);
        if (track.hz[(size_t) c] > 0) hz = track.hz[(size_t) c];
        const double period = rate / hz; float* w = out.data() + (size_t) f * N; loudness[(size_t) f] = track.level[(size_t) c] / loud;
        if (style == 2)     // one raw cycle, corners and all
        {
            const double start = centre - period / 2; for (int i = 0; i < N; ++i) w[i] = at (start + period * i / N);
            const float gap = w[N - 1] - w[0]; for (int i = 0; i < 64; ++i) w[N - 64 + i] -= gap * (float) (i + 1) / 64;
        }
        else
        {
            // Four cycles are averaged into one spectrum, which keeps the vowel and drops the breath.
            std::fill (work.begin(), work.end(), 0.0f); for (int i = 0; i < 4096; ++i) work[(size_t) i] = at (centre + period * 4 * ((double) i / 4096 - 0.5)) * (0.5f - 0.5f * std::cos (twoPi * (float) i / 4096));
            fft.performRealOnlyForwardTransform (work.data(), true);
            const int top = juce::jmin (500, (int) (period / 2)); std::vector<float> spectrum ((size_t) N * 2, 0.0f); const float first = std::atan2 (work[9], work[8]);
            for (int h = 1; h <= top; ++h)
            {
                float power = 0; for (int k = -2; k < 2; ++k) { const auto q = (size_t) (4 * h + k) * 2; power += work[q] * work[q] + work[q + 1] * work[q + 1]; }
                const float m = std::sqrt (power), ph = style == 1 ? std::atan2 (work[(size_t) h * 8 + 1], work[(size_t) h * 8]) - (float) h * (first + twoPi / 4) : -twoPi / 4;
                spectrum[(size_t) h * 2] = m * std::cos (ph); spectrum[(size_t) h * 2 + 1] = m * std::sin (ph);
            }
            back.performRealOnlyInverseTransform (spectrum.data()); std::copy_n (spectrum.begin(), N, w);
        }
    }
    // A pause holds only room noise, so it borrows the nearest wave that was really sung.
    std::vector<int> use ((size_t) frames); for (int f = 0; f < frames; ++f) { int best = f; if (loudness[(size_t) f] < 0.12f) for (int d = 1; d < frames; ++d) { if (f - d >= 0 && loudness[(size_t) (f - d)] >= 0.12f) { best = f - d; break; } if (f + d < frames && loudness[(size_t) (f + d)] >= 0.12f) { best = f + d; break; } } use[(size_t) f] = best; }
    for (int f = 0; f < frames; ++f) if (use[(size_t) f] != f) std::copy_n (out.begin() + (std::ptrdiff_t) use[(size_t) f] * N, N, out.begin() + (std::ptrdiff_t) f * N);
    for (int f = 0; f < frames; ++f)
    {
        // Every wave is made equally loud. The loudness is kept beside them, so spoken words keep their rhythm.
        float* w = out.data() + (size_t) f * N; float mean = 0, power = 0, peak = 0; for (int i = 0; i < N; ++i) mean += w[i] / N;
        for (int i = 0; i < N; ++i) { w[i] -= mean; power += w[i] * w[i] / N; peak = juce::jmax (peak, std::abs (w[i])); }
        const float g = peak > 1.0e-7f ? juce::jmin (1 / peak, 0.3f / std::sqrt (power)) : 0.0f;
        for (int i = 0; i < N; ++i) w[i] *= g;
    }
    auto t = build (name, std::move (out)); t->seconds = seconds; for (float& q : loudness) q = std::pow (juce::jlimit (0.0f, 1.0f, q), 0.7f); t->loudness = std::move (loudness); return t;
}

// A sung "ah" sliding to "oh", so the keys make a sound before anything has been recorded.
Wavetable::Ptr Wavetable::starter()
{
    const double rate = 24000; const int n = 48000; std::vector<float> x ((size_t) n); static const float v[3][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 450, 800, 2830 } };
    float z[3][2] {}, before = 0; double phase = 0;
    for (int i = 0; i < n; ++i)
    {
        const float m = (float) i / (float) n * 2; const int k = juce::jmin (1, (int) m); const float t = m - (float) k; phase += 130.0 / rate; if (phase >= 1) phase -= 1;
        const float pulse = phase < 0.4 ? (float) (phase * phase * (0.4 - phase) * 100) : 0.0f; float y = 0; const float d = pulse - before; before = pulse;
        for (int j = 0; j < 3; ++j)
        {
            const float hz = v[k][j] + (v[k + 1][j] - v[k][j]) * t, r = std::exp (-MathConstants<float>::pi * (70 + 30 * (float) j) / (float) rate), c = 2 * r * std::cos (twoPi * hz / (float) rate);
            const float o = d * (1 - r) + c * z[j][0] - r * r * z[j][1]; z[j][1] = z[j][0]; z[j][0] = o; y += o * (j == 0 ? 1.0f : 0.8f);
        }
        x[(size_t) i] = y * 6;
    }
    return fromVoice ("Built-in voice", x.data(), n, rate, trackPitch (x.data(), n, rate), 0.02f, 0.98f, 0);
}

bool Wavetable::writeWav (const juce::File& file) const
{
    // 2048 samples per wave with the marker Serum writes, so other wavetable synths know how to cut it up.
    const juce::String marker ("<!>2048 00000000 wavetable (Phenom Voice)"); const int mark = (marker.length() + 1) & ~1, bytes = (int) source.size() * 4;
    file.getParentDirectory().createDirectory(); juce::TemporaryFile temp (file);
    {
        juce::FileOutputStream o (temp.getFile()); if (! o.openedOk()) return false;
        auto tag = [&o] (const char* t) { o.write (t, 4); };
        tag ("RIFF"); o.writeInt (4 + 8 + 16 + 8 + mark + 8 + bytes); tag ("WAVE"); tag ("fmt "); o.writeInt (16); o.writeShort (3); o.writeShort (1); o.writeInt (44100); o.writeInt (44100 * 4); o.writeShort (4); o.writeShort (32);
        tag ("clm "); o.writeInt (mark); o.write (marker.toRawUTF8(), (size_t) marker.length()); if (marker.length() & 1) o.writeByte (0);
        tag ("data"); o.writeInt (bytes); for (float v : source) o.writeFloat (v);
        o.flush(); if (o.getStatus().failed()) return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}
}
