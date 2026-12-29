// Offline checks: every preset makes sane sound, tuning, aliasing, saved state, speed, and a screenshot.
#include "Processor.h"
#include <chrono>
#include <iostream>
using namespace tf;

static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl; }

static juce::AudioBuffer<float> play (Processor& p, std::vector<int> notes, double hold, double total, double rate = 48000, int block = 256)
{
    p.setRateAndBufferSizeDetails (rate, block);
    p.prepareToPlay (rate, block);
    juce::AudioBuffer<float> out (2, (int) (total * rate) / block * block);
    for (int at = 0; at < out.getNumSamples(); at += block)
    {
        juce::MidiBuffer midi;
        for (int n : notes)
        {
            if (at == 0) midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 3);
            const int off = (int) (hold * rate);
            if (off >= at && off < at + block) midi.addEvent (juce::MidiMessage::noteOff (1, n), off - at);
        }
        juce::AudioBuffer<float> b (out.getArrayOfWritePointers(), 2, at, block);
        p.processBlock (b, midi);
    }
    return out;
}

static std::vector<float> spectrum (const juce::AudioBuffer<float>& b, int start)
{
    constexpr int order = 15, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> d ((size_t) n * 2);
    for (int i = 0; i < n; ++i)
    {
        const float x = juce::MathConstants<float>::twoPi * (float) i / n;
        d[(size_t) i] = b.getSample (0, start + i) * (0.35875f - 0.48829f * std::cos (x) + 0.14128f * std::cos (2 * x) - 0.01168f * std::cos (3 * x));
    }
    fft.performFrequencyOnlyForwardTransform (d.data(), true);
    d.resize (n / 2);
    return d;
}

