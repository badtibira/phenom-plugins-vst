// Offline checks. Usage: layers_test <what> [output folder]; what is presets N/M, sounds N/M, engine, state or shot.
#include "Processor.h"
#include <chrono>
#include <iostream>
using namespace pl;
namespace pl { juce::Image drawEditor (juce::AudioProcessorEditor&, int page, int layer, int browser); }

static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl; }
static float dB (float x) { return juce::Decibels::gainToDecibels (x); }

struct Host : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};

static juce::AudioBuffer<float> play (Processor& p, std::vector<int> notes, double hold, double total, double rate = 48000, int block = 256, float vel = 0.8f)
{
    p.setRateAndBufferSizeDetails (rate, block); p.prepareToPlay (rate, block); p.loadSoundsNow();
    juce::AudioBuffer<float> out (2, (int) (total * rate) / block * block);
    for (int at = 0; at < out.getNumSamples(); at += block)
    {
        juce::MidiBuffer midi;
        for (int n : notes)
        {
            if (at == 0) midi.addEvent (juce::MidiMessage::noteOn (1, n, vel), 3);
            const int off = (int) (hold * rate);
            if (off >= at && off < at + block) midi.addEvent (juce::MidiMessage::noteOff (1, n), off - at);
        }
        juce::AudioBuffer<float> b (out.getArrayOfWritePointers(), 2, at, block);
        p.processBlock (b, midi);
    }
    return out;
}
static bool finite (const juce::AudioBuffer<float>& b) { for (int c = 0; c < 2; ++c) for (int k = 0; k < b.getNumSamples(); ++k) if (! std::isfinite (b.getSample (c, k))) return false; return true; }
static void save (const juce::AudioBuffer<float>& b, juce::File f)
{
    f.deleteFile(); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), 48000, 2, 16, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static void clean (Processor& p) { p.initialise(); for (int l = 0; l < numLayers; ++l) for (int q : { a_dly, a_rev }) p.setValue (lp (l, q), 0); p.setValue (orb_blend, 0); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String what (argc > 1 ? argv[1] : "engine"), part (argc > 2 ? argv[2] : "0/1");
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 3 ? argv[3] : "out")); out.createDirectory();
    const int shard = part.getIntValue(), shards = juce::jmax (1, part.fromFirstOccurrenceOf ("/", false, false).getIntValue());

    if (what == "presets")
        for (int i = 0; i < (int) factoryPresets.size(); ++i)
        {
            if (i % shards != shard) continue;
            Processor p; p.loadFactoryPreset (i); const juce::String cat (factoryPresets[(size_t) i].category);
            const auto notes = cat == "Bass" ? std::vector<int> { 48 } : cat == "Leads" ? std::vector<int> { 72 } : std::vector<int> { 48, 55, 60, 64 };
            p.setRateAndBufferSizeDetails (48000, 256); p.loadSoundsNow();
            const auto t0 = std::chrono::steady_clock::now(); auto b = play (p, notes, 3.0, 5.0);
            const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5.0;
            const float peak = b.getMagnitude (0, b.getNumSamples()), rms = b.getRMSLevel (0, 0, 144000), end = b.getRMSLevel (0, b.getNumSamples() - 24000, 24000);
            check (finite (b) && (dB (rms) > -30 || dB (peak) > -6) && dB (rms) < -10 && peak < 1.0f && p.badSettings == 0, (cat + ": " + factoryPresets[(size_t) i].name).paddedRight (' ', 34)
                + " peak " + juce::String (dB (peak), 1) + ", rms " + juce::String (dB (rms), 1) + ", tail " + juce::String (dB (end), 1) + ", cpu " + juce::String (cpu * 100, 1) + "%" + (p.badSettings ? "  BAD SETTINGS " + juce::String (p.badSettings) : juce::String()));
            save (b, out.getChildFile (juce::String (factoryPresets[(size_t) i].name).replaceCharacter (' ', '_') + ".wav"));
        }

    if (what == "sounds")       // every source: load time, loudness, tuning at three pitches
    {
        juce::SharedResourcePointer<Library> lib;
        for (int i = 1; i < (int) lib->list().size(); ++i)
        {
            if (i % shards != shard) continue;
            const auto t0 = std::chrono::steady_clock::now(); auto s = lib->get (i);
            const double ms = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1000;
            juce::String line = (lib->list()[(size_t) i].name + " (" + lib->list()[(size_t) i].category + ")").paddedRight (' ', 32) + juce::String (juce::roundToInt (ms)).paddedLeft (' ', 5) + " ms"; bool ok = true; int off = 0;
            for (int note : { 48, 60, 72, 84 })
            {
                Processor p; clean (p); p.setValue (a_src, (float) i); p.setValue (a_pos, 0.0f); if (s->table != nullptr) p.setValue (a_pos, 0.3f);
                auto b = play (p, { note }, 1.0, 1.1);
                const float r = b.getRMSLevel (0, 0, 48000), heard = Sound::detectNote (b.getReadPointer (0), 48000, 48000);
                const float cents = heard > 0 ? (heard - (float) note) * 100 : 999.0f;
                line << "  " << juce::String (dB (r), 1) << "dB/" << (heard > 0 ? juce::String (juce::roundToInt (cents)) + "ct" : juce::String ("-")); ok = ok && finite (b) && r > 0.002f;
                if (heard > 0 && s->pitched) off += std::abs (std::fmod (std::abs (cents) + 50, 1200.0f) - 50) > (lib->list()[(size_t) i].category == "Mallets" ? 45 : 20);
            }
            check (ok && off < 2, line);      // one odd reading can be the pitch detector
        }
    }

    if (what == "engine")
    {
        std::cout << "Extremes stay finite and bounded\n";
        juce::Random r (3);
        for (int round = 0; round < 24; ++round)
        {
            Processor p; const auto n = p.library->list().size();
            for (int q = 0; q < numParams; ++q) if (q != master) { const auto& s = specs[q]; p.param (q).setValueNotifyingHost (s.kind == C || s.kind == I ? r.nextFloat() : r.nextInt (3) == 0 ? (float) r.nextInt (2) : r.nextFloat()); }
            for (int l = 0; l < numLayers; ++l) { p.setValue (lp (l, a_on), 1); p.setValue (lp (l, a_src), (float) (1 + r.nextInt ((int) n - 1))); p.setValue (lp (l, a_klo), 0); p.setValue (lp (l, a_khi), 127); }
            auto b = play (p, { 24, 60, 79, 108 }, 0.6, 1.0, round % 2 ? 44100 : 96000, 333);
            if (! finite (b) || b.getMagnitude (0, b.getNumSamples()) > 1.0f) check (false, "round " + juce::String (round) + " peak " + juce::String (b.getMagnitude (0, b.getNumSamples())));
        }
        check (true, "24 random patches played");

        std::cout << "No stuck notes\n";
        for (int mode = 0; mode < 3; ++mode) for (int arp = 0; arp < 2; ++arp)
        {
            Processor p; p.initialise(); p.setValue (voice_mode, (float) mode); p.setValue (arp_on, (float) arp); p.setValue (b_on, 1); p.setValue (b_arp, 0); p.setValue (rev_level, 0); p.setValue (dly_level, 0);
            p.setRateAndBufferSizeDetails (48000, 128); p.prepareToPlay (48000, 128); p.loadSoundsNow();
            juce::Random q (5); juce::AudioBuffer<float> b (2, 128); std::vector<int> down;
            for (int i = 0; i < 3000; ++i)
            {
                juce::MidiBuffer m;
                if (down.size() < 12 && q.nextInt (3) == 0) { const int k = 30 + q.nextInt (60); if (std::find (down.begin(), down.end(), k) == down.end()) { down.push_back (k); m.addEvent (juce::MidiMessage::noteOn (1, k, 0.7f), q.nextInt (128)); } }
                else if (! down.empty() && q.nextInt (3) == 0) { const auto k = (size_t) q.nextInt ((int) down.size()); m.addEvent (juce::MidiMessage::noteOff (1, down[k]), q.nextInt (128)); down.erase (down.begin() + (long) k); }
                p.processBlock (b, m);
            }
            juce::MidiBuffer m; for (int k : down) m.addEvent (juce::MidiMessage::noteOff (1, k), 0);
            p.processBlock (b, m); m.clear(); for (int i = 0; i < 1500; ++i) p.processBlock (b, m);
            check (b.getMagnitude (0, 128) < 1.0e-4f, "mode " + juce::String (mode) + (arp ? " with arp" : "") + " left " + juce::String (dB (b.getMagnitude (0, 128)), 0) + " dB");
        }

        std::cout << "Arpeggiator timing against the song\n";
        for (double start : { 0.0, 7.0, 3.9 })
        {
            Processor p; clean (p); Host h; h.playing = true; h.ppq = start; p.setPlayHead (&h);
            p.setValue (a_src, (float) p.library->names().indexOf ("Marimba")); p.setValue (arp_on, 1); p.setValue (arp_div, 14); p.setValue (arp_gate, 0.3f); p.setValue (a_ar, 0.01f);
            p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256); p.loadSoundsNow();
            std::vector<double> hits; double loud = -9; juce::AudioBuffer<float> b (2, 256);
            for (int i = 0; i < 400; ++i)
            {
                juce::MidiBuffer m; if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
                p.processBlock (b, m);
                for (int k = 0; k < 256; ++k) if (std::abs (b.getSample (0, k)) > 0.004f) { const double t = h.ppq + k / 24000.0; if (t - loud > 0.03) hits.push_back (t); loud = t; }
                h.ppq += 256 / 24000.0;
            }
            double worst = 0; for (double t : hits) worst = juce::jmax (worst, std::abs (t * 4 - std::round (t * 4)) / 4 * 500);
            check (hits.size() >= 15 && worst < 6, "from beat " + juce::String (start, 1) + ": " + juce::String ((int) hits.size()) + " hits, worst " + juce::String (worst, 2) + " ms from the grid");
            p.setPlayHead (nullptr);
        }

        std::cout << "Orb\n";
        {
            // With the orb in a corner only that layer should sound.
            for (int l = 0; l < 4; ++l)
            {
                float levels[2];
                for (int off = 0; off < 2; ++off)
                {
                    Processor p; clean (p); p.setValue (orb_blend, 1); p.setValue (orb_x, (float) (l & 1)); p.setValue (orb_y, l & 2 ? 0.0f : 1.0f);
                    for (int k = 0; k < 4; ++k) { p.setValue (lp (k, a_on), off ? (float) (k != l) : (float) (k == l)); p.setValue (lp (k, a_src), 41); }
                    levels[off] = play (p, { 60 }, 0.8, 0.8).getRMSLevel (0, 4800, 30000);
                }
                check (levels[0] > 0.02f && levels[1] < 1.0e-4f, juce::String ("corner ") + "ABCD"[l] + ": own layer " + juce::String (dB (levels[0]), 1) + " dB, others " + juce::String (dB (levels[1]), 0) + " dB");
            }
        }

        std::cout << "Loops and grains have no clicks\n";
        for (const char* name : { "Silk Swarm", "String Orchestra", "Choir Aah", "Church Organ", "Flute" }) for (int mode : { 0, 2 })
        {
            Processor p; clean (p); p.setValue (a_src, (float) p.library->names().indexOf (name)); p.setValue (a_mode, (float) mode); p.setValue (a_pos, 0.4f * (float) (mode == 2));
            auto b = play (p, { 55 }, 9, 9); float worst = 0, usual = 0;
            for (int k = 24000; k < b.getNumSamples() - 2; ++k) { const float j = std::abs (b.getSample (0, k + 1) - 2 * b.getSample (0, k) + b.getSample (0, k - 1)); worst = juce::jmax (worst, j); usual += j; }
            usual /= (float) b.getNumSamples(); check (worst < usual * 22, juce::String (name) + (mode ? " grains" : " loop") + ": sharpest corner " + juce::String (worst / usual, 1) + " times the average");
        }
    }

    if (what == "state")
    {
        juce::Random r (9);
        for (int i : { 0, 12, 40 })
        {
            Processor p; p.loadFactoryPreset (i); p.vary (1.0f); juce::MemoryBlock m; p.getStateInformation (m);
            Processor q; q.setStateInformation (m.getData(), (int) m.getSize()); float worst = 0;
            for (int k = 0; k < numParams; ++k) worst = juce::jmax (worst, std::abs (toNorm (specs[k], p.value (k)) - toNorm (specs[k], q.value (k))));
            check (worst < 0.002f && q.presetName == p.presetName, "saved and reopened: worst difference " + juce::String (worst, 5));
            const float before = p.value (a_level); p.invent(); p.undo(); check (std::abs (p.value (a_level) - before) < 0.001f, "undo");
        }
        {
            // Your own sample: write a tone at a known pitch, import it, and play it back at another.
            const auto f = out.getChildFile ("tone.wav"); juce::AudioBuffer<float> b (2, 48000);
            for (int k = 0; k < 48000; ++k) { float x = 0; for (int h = 1; h < 8; ++h) x += std::sin (6.2831853f * 311.127f * (float) h * (float) k / 48000) / (float) h; b.setSample (0, k, x * 0.2f); b.setSample (1, k, x * 0.2f); }
            save (b, f); Processor p; clean (p); juce::String e; const bool ok = p.importSample (0, f, e); auto a = play (p, { 57 }, 0.7, 0.8);
            const float heard = Sound::detectNote (a.getReadPointer (0), a.getNumSamples(), 48000); check (ok && std::abs (heard - 57) < 0.1f, "imported E flat tone plays A as note " + juce::String (heard, 2));
            juce::MemoryBlock m; p.getStateInformation (m); Processor q; q.setStateInformation (m.getData(), (int) m.getSize()); f.deleteFile(); auto c = play (q, { 57 }, 0.7, 0.8);
            check (std::abs (a.getRMSLevel (0, 0, 30000) - c.getRMSLevel (0, 0, 30000)) < 0.001f && q.soundName (0) == "tone", "sample travels inside the project (" + juce::String (m.getSize() / 1024) + " KB)");
            check (! p.importSample (0, out.getChildFile ("missing.wav"), e) && e.isNotEmpty(), "missing file refused: " + e);
        }
        int quiet = 0, loud = 0; float lo = 0, hi = -100;
        for (int i = 0; i < 24; ++i) { Processor p; p.invent(); auto b = play (p, { 48, 55, 60, 64 }, 1.5, 1.6); const float d = dB (b.getRMSLevel (0, 0, 72000)); lo = juce::jmin (lo, d); hi = juce::jmax (hi, d); quiet += d < -34; loud += d > -9 || ! finite (b); }
        check (quiet == 0 && loud == 0, "24 invented sounds between " + juce::String (lo, 1) + " and " + juce::String (hi, 1) + " dB");
        // Hammer the loader while playing, as fast preset browsing does.
        Processor p; p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256); juce::AudioBuffer<float> b (2, 256); bool ok = true;
        for (int i = 0; i < 6000; ++i) { juce::MidiBuffer m; if (i % 40 == 0) m.addEvent (juce::MidiMessage::noteOn (1, 40 + r.nextInt (40), 0.8f), 0); if (i % 97 == 0) p.loadFactoryPreset (r.nextInt ((int) factoryPresets.size())); if (i % 300 == 0) p.prepareToPlay (48000, 256); p.processBlock (b, m); ok = ok && finite (b); if (i % 10 == 0) juce::Thread::sleep (1); }
        check (ok, "fast preset browsing while playing");
    }
    if (what == "shot")
    {
        Processor p; const int which = part.getIntValue(); p.loadFactoryPreset (which); p.prepareToPlay (48000, 256); p.loadSoundsNow();
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); juce::AudioBuffer<float> b (2, 256);
        for (int i = 0; i < 400; ++i) { juce::MidiBuffer m; if (i == 0) for (int k : { 48, 55, 60, 64 }) { m.addEvent (juce::MidiMessage::noteOn (1, k, 0.8f), 0); } p.processBlock (b, m); }
        const int views[][3] = { { 0, 0, -9 }, { 1, 1, -9 }, { 2, 2, -9 }, { 3, 3, -9 }, { 0, 0, -1 }, { 0, 0, 1 } };
        for (int i = 0; i < 6; ++i)
        {
            const auto image = drawEditor (*e, views[i][0], views[i][1], views[i][2]); auto f = out.getChildFile ("shot" + juce::String (i) + ".png"); f.deleteFile();
            juce::FileOutputStream o (f); check (juce::PNGImageFormat().writeImageToStream (image, o), f.getFileName());
        }
    }
    std::cout << (failures ? juce::String (failures) + " FAILED\n" : juce::String ("all passed\n"));
    return failures ? 1 : 0;
}
