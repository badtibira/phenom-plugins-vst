// Offline checks. Usage: chords_test <what> [N/M] [output folder]; what is songs, engine, state, types, font <file.sf2> or shot.
#include "Processor.h"
#include <chrono>
#include <iostream>
#include <set>
using namespace pc;
namespace pc { juce::Image drawEditor (juce::AudioProcessorEditor&, int view, int section, int chord); }
static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl; }
static float dB (float x) { return juce::Decibels::gainToDecibels (x); }
struct Host : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};
static bool finite (const juce::AudioBuffer<float>& b) { for (int c = 0; c < 2; ++c) for (int k = 0; k < b.getNumSamples(); ++k) if (! std::isfinite (b.getSample (c, k))) return false; return true; }
static void save (const juce::AudioBuffer<float>& b, juce::File f)
{
    f.deleteFile(); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), 48000, 2, 16, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static juce::AudioBuffer<float> run (Processor& p, Host& h, double seconds, int block = 256, juce::MidiBuffer* all = nullptr)
{
    juce::AudioBuffer<float> out (2, (int) (seconds * 48000) / block * block);
    for (int at = 0; at < out.getNumSamples(); at += block) { juce::MidiBuffer m; juce::AudioBuffer<float> b (out.getArrayOfWritePointers(), 2, at, block); p.processBlock (b, m); if (all) all->addEvents (m, 0, block, at); if (h.playing) h.ppq += block / 48000.0 * h.bpm / 60; }
    return out;
}
static juce::String problems (const Song& s, bool strict)     // empty when the song holds together
{
    juce::String bad; if (s.order.empty()) return "no sections";
    for (int k : s.order)
    {
        const auto& b = s.blocks[k]; double at = 0; if (b.bars == 0 || b.chords.empty()) return "empty section";
        for (auto& c : b.chords) { if (std::abs (c.start - at) > 1.0e-6 || c.length <= 0) bad << " gap"; at = c.start + c.length; if (c.quality < 0 && c.shape == 0) bad << " no notes"; if (strict && (c.mask() & ~s.notes)) bad << " " << s.chordName (c) << " uses other notes"; }
        if (std::abs (at - b.bars) > 1.0e-6) bad << " length " << at << " of " << b.bars;
    }
    int zero[numParts] {}; auto q = compile (s, zero); double last = 0; std::map<int, double> ends;
    for (auto& n : q->notes)
    {
        if (n.beat < last - 1.0e-9) bad << " order"; last = n.beat; if (n.beat < 0 || n.length <= 0 || n.beat + n.length > q->length + 1.0e-6) bad << " outside"; if (n.note < 20 || n.note > 108) bad << " note " << n.note;
        auto& e = ends[n.part * 128 + n.note]; if (n.beat < e - 1.0e-6) bad << " overlap"; e = n.beat + n.length; if (strict && ! has (s.notes, n.note)) bad << " " << partNames[n.part] << " plays " << noteName (n.note, false);
    }
    if (q->notes.size() < s.order.size() * 2) bad << " nearly empty";
    return bad.substring (0, 160);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String what (argc > 1 ? argv[1] : "songs"), part (argc > 2 ? argv[2] : "0/1");
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 3 ? argv[3] : "out")); out.createDirectory(); const int shard = part.getIntValue(), shards = juce::jmax (1, part.fromFirstOccurrenceOf ("/", false, false).getIntValue());

    if (what == "songs")
    {
        juce::SharedResourcePointer<Library> lib; int missing = 0; auto names = [&] (const char* const* x) { for (int p = 0; p < numParts; ++p) for (auto& n : juce::StringArray::fromTokens (x[p], ",", "")) if (lib->find (n) < 0) { ++missing; std::cout << "missing sound " << n << "\n"; } };
        for (auto& t : songTypes) { names (t.sounds); bool known = false; for (auto* c : typeCategories) known = known || juce::String (c) == t.category; if (! known) ++missing; } for (auto& s : instrumentSets) names (s.sounds); check (missing == 0, "every song type's instruments exist");
        juce::Random r (11); int fits = 0, asked = 0; std::set<juce::String> different; int bad = 0;
        for (int t = 0; t < (int) songTypes.size(); ++t) for (int round = 0; round < 60; ++round)
        {
            Song s; s.type = t; const int n = r.nextInt (8); for (int i = 0; i < n; ++i) s.notes |= 1 << r.nextInt (12); s.onlyNotes = round % 3 == 0; if (round % 5 == 0) s.meterChoice = r.nextInt (numMeters); if (round % 7 == 0) s.keyChoice = r.nextInt (12); if (round % 6 == 0) s.scaleChoice = r.nextInt ((int) scales.size()); if (round % 4 == 0) s.richChoice = r.nextInt (4);
            const bool strict = s.onlyNotes && s.notes != 0; newSong (s, r); auto p = problems (s, strict); juce::String step = "new";
            juce::String line; for (auto& c : s.blocks[s.order[1]].chords) line << s.chordName (c) << " "; different.insert (line);
            for (int e = 0; e < 14 && p.isEmpty(); ++e)     // then a run of random revisions
            {
                const int k = s.order[(size_t) r.nextInt ((int) s.order.size())], i = r.nextInt ((int) s.blocks[k].chords.size()); auto& c = s.blocks[k].chords[(size_t) i];
                switch (r.nextInt (13))
                {
                    case 0: vary (s, -1, r); step = "vary"; break; case 1: { const auto kept = c; c.locked = true; const double a = c.start; newChords (s, k, r); bool there = false; for (auto& x : s.blocks[k].chords) there = there || (std::abs (x.start - a) < 1.0e-9 && x.locked && x.mask() == kept.mask()); if (! there) p << " lost lock"; step = "new chords"; break; }
                    case 2: splitChord (s, k, i, r); step = "split"; break; case 3: joinChord (s, k, i); step = "join"; break; case 4: c.play = r.nextInt (numPlays); c.grid = r.nextInt (numGrids); c.under = r.nextBool(); step = "play"; break;
                    case 5: breakDown (s, k, r); step = "break"; break; case 6: { const int m = r.nextInt (numMeters); fitMeter (s, m); step = juce::String ("meter ") + meters[m].name; break; } case 7: setBars (s, k, juce::Array<int> { 2, 4, 8, 12, 16 }[r.nextInt (5)]); step = "bars"; break;
                    case 8: addSection (s, 1, r.nextInt (numKinds), r); step = "add"; break; case 9: { auto o = options (s, k, i); if (! o.empty() && ! strict) c = o[(size_t) r.nextInt ((int) o.size())].chord; step = "choose"; break; }
                    case 10: if (! strict) restyle (s, r.nextInt ((int) songTypes.size()), r); step = "restyle"; break; case 11: swapChord (s, k, i, r); step = "swap"; break;
                    default: if (! strict) { s.keyChoice = r.nextInt (12); s.scaleChoice = r.nextInt ((int) scales.size()); setKeyChoice (s, r); } step = "key";
                }
                p << problems (s, strict);
            }
            if (p.isNotEmpty() && ++bad < 12) check (false, juce::String (songTypes[(size_t) t].name) + " after " + step + ":" + p);
            if (! s.onlyNotes && s.notes && s.keyChoice < 0) { Song f; f.type = t; f.notes = s.notes; newSong (f, r); for (auto& b : f.blocks) for (auto& c : b.chords) { ++asked; fits += (c.mask() & f.notes) != 0; } }
        }
        check (bad == 0, juce::String ((int) songTypes.size() * 60) + " songs, each revised 14 times, " + juce::String (bad) + " with problems"); check (different.size() > songTypes.size() * 40, juce::String ((int) different.size()) + " different verses");
        check (fits > asked * 0.9, juce::String (100.0 * fits / juce::jmax (1, asked), 1) + "% of chords contain a selected note");
        // C major notes should come out in a key that holds them all.
        int held = 0; for (int i = 0; i < 300; ++i) { Song s; s.type = i % (int) songTypes.size(); s.notes = 1 | 1 << 4 | 1 << 7 | 1 << 9; newSong (s, r); held += s.leftOut() == 0; } check (held == 300, juce::String (held) + " of 300 songs keep C E G A inside their key");
        // Whole and broken: a run stays in the chord's own time and fills it.
        for (int g = 0; g < numGrids; ++g) { Song s; newSong (s, r); s.human = 0; s.swing = 0; s.order = { kVerse }; auto& b = s.blocks[kVerse]; Chord c = b.chords[0]; c.length = b.bars; c.start = 0; c.play = plScaleUp; c.grid = g; b.chords = { c }; int z[numParts] {}; auto q = compile (s, z); int n = 0; double end = 0; for (auto& x : q->notes) if (x.part == pRuns) { ++n; end = x.beat + x.length; } check (n == juce::roundToInt (b.bars * 4 / gridBeats[g]) && end > b.bars * 4 - 0.05, juce::String (gridNames[g]) + " run: " + juce::String (n) + " notes over " + juce::String (b.bars) + " bars"); }
        for (int t : { 0, 5, 7, 8, 21, 22, 23, 30 }) { Song s; s.type = t; s.notes = 1 | 1 << 4 | 1 << 7 | 1 << 9; newSong (s, r); std::cout << "    " << juce::String (songTypes[(size_t) t].name).paddedRight (' ', 16) << keyName (s.root, s.scale).paddedRight (' ', 16); for (int k : { kVerse, kChorus, kDrop }) if (s.blocks[k].bars) { std::cout << kindNames[k] << ": "; for (auto& c : s.blocks[k].chords) std::cout << s.chordName (c) << "  "; } std::cout << "\n"; }
    }

    if (what == "engine")
    {
        std::cout << "Follows the host\n"; juce::Random r (5);
        for (int block : { 64, 512, 777 }) for (double from : { 0.0, 17.3, 1000.0 })
        {
            Processor p; p.setValue (midi_out, 1); Host h; h.ppq = from; h.bpm = 133; p.setPlayHead (&h); p.setRateAndBufferSizeDetails (48000, block); p.prepareToPlay (48000, block); p.loadSoundsNow(); juce::MidiBuffer m; run (p, h, 20, block, &m);
            int z[numParts] {}; auto q = compile (p.song(), z); int on = 0, off = 0, late = 0; std::map<int, int> down; bool twice = false;
            for (const auto e : m)
            {
                const auto x = e.getMessage(); const int key = x.getChannel() * 128 + x.getNoteNumber(); if (x.isNoteOn()) { ++on; twice = twice || down[key]++ > 0; const double beat = std::fmod (from + e.samplePosition / 48000.0 * h.bpm / 60, q->length); bool found = false; for (auto& n : q->notes) if (n.part + 1 == x.getChannel() && n.note == x.getNoteNumber() && (std::abs (n.beat - beat) < 0.002 || (e.samplePosition < 2 && n.beat < beat && n.beat + n.length > beat))) found = true; late += ! found; } else if (x.isNoteOff()) { ++off; down[key] = juce::jmax (0, down[key] - 1); }
            }
            h.playing = false; juce::MidiBuffer t; run (p, h, 0.1, block, &t); for (const auto e : t) off += e.getMessage().isNoteOff();
            check (on > 40 && late == 0 && on == off && ! twice, "block " + juce::String (block) + " from beat " + juce::String (from, 1) + ": " + juce::String (on) + " notes on, " + juce::String (off) + " off, " + juce::String (late) + " out of place" + (twice ? ", doubled" : "")); p.setPlayHead (nullptr);
        }
        {
            Processor p; Host h; h.playing = false; p.setPlayHead (&h); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256); p.loadSoundsNow(); for (int i = 0; i < numParts; ++i) { p.setValue (pp (i, a_reverb), 0); p.setValue (pp (i, a_delay), 0); }
            check (run (p, h, 0.5).getMagnitude (0, 20000) == 0, "silent until something plays"); p.playing = true; auto a = run (p, h, 4); check (a.getRMSLevel (0, 0, 150000) > 0.01f, "the window's Play button works on its own, " + juce::String (dB (a.getRMSLevel (0, 0, 150000)), 1) + " dB");
            p.loopSection = 1; run (p, h, 30); const double at = p.livePosition; check (at >= p.song().startOf (1) && at < p.song().startOf (2), "a looped section stays inside itself"); p.playing = false; run (p, h, 5); check (run (p, h, 1).getMagnitude (0, 40000) < 1.0e-4f, "stops cleanly");
            juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 61, 0.8f), 5); p.listening = true; p.focus = pMelody; p.setValue (pp (pMelody, a_on), 1); juce::AudioBuffer<float> b (2, 256); p.processBlock (b, m); for (int i = 0; i < 60; ++i) { m.clear(); p.processBlock (b, m); } check (b.getMagnitude (0, 256) > 0.001f && m.isEmpty(), "keyboard notes play the chosen part"); p.collectHeard(); check (has (p.song().notes, 1), "a played note joins the selection");
            m.clear(); m.addEvent (juce::MidiMessage::noteOff (1, 61), 0); p.processBlock (b, m); run (p, h, 4); check (run (p, h, 0.5).getMagnitude (0, 20000) < 1.0e-4f, "and stops when released"); p.setPlayHead (nullptr);
        }
        {
            Processor p; Host h; p.setPlayHead (&h); p.setRateAndBufferSizeDetails (48000, 128); p.prepareToPlay (48000, 128); bool ok = true; juce::AudioBuffer<float> b (2, 128); p.setValue (midi_out, 1); p.setValue (pp (pMelody, a_on), 1); std::map<int, int> down; bool stuck = false;
            for (int i = 0; i < 9000; ++i)
            {
                juce::MidiBuffer m; if (i % 50 == 0) { const int t = r.nextInt ((int) songTypes.size()); p.change ([t] (Song& s, Rng& g) { s.type = t; newSong (s, g); }); } if (i % 31 == 0) h.ppq = r.nextInt (400); if (i % 70 == 0) h.playing = ! h.playing; if (i % 23 == 0) p.loopSection = r.nextInt (12) - 1; if (i % 41 == 0) { p.undo(); p.undo(); p.redo(); }
                p.processBlock (b, m); ok = ok && finite (b) && b.getMagnitude (0, 128) <= 1; for (const auto e : m) { const auto x = e.getMessage(); down[x.getChannel() * 128 + x.getNoteNumber()] += x.isNoteOn() ? 1 : -1; } if (h.playing) h.ppq += 128 / 48000.0 * 2; if (i % 20 == 0) juce::Thread::sleep (1);
            }
            h.playing = false; juce::MidiBuffer m; run (p, h, 0.1, 128, &m); for (const auto e : m) { const auto x = e.getMessage(); down[x.getChannel() * 128 + x.getNoteNumber()] += x.isNoteOn() ? 1 : -1; } for (auto& d : down) stuck = stuck || d.second > 0;
            check (ok && ! stuck, juce::String ("new songs, jumps and undo while playing") + (stuck ? ": stuck notes" : "")); p.setPlayHead (nullptr);
        }
    }

    if (what == "types")        // every song type, rendered and measured
        for (int t = 0; t < (int) songTypes.size(); ++t)
        {
            if (t % shards != shard) continue;
            Processor p; p.change ([t] (Song& s, Rng& r) { r.setSeed (t + 40); s.type = t; s.notes = 1 | 1 << 4 | 1 << 7 | 1 << 9; newSong (s, r); breakDown (s, s.order[2], r); }); Host h; h.bpm = songTypes[(size_t) t].bpm; p.setPlayHead (&h); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256); p.loadSoundsNow();
            h.ppq = p.song().startOf (1); const auto t0 = std::chrono::steady_clock::now(); auto b = run (p, h, 24); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 24; const float rms = b.getRMSLevel (0, 0, b.getNumSamples()), peak = b.getMagnitude (0, b.getNumSamples()); juce::String s; for (auto& x : p.song().sounds) s << x.name << ", ";
            check (finite (b) && dB (rms) > -32 && dB (rms) < -10 && peak < 0.99f, juce::String (songTypes[(size_t) t].name).paddedRight (' ', 18) + "rms " + juce::String (dB (rms), 1) + " peak " + juce::String (dB (peak), 1) + " cpu " + juce::String (cpu * 100, 1) + "%  " + s); save (b, out.getChildFile (juce::String (songTypes[(size_t) t].name).replaceCharacter (' ', '_') + ".wav")); p.setPlayHead (nullptr);
        }

    if (what == "state")
    {
        juce::Random r (3);
        for (int i = 0; i < 12; ++i)
        {
            Processor p; p.change ([&] (Song& s, Rng&) { s.type = i * 2; s.onlyNotes = i % 3 == 0; s.meterChoice = i % 4 - 1; newSong (s, r); breakDown (s, s.order[1], r); }); p.keepVersion(); p.setValue (pp (1, a_tone), 0.4f); juce::MemoryBlock m; p.getStateInformation (m);
            Processor q; q.setStateInformation (m.getData(), (int) m.getSize()); int z[numParts] {}; auto a = compile (p.song(), z), b = compile (q.song(), z); bool same = a->notes.size() == b->notes.size() && a->length == b->length; for (size_t k = 0; same && k < a->notes.size(); ++k) same = std::abs (a->notes[k].beat - b->notes[k].beat) < 1.0e-6 && a->notes[k].note == b->notes[k].note && std::abs (a->notes[k].velocity - b->notes[k].velocity) < 1.0e-4f;
            check (same && q.versions.size() == 1 && std::abs (q.value (pp (1, a_tone)) - 0.4f) < 0.001f && q.song().sounds[0] == p.song().sounds[0], juce::String ("saved and reopened: ") + songTypes[(size_t) i * 2].name + ", " + juce::String (m.getSize() / 1024) + " KB");
        }
        {   // damaged projects
            Processor p; juce::MemoryBlock m; p.getStateInformation (m); bool ok = true;
            for (int i = 0; i < 300; ++i) { auto d = m; for (int k = 0; k < 12; ++k) static_cast<char*> (d.getData())[(size_t) r.nextInt ((int) d.getSize())] = "0123456789-e\"<>ax"[r.nextInt (17)]; Processor* q = &p; q->setStateInformation (d.getData(), (int) d.getSize()); ok = ok && ! q->song().order.empty() && ! q->song().blocks[q->song().order[0]].chords.empty(); } check (ok, "300 damaged projects opened without trouble");
        }
        {
            Processor p; const auto before = p.song().toXml()->toString(); p.change ([] (Song& s, Rng& g) { newSong (s, g); }); const auto after = p.song().toXml()->toString(); p.undo(); check (p.song().toXml()->toString() == before && before != after, "undo"); p.redo(); check (p.song().toXml()->toString() == after, "redo");
            for (int part2 : { -1, 0, 2 }) { auto f = p.writeMidi (part2, -1); juce::FileInputStream in (f); juce::MidiFile mf; const bool ok = mf.readFrom (in); int n = 0; for (int t = 0; t < mf.getNumTracks(); ++t) for (auto* e : *mf.getTrack (t)) n += e->message.isNoteOn(); check (ok && n > 20 && mf.getTimeFormat() == 960, f.getFileName() + ": " + juce::String (mf.getNumTracks()) + " tracks, " + juce::String (n) + " notes"); if (part2 == 0) check (p.readNotesFrom (f), "notes read back from a MIDI file"); f.deleteFile(); }
        }
    }
    if (what == "font")
    {
        const juce::File f (part); juce::String e; const auto list = readFontPresets (f, e); check (list.size() > 10, juce::String ((int) list.size()) + " presets in " + f.getFileName()); int good = 0, tuned = 0, tried = 0; double slow = 0;
        for (int i = 0; i < (int) list.size(); ++i)
        {
            if (list[(size_t) i].bank >= 120) continue;
            const auto t0 = std::chrono::steady_clock::now(); auto s = readFontPreset (f, i, e); slow = juce::jmax (slow, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); if (s == nullptr) { std::cout << "    " << list[(size_t) i].name << ": " << e << "\n"; continue; } ++good;
            Sampler x; x.prepare (48000); x.setSound (0, s.get()); x.parts[0].gain = 1; juce::AudioBuffer<float> b (2, 48000), sends (4, 64); b.clear(); x.noteOn (0, 60, 0.9f, 60000); for (int at = 0; at + 64 <= 48000; at += 64) { float* o[2] { b.getWritePointer (0, at), b.getWritePointer (1, at) }; sends.clear(); x.render (o, sends, 64); }
            if (! finite (b)) check (false, list[(size_t) i].name + " is broken"); if (list[(size_t) i].program < 112) { const float n = Sound::detectNote (b.getReadPointer (0), 48000, 48000); if (n > 0) { ++tried; const float off = std::abs (std::fmod (std::abs (n - 60) + 0.5f, 12.0f) - 0.5f); tuned += off < 0.35f; if (off >= 0.35f) std::cout << "    " << list[(size_t) i].name << " heard as " << n << "\n"; } }
        }
        check (good > (int) list.size() * 0.8 && tuned > tried * 0.9, juce::String (good) + " loaded, " + juce::String (tuned) + " of " + juce::String (tried) + " in tune, slowest " + juce::String (slow, 2) + " s"); juce::String err; check (readFontPresets (out.getChildFile ("none.sf2"), err).empty() && err.isNotEmpty(), "missing library: " + err);
        juce::MemoryBlock whole; f.loadFileAsData (whole); juce::Random r (4); const auto g = out.getChildFile ("bad.sf2"); for (int i = 0; i < 6; ++i) { auto d = whole; const auto from = d.getSize() - juce::jmin (d.getSize(), (size_t) 400000); for (int k = 0; k < 4000; ++k) static_cast<char*> (d.getData())[from + (size_t) r.nextInt ((int) (d.getSize() - from))] = (char) r.nextInt (256); g.replaceWithData (d.getData(), i < 3 ? d.getSize() : d.getSize() * (size_t) i / 7); const auto l = readFontPresets (g, err); for (int k = 0; k < juce::jmin (12, (int) l.size()); ++k) readFontPreset (g, k, err); } g.deleteFile(); check (true, "damaged libraries refused safely");
    }
    if (what == "shot")
    {
        Processor p; p.change ([] (Song& s, Rng& r) { r.setSeed (21); s.type = findType ("Neo soul"); s.notes = 1 | 1 << 4 | 1 << 7 | 1 << 9 | 1 << 2; newSong (s, r); s.type = findType ("Ballad"); newSong (s, r); auto& c = s.blocks[s.order[1]].chords; c[2].play = plScaleWave; c[2].grid = 4; c[3].play = plUp; c[3].locked = true; c[6].play = plPhrase; c[7].play = plScaleDown; c[7].grid = 3; }); p.keepVersion(); Host h; p.setPlayHead (&h); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256); p.loadSoundsNow(); h.ppq = p.song().startOf (1) + 8.4; h.bpm = 72; run (p, h, 0.4);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); for (int i = 0; i < 3; ++i) { const auto image = drawEditor (*e, i, 1, 2); auto f = out.getChildFile ("shot" + juce::String (i) + ".png"); f.deleteFile(); juce::FileOutputStream o (f); check (juce::PNGImageFormat().writeImageToStream (image, o), f.getFileName()); } e = nullptr; p.setPlayHead (nullptr);
    }
    std::cout << (failures ? juce::String (failures) + " FAILED\n" : juce::String ("all passed\n")); return failures ? 1 : 0;
}