// Wavetables coming from another Phenom plugin.
static int linkTest()
{
    auto shape = [] (float bright) { std::vector<float> w (2048 * 8); for (int i = 0; i < (int) w.size(); ++i) { const float x = 6.2831853f * (float) (i % 2048) / 2048; w[(size_t) i] = 0.6f * std::sin (x) + bright * std::sin (9 * x); } return w; };
    auto high = [] (const juce::AudioBuffer<float>& b) { double d = 0, s = 0; for (int i = 1; i < b.getNumSamples(); ++i) { d += juce::square (b.getSample (0, i) - b.getSample (0, i - 1)); s += juce::square (b.getSample (0, i)); } return std::sqrt (d / s); };
    Processor voice; phenom::Link from (voice, phenom::kindVoice); from.shareTable (0, "Loop 1", shape (0));
    Processor p; check (p.link.tables().contains ("Phenom Voice: Loop 1"), "a loop is offered"); check (p.useShared (0, "Phenom Voice: Loop 1") && p.sharedName (0) == "Phenom Voice: Loop 1", "it can be picked"); check (p.currentTable (0)->name == "Loop 1", "its name shows");
    const double dull = high (play (p, { 60 }, 0.5, 0.6)); from.shareTable (0, "Loop 1", shape (0.4f)); p.followShared(); const double bright = high (play (p, { 60 }, 0.5, 0.6)); check (bright > dull * 1.5, "recording the loop again changes the sound");
    juce::MemoryBlock b; p.getStateInformation (b); from.removeTable (0); Processor q; q.setStateInformation (b.getData(), (int) b.getSize()); check (std::abs (high (play (q, { 60 }, 0.5, 0.6)) / bright - 1) < 0.02 && q.sharedName (0).isNotEmpty(), "the project keeps the wave without Phenom Voice");
    from.shareTable (0, "Loop 1", shape (0)); q.followShared(); check (std::abs (high (play (q, { 60 }, 0.5, 0.6)) / dull - 1) < 0.02, "and follows again when it is back");
    q.setValue (a_table, 3); q.followShared(); from.shareTable (0, "Loop 1", shape (0.4f)); q.followShared(); check ((int) q.value (a_table) == 3 && q.sharedName (0).isEmpty(), "choosing another table lets go"); p.initialise(); check (p.sharedName (0).isEmpty(), "so does a preset");
    p.link.setFollow (phenom::followBass); p.loadFactoryPreset (3); check (p.link.follow() == phenom::followBass, "a preset keeps the link"); check (std::isinf (p.getTailLengthSeconds()), "the host is told not to put it to sleep"); return failures;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && juce::String (argv[1]) == "link") return linkTest();
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();

    std::cout << "Presets\n";
    for (size_t i = 0; i < factoryPresets.size(); ++i)
    {
        Processor p; p.loadFactoryPreset ((int) i);
        const juce::String cat (factoryPresets[i].category);
        const auto notes = cat == "Bass" ? std::vector<int> { 36 } : cat == "Lead" ? std::vector<int> { 69 } : std::vector<int> { 48, 55, 60, 64 };
        const auto t0 = std::chrono::steady_clock::now();
        auto b = play (p, notes, 2.0, 4.0);
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0;
        bool finite = true; float jump = 0;
        for (int c = 0; c < 2; ++c) for (int k = 0; k < b.getNumSamples(); ++k) finite = finite && std::isfinite (b.getSample (c, k));
        const float peak = b.getMagnitude (0, b.getNumSamples()), rms = b.getRMSLevel (0, 0, 96000);
        juce::ignoreUnused (jump);
        check (finite && peak > 0.06f && peak < 1.0f, juce::String (factoryPresets[i].name).paddedRight (' ', 18)
            + " peak " + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB, rms " + juce::String (juce::Decibels::gainToDecibels (rms), 1)
            + " dB, " + juce::String (cpu * 100, 1) + "% of one core");
        juce::File f = outDir.getChildFile (juce::String (factoryPresets[i].name).replaceCharacter (' ', '_') + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), 48000, 2, 16, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    std::cout << "Tuning and aliasing (plain saw)\n";
    for (int note : { 33, 69, 93, 105 })
    {
        Processor p; p.setValue (a_pos, 0.667f);
        auto s = spectrum (play (p, { note }, 2, 2), 24000);
        const double f0 = 440 * std::pow (2.0, (note - 69) / 12.0), bin = 48000.0 / 32768;
        float top = 0; int at = 0;
        for (int i = 0; i < (int) s.size(); ++i) if (s[(size_t) i] > top) { top = s[(size_t) i]; at = i; }
        float alias = 0;
        for (int i = 20; i < (int) s.size(); ++i)
        {
            const double h = i * bin / f0;
            if (std::abs (h - std::round (h)) * f0 / bin > 6 || h < 0.5) alias = juce::jmax (alias, s[(size_t) i]);
        }
        const double db = 20 * std::log10 (alias / top);
        check (std::abs (at * bin - f0) < bin && db < -70, "note " + juce::String (note) + ": " + juce::String (at * bin, 1) + " Hz, loudest stray tone " + juce::String (db, 1) + " dB");
    }

    std::cout << "Table frames, warps and filters stay finite at extremes\n";
    {
        bool ok = true; float worst = 0;
        for (int warp = 0; warp < 8; ++warp) for (int type = 0; type < 7; ++type)
        {
            Processor p;
            p.setValue (a_warp, (float) warp); p.setValue (a_warpamt, 1); p.setValue (a_uni, 16); p.setValue (a_det, 1); p.setValue (a_table, (float) (1 + (warp * 7 + type) % 12)); p.setValue (a_pos, 1);
            p.setValue (b_on, 1); p.setValue (b_warp, (float) warp); p.setValue (b_warpamt, 1);
            p.setValue (flt_on, 1); p.setValue (flt_type, (float) type); p.setValue (flt_res, 1); p.setValue (flt_cut, 20000); p.setValue (flt_drive, 1);
            p.addModulation (srcLfo1, destForParam (flt_cut), 1.0f); p.addModulation (srcLfo2, destForParam (a_pos), 1.0f);
            for (int e : { dist_on, cho_on, dly_on, rev_on }) p.setValue (e, 1);
            p.setValue (dist_mode, (float) (type % 4)); p.setValue (dly_fb, 0.95f); p.setValue (rev_size, 1);
            auto b = play (p, { 24, 60, 108 }, 0.6, 1.0, 44100, 333);
            for (int k = 0; k < b.getNumSamples(); ++k) ok = ok && std::isfinite (b.getSample (0, k));
            worst = juce::jmax (worst, b.getMagnitude (0, b.getNumSamples()));
        }
        check (ok && worst < 12, "worst peak " + juce::String (juce::Decibels::gainToDecibels (worst), 1) + " dB");
    }

    std::cout << "Silence after release, stuck notes\n";
    for (int mode = 0; mode < 3; ++mode)
    {
        Processor p; p.setValue (voice_mode, (float) mode);
        p.setRateAndBufferSizeDetails (48000, 128); p.prepareToPlay (48000, 128);
        juce::Random r (5); juce::AudioBuffer<float> b (2, 128);
        std::vector<int> down;
        for (int i = 0; i < 4000; ++i)
        {
            juce::MidiBuffer m;
            if (down.size() < 30 && r.nextInt (3) == 0) { const int n = 30 + r.nextInt (60); if (std::find (down.begin(), down.end(), n) == down.end()) { down.push_back (n); m.addEvent (juce::MidiMessage::noteOn (1, n, 0.7f), r.nextInt (128)); } }
            else if (! down.empty() && r.nextInt (3) == 0) { const auto k = (size_t) r.nextInt ((int) down.size()); m.addEvent (juce::MidiMessage::noteOff (1, down[k]), r.nextInt (128)); down.erase (down.begin() + (long) k); }
            p.processBlock (b, m);
        }
        juce::MidiBuffer m; for (int n : down) m.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        p.processBlock (b, m); juce::MidiBuffer none;
        for (int i = 0; i < 1000; ++i) p.processBlock (b, none);
        check (b.getMagnitude (0, 128) == 0, juce::String ("mode ") + juce::String (mode) + " returns to silence");
    }

    std::cout << "Import and saved state\n";
    {
        const auto wav = outDir.getChildFile ("import_test.wav"); wav.deleteFile();
        juce::AudioBuffer<float> t (1, 2048 * 5);
        for (int i = 0; i < t.getNumSamples(); ++i) t.setSample (0, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * (float) (i % 2048) / 2048 * (float) (1 + i / 2048)));
        { std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (wav), 44100, 1, 24, {}, 0)); w->writeFromAudioSampleBuffer (t, 0, t.getNumSamples()); }
        Processor p; juce::String err;
        check (p.importTable (0, wav, err) && p.currentTable (0)->numFrames == 5, "imports a 5-frame table");
        p.setValue (a_pos, 1); p.setValue (a_rand, 0); p.setLfoPoints (1, { { 0, 0, 0.5f }, { 1, 1, 0 } }); p.addModulation (srcLfo2, destForParam (a_level), -0.4f);
        wav.deleteFile();
        juce::MemoryBlock m; p.getStateInformation (m);
        Processor q; q.setStateInformation (m.getData(), (int) m.getSize());
        auto x = play (p, { 57 }, 1, 1), y = play (q, { 57 }, 1, 1);
        float diff = 0; for (int i = 0; i < x.getNumSamples(); ++i) diff = juce::jmax (diff, std::abs (x.getSample (0, i) - y.getSample (0, i)));
        check (x.getMagnitude (0, 48000) > 0.05f && diff < 1.0e-3f, "a reloaded project sounds the same (difference " + juce::String (diff, 6) + ")");
    }

    {
        // Projects saved by 0.1.0, under the old name, must still open.
        Processor p; p.setValue (flt_cut, 432); juce::MemoryBlock m; p.getStateInformation (m);
        auto xml = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()); xml->setTagName ("Tidefold");
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        Processor q; q.setStateInformation (old.getData(), (int) old.getSize());
        check (std::abs (q.value (flt_cut) - 432) < 1 && q.value (mot_on) < 0.5f, "a project saved as Tidefold still opens");
    }

    std::cout << "Motion\n";
    {
        struct Head : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (120); i.setPpqPosition (ppq); i.setIsPlaying (true); return i; }
            double ppq = 0;
        };
        // One bar at 120 BPM is two seconds; read both positions across it.
        auto run = [] (int mode, std::vector<float>& pa, std::vector<float>& pb, std::vector<float>& loud, bool onlyB)
        {
            Processor p; Head head; p.setPlayHead (&head);
            p.setValue (b_on, 1); p.setValue (mot_on, 1); p.setValue (mot_mode, (float) mode); p.setValue (mot_amt, 1); if (onlyB) p.setValue (a_level, 0);
            p.setRateAndBufferSizeDetails (48000, 240); p.prepareToPlay (48000, 240); juce::AudioBuffer<float> b (2, 240);
            for (int i = 0; i < 400; ++i)
            {
                juce::MidiBuffer m; if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                head.ppq = i * 240 / 48000.0 * 2; p.processBlock (b, m);
                pa.push_back (p.liveMod[destForParam (a_pos)]); pb.push_back (p.liveMod[destForParam (b_pos)]); loud.push_back (b.getRMSLevel (0, 0, 240));
            }
        };
        std::vector<float> a, b, l; run (motTogether, a, b, l, false); float same = 0; for (size_t i = 0; i < a.size(); ++i) same = juce::jmax (same, std::abs (a[i] - b[i]));
        check (same < 1.0e-4f && a[0] < 0.02f && a[199] > 0.98f && a[399] < 0.02f, "together: both sweep the whole table once per bar, in step");
        a.clear(); b.clear(); l.clear(); run (motOpposite, a, b, l, false); float off = 0; for (size_t i = 0; i < a.size(); ++i) off = juce::jmax (off, std::abs (a[i] + b[i] - 1));
        check (off < 1.0e-4f && a[199] > 0.98f && b[199] < 0.02f, "opposite: one rises while the other falls");
        a.clear(); b.clear(); l.clear(); run (motMorph, a, b, l, true);
        check (l[4] < 0.02f * l[199] && l[395] < 0.02f * l[199] && l[199] > 0.01f, "A to B: B is silent on the bar line and full at mid-bar");
    }

    std::cout << "Load\n";
    {
        Processor p;
        for (int o : { 0, oscStride }) { p.setValue (a_on + o, 1); p.setValue (a_uni + o, 16); }
        p.setValue (flt_on, 1); for (int e : { dist_on, cho_on, dly_on, rev_on }) p.setValue (e, 1);
        const auto t0 = std::chrono::steady_clock::now();
        play (p, { 36, 40, 43, 48, 52, 55, 60, 64 }, 4, 4, 44100, 512);
        std::cout << "  8 notes, both oscillators at 16 unison, everything on: " << std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4 * 100 << "% of one core\n";
    }

    {
        Processor p; p.loadFactoryPreset (argc > 2 ? atoi (argv[2]) : 2);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        play (p, { 48, 55 }, 5, 0.7);
        e->setVisible (true);
        juce::Timer::callAfterDelay (600, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
        const auto f = outDir.getChildFile ("editor.png"); f.deleteFile(); juce::FileOutputStream s (f);
        check (juce::PNGImageFormat().writeImageToStream (image, s), "editor drawn at " + juce::String (e->getWidth()) + " x " + juce::String (e->getHeight()));
        std::function<juce::TextButton* (juce::Component*)> find = [&] (juce::Component* c) -> juce::TextButton*
        {
            if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "Matrix") return b;
            for (auto* k : c->getChildren()) if (auto* b = find (k)) return b;
            return nullptr;
        };
        if (auto* b = find (e.get())) b->onClick();
        e->setSize (826, 580);
        juce::Timer::callAfterDelay (200, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        const auto f2 = outDir.getChildFile ("editor_matrix.png"); f2.deleteFile(); juce::FileOutputStream s2 (f2);
        check (juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f), s2), "matrix page drawn at 70% size");
    }
    std::cout << (failures == 0 ? "All checks passed\n" : juce::String (failures) + " checks FAILED\n");
    return failures;
}
