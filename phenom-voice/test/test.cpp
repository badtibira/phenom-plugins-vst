// Offline checks. Usage: voice_test <voice|loop|table|state|presets|shot> [output folder] [a recording to use]
#include "Processor.h"
#include <chrono>
#include <iostream>
using namespace pv;
namespace pv { juce::Image drawEditor (juce::AudioProcessorEditor&, int view); }

static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl; }
static float dB (float x) { return juce::Decibels::gainToDecibels (x); }
using Audio = std::vector<float>;
constexpr double SR = 48000;

struct Host : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 }); return i; }
};
// Runs the plugin like a host would.
struct Rig
{
    Processor p; Host h; int block; double wrapAt = 0;
    explicit Rig (int b = 256, double rate = SR) : block (b) { p.setPlayHead (&h); p.setRateAndBufferSizeDetails (rate, b); p.prepareToPlay (rate, b); p.setValue (rev_mix, 0); p.setValue (master, 0); p.setValue (in_from, 1); }
    ~Rig() { p.setPlayHead (nullptr); }
    Audio run (const Audio& in, std::function<void (int)> at = {}, juce::MidiBuffer first = {})
    {
        Audio out (in.size());
        for (int i = 0; i < (int) in.size(); i += block)
        {
            const int n = juce::jmin (block, (int) in.size() - i); if (at) at (i); juce::AudioBuffer<float> b (2, n); b.clear(); std::copy_n (in.data() + i, n, b.getWritePointer (0));
            juce::MidiBuffer m; if (i == 0) m = first; p.processBlock (b, m); std::copy_n (b.getReadPointer (0), n, out.begin() + i);
            if (h.playing) { h.ppq += n * h.bpm / 60 / p.getSampleRate(); if (wrapAt > 0 && h.ppq >= wrapAt - 1.0e-9) h.ppq -= wrapAt; }
        }
        return out;
    }
    Audio silence (double s) { return Audio ((size_t) (s * SR), 0.0f); }
    void press (int k) { p.setValue (lp (k, l1_rec), 1); p.setValue (lp (k, l1_rec), 0); }
};
static Audio vowel (double hz, double seconds, float gain = 0.4f, double glide = 0)
{
    Audio x ((size_t) (seconds * SR)); double ph = 0; float z[3][2] {}, before = 0; const float f[3] = { 700, 1150, 2600 };
    for (size_t i = 0; i < x.size(); ++i)
    {
        ph += hz * std::exp2 (glide * (double) i / (double) x.size() / 12) / SR; if (ph >= 1) ph -= 1; const float pulse = ph < 0.4 ? (float) (ph * ph * (0.4 - ph) * 105) : 0.0f, d = pulse - before; before = pulse; float y = 0;
        for (int j = 0; j < 3; ++j) { const float r = std::exp (-3.14159f * (80 + 30 * (float) j) / (float) SR), c = 2 * r * std::cos (6.2831853f * f[j] / (float) SR), o = d * (1 - r) + c * z[j][0] - r * r * z[j][1]; z[j][1] = z[j][0]; z[j][0] = o; y += o; } x[i] = y;
    }
    float m = 0; for (float v : x) m = juce::jmax (m, std::abs (v)); for (float& v : x) v *= gain / m; return x;
}
static float note (const Audio& x, double from, double to) { const int a = (int) (from * SR); return trackPitch (x.data() + a, juce::jmin ((int) x.size(), (int) (to * SR)) - a, SR).note; }
static float hzNote (double hz) { return (float) (69 + 12 * std::log2 (hz / 440)); }
static float rms (const Audio& x, double from, double to) { double s = 0; int n = 0; for (int i = (int) (from * SR); i < (int) (to * SR) && i < (int) x.size(); ++i, ++n) s += x[(size_t) i] * x[(size_t) i]; return n ? (float) std::sqrt (s / n) : 0; }
static bool finite (const Audio& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
// The brightness balance: energy-weighted mean frequency.
static float centroid (const Audio& x, double at) { juce::dsp::FFT f (13); std::vector<float> d (16384, 0.0f); for (int i = 0; i < 8192; ++i) d[(size_t) i] = x[(size_t) (at * SR) + (size_t) i] * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / 8192)); f.performFrequencyOnlyForwardTransform (d.data()); float a = 0, b = 0; for (int i = 4; i < 1200; ++i) { a += d[(size_t) i] * d[(size_t) i] * (float) i; b += d[(size_t) i] * d[(size_t) i]; } return a / b * (float) SR / 8192; }
static float roughness (const Audio& x, double from, double to) { float worst = 0; double sum = 0; int n = 0; for (int i = (int) (from * SR) + 1; i < (int) (to * SR) - 1; ++i, ++n) { const float j = std::abs (x[(size_t) i + 1] - 2 * x[(size_t) i] + x[(size_t) i - 1]); worst = juce::jmax (worst, j); sum += j; } return worst / (float) (sum / n + 1.0e-9); }
static void save (const Audio& x, juce::File f) { f.deleteFile(); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), SR, 1, 16, {}, 0)); const float* d[1] = { x.data() }; w->writeFromFloatArrays (d, 1, (int) x.size()); }
static Audio load (const juce::File& f) { juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (f)); if (r == nullptr) return {}; juce::AudioBuffer<float> b (1, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, false); const double q = r->sampleRate / SR; Audio x ((size_t) (b.getNumSamples() / q) - 4); juce::LagrangeInterpolator i; i.process (q, b.getReadPointer (0), x.data(), (int) x.size()); return x; }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String what (argc > 1 ? argv[1] : "voice"); const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File out (cwd.getChildFile (argc > 2 ? argv[2] : "out")); out.createDirectory(); const Audio speech = argc > 3 ? load (cwd.getChildFile (argv[3])) : vowel (140, 3);

    if (what == "voice")
    {
        { Rig r; auto y = r.run (vowel (150, 1)); check (rms (y, 0, 1) < 1.0e-6f, "nothing is heard while Hear yourself is off"); }
        { Rig r; r.p.setValue (hear, 1); const auto x = vowel (150, 1); auto y = r.run (x); float worst = 0; for (size_t i = 12000; i < y.size(); ++i) worst = juce::jmax (worst, std::abs (y[i] - x[i] * (y[30000] / x[30000]))); check (worst < 0.01f, "an unchanged voice passes straight through, error " + juce::String (worst, 5)); }
        for (double hz : { 95.0, 140.0, 220.0, 380.0, 620.0 }) for (float st : { -12.0f, -5.0f, 4.0f, 12.0f })
        {
            Rig r; r.p.setValue (hear, 1); r.p.setValue (pitch, st); const auto x = vowel (hz, 1.2); auto y = r.run (x); const float n = note (y, 0.3, 1.1), want = hzNote (hz) + st;
            const float level = dB (rms (y, 0.3, 1.1) / rms (x, 0.3, 1.1)); if (want > 82) continue;
            check (finite (y) && (want < 39 || std::abs (n - want) < 0.15f) && std::abs (level) < 5 && roughness (y, 0.3, 1.1) < 60, "voice at " + juce::String (hz, 0) + " Hz moved " + juce::String (st, 0) + ": off by " + juce::String ((n - want) * 100, 0) + " ct, level " + juce::String (level, 1) + " dB, sharpest corner " + juce::String (roughness (y, 0.3, 1.1), 0) + " (before " + juce::String (roughness (x, 0.3, 1.1), 0) + ")");
        }
        {
            // Not autotune: a voice sliding by a quarter tone must keep sliding.
            Rig r; r.p.setValue (hear, 1); r.p.setValue (pitch, 3); r.p.setValue (key, 0); r.p.setValue (scale, 1); auto y = r.run (vowel (200, 2, 0.4f, 1.0)); const float a = note (y, 0.2, 0.5), b = note (y, 1.6, 1.9);
            check (std::abs ((b - a) - 0.7f) < 0.12f, "a voice sliding 0.70 semitones still slides " + juce::String (b - a, 2) + " with a key chosen");
        }
        for (float st : { -7.0f, 7.0f }) { Rig r; r.p.setValue (hear, 1); r.p.setValue (size, st); const auto x = vowel (140, 1.2); auto y = r.run (x); const float c0 = centroid (x, 0.5), c1 = centroid (y, 0.5); check (std::abs (note (y, 0.3, 1.1) - hzNote (140)) < 0.12f && (st < 0 ? c1 < c0 * 0.85f : c1 > c0 * 1.15f), "formant " + juce::String (st, 0) + " keeps the note, brightness " + juce::String (c0, 0) + " to " + juce::String (c1, 0) + " Hz"); }
        { Rig r; r.p.setValue (hear, 1); r.p.setValue (robot, 1); r.p.setValue (robot_note, 50); auto y = r.run (vowel (140, 2, 0.4f, 7)); check (std::abs (note (y, 0.3, 1.0) - 50) < 0.1f && std::abs (note (y, 1.2, 1.9) - 50) < 0.1f, "robot holds one note: " + juce::String (note (y, 1.2, 1.9), 2)); save (y, out.getChildFile ("robot.wav")); }
        { Rig r; r.p.setValue (hear, 1); r.p.setValue (robot, 1); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0); r.p.setValue (syn_level, 0); auto y = r.run (vowel (140, 1.5), {}, m); check (std::abs (note (y, 0.4, 1.4) - 57) < 0.1f, "robot follows a held key: " + juce::String (note (y, 0.4, 1.4), 2)); }
        { Rig r; r.p.setValue (hear, 1); r.p.setValue (whisper, 1); const auto x = vowel (140, 1.5); auto y = r.run (x); check (note (y, 0.3, 1.4) == 0 && std::abs (dB (rms (y, 0.3, 1.4) / rms (x, 0.3, 1.4))) < 6, "whisper has no pitch, level " + juce::String (dB (rms (y, 0.3, 1.4) / rms (x, 0.3, 1.4)), 1) + " dB"); }
        for (auto& t : std::vector<std::pair<const char*, std::vector<std::pair<int, float>>>> { { "clean", {} }, { "giant", { { pitch, -5 }, { size, -4 } } }, { "helium", { { pitch, 9 }, { size, 9 } } }, { "whisper", { { whisper, 1 } } }, { "robot", { { robot, 1 } } }, { "phone", { { flt_type, 3 }, { drive, 0.4f } } } })
        { Rig r; r.p.setValue (hear, 1); for (auto& s : t.second) r.p.setValue (s.first, s.second); auto y = r.run (speech); check (finite (y) && dB (rms (y, 0, 3)) > -40, juce::String ("speech, ") + t.first + ": " + juce::String (dB (rms (y, 0, 3)), 1) + " dB"); save (y, out.getChildFile (juce::String ("speech_") + t.first + ".wav")); }
        {
            // Feedback: the input is the plugin's own output, louder.
            Rig r; r.p.setValue (hear, 1); juce::AudioBuffer<float> b (2, 256), last (2, 256); last.clear(); last.setSample (0, 0, 0.1f); double sum = 0; float gain = 1.3f; std::vector<float> d (2048, 0); int w = 0; float low = 0;
            for (int i = 0; i < 1500; ++i) { for (int k = 0; k < 256; ++k) { const float x = d[(size_t) ((w + k) % 2048)]; low += (x - low) * 0.3f; b.setSample (0, k, juce::jlimit (-1.0f, 1.0f, low * gain + (i == 0 && k == 0 ? 0.2f : 0.0f))); b.setSample (1, k, 0); } juce::MidiBuffer m; r.p.processBlock (b, m); for (int k = 0; k < 256; ++k) d[(size_t) ((w + k + 1000) % 2048)] = b.getSample (0, k); w = (w + 256) % 2048; sum = b.getMagnitude (0, 256); if (i % 100 == 0) pump (70); }
            pump (150); check (sum < 0.001 && r.p.value (hear) < 0.5f, "a feedback howl is stopped: " + r.p.takeMessage());
        }
        { Rig r; r.p.setValue (hear, 1); auto x = vowel (180, 6, 0.95f); r.run (x); pump (150); check (r.p.value (hear) > 0.5f, "loud steady singing is not mistaken for feedback"); }
        {
            Rig r; r.p.setValue (hear, 1); r.p.setValue (pitch, -3); r.p.setValue (vocode, 0.5f); for (int k = 0; k < 4; ++k) { r.p.setValue (lp (k, l1_fx), 1); r.p.setValue (rec_len, 1); r.p.setValue (rec_start, 1); r.press (k); r.run (vowel (120 + 30 * k, 2.2)); }
            juce::MidiBuffer m; for (int n : { 48, 52, 55, 60 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); r.p.setValue (syn_uni, 7); const auto x = vowel (150, 5); const auto t0 = std::chrono::steady_clock::now(); r.run (x, {}, m); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5; check (cpu < 0.4, "everything at once uses " + juce::String (cpu * 100, 1) + "% of one core");
        }
    }

    if (what == "loop")
    {
        auto ramp = [] (int n) { Audio x ((size_t) n); juce::Random r (3); float y = 0; for (auto& v : x) { y += (r.nextFloat() * 0.6f - 0.3f - y) * 0.2f; v = y; } return x; };
        for (int block : { 64, 256, 2700, 441 }) for (float late : { 0.0f, 0.1f })
        {
            // One bar at 120 BPM is 96000 samples. Pressed during bar 1, it must record exactly bar 2.
            Rig r (block); r.h.playing = true; r.p.setValue (rec_len, 1); r.p.setValue (timing, late); const auto x = ramp (96000 * 5); bool pressed = false;
            auto y = r.run (x, [&] (int i) { if (i >= 30000 && ! pressed) { pressed = true; r.press (0); } }); const int shift = (int) (late * SR); float worst = 0; const float g = y[96000 * 2 + 5000] / x[(size_t) (96000 + 5000 + shift)];
            for (int i = 400; i < 95500; ++i) worst = juce::jmax (worst, std::abs (y[(size_t) (96000 * 2 + i)] - g * x[(size_t) (96000 + shift + i)]), std::abs (y[(size_t) (96000 * 4 + i)] - g * x[(size_t) (96000 + shift + i)]));
            check (r.p.looper.loops[0].state == loopReady && rms (y, 0, 3.99) < 1.0e-6f && worst < 0.006f, "blocks of " + juce::String (block) + ", mic " + juce::String (late * 1000, 0) + " ms late: loop lands on the beat, error " + juce::String (worst, 5));
        }
        {
            // The song repeats a one-bar pattern while a four-bar loop is recorded and played.
            Rig r; r.h.playing = true; r.wrapAt = 4; r.p.setValue (rec_len, 3); r.press (0); const auto x = ramp (96000 * 9); auto y = r.run (x); float worst = 0; const float g = y[96000 * 4 + 5000] / x[5000];
            for (int i = 400; i < 96000 * 4 - 400; ++i) worst = juce::jmax (worst, std::abs (y[(size_t) (96000 * 4 + i)] - g * x[(size_t) i])); check (worst < 0.006f, "a 4 bar loop survives a repeating 1 bar pattern, error " + juce::String (worst, 5));
            r.wrapAt = 0; r.h.playing = false; r.run (r.silence (0.7)); r.h.ppq = 0; r.h.playing = true; auto z = r.run (r.silence (2)); worst = 0; for (int i = 1000; i < 90000; ++i) worst = juce::jmax (worst, std::abs (z[(size_t) i] - g * x[(size_t) i])); check (worst < 0.006f, "restarting the song restarts the loop with it, error " + juce::String (worst, 5));
        }
        {
            Rig r; r.p.setValue (rec_len, 0); r.press (0); const auto x = vowel (150, 1.5); r.run (x); r.press (0); auto y = r.run (r.silence (5)); check (r.p.looper.loops[0].state == loopReady && std::abs (r.p.looper.loops[0].len - 72000) < 300 && rms (y, 3.2, 4.8) > 0.05f, "free length with the song stopped: " + juce::String (r.p.looper.loops[0].len / SR, 3) + " s, still looping");
            check (roughness (y, 0.5, 4.5) < 45, "no click at the seam: sharpest corner " + juce::String (roughness (y, 0.5, 4.5), 0) + " times the average");
            const float one = rms (y, 0.2, 1.4); r.press (0); auto o = vowel (225, 1.5, 0.4f); r.run (o); r.press (0); auto z = r.run (r.silence (1.6)); check (rms (z, 0.1, 1.5) > one * 1.25f, "a second layer adds up"); r.p.undoLoop (0); auto u = r.run (r.silence (1.6)); check (std::abs (rms (u, 0.1, 1.5) / one - 1) < 0.02f, "undo removes the layer"); r.p.undoLoop (0); u = r.run (r.silence (1.6)); check (std::abs (rms (u, 0.1, 1.5) / rms (z, 0.1, 1.5) - 1) < 0.02f, "undo again brings it back");
            r.p.setValue (l1_way, wayDouble); u = r.run (r.silence (1.4)); r.p.setValue (l1_way, wayHalf); auto h = r.run (r.silence (2)); r.p.undoLoop (0); r.run (r.silence (0.2)); h = r.run (r.silence (2)); check (std::abs (note (h, 0.2, 1.2) - (hzNote (150) - 12)) < 0.2f, "half speed plays an octave down");
            r.p.setValue (l1_play, 0); u = r.run (r.silence (1)); check (rms (u, 0.1, 1) < 1.0e-6f, "stop silences it"); r.p.clearLoop (0); r.run (r.silence (0.1)); check (r.p.looper.loops[0].state == loopEmpty, "clear empties it");
        }
        {
            Rig r; r.p.setValue (rec_start, startVoice); r.p.setValue (rec_len, 1); r.press (1); auto x = r.silence (1); const auto v = vowel (150, 1); x.insert (x.end(), v.begin(), v.end()); x.resize (96000 * 3); r.run (x); auto& l = r.p.looper.loops[1]; int on = 0; while (on < l.length && std::abs (l.data[(size_t) on]) < 0.02f) ++on; check (l.state == loopReady && on > 500 && on < 4000, "waiting for a voice: the first word is kept, starting " + juce::String (on / 48.0, 0) + " ms in");
        }
        {
            Rig r; r.p.setValue (rec_len, 1); r.p.setValue (rec_start, 1); r.p.setValue (pitch, 12); r.h.playing = false; r.press (0); auto x = r.silence (2.2); const auto v = vowel (150, 0.3); std::copy (v.begin(), v.end(), x.begin() + 24000); r.run (x); auto& l = r.p.looper.loops[0]; int on = 0; while (std::abs (l.data[(size_t) on]) < 0.05f) ++on; Audio d (l.data.begin(), l.data.begin() + l.length); check (std::abs (note (d, 0.5, 0.85) - (hzNote (150) + 12)) < 0.2f && std::abs (on - 24000) < 900, "recording the changed voice keeps its timing: off by " + juce::String ((on - 24000) / 48.0, 1) + " ms");
        }
        {
            // Loop through the changer against the same loop dry: they must line up.
            Rig r; r.p.setValue (rec_len, 1); r.p.setValue (rec_start, 1); r.press (0); auto x = r.silence (2.1); const auto v = vowel (150, 0.3); std::copy (v.begin(), v.end(), x.begin() + 24000); r.run (x); r.run (r.silence (1.9)); auto a = r.run (r.silence (2)); r.p.setValue (l1_fx, 1); r.p.setValue (pitch, 0.02f); r.run (r.silence (2)); auto b = r.run (r.silence (2)); auto first = [] (const Audio& q) { int i = 0; while (i < (int) q.size() && std::abs (q[(size_t) i]) < 0.05f) ++i; return i; }; check (std::abs (first (a) - first (b)) < 500, "a loop sent through the voice changer stays in time: " + juce::String ((first (b) - first (a)) / 48.0, 1) + " ms");
            r.run (r.silence (0.3)); r.p.buildTables(); const float sung = r.p.loopNote[0]; r.p.setValue (l1_fx, 0); r.p.setValue (tune1, 1 + 9); r.run (r.silence (1.7)); auto c = r.run (r.silence (2)); const float n = note (c, 0, 2); check (std::abs (n - std::round (n)) < 0.12f && ((int) std::round (n) % 12) == 9 && std::abs (n - sung) <= 6.2f, "a loop sung at " + juce::String (sung, 2) + " and set to A plays at " + juce::String (n, 2));
        }
        { Rig r; r.h.playing = true; r.p.setValue (rec_len, 1); r.press (0); r.run (vowel (200, 2.1)); r.h.bpm = 100; auto y = r.run (r.silence (6)); check (std::abs (note (y, 1, 5) - (hzNote (200) + 12 * (float) std::log2 (100 / 120.0))) < 0.2f && finite (y), "a tempo change carries the loop along"); }
        {
            Rig r (512); const int late = 5400; Audio echo ((size_t) (SR * 4), 0.0f); int at = 0; juce::Random rnd (2); r.p.measure(); juce::AudioBuffer<float> b (2, 512);
            while (at + 512 + late < (int) echo.size()) { for (int i = 0; i < 512; ++i) { b.setSample (0, i, echo[(size_t) (at + i)] + rnd.nextFloat() * 0.0008f); b.setSample (1, i, 0); } juce::MidiBuffer m; r.p.processBlock (b, m); for (int i = 0; i < 512; ++i) echo[(size_t) (at + i + late)] += b.getSample (0, i) * 0.05f; at += 512; } pump (200);
            check (std::abs (r.p.value (timing) - (float) (late / SR)) < 0.001f, r.p.takeMessage()); r.p.measure(); r.run (r.silence (4)); pump (200); check (std::abs (r.p.value (timing) - (float) (late / SR)) < 0.001f, r.p.takeMessage());
        }
    }

    if (what == "table")
    {
        for (int source = 0; source < 3; ++source) for (int style = 0; style < 3; ++style)
        {
            Rig r; r.p.setValue (tab_style, (float) style); r.p.setValue (rec_len, 0); r.press (0); r.run (source == 2 ? speech : vowel (source ? 233 : 117, 2)); r.press (0); r.run (r.silence (0.1)); r.p.setValue (l1_play, 0); const auto t0 = std::chrono::steady_clock::now(); r.p.buildTables(); const double ms = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1000; auto t = r.p.currentTable();
            juce::String line; bool ok = t != nullptr; for (int n : { 36, 48, 60, 72 }) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); if (source < 2) r.p.setValue (tab_move, 0); r.p.setValue (tab_pos, 0.4f); auto y = r.run (r.silence (1), {}, m); const float heard = note (y, 0.2, 0.9); line << " " << juce::String ((heard - (float) n) * 100, 0) << "ct/" << juce::String (dB (rms (y, 0.1, 0.9)), 0) << "dB"; ok = ok && finite (y) && rms (y, 0.1, 0.9) > 0.01f && (n == 36 || source == 2 || std::abs (heard - (float) n) < 0.1f); juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, n), 0); r.run (r.silence (1), {}, off); }
            check (ok, juce::String (source == 0 ? "low vowel" : source == 1 ? "high vowel" : "speech") + ", style " + juce::String (style) + ": " + juce::String (t->numFrames) + " waves in " + juce::String (ms, 0) + " ms," + line);
            if (source == 2) { juce::MidiBuffer m; r.p.setValue (tab_move, 1); r.p.setValue (tab_pos, 0); m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 0); save (r.run (r.silence (3.5), {}, m), out.getChildFile ("speaking_style" + juce::String (style) + ".wav")); }
            if (source == 2 && style == 0) { const auto f = out.getChildFile ("table.wav"); check (t->writeWav (f) && load (f).size() > 0, "wavetable file written"); juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f)); check (rd != nullptr && rd->lengthInSamples == (juce::int64) t->numFrames * 2048 && rd->usesFloatingPointData, "it holds " + juce::String (t->numFrames) + " waves of 2048 samples"); }
        }
        {
            Rig r; r.p.setValue (tab_move, 0); r.p.setValue (key, 9); r.p.setValue (scale, 2); juce::String line; bool ok = true;       // A minor: C#, D#, F#, G#, A# are out
            for (int n = 60; n < 72; ++n) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); auto y = r.run (r.silence (0.5), {}, m); const int heard = (int) std::round (note (y, 0.1, 0.5)); line << noteNames[heard % 12] << " "; ok = ok && juce::String ("0 2 4 5 7 9 11").contains (juce::String (heard % 12)) && std::abs (heard - n) <= 1; juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, n), 0); r.run (r.silence (0.6), {}, off); }
            check (ok, "A minor: twelve keys play " + line); r.p.toggleNote (11); check ((int) r.p.value (scale) == scaleCustom && (r.p.mask() >> 11 & 1) == 0 && (r.p.mask() >> 9 & 1) == 1, "switching a note off starts My notes from the same scale"); r.p.setValue (in_key, 0); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 61, 0.8f), 0); check (std::abs (note (r.run (r.silence (0.5), {}, m), 0.1, 0.5) - 61) < 0.1f, "with Keys stay in key off, C# plays C#");
        }
        { Rig r; r.p.setValue (syn_hold, 1); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0); m.addEvent (juce::MidiMessage::noteOff (1, 60), 100); auto y = r.run (r.silence (2), {}, m); check (rms (y, 1.8, 2) > 0.01f, "Hold keeps a note after the key is let go"); r.p.setValue (syn_hold, 0); y = r.run (r.silence (2)); check (rms (y, 1.8, 2) < 1.0e-4f, "and lets it go when switched off"); }
        { Rig r; r.p.setValue (syn_mono, 1); r.p.setValue (tab_move, 0); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0); m.addEvent (juce::MidiMessage::noteOn (1, 67, 0.8f), 100); check (std::abs (note (r.run (r.silence (0.6), {}, m), 0.2, 0.6) - 67) < 0.1f, "one note at a time takes the newest"); juce::MidiBuffer o; o.addEvent (juce::MidiMessage::noteOff (1, 67), 0); check (std::abs (note (r.run (r.silence (0.6), {}, o), 0.2, 0.6) - 60) < 0.1f, "and returns to the held one"); }
        for (double rate : { 44100.0, 96000.0 }) { Rig r (256, rate); juce::MidiBuffer m; r.p.setValue (tab_move, 0); m.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 0); auto y = r.run (r.silence (1), {}, m); check (std::abs (trackPitch (y.data() + 10000, 30000, rate).note - 69) < 0.1f, "in tune at " + juce::String (rate, 0) + " Hz"); }
    }

    if (what == "link")
    {
        Audio tone ((size_t) SR); for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.5f * std::sin (6.2831853f * 220 * (float) i / (float) SR); const auto f = out.getChildFile ("tone.wav"); f.deleteFile();
        { juce::AudioBuffer<float> b (1, (int) tone.size()); std::copy (tone.begin(), tone.end(), b.getWritePointer (0)); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), SR, 1, 16, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        Rig r; Rig other; phenom::Link eye (other.p, phenom::kindTables); juce::String e; check (eye.tables().isEmpty(), "no loops offered at first"); check (r.p.importLoop (0, f, e), "loop made"); r.p.buildTables(); check (eye.tables().contains ("Phenom Voice: Loop 1"), "it is offered to Phenom Tables: " + eye.tables().joinIntoString (", "));
        r.p.clearLoop (0); r.run (Audio (4800, 0.0f)); r.p.buildTables(); check (eye.tables().isEmpty(), "and withdrawn when cleared");
        // Key: a scale by name, and one that has no name.
        r.p.link.onKey (9, 0xab5, 0); check ((int) r.p.value (key) == 9 && r.p.mask() == 0xab5, "key follows, scale with these notes: " + juce::String::toHexString (r.p.mask())); r.p.link.onKey (0, 0x5ad, 0); check (r.p.param (scale).getCurrentValueAsText() == "Minor", "C minor is shown by name"); r.p.link.onKey (0, 0x8d3, 0); check (r.p.mask() == 0x8d3, "an unnamed scale becomes My notes");
    }
    if (what == "state")
    {
        Rig r; r.h.playing = true; r.p.setValue (rec_len, 1); r.p.setValue (pitch, 5); r.p.setValue (rec_print, 0); r.press (2); const auto x = vowel (170, 2.1); r.run (x); r.p.setValue (tune3, 4); r.p.setValue (key, 3); r.p.setValue (l3_from, 0.2f);
        juce::MemoryBlock m; const auto t0 = std::chrono::steady_clock::now(); r.p.getStateInformation (m); const double first = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1000; const auto t1 = std::chrono::steady_clock::now(); r.p.getStateInformation (m); const double again = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count() * 1000;
        for (double rate : { 48000.0, 44100.0 })
        {
            Processor q; q.setStateInformation (m.getData(), (int) m.getSize()); q.setRateAndBufferSizeDetails (rate, 256); q.prepareToPlay (rate, 256); q.buildTables(); auto& a = r.p.looper.loops[2]; auto& b = q.looper.loops[2]; float worst = 0; for (int k = 0; k < numParams; ++k) worst = juce::jmax (worst, std::abs (toNorm (specs[k], r.p.value (k)) - toNorm (specs[k], q.value (k))));
            r.p.buildTables(); check (worst < 0.002f && b.state == loopReady && std::abs (b.len / rate - a.len / SR) < 0.001 && b.beats == a.beats && std::abs (q.loopNote[2] - r.p.loopNote[2]) < 0.05f && q.looper.loops[0].state == loopEmpty, "project reopened at " + juce::String (rate, 0) + " Hz: loop, note and settings are back (" + juce::String (m.getSize() / 1024) + " KB, " + juce::String (first, 0) + " ms, then " + juce::String (again, 1) + " ms)");
        }
        r.p.loadFactoryPreset (3); check (r.p.looper.loops[2].state == loopReady && r.p.value (key) == 3 && r.p.value (rec_len) == 1 && r.p.value (pitch) == 7, "a preset changes the sound and keeps loops, key and recording settings");
        const auto f = out.getChildFile ("mine.phenomvoice"); check (r.p.savePreset (f) && (r.p.setValue (pitch, 0), r.p.loadPreset (f)) && r.p.value (pitch) == 7 && r.p.presetName == "mine", "own preset saved and loaded");
        const auto w = out.getChildFile ("loop.wav"); check (r.p.exportLoop (2, w), "loop written as WAV"); juce::String e; check (r.p.importLoop (0, w, e) && r.p.looper.loops[0].state == loopReady, "and loaded into another loop"); r.p.buildTables(); check (std::abs (r.p.loopNote[0] - r.p.loopNote[2]) < 0.1f, "at the same pitch"); check (! r.p.importLoop (1, out.getChildFile ("nothing.wav"), e) && e.isNotEmpty(), "missing file refused: " + e);
        // Press everything at random while audio runs on another thread.
        Rig z; std::atomic<bool> done { false }, ok { true }; std::thread audio ([&] { juce::Random q (4); while (! done) { juce::AudioBuffer<float> b (2, 1 + q.nextInt (900)); for (int i = 0; i < b.getNumSamples(); ++i) { b.setSample (0, i, q.nextFloat() * 0.4f - 0.2f); b.setSample (1, i, 0); } juce::MidiBuffer mm; if (q.nextInt (6) == 0) mm.addEvent (juce::MidiMessage::noteOn (1, 30 + q.nextInt (60), 0.7f), 0); if (q.nextInt (6) == 0) mm.addEvent (juce::MidiMessage::noteOff (1, 30 + q.nextInt (60)), 0); z.p.processBlock (b, mm); for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (0, i)) || std::abs (b.getSample (0, i)) > 1) ok = false; juce::Thread::sleep (1); } });
        juce::Random q (8); for (int i = 0; i < 6000; ++i) { const int a = q.nextInt (12), k = q.nextInt (4); if (a < 3) z.press (k); else if (a == 3) z.p.undoLoop (k); else if (a == 4 && q.nextInt (4) == 0) z.p.clearLoop (k); else if (a == 5) z.p.loadFactoryPreset (q.nextInt ((int) factoryPresets.size())); else if (a == 6 && q.nextInt (20) == 0) z.p.setStateInformation (m.getData(), (int) m.getSize()); else if (a == 7 && q.nextInt (10) == 0) { juce::MemoryBlock mm; z.p.getStateInformation (mm); } else { const int p = q.nextInt (numParams); if (p != in_gain) z.p.setValue (p, fromNorm (specs[p], q.nextFloat())); } juce::Thread::sleep (3); }
        done = true; audio.join(); check (ok, "6000 random actions while audio runs");
    }

    if (what == "presets")
        for (int i = 0; i < (int) factoryPresets.size(); ++i)
        {
            Rig r; r.p.loadFactoryPreset (i); const juce::String cat (factoryPresets[(size_t) i].category); const bool keys = cat == "Synth" || cat == "Talk"; r.p.setValue (hear, cat == "Synth" ? 0.0f : 1.0f); r.p.setValue (rec_len, 0); r.press (0); r.run (speech); r.press (0); r.run (r.silence (0.1)); r.p.setValue (l1_play, 0); r.p.buildTables();
            juce::MidiBuffer m; if (keys) for (int n : { 48, 55, 60 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); auto y = r.run (cat == "Synth" ? r.silence (3) : speech, {}, m); float most = 0; for (float v : y) most = juce::jmax (most, std::abs (v));
            check (finite (y) && (dB (rms (y, 0, 3)) > -34 || dB (most) > -12) && most < 1 && r.p.badSettings == 0, (cat + ": " + factoryPresets[(size_t) i].name).paddedRight (' ', 30) + " peak " + juce::String (dB (most), 1) + ", rms " + juce::String (dB (rms (y, 0, 3)), 1) + " dB" + (r.p.badSettings ? "  BAD SETTINGS" : "")); save (y, out.getChildFile (juce::String (factoryPresets[(size_t) i].name).replaceCharacter (' ', '_') + ".wav"));
        }
#ifndef NO_EDITOR
    if (what == "shot")
    {
        Rig r; r.p.loadFactoryPreset (17); r.p.setValue (hear, 1); r.p.setValue (key, 9); r.p.setValue (scale, 2); r.p.setValue (rec_len, 1); r.p.setValue (rec_start, 1); std::unique_ptr<juce::AudioProcessorEditor> e (r.p.createEditor());
        auto shot = [&] (int view, const char* name) { r.p.buildTables(); const auto im = drawEditor (*e, view); auto f = out.getChildFile (name); f.deleteFile(); juce::FileOutputStream o (f); check (juce::PNGImageFormat().writeImageToStream (im, o), name); };
        r.p.setValue (hear, 0); shot (0, "shot_empty.png"); r.p.setValue (hear, 1);
        auto s = speech; while (s.size() < 100000) s.insert (s.end(), speech.begin(), speech.end()); s.resize (100000); r.press (0); r.run (s); r.press (1); r.run (vowel (220, 2.1, 0.4f, 5)); r.p.setValue (tune2, 10); r.press (2); r.p.setValue (l1_from, 0.12f); r.p.setValue (l1_to, 0.7f);
        juce::MidiBuffer m; for (int n : { 57, 60, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); auto half = s; half.resize (50000); r.run (half, {}, m); shot (0, "shot_main.png"); shot (1, "shot_presets.png");
    }
#endif
    std::cout << (failures ? juce::String (failures) + " FAILED\n" : juce::String ("all passed\n")); return failures ? 1 : 0;
}
