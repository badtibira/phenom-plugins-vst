// Offline checks. Usage: metal_test <notes|sound|riff|state|presets|shot> [output folder]
#include "Processor.h"
#include <chrono>
#include <iostream>
#include <thread>
#include <set>
using namespace pm;
namespace pm { juce::Image drawEditor (juce::AudioProcessorEditor&); }

static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl; }
static float dB (double x) { return juce::Decibels::gainToDecibels ((float) x); }
using Audio = std::vector<float>;
constexpr double SR = 48000;
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

struct Host : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 }); return i; }
};
struct Event { double at; int note; float velocity; };
// Runs the plugin like a host would, and lines the output up again as FL Studio does.
struct Rig
{
    Processor p; Host h; int block; double rate; Audio right;
    explicit Rig (bool keys, int b = 256, double r = SR, bool isLive = false) : p (keys), block (b), rate (r) { p.setPlayHead (&h); p.setValue (live, isLive); p.setRateAndBufferSizeDetails (r, b); p.prepareToPlay (r, b); }
    ~Rig() { p.setPlayHead (nullptr); }
    Audio run (Audio in, const std::vector<Event>& notes = {}, bool align = true)
    {
        const int late = align ? p.getLatencySamples() : 0; in.resize (in.size() + (size_t) late, 0.0f); Audio out (in.size()); right.assign (in.size(), 0);
        for (int i = 0; i < (int) in.size(); i += block)
        {
            const int n = juce::jmin (block, (int) in.size() - i); juce::AudioBuffer<float> b (2, n); if (p.instrument) b.clear(); else for (int c = 0; c < 2; ++c) std::copy_n (in.data() + i, n, b.getWritePointer (c));
            juce::MidiBuffer m; for (auto& e : notes) { const int at = (int) (e.at * rate); if (at >= i && at < i + n) m.addEvent (e.velocity > 0 ? juce::MidiMessage::noteOn (1, e.note, e.velocity) : juce::MidiMessage::noteOff (1, e.note), at - i); }
            p.processBlock (b, m); std::copy_n (b.getReadPointer (0), n, out.begin() + i); std::copy_n (b.getReadPointer (1), n, right.begin() + i); if (h.playing) h.ppq += n * h.bpm / 60 / rate;
        }
        out.erase (out.begin(), out.begin() + late); right.erase (right.begin(), right.begin() + late); return out;
    }
    void only (int source) { for (int s : { (int) chords, (int) wave, (int) bass }) p.setValue (s, s == source ? 0.8f : 0.0f); p.setValue (rev_mix, 0); }
};
static double hz (double note) { return 440 * std::exp2 ((note - 69) / 12); }
// A synth playing notes: a saw through a soft filter with a quick attack and a fall.
static void tone (Audio& x, std::initializer_list<double> notes, double at, double length, float gain = 0.25f, double fall = 1.5, double rate = SR)
{
    if (x.size() < (size_t) ((at + length + 0.2) * rate)) x.resize ((size_t) ((at + length + 0.2) * rate), 0.0f);
    for (double n : notes) { double ph = 0.1 * n, f = hz (n) / rate; float lp = 0; const int a = (int) (at * rate), len = (int) (length * rate); for (int i = 0; i < len; ++i) { ph += f; ph -= std::floor (ph); lp += ((float) (2 * ph - 1) - lp) * 0.2f; const double t = i / rate; x[(size_t) (a + i)] += lp * gain * (float) (juce::jmin (1.0, t / 0.004) * std::exp (-t / fall) * juce::jmin (1.0, (len - i) / (0.01 * rate))); } }
}
static double rms (const Audio& x, double a, double b, double rate = SR) { double s = 0; int n = 0; for (int i = (int) (a * rate); i < (int) (b * rate) && i < (int) x.size(); ++i, ++n) s += x[(size_t) i] * x[(size_t) i]; return n ? std::sqrt (s / n) : 0; }
static bool fine (const Audio& x) { for (float v : x) if (! std::isfinite (v) || std::abs (v) > 1) return false; return true; }
static double power (const Audio& x, double a, double b, double f, double rate = SR) { const int s = (int) (a * rate), n = juce::jmin ((int) (b * rate), (int) x.size()) - s; double re = 0, im = 0; for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / n), q = 6.283185307 * f * i / rate; re += x[(size_t) (s + i)] * w * std::cos (q); im += x[(size_t) (s + i)] * w * std::sin (q); } return std::sqrt (re * re + im * im) / n * 4; }
// The lowest note that is really sounding: the first strong peak from the bottom.
static int lowNote (const Audio& x, double a, double b, int from = 28, int to = 60, double rate = SR) { std::vector<double> v; double most = 0; for (int n = from - 1; n <= to + 1; ++n) { v.push_back (power (x, a, b, hz (n), rate)); most = juce::jmax (most, v.back()); } for (int i = 1; i + 1 < (int) v.size(); ++i) if (v[(size_t) i] > most * 0.28 && v[(size_t) i] >= v[(size_t) i - 1] && v[(size_t) i] >= v[(size_t) i + 1]) return from - 1 + i; return -1; }
static double onset (const Audio& x, double after, double level) { for (int i = (int) (after * SR); i < (int) x.size(); ++i) if (std::abs (x[(size_t) i]) > level) return i / SR; return -1; }
static void save (const Audio& l, const Audio& r, juce::File f) { f.deleteFile(); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), SR, 2, 16, {}, 0)); const float* d[2] = { l.data(), r.data() }; w->writeFromFloatArrays (d, 2, (int) l.size()); }
static Audio drums (double bars) { Audio x ((size_t) (bars * 2 * SR), 0.0f); juce::Random q (5); for (int s = 0; s < bars * 8; ++s) { const int a = (int) (s * 0.25 * SR); const bool snare = s % 4 == 2, kick = s % 4 == 0 || s % 8 == 5; for (int i = 0; i < 9000 && a + i < (int) x.size(); ++i) { const double t = i / SR; float v = (q.nextFloat() - 0.5f) * 0.25f * (float) std::exp (-t * 90); if (kick) v += 0.7f * (float) (std::sin (6.2832 * (50 * t + 5 * (1 - std::exp (-t * 30)))) * std::exp (-t * 12)); if (snare) v += (q.nextFloat() - 0.5f) * 0.9f * (float) std::exp (-t * 18); x[(size_t) (a + i)] += v; } } return x; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String what (argc > 1 ? argv[1] : "notes"); const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "out")); out.createDirectory();

    if (what == "notes")
    {
        // Single notes, chords and lines go in; the right low chord must come out, on time.
        struct Case { const char* name; std::initializer_list<double> notes; int root; }; const Case cases[] = { { "bass E", { 28 }, 4 }, { "low A", { 33 }, 9 }, { "C3", { 48 }, 0 }, { "F#4", { 66 }, 6 }, { "B5", { 83 }, 11 }, { "slightly flat G", { 54.75 }, 7 },
            { "C major", { 48, 52, 55 }, 0 }, { "A minor", { 57, 60, 64 }, 9 }, { "D minor", { 50, 53, 57 }, 2 }, { "F minor low", { 41, 44, 48 }, 5 }, { "E power chord", { 40, 47, 52 }, 4 }, { "G major, B on top", { 55, 62, 67, 71 }, 7 }, { "Bb major 7", { 46, 50, 53, 57 }, 10 }, { "C# minor 7", { 49, 52, 56, 59 }, 1 }, { "F# minor", { 54, 57, 61 }, 6 } };
        for (int isLive = 0; isLive < 2; ++isLive) for (auto& c : cases)
        {
            Rig r (false, 256, SR, isLive); r.only (chords); Audio x; tone (x, c.notes, 0.5, 1.2); auto y = r.run (x); const int n = lowNote (y, 0.75, 1.6, 34, 49), root = r.p.engine.show.root; const double t = onset (y, 0.2, 0.02);
            check (fine (y) && root % 12 == c.root && (n == root || (n == root - 12 && power (y, 0.75, 1.6, hz (root)) > power (y, 0.75, 1.6, hz (n)))) && std::abs (t - 0.5) < 0.012 && rms (y, 0, 0.49) < 1e-4, juce::String (isLive ? "live, " : "") + c.name + ": plays " + noteName (root) + ", heard " + noteName (n) + ", " + juce::String ((t - 0.5) * 1000, 1) + " ms after the note");
        }
        {
            // A line of different notes: each chord must match its own note, not the one before.
            const int line[] = { 48, 51, 53, 55, 50, 58, 57, 49, 60, 54 }; for (double gap : { 0.5, 0.25, 0.14 }) { Rig r (false); r.only (chords); r.p.setValue (gate, 0.7f); Audio x; for (int i = 0; i < 10; ++i) tone (x, { (double) line[i] }, 0.3 + i * gap, gap * 0.85); auto y = r.run (x); int right = 0; juce::String s; for (int i = 0; i < 10; ++i) { const int n = lowNote (y, 0.3 + i * gap + 0.015, 0.3 + (i + 0.8) * gap, 34, 49); right += n % 12 == line[i] % 12; s << noteNames[n % 12] << " "; } check (right >= (gap < 0.2 ? 9 : 10), "ten notes, " + juce::String (gap * 1000, 0) + " ms apart: " + juce::String (right) + " right, " + s); }
            Rig r (false); r.only (chords); Audio x; const std::initializer_list<double> prog[] = { { 57, 60, 64 }, { 53, 57, 60 }, { 48, 52, 55 }, { 55, 59, 62 } }; const int want[] = { 9, 5, 0, 7 }; for (int i = 0; i < 4; ++i) tone (x, prog[i], 0.3 + i, 1.0, 0.2f, 30); auto y = r.run (x); int right = 0; juce::String s; for (int i = 0; i < 4; ++i) { const int n = lowNote (y, 0.45 + i, 1.2 + i, 34, 49); right += n % 12 == want[i]; s << noteNames[n % 12] << " "; } check (right == 4, "a pad's chord changes, Am F C G: " + s);
        }
        { Rig r (false); auto y = r.run (Audio (96000, 0.0f)); check (rms (y, 0, 2) < 1e-6, "silence in, silence out"); juce::Random q; Audio hiss (96000); for (auto& v : hiss) v = q.nextFloat() * 0.001f; y = r.run (hiss); check (rms (y, 0.2, 2) < 0.003, "faint hiss does not set it off, " + juce::String (dB (rms (y, 0.2, 2)), 0) + " dB, hits " + juce::String (r.p.engine.show.strikes.load())); }
        { Rig r (false); juce::Random q; Audio x (96000 * 2); for (auto& v : x) v = (q.nextFloat() - 0.5f) * 0.3f; r.run (x); check (r.p.engine.show.strikes <= 4, "four seconds of loud noise: " + juce::String (r.p.engine.show.strikes.load()) + " hits"); }
        { Rig r (false); r.only (chords); Audio x; tone (x, { 48 }, 0.2, 0.1); tone (x, { 48 }, 1.2, 1.0); auto y = r.run (x); check (rms (y, 0.42, 1.1) < 0.002 && rms (y, 1.4, 2) > 0.03, "a short note gives a short chord: tail " + juce::String (dB (rms (y, 0.42, 1.1)), 0) + " dB, long one " + juce::String (dB (rms (y, 1.4, 2)), 0) + " dB"); }
        { Rig r (false); r.p.setValue (rhythm, rhythmFollow); auto x = drums (2); auto y = r.run (x); int hits = 0; for (int s = 0; s < 16; ++s) hits += rms (y, s * 0.25 + 0.005, s * 0.25 + 0.06) > 0.02; check (fine (y) && hits >= 9, "a drum loop is turned into a riff: sound on " + juce::String (hits) + " of 16 eighths"); save (y, r.right, out.getChildFile ("drums.wav")); }
        for (int block : { 1, 17, 64, 480, 2048 }) { Rig r (false, block); r.only (chords); Audio x; tone (x, { 57 }, 0.5, 0.6); auto y = r.run (x); check (std::abs (onset (y, 0.2, 0.02) - 0.5) < 0.012 && lowNote (y, 0.6, 1.0, 34, 49) == 45, "blocks of " + juce::String (block)); }
        for (double rate : { 44100.0, 96000.0, 192000.0 }) { Rig r (false, 512, rate); r.only (chords); Audio x; tone (x, { 57 }, 0.3, 0.7, 0.25f, 1.5, rate); auto y = r.run (x); check (lowNote (y, 0.4, 0.9, 34, 49, rate) == 45 && fine (y), "at " + juce::String (rate, 0) + " Hz"); }
    }

    if (what == "sound")
    {
        const char* const from[] = { "chords", "wave", "bass" }; int k = 0;
        for (int s : { (int) chords, (int) wave, (int) bass }) for (int keys = 0; keys < 2; ++keys)
        {
            Rig r (keys); r.only (s); r.p.setValue (tuning, 2); r.p.setValue (scale, 0); Audio x; tone (x, { 48 }, 0.2, 1.5); auto y = keys ? r.run (Audio (96000, 0.0f), { { 0.2, 48, 0.8f }, { 1.7, 48, 0 } }) : r.run (x); const double f = hz (36); juce::String t; for (double q : { 0.5, 1.0, 1.498, 2.0, 2.996, 4.0, 8.0 }) t << " " << juce::String (dB (power (y, 0.5, 1.5, f * q)), 0);
            check (fine (y) && rms (y, 0.3, 1.5) > 0.03 && rms (y, 1.95, 2.0) < 0.004, juce::String (from[k]) + (keys ? " from keys: " : " from sound: ") + juce::String (dB (rms (y, 0.3, 1.5)), 1) + " dB; half, root, fifth, octave, 12th, 2 oct, 3 oct:" + t); if (keys) ++k; save (y, r.right, out.getChildFile (juce::String (from[k - (keys ? 1 : 0)]) + (keys ? "_keys.wav" : "_sound.wav")));
        }
        // The top amp setting must not whistle: energy between the overtones stays far below them.
        { Rig r (true); r.only (chords); r.p.setValue (chord, 0); r.p.setValue (gain, 1); r.p.setValue (cab, 3); r.p.setValue (wide, 1); r.p.setValue (ring, 1); auto y = r.run (Audio (120000, 0.0f), { { 0.1, 59, 1 } }); double on = 0, off = 0; const double f0 = hz (47); double best = f0, most = 0; for (double c = -8; c <= 8; c += 0.25) { const double p = power (y, 0.8, 2.3, f0 * 8 * std::exp2 (c / 1200)); if (p > most) { most = p; best = f0 * std::exp2 (c / 1200); } } for (int h = 2; h < 40; ++h) { on = juce::jmax (on, power (y, 0.8, 2.3, best * h)); off = juce::jmax (off, power (y, 0.8, 2.3, best * (h + 0.5))); } check (dB (off / on) < -38 && std::abs (1200 * std::log2 (best / f0)) < 7, "full gain stays clean between overtones: " + juce::String (dB (off / on), 0) + " dB, tuning " + juce::String (1200 * std::log2 (best / f0), 1) + " ct"); }
        // Each kind of hit
        for (int h = hitChug; h < numHits; ++h) { Rig r (true); r.p.setValue (rhythm, rhythmRiff); r.p.setValue (rev_mix, 0); r.p.setRiff ("1/4 O . x ."); r.p.setValue (s2_hit, (float) h); auto y = r.run (Audio (96000 * 2, 0.0f), { { 0, 48, 1 }, { 1.99, 48, 0 } }); check (fine (y) && rms (y, 0.5, 0.6) > 0.02, choicesFor (s1_hit)[h] + ": first tenth " + juce::String (dB (rms (y, 0.505, 0.6)), 0) + " dB, end of the step " + juce::String (dB (rms (y, 0.9, 0.99)), 0) + " dB, next rest " ); save (y, r.right, out.getChildFile ("hit_" + choicesFor (s1_hit)[h] + ".wav")); }
        for (int a = 0; a < 5; ++a) for (float g : { 0.1f, 0.65f, 1.0f }) { Rig r (true); r.only (chords); r.p.setValue (amp, (float) a); r.p.setValue (gain, g); auto y = r.run (Audio (72000, 0.0f), { { 0.1, 45, 0.9f } }); check (fine (y) && rms (y, 0.15, 1) > 0.02 && rms (y, 0.15, 1) < 0.35, choicesFor (amp)[a] + " at gain " + juce::String (g, 2) + ": " + juce::String (dB (rms (y, 0.15, 1)), 1) + " dB"); }
        { Rig r (false); r.p.loadFactoryPreset (0); r.p.setValue (wah, 1); r.p.setValue (flange, 1); r.p.setValue (radio, 1); r.p.setValue (creep, 1); r.p.setValue (dry, 1); r.p.setValue (dly_mix, 1); auto x = drums (4); tone (x, { 48, 52, 55 }, 0, 7.9); const auto t0 = std::chrono::steady_clock::now(); auto y = r.run (x); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 8; check (cpu < 0.35 && fine (y), "everything on uses " + juce::String (cpu * 100, 1) + "% of one core"); }
    }

    if (what == "riff")
    {
        for (int isLive = 0; isLive < 2; ++isLive)
        {
            Rig r (false, 333, SR, isLive); r.h.playing = true; r.only (chords); r.p.setValue (rhythm, rhythmRiff); r.p.setRiff ("1/16 x . . . x . . . . . x . . . . ."); r.p.setValue (gate, 0.8f); r.p.setValue (mute, 0.9f); Audio x; tone (x, { 57, 60, 64 }, 0, 3.9, 0.2f, 60); auto y = r.run (x); juce::String s; double worst = 0;
            for (double at : { 2.0, 2.5, 3.25 }) { const double t = onset (y, at - 0.03, 0.03) - at; worst = juce::jmax (worst, std::abs (t)); s << juce::String (t * 1000, 1) << " "; } check (worst < 0.006 && rms (y, 2.36, 2.49) < 0.01, juce::String (isLive ? "live: " : "") + "steps land on the beat, off by " + s + "ms; quiet between them, " + juce::String (dB (rms (y, 2.36, 2.49)), 0) + " dB"); if (! isLive) check (r.p.engine.show.root % 12 == 9 && rms (r.run (Audio (96000, 0.0f)), 0.8, 2) < 0.003, "it follows the chord and stops when the sound stops");
        }
        { Rig r (true); r.only (chords); r.p.setValue (rhythm, rhythmRiff); r.p.setValue (chord, 0); r.p.setRiff ("1/8 O - O3 - O-2 - O12 -"); r.p.setValue (tuning, 2); auto y = r.run (Audio (96000 * 2, 0.0f), { { 0.1, 50, 1 } }); juce::String s; const int want[] = { 38, 41, 36, 50 }; int ok = 0; for (int i = 0; i < 4; ++i) { const int n = lowNote (y, 0.2 + i * 0.5, 0.55 + i * 0.5, 34, 52); ok += n == want[i]; s << noteName (n) << " " << juce::String (dB (power (y, 0.2 + i * 0.5, 0.55 + i * 0.5, hz (n - 12))), 0) << " "; } check (ok == 4, "D with +3, -2 and +12 steps: " + s); check (std::abs (onset (y, 0, 0.03) - 0.1) < 0.008, "with the song stopped the riff starts with the key"); }
        { Rig r (true); r.h.playing = true; r.only (chords); r.p.setValue (rhythm, rhythmRiff); r.p.setRiff ("1/8 O - O1 - O2 - O4 -"); r.p.setValue (key, 9); r.p.setValue (scale, 4); r.p.setValue (tuning, 5); r.run (Audio (96000, 0.0f), { { 0, 45, 1 } }); auto y = r.run (Audio (96000, 0.0f)); juce::String s; bool ok = true; for (int i = 0; i < 4; ++i) { const int n = lowNote (y, 0.05 + i * 0.5, 0.45 + i * 0.5, 30, 48); ok = ok && (r.p.mask() >> (n % 12) & 1); s << noteName (n) << " "; } check (ok, "A Phrygian keeps steps in key: " + s); }
        { Rig r (false); r.p.setValue (rhythm, rhythmAlways); r.h.playing = false; check (rms (r.run (Audio (96000, 0.0f)), 0, 2) < 1e-5, "Riff always is silent while the song is stopped"); r.h.playing = true; check (rms (r.run (Audio (96000, 0.0f)), 0.2, 2) > 0.03, "and plays when it runs"); }
        { Rig r (true); r.only (chords); r.p.setValue (chord, (float) numChords - 1); r.p.setValue (tuning, 2); auto y = r.run (Audio (72000, 0.0f), { { 0.1, 48, 1 }, { 0.105, 55, 1 }, { 0.11, 58, 1 } }); auto& s = r.p.engine.show; check (s.root == 36 && s.count == 3 && s.notes[1] == 7 && s.notes[2] == 10 && rms (y, 0.2, 1) > 0.03, "Keys I hold: C G A# becomes that chord"); }
        { Rig r (true); r.only (chords); auto y = r.run (Audio (96000, 0.0f), { { 0.1, 48, 0.2f }, { 1.0, 48, 0 }, { 1.1, 48, 0.9f } }); check (rms (y, 0.5, 0.9) < rms (y, 1.4, 1.8) * 0.25, "a soft key chugs, a hard key rings"); }
        { Rig r (true); auto y = r.run (Audio (96000 * 2, 0.0f), { { 0.1, 48, 1 }, { 0.5, 52, 1 }, { 0.9, 52, 0 }, { 1.4, 48, 0 } }); check (rms (y, 1.0, 1.3) > 0.03 && rms (y, 2.6, 4) < 0.002, "letting go of every key ends the sound"); }
        {
            Rig r (false, 256); r.h.playing = true; r.p.setValue (rhythm, rhythmRiff); r.p.setValue (pm::take, 1); Audio x; tone (x, { 45 }, 0, 9.7, 0.25f, 60); r.run (x, {}, false); juce::String e; const auto f = out.getChildFile ("take.wav"); check (r.p.saveTake (f, e), "the last bars are saved " + e); juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> w (m.createReaderFor (f)); check (w != nullptr && std::abs ((double) w->lengthInSamples - 192000) <= 2, "two bars at 120 BPM: " + juce::String (w != nullptr ? (int) w->lengthInSamples : 0) + " samples"); juce::AudioBuffer<float> b (2, 192000); w->read (&b, 0, 192000, 0, true, true); check (b.getMagnitude (0, 2000) > 0.03f, "and they start on the downbeat");
            const auto g = out.getChildFile ("table.wav"); const auto t0 = std::chrono::steady_clock::now(); check (r.p.saveWavetable (g), "wavetable written in " + juce::String (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), 2) + " s"); std::unique_ptr<juce::AudioFormatReader> q (m.createReaderFor (g)); check (q != nullptr && q->lengthInSamples % 2048 == 0 && q->lengthInSamples > 2048 * 8, juce::String (q != nullptr ? (int) (q->lengthInSamples / 2048) : 0) + " waves");
            Rig z (false); check (! z.p.saveTake (out.getChildFile ("none.wav"), e), "an empty take is refused: " + e);
        }
    }

    if (what == "link")
    {
        // On a mixer track the song picks the chord and the sound picks the moment.
        Rig r (false); r.p.loadFactoryPreset (0); r.p.setValue (rhythm, 0); r.p.setValue (scale, 0); r.p.link.setFollow (phenom::followRoots); Audio in ((size_t) (SR * 2), 0.0f); for (int h = 0; h < 4; ++h) for (int i = 0; i < 9600; ++i) in[(size_t) (h * 24000 + i)] = 0.6f * std::exp (-(float) i / 3000) * std::sin (6.2831853f * 220 * (float) i / (float) SR);
        auto roots = [&] (int note) { std::set<int> heard; for (int at = 0; at < (int) in.size(); at += 256) { const int n = juce::jmin (256, (int) in.size() - at); juce::AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) std::copy_n (in.data() + at, n, b.getWritePointer (c)); juce::MidiBuffer m; if (at == 0 && note >= 0) m.addEvent (juce::MidiMessage::noteOn (phenom::Link::channel, note, 0.8f), 0); r.p.processBlock (b, m); if (at > 4096 * 3) heard.insert (r.p.engine.show.root % 12); } return heard; };
        const int before = r.p.engine.show.strikes; auto a = roots (41); const int hits = r.p.engine.show.strikes - before; check (a.size() == 1 && *a.begin() == 5, "an A in the sound plays the song's F"); check (hits >= 4 && hits <= 5, "one chord for every hit: " + juce::String (hits)); auto b = roots (38); check (b.size() == 1 && *b.begin() == 2, "and D when the song moves on");
        Rig other (true); phenom::Link eye (other.p, phenom::kindTables); check (r.p.shareWavetable() && eye.tables().size() == 1, "tone offered to Phenom Tables: " + eye.tables().joinIntoString (", ")); r.p.link.onKey (0, 0xab5, 1 << 10); check (r.p.mask() == (0xab5 | 1 << 10), "a borrowed chord keeps its root");
    }
    if (what == "state")
    {
        Rig r (false); juce::Random q (3); for (int p = 0; p < numParams; ++p) r.p.setValue (p, fromNorm (specs[p], q.nextFloat())); r.p.setValue (live, 0); r.p.presetName = "Mine"; juce::MemoryBlock m; r.p.getStateInformation (m); Processor o (false); o.setStateInformation (m.getData(), (int) m.getSize()); float worst = 0; for (int p = 0; p < numParams; ++p) worst = juce::jmax (worst, std::abs (toNorm (specs[p], r.p.value (p)) - toNorm (specs[p], o.value (p)))); check (worst < 0.002f && o.presetName == "Mine", "a saved project reopens the same");
        r.p.setValue (tuning, 4); r.p.setValue (key, 3); r.p.loadFactoryPreset (9); check (r.p.value (tuning) == 4 && r.p.value (key) == 3 && r.p.value (rhythm) == rhythmRiff, "presets keep the tuning and key"); const auto f = out.getChildFile ("mine.phenommetal"); check (r.p.savePreset (f) && (r.p.setValue (gain, 0), r.p.loadPreset (f)) && std::abs (r.p.value (gain) - 0.75f) < 0.001f, "own preset saved and loaded"); check (! r.p.loadPreset (out.getChildFile ("nothing")), "a missing preset is refused");
        { Rig l (false); const int a = l.p.getLatencySamples(); l.p.setValue (live, 1); pump (300); const int b = l.p.getLatencySamples(); l.p.setValue (live, 0); pump (300); check (a > 4000 && b == 0 && l.p.getLatencySamples() == a, "Live tells the host there is no delay: " + juce::String (a) + ", " + juce::String (b)); }
        for (int keys = 0; keys < 2; ++keys)
        {
            Rig z (keys); std::atomic<bool> done { false }, ok { true }; std::thread audio ([&] { juce::Random n (4); while (! done) { const int size = 1 + n.nextInt (900); juce::AudioBuffer<float> b (2, size); const float g = n.nextInt (3) * 0.4f; for (int i = 0; i < size; ++i) { b.setSample (0, i, (n.nextFloat() - 0.5f) * g); b.setSample (1, i, 0); } juce::MidiBuffer mm; if (n.nextInt (4) == 0) mm.addEvent (juce::MidiMessage::noteOn (1, 30 + n.nextInt (60), 0.7f), 0); if (n.nextInt (4) == 0) mm.addEvent (juce::MidiMessage::noteOff (1, 30 + n.nextInt (60)), 0); if (n.nextInt (50) == 0) { z.h.playing = ! z.h.playing; z.h.ppq = n.nextDouble() * 60 - 4; z.h.bpm = 40 + n.nextInt (200); } z.p.processBlock (b, mm); z.h.ppq += size * z.h.bpm / 60 / SR; for (int c = 0; c < 2; ++c) for (int i = 0; i < size; ++i) if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > 1) ok = false; juce::Thread::sleep (1); } });
            for (int i = 0; i < 2500; ++i) { const int a = q.nextInt (14); if (a == 0) z.p.loadFactoryPreset (q.nextInt ((int) factoryPresets.size())); else if (a == 1) z.p.randomRiff(); else if (a == 2 && q.nextInt (20) == 0) z.p.setStateInformation (m.getData(), (int) m.getSize()); else if (a == 3 && q.nextInt (20) == 0) { juce::String e; z.p.saveTake (out.getChildFile ("random.wav"), e); } else { const int p = q.nextInt (numParams); z.p.setValue (p, fromNorm (specs[p], q.nextFloat())); } if (i % 40 == 0) pump (5); juce::Thread::sleep (2); }
            done = true; audio.join(); check (ok, juce::String (keys ? "instrument" : "effect") + ": 2500 random actions while audio runs");
        }
        check (o.badSettings == 0, "riffs all read"); { Processor p (true); for (auto& x : riffs) p.setRiff (x.text); check (p.badSettings == 0, juce::String ((int) riffs.size()) + " riffs make sense"); }
    }

    if (what == "presets")
        for (int i = 0; i < (int) factoryPresets.size(); ++i) for (int keys = 0; keys < 2; ++keys)
        {
            Rig r (keys); r.p.loadFactoryPreset (i); r.h.playing = true; r.h.bpm = 100; Audio x; const double beat = 0.6; const int line[] = { 45, 45, 48, 43 }; for (int b = 0; b < 8; ++b) tone (x, { (double) line[b / 2], (double) line[b / 2] + 3 + (b / 2 > 1), (double) line[b / 2] + 7 }, b * beat, beat * 0.9, 0.2f); std::vector<Event> e; for (int b = 0; b < 4; ++b) { e.push_back ({ b * 2 * beat, line[b] + 12, 0.9f }); e.push_back ({ (b * 2 + 1.95) * beat, line[b] + 12, 0 }); }
            if (i == 0) save (x, x, out.getChildFile ("before.wav")); auto y = keys ? r.run (Audio (x.size(), 0.0f), e) : r.run (x); float most = 0; for (float v : y) most = juce::jmax (most, std::abs (v)); const double level = dB (rms (y, 0, 4.7)); check (fine (y) && level > -24 && level < -8 && r.p.badSettings == 0, (juce::String (keys ? "keys: " : "sound: ") + factoryPresets[(size_t) i].name).paddedRight (' ', 28) + " peak " + juce::String (dB (most), 1) + ", rms " + juce::String (level, 1) + (r.p.badSettings ? " BAD SETTINGS" : "")); save (y, r.right, out.getChildFile (juce::String (factoryPresets[(size_t) i].name).replaceCharacter (' ', '_') + (keys ? "_keys.wav" : ".wav")));
        }

    if (what == "shot") for (int keys = 0; keys < 2; ++keys)
    {
        Rig r (keys); std::unique_ptr<juce::AudioProcessorEditor> e (r.p.createEditor()); auto shot = [&] (const char* name) { const auto im = drawEditor (*e); auto f = out.getChildFile (name); f.deleteFile(); juce::FileOutputStream o (f); check (juce::PNGImageFormat().writeImageToStream (im, o), name); };
        if (! keys) { shot ("empty.png"); r.p.loadFactoryPreset (13); r.p.setValue (key, 9); r.p.setValue (scale, 2); r.h.playing = true; Audio x; tone (x, { 57, 60, 64 }, 0, 2.62, 0.2f, 20); x.resize ((size_t) (2.6 * SR)); r.run (x, {}, false); shot ("main.png"); } else { r.run (Audio (40000, 0.0f), { { 0.1, 55, 0.9f } }); shot ("keys.png"); }
    }
    std::cout << (failures ? juce::String (failures) + " FAILED\n" : juce::String ("all passed\n")); return failures ? 1 : 0;
}
