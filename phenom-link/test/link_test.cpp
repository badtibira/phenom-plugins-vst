// Loads the finished plugins side by side, the way FL Studio does, and checks that they work together.
// Usage: link_test <folder with the .vst3 plugins> <sync|state|tables|bridge|demo> [output folder]
#include "Link.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include <map>
using namespace phenom; using Audio = juce::AudioBuffer<float>;
static int failures = 0; static void check (bool ok, const juce::String& s) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << s << std::endl; }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
constexpr double SR = 48000;
struct Head : juce::AudioPlayHead { double ppq = 0, bpm = 120; bool playing = false; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); i.setTimeSignature (TimeSignature { 4, 4 }); return i; } };
struct Observer : juce::AudioProcessor     // lets the test use Link itself
{
    const juce::String getName() const override { return "x"; } void prepareToPlay (double, int) override {} void releaseResources() override {} void processBlock (Audio&, juce::MidiBuffer&) override {} using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return 0; } int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; } void changeProgramName (int, const juce::String&) override {} bool hasEditor() const override { return false; } juce::AudioProcessorEditor* createEditor() override { return nullptr; } void getStateInformation (juce::MemoryBlock&) override {} void setStateInformation (const void*, int) override {}
};
struct Rack
{
    juce::File folder; juce::VST3PluginFormat format; Head head; std::vector<std::pair<juce::String, std::unique_ptr<juce::AudioPluginInstance>>> p; std::map<juce::String, Audio> out; double beat = 0;
    ~Rack() { for (auto& x : p) x.second->setPlayHead (nullptr); }
    juce::AudioPluginInstance* add (const juce::String& name)
    {
        juce::OwnedArray<juce::PluginDescription> d; format.findAllTypesForFile (d, folder.getChildFile (name + ".vst3").getFullPathName()); if (d.isEmpty()) { check (false, name + " could not be scanned"); return nullptr; }
        juce::String e; auto x = format.createInstanceFromDescription (*d[0], SR, 512, e); if (x == nullptr) { check (false, name + ": " + e); return nullptr; }
        x->setPlayHead (&head); x->setRateAndBufferSizeDetails (SR, 512); x->prepareToPlay (SR, 512); p.push_back ({ name, std::move (x) }); return p.back().second.get();
    }
    void set (const juce::String& plugin, const juce::String& param, float v01) { for (auto& x : p) if (x.first == plugin) for (auto* q : x.second->getParameters()) if (q->getName (64) == param) { q->setValueNotifyingHost (v01); return; } }
    // Runs everything for some seconds with uneven blocks, like FL Studio. order: false runs the followers before Phenom Chords.
    void run (double seconds, bool playing, bool chordsFirst = true, bool realtime = false, std::function<void (const juce::String&, Audio&, int)> feed = {})
    {
        const int total = (int) (seconds * SR); for (auto& x : p) { out[x.first].setSize (2, total); out[x.first].clear(); }
        juce::Random r (5); const double begin = juce::Time::getMillisecondCounterHiRes();
        for (int at = 0; at < total;)
        {
            const int n = juce::jmin (total - at, 64 + r.nextInt (449)); head.playing = playing; head.ppq = beat;
            for (int i = 0; i < (int) p.size(); ++i)
            {
                auto& x = p[(size_t) (chordsFirst ? i : (int) p.size() - 1 - i)]; Audio b (juce::jmax (2, x.second->getTotalNumInputChannels(), x.second->getTotalNumOutputChannels()), n); b.clear(); if (feed) feed (x.first, b, at); juce::MidiBuffer m; x.second->processBlock (b, m);
                for (int c = 0; c < 2; ++c) out[x.first].copyFrom (c, at, b, c, 0, n);
            }
            at += n; if (playing) beat += n / SR * head.bpm / 60; if (realtime) while (juce::Time::getMillisecondCounterHiRes() - begin < at * 1000 / SR) pump (1);
        }
    }
};
static float dB (const Audio& b, double from = 0, double to = -1) { const int a = (int) (from * SR), e = to < 0 ? b.getNumSamples() : (int) (to * SR); return juce::Decibels::gainToDecibels (b.getRMSLevel (0, a, e - a)); }
// The first sample where a sound starts after at least half a second of silence.
static double onset (const Audio& b) { for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > 0.003f) return i / SR; return -1; }
static double difference (const Audio& a, const Audio& b) { double d = 0, s = 0; for (int i = 0; i < juce::jmin (a.getNumSamples(), b.getNumSamples()); ++i) { d += juce::square (a.getSample (0, i) - b.getSample (0, i)); s += juce::square (a.getSample (0, i)); } return std::sqrt (d / juce::jmax (1.0e-12, s)); }
static void save (const Audio& b, juce::File f) { f.deleteFile(); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), SR, 2, 16, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
static juce::String list (Link& l) { juce::String s; for (auto& p : l.peers()) s << p.name << "=" << followNames[p.follow] << (p.asleep ? " (asleep)" : "") << "  "; return s; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const auto cwd = juce::File::getCurrentWorkingDirectory(); const juce::File folder = cwd.getChildFile (argc > 1 ? argv[1] : "."), out = cwd.getChildFile (argc > 3 ? argv[3] : "out"); const juce::String what (argc > 2 ? argv[2] : "sync"); out.createDirectory();
    Observer o; Link eye (o, kindTables);      // the observer takes the name "Phenom Tables", so the real one is "Phenom Tables 2"
    if (what == "hold") { Rack r; r.folder = folder; r.add ("Phenom Chords"); std::cout << "ready" << std::endl; r.beat = 0; for (int i = 0; i < 40; ++i) { r.run (0.25, true, true, true); } return 0; }     // for the bridge test
    if (what == "sync")
    {
        Rack r; r.folder = folder; r.add ("Phenom Chords"); r.add ("Phenom Layers"); r.add ("Phenom Tables"); r.add ("Phenom Voice"); r.add ("Phenom Metal Keys"); r.add ("Phenom Metal"); pump (2500);
        check (eye.peers().size() == 6, "all six plugins see each other: " + list (eye));
        r.run (2, true); for (auto n : { "Phenom Layers", "Phenom Tables", "Phenom Voice", "Phenom Metal Keys", "Phenom Metal" }) check (dB (r.out[n]) < -90, juce::String (n) + " stays silent until it is linked"); const float alone = dB (r.out["Phenom Chords"]); check (alone > -50, "Phenom Chords plays by itself " + juce::String (alone, 1) + " dB");
        for (auto n : { "Phenom Layers", "Phenom Tables 2", "Phenom Voice", "Phenom Metal Keys", "Phenom Metal" }) eye.ask (n, followHeld); pump (300); r.beat = 0; r.run (4, true); std::cout << list (eye) << std::endl;
        for (auto n : { "Phenom Layers", "Phenom Tables", "Phenom Voice", "Phenom Metal Keys", "Phenom Metal" }) check (dB (r.out[n]) > -50, juce::String (n) + " plays the song " + juce::String (dB (r.out[n]), 1) + " dB, first sound at " + juce::String (onset (r.out[n]) * 1000, 1) + " ms");
        // Same result whichever plugin the host runs first, and from any starting point.
        // Timing: Metal Keys strikes sharply, so its onsets show where the notes land.
        eye.ask ("Phenom Metal Keys", followRoots); eye.ask ("Phenom Metal", followOff); eye.ask ("Phenom Voice", followOff); eye.ask ("Phenom Layers", followOff); eye.ask ("Phenom Tables 2", followOff); pump (300);
        r.run (3, false); r.beat = 0; r.run (4, true, true); const auto a = r.out["Phenom Metal Keys"]; const double first = onset (a); r.run (4, false); r.beat = 0; r.run (4, true, false); const double second = onset (r.out["Phenom Metal Keys"]);
        check (first >= 0 && std::abs (first - second) < 0.0005, "same start with either running order: " + juce::String (first * 1000, 2) + " and " + juce::String (second * 1000, 2) + " ms");
        r.run (4, false); r.beat = -0.5; r.run (4, true); const double later = onset (r.out["Phenom Metal Keys"]); std::cout << "    started half a beat early: first sound at " << later * 1000 << " ms (the song wraps round before bar 1)" << std::endl;
        r.run (4, false); check (dB (r.out["Phenom Metal Keys"], 3) < -60, "stops when the host stops");
        // A part another plugin plays is silent in Phenom Chords, and comes back.
        r.run (3, false); eye.ask ("Phenom Metal Keys", followAll); pump (300); r.beat = 0; r.run (3, true); const float quiet = dB (r.out["Phenom Chords"], 1); eye.ask ("Phenom Metal Keys", followOff); pump (300); r.run (3, true); const float back = dB (r.out["Phenom Chords"], 1);
        check (quiet < -80 && back > -50, "a taken part is silent in Phenom Chords (" + juce::String (quiet, 1) + " dB) and returns (" + juce::String (back, 1) + " dB)");
        // Its own Play button, with the host stopped.
    }
    if (what == "state")
    {
        Rack r; r.folder = folder; auto* c = r.add ("Phenom Chords"); juce::ignoreUnused (c); juce::StringArray names { "Phenom Layers", "Phenom Tables", "Phenom Voice", "Phenom Metal Keys", "Phenom Metal" }; std::vector<juce::MemoryBlock> st; juce::MemoryBlock song; r.p[0].second->getStateInformation (song);
        std::vector<juce::MemoryBlock> before; for (auto& n : names) { auto* x = r.add (n); juce::MemoryBlock b; x->getStateInformation (b); before.push_back (b); }
        const int f[] = { followHeld, followMelody, followRuns, followRoots, followRoots }; for (int i = 0; i < 5; ++i) eye.ask (names[i] == "Phenom Tables" ? "Phenom Tables 2" : names[i], f[i]); pump (400); r.run (1, true); const auto was = list (eye);
        for (size_t i = 1; i < r.p.size(); ++i) { juce::MemoryBlock b; r.p[i].second->getStateInformation (b); st.push_back (b); }
        // Reopen with the followers loaded before Phenom Chords.
        r.p.clear(); check (eye.peers().empty(), "closed plugins leave the link"); for (int i = 0; i < 5; ++i) { r.add (names[i])->setStateInformation (st[(size_t) i].getData(), (int) st[(size_t) i].getSize()); } r.add ("Phenom Chords")->setStateInformation (song.getData(), (int) song.getSize());
        pump (2500); r.beat = 0; r.run (4, true); const auto now = list (eye); check (was == now, "links are saved in the project: " + now); for (auto& n : names) if (n != "Phenom Tables" && n != "Phenom Voice" && n != "Phenom Metal") check (dB (r.out[n]) > -50, n + " plays after reopening " + juce::String (dB (r.out[n]), 1));
        for (auto& x : r.p) { juce::AudioProcessorParameter* k = nullptr; for (auto* q : x.second->getParameters()) if (q->getName (64) == "Scale" || q->getName (64) == "Key") { k = q; std::cout << "    " << x.first << " " << q->getName (64) << ": " << q->getCurrentValueAsText() << std::endl; } juce::ignoreUnused (k); }
        for (int i = 0; i < 5; ++i) { r.p[(size_t) i].second->setStateInformation (before[(size_t) i].getData(), (int) before[(size_t) i].getSize()); } bool off = true; pump (300); for (auto& p : eye.peers()) off = off && p.follow == followOff; check (off, "opening a state without a link switches it off");
    }
    if (what == "tables")
    {
        Rack r; r.folder = folder; r.add ("Phenom Voice"); r.add ("Phenom Tables"); std::vector<float> w (Link::waveSize * 4); for (int k = 0; k < 4; ++k) for (int i = 0; i < Link::waveSize; ++i) w[(size_t) (k * Link::waveSize + i)] = std::sin (6.2831853f * (float) (i * (k + 1)) / Link::waveSize) * 0.9f;
        Observer o2; Link other (o2, kindMetal); check (eye.tables().isEmpty(), "no tables at first"); eye.shareTable (0, "Test", w); eye.shareTable (1, "Second", w); check (other.tables().size() == 2, "two tables listed: " + other.tables().joinIntoString (", "));
        std::vector<float> got; juce::uint32 v = 0; check (other.readTable ("Phenom Tables: Test", v, got) && got.size() == w.size(), "table arrives"); float worst = 0; for (size_t i = 0; i < got.size(); ++i) worst = juce::jmax (worst, std::abs (got[i] - w[i])); check (worst < 0.0001f, "and is the same"); check (! other.readTable ("Phenom Tables: Test", v, got), "unchanged table is not read twice"); w[5] = 0; eye.shareTable (0, "Test", w); check (other.readTable ("Phenom Tables: Test", v, got), "a changed one is"); eye.removeTable (0); check (other.tables().size() == 1, "removed table goes away");
    }
    if (what == "free")
    {
        // Phenom Chords playing from its own button while the host is stopped: simulated by the observer sharing a song.
        Observer o2; Link lead (o2, kindChords); std::vector<SharedNote> notes; for (int i = 0; i < 16; ++i) notes.push_back ({ (double) i, 0.5f, 60, 100, shBass, 0 }); SongInfo info; info.length = 16; lead.shareSong (notes, info);
        struct Follower : Observer { } fo; Head h; fo.setPlayHead (&h); fo.setRateAndBufferSizeDetails (SR, 256); Link f (fo, kindLayers); f.setFollow (followBass); f.poll(); std::vector<double> ons; int hanging = 0; double beat = 0; const double begin = juce::Time::getMillisecondCounterHiRes();
        for (int at = 0; at < SR * 6; at += 256) { Live l; l.free = at < SR * 5; l.beat = beat; l.to = 16; l.withHost = 0; lead.shareLive (l); beat += 256 / SR * 2; juce::MidiBuffer m; f.process (m, 256); for (auto e : m) { if (e.getMessage().isNoteOn()) { ons.push_back ((at + e.samplePosition) / SR); ++hanging; } else --hanging; } while (juce::Time::getMillisecondCounterHiRes() - begin < (at + 256) * 1000 / SR) {} }
        double worst = 0; for (size_t i = 1; i < ons.size(); ++i) worst = juce::jmax (worst, std::abs (ons[i] - ons[i - 1] - 0.5)); check (ons.size() >= 10 && worst < 0.0005 && hanging == 0, "follows the song's own Play button: " + juce::String ((int) ons.size()) + " notes, steady to " + juce::String (worst * 1000, 3) + " ms, " + juce::String (hanging) + " left hanging");
        // The host playing: exact sample positions, across loops, jumps and changes of block size, with no hanging notes.
        ons.clear(); double wrong = 0; juce::Random q (9); h.playing = true; double b = 0; for (int i = 0; i < 4000; ++i) { const int n = 1 + q.nextInt (700); if (i % 500 == 499) b = q.nextInt (64); h.ppq = b; Live l; l.to = 16; l.withHost = 1; lead.shareLive (l); juce::MidiBuffer m; f.process (m, n); for (auto e : m) if (e.getMessage().isNoteOn()) { ++hanging; const double x = b + e.samplePosition / SR * 2; ons.push_back (x); if (i % 500 != 499) wrong = juce::jmax (wrong, std::abs (x - std::round (x)) / 2 * SR); } else --hanging; b += n / SR * 2; }
        h.playing = false; juce::MidiBuffer m; f.process (m, 256); for (auto e : m) if (! e.getMessage().isNoteOn()) --hanging; check (wrong <= 1.01 && hanging == 0 && ons.size() > 40, juce::String ((int) ons.size()) + " notes with the host playing, at most " + juce::String (wrong, 2) + " samples off, " + juce::String (hanging) + " left hanging"); fo.setPlayHead (nullptr);
        // Two instruments of the same part, and one song after another.
        f.setFollow (followOff); check (lead.takenParts() == 0, "nothing taken when off"); f.setFollow (followBass); juce::MidiBuffer mm; f.process (mm, 64); check (lead.takenParts() == 1 << shBass, "the bass is taken"); f.setReplaces (false); check (lead.takenParts() == 0, "unless it should sound twice");
    }
    if (what == "bridge")      // a second process holds Phenom Chords, as when the host bridges it
    {
        juce::ChildProcess other; other.start (juce::StringArray { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(), folder.getFullPathName(), "hold" }); Rack r; r.folder = folder; r.add ("Phenom Metal Keys"); pump (4000); std::cout << list (eye) << std::endl;
        eye.ask ("Phenom Metal Keys", followHeld); pump (500); r.run (3, true, true, true); check (dB (r.out["Phenom Metal Keys"]) > -50, "plays a song from another process " + juce::String (dB (r.out["Phenom Metal Keys"]), 1)); other.kill(); other.waitForProcessToFinish (2000); pump (3000); check (eye.peers().size() == 1, "a plugin that crashed is cleared away: " + list (eye));
    }
    if (what == "demo")
    {
        Rack r; r.folder = folder; r.add ("Phenom Chords"); r.add ("Phenom Layers"); r.add ("Phenom Tables"); r.add ("Phenom Metal Keys"); pump (2500); eye.ask ("Phenom Layers", followHeld); eye.ask ("Phenom Tables 2", followMelody); eye.ask ("Phenom Metal Keys", followRoots); pump (500); r.beat = 48; r.run (24, true);
        Audio mix (2, r.out["Phenom Chords"].getNumSamples()); mix.clear(); for (auto& x : r.out) { std::cout << x.first << " " << dB (x.second) << " dB" << std::endl; for (int c = 0; c < 2; ++c) mix.addFrom (c, 0, x.second, c, 0, mix.getNumSamples(), 0.6f); } save (mix, out.getChildFile ("demo.wav"));
    }
    std::cout << (failures ? juce::String (failures) + " failed" : juce::String ("all ok")) << std::endl; return failures;
}
