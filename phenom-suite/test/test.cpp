// Runs the suite's engine and window. The plugins are looked for four folders above this program.
// suite_test load|setups|route|state|old|fx|two|macro|update|show [folder or number]
#include "Processor.h"
#include "Update.h"
#include <iostream>
using namespace ps; using Audio = juce::AudioBuffer<float>; constexpr double SR = 48000;
#if JUCE_WINDOWS     // Wine has no vertical blank, so windows there must be told to draw
extern "C" __declspec(dllimport) int __stdcall RedrawWindow (void*, const void*, void*, unsigned);
static void redraw (juce::Component& c) { RedrawWindow (c.getWindowHandle(), nullptr, nullptr, 0x181); }
#else
static void redraw (juce::Component&) {}
#endif
static int failures = 0; static void check (bool ok, const juce::String& s) { if (! ok) ++failures; std::cout << (ok ? "  ok   " : "  FAIL ") << s << std::endl; }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static float dB (const Audio& b, int from = 0) { return juce::Decibels::gainToDecibels (juce::jmax (b.getRMSLevel (0, from, b.getNumSamples() - from), b.getRMSLevel (1, from, b.getNumSamples() - from))); }
static juce::String n1 (double x) { return juce::String (x, 1); }
struct Song : juce::AudioPlayHead { double ppq = 0; bool playing = true; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (120.0); i.setPpqPosition (ppq); i.setIsPlaying (playing); i.setTimeInSeconds (ppq / 2); i.setTimeSignature (TimeSignature { 4, 4 }); return i; } };
struct Host
{
    explicit Host (bool instrument = true) : p (instrument) { p.setPlayHead (&song); p.setRateAndBufferSizeDetails (SR, 512); p.prepareToPlay (SR, 512); }
    void ready() { for (int i = 0; i < 100 && p.rack == nullptr; ++i) pump (20); settle(); }
    void settle() { Audio b (2, 512); juce::MidiBuffer m; const bool was = song.playing; song.playing = false; for (int i = 0; i < 60; ++i) { b.clear(); p.processBlock (b, m); pump (50); } song.playing = was; }
    Audio run (double seconds, std::function<void (Audio&, juce::MidiBuffer&, int)> feed = {})
    {
        for (auto& x : p.peaks) x = 0; const int total = (int) (seconds * SR); Audio out (2, total); juce::Random r (3); for (int at = 0; at < total;) { const int n = juce::jmin (total - at, 100 + r.nextInt (900)); Audio b (2, n); b.clear(); juce::MidiBuffer m; if (feed) feed (b, m, at); p.processBlock (b, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, at, b, c, 0, n); at += n; if (song.playing) song.ppq += n / SR * 2; } return out;
    }
    void only (int slot) { for (int i = 0; i < numSlots; ++i) p.setValue (sp (i, a_solo), i == slot); }
    Song song; Processor p;
};
static double onset (const Audio& b, float over = 0.003f) { for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > over) return i / SR; return -1; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String what (argc > 1 ? argv[1] : "load"), arg (argc > 2 ? argv[2] : "");
    if (what == "load")
    {
        const auto t = juce::Time::getMillisecondCounter(); { Processor look (true); juce::MemoryBlock b; look.getStateInformation (b); check (look.rack == nullptr, "looking at the plugin loads nothing"); } const auto t2 = juce::Time::getMillisecondCounter(); Host h; check (h.p.wake(), "loads"); const auto t3 = juce::Time::getMillisecondCounter();
        std::cout << "  scan " << int (t2 - t) << " ms, load " << int (t3 - t2) << " ms" << std::endl; for (int i = 0; i < numSlots; ++i) check (h.p.rack->plugin (i) != nullptr, juce::String (slots[i].name) + " " + h.p.rack->problem (i));
        h.settle(); for (int i = 0; i < numSlots; ++i) { auto* p = h.p.peer (i); check (p != nullptr, juce::String (slots[i].name) + " joined: " + (p ? p->label + ", " + phenom::followNames[p->follow] : juce::String())); }
        const auto a = h.run (8); check (dB (a) > -40, "plays, " + n1 (dB (a)) + " dB, peak " + juce::String (a.getMagnitude (0, a.getNumSamples()), 2)); h.song.playing = false; h.run (4); const auto s = h.run (1); check (dB (s) < -60, "silent when stopped: " + n1 (dB (s)));
        const auto k = h.run (1, [] (Audio&, juce::MidiBuffer& m, int at) { if (at == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0); }); check (dB (k) > -50, "keyboard plays Layers, " + n1 (dB (k)));
        const double t0 = juce::Time::getMillisecondCounterHiRes(); h.song.playing = true; h.run (10); std::cout << "  uses " << n1 ((juce::Time::getMillisecondCounterHiRes() - t0) / 100) << "% of one core" << std::endl;
    }
    if (what == "setups")
    {
        Host h; h.ready();
        for (auto& s : setups)
        {
            h.p.apply (s); h.settle(); h.song.ppq = 0; const auto a = h.run (24); const float peak = a.getMagnitude (0, a.getNumSamples()); juce::String each; bool all = true;
            for (int i = 0; i < numSlots; ++i) if (s.use[i].part >= 0) { auto* p = h.p.peer (i); const float x = h.p.peaks[i]; const bool named = i == slChords ? p->label == s.song : juce::String (s.use[i].preset).isEmpty() || p->label == s.use[i].preset; each << "  " << slots[i].id << " " << p->label << " " << n1 (juce::Decibels::gainToDecibels (x)) << (named ? "" : " WRONG SOUND"); all = all && named && x > 0.01f; }
            check (all && dB (a) > -28 && peak < 1.0f, juce::String (s.name) + ": " + n1 (dB (a)) + " dB, peak " + n1 (juce::Decibels::gainToDecibels (peak)) + each);
        }
    }
    if (what == "route")
    {
        Host h; h.ready(); h.p.apply (setups[7]); h.settle(); check (h.p.getLatencySamples() > 0, "metal delay " + juce::String (h.p.getLatencySamples()));
        // The same keys through the mix and through Phenom Metal come out together.
        h.song.playing = false; h.run (3); auto hit = [] (Audio&, juce::MidiBuffer& m, int at) { if (at == 0) { for (int n : { 40, 47, 52 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 1.0f), 0); } }; auto off = [] (Audio&, juce::MidiBuffer& m, int at) { if (at == 0) m.addEvent (juce::MidiMessage::allNotesOff (1), 0); };
        h.p.setValue (sp (slLayers, a_route), toMix); h.p.setValue (sp (slLayers, a_solo), 1); const double dry = onset (h.run (1.5, hit)); h.run (4, off); h.p.setValue (sp (slLayers, a_route), toMetal); const auto w = h.run (1.5, hit); const double wet = onset (w); h.run (4, off);
        check (dry > 0 && std::abs (dry - wet) < 0.03, "through metal " + n1 (wet * 1000) + " ms, straight " + n1 (dry * 1000) + " ms"); check (dB (w) > -35, "solo is heard through metal " + n1 (dB (w)));
        h.p.setValue (sp (slLayers, a_mute), 1); const auto m = h.run (1.5, hit); h.run (4, off); check (dB (m) < -50, "mute " + n1 (dB (m))); h.p.setValue (sp (slLayers, a_mute), 0);
        h.p.setValue (sp (slMetal, a_on), 0); pump (300); check (h.p.getLatencySamples() == 0, "no delay without metal"); h.p.setValue (sp (slVoice, a_on), 1); h.p.setValue (sp (slLayers, a_route), toVoice); h.settle(); const auto v = h.run (1.5, hit); check (dB (v) > -45, "through voice " + n1 (dB (v)));
    }
    if (what == "state")
    {
        juce::MemoryBlock saved, again; Audio before; juce::StringArray names; { Host h; h.ready(); h.p.apply (setups[4]); h.settle(); h.p.setValue (sp (slTables, a_pan), -0.5f); h.p.page = 2; h.p.assign (3, { slTables, 5 }); h.p.setValue (macro1 + 3, 0.6f); h.song.ppq = 0; h.p.getStateInformation (saved); before = h.run (6); for (int i = 0; i < 3; ++i) names.add (h.p.peer (i)->label); }
        std::cout << "  " << (int) saved.getSize() / 1024 << " kB" << std::endl;
        Host h; h.p.setStateInformation (saved.getData(), (int) saved.getSize()); h.settle(); for (int i = 0; i < 3; ++i) check (h.p.peer (i)->label == names[i], "sound back: " + h.p.peer (i)->label); check (h.p.page == 2 && h.p.macros[3].to.slot == slTables && std::abs (h.p.value (sp (slTables, a_pan)) + 0.5f) < 0.01f, "page, macro and pan back"); check (h.p.peer (slTables)->follow == phenom::followChordsRuns, "part back");
        const auto after = h.run (6); check (std::abs (dB (before) - dB (after)) < 2, "same level " + n1 (dB (before)) + " / " + n1 (dB (after)));
        std::atomic<bool> done { false }; Host early; early.p.setStateInformation (saved.getData(), (int) saved.getSize()); { std::thread t ([&] { early.p.getStateInformation (again); done = true; }); while (! done) pump (10); t.join(); } check (again.getSize() > 1000, "saved right after opening");
        Host late (true); late.ready(); std::thread t ([&] { late.p.setStateInformation (saved.getData(), (int) saved.getSize()); }); t.join(); { done = false; std::thread u ([&] { late.p.getStateInformation (again); done = true; }); while (! done) pump (10); u.join(); check (again.getSize() > 1000, "saved from another thread"); } late.settle(); check (late.p.peer (slTables)->label == names[slTables], "opened from another thread");
        for (int i = 0; i < 20; ++i) { juce::MemoryBlock bad (saved); bad.setSize (bad.getSize() / (size_t) (i + 2)); late.p.setStateInformation (bad.getData(), (int) bad.getSize()); } late.settle(); check (true, "damaged settings do no harm");
        juce::File::getCurrentWorkingDirectory().getChildFile ("suite.state").replaceWithData (saved.getData(), saved.getSize());
    }
    if (what == "missing")      // run with a plugin taken away; suite.state comes from the state test
    {
        juce::MemoryBlock b, c; juce::File::getCurrentWorkingDirectory().getChildFile ("suite.state").loadFileAsData (b); Host h; h.p.setStateInformation (b.getData(), (int) b.getSize()); h.settle(); check (h.p.rack->plugin (slTables) == nullptr && h.p.rack->problem (slTables).isNotEmpty(), h.p.rack->problem (slTables)); check (dB (h.run (6)) > -45, "the others play");
        h.p.getStateInformation (c); auto text = [] (const juce::MemoryBlock& m) { auto x = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()); for (auto* e : x->getChildWithTagNameIterator ("Plugin")) if (e->getStringAttribute ("id") == "tables") return e->getAllSubText(); return juce::String(); }; check (text (b).isNotEmpty() && text (b) == text (c), "its settings are kept");
    }
    if (what == "fx")
    {
        Host h (false); h.ready(); h.song.playing = false; h.run (2); auto sing = [] (Audio& b, juce::MidiBuffer&, int at) { for (int i = 0; i < b.getNumSamples(); ++i) { float x = 0; for (int k = 1; k < 9; ++k) x += std::sin ((float) ((at + i) * 220.0 * k * juce::MathConstants<double>::twoPi / SR)) / (float) k; b.setSample (0, i, x * 0.15f); b.setSample (1, i, x * 0.15f); } };
        check (h.p.value (sp (slVoice, a_on)) > 0.5f, "voice is on"); for (auto* q : h.p.rack->plugin (slVoice)->getParameters()) if (q->getName (40) == "Hear Yourself") q->setValueNotifyingHost (1); pump (100); const auto v = h.run (2, sing); check (dB (v, 24000) > -35, "input through Phenom Voice " + n1 (dB (v, 24000))); h.p.setValue (in_route, toMix); const auto m = h.run (2, sing); Audio dry (2, 96000); juce::MidiBuffer none; sing (dry, none, 0); check (std::abs (dB (m, 24000) - dB (dry, 24000)) < 1, "input straight " + n1 (dB (m, 24000)) + " / " + n1 (dB (dry, 24000)));
        h.p.setValue (in_route, toMetal); h.p.setValue (sp (slMetal, a_on), 1); const auto t = h.run (3, sing); check (dB (t, 48000) > -35, "input through Phenom Metal " + n1 (dB (t, 48000)));
    }
    if (what == "two")
    {
        Host a, b; a.ready(); b.ready(); b.p.apply (setups[2]); b.settle(); phenom::SongInfo x, y; bool f = false; a.p.link->songInfo (x, f); b.p.link->songInfo (y, f); check (a.p.peer (slChords)->label == "Synthwave" && b.p.peer (slChords)->label == "Lo-fi", juce::String (x.keyName) + " and " + y.keyName); check (a.p.team.size() == 6 && b.p.team.size() == 6, "each has its own six");
        a.p.tell (slLayers, "next"); a.settle(); check (b.p.peer (slLayers)->label == "Midnight Tines" && a.p.peer (slLayers)->label != "Analog Dusk", "commands stay in their suite: " + a.p.peer (slLayers)->label);
    }
    if (what == "macro")
    {
        Host h; h.ready(); auto& all = h.p.rack->plugin (slTables)->getParameters(); all[7]->beginChangeGesture(); all[7]->endChangeGesture(); pump (50); const auto t = h.p.rack->lastTouch(); h.p.assign (0, { slTables, 7 }); h.p.setValue (macro1, 0.3f); h.run (0.1); check (std::abs (all[7]->getValue() - 0.3f) < 0.05f, h.p.macros[0].name + " follows the macro, last touch " + juce::String (t.slot) + "/" + juce::String (t.param));
        const auto was = h.p.peer (slChords)->label; h.p.tell (slChords, "play"); h.settle(); h.song.playing = false; const auto s = h.run (3); check (dB (s) > -45, "plays by itself " + n1 (dB (s))); h.p.tell (slChords, "play"); h.settle(); h.p.tell (slChords, "new"); h.p.shareOut(); h.settle(); check (h.p.peer (slChords)->label == was && h.p.peer (slLayers)->follow == phenom::followHeld && h.p.peer (slTables)->follow == phenom::followMelody, "new song of the same type, parts shared out");
    }
    if (what == "update")
    {
        auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ps_update"); d.deleteRecursively(); d.createDirectory(); auto e = d.getChildFile ("Phenom-Plugins-Setup.exe"), v = d.getChildFile ("version.txt"); e.replaceWithText ("abc"); check (! Update::find (d, "1.1.0").found(), "nothing without version.txt");
        v.replaceWithText ("1.10.0\r\nba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\r\nMore sounds\r\n"); auto u = Update::find (d, "1.9.3"); check (u.found() && u.complete() && u.news == "More sounds", "finds " + u.version); check (! Update::find (d, "1.10.0").found() && ! Update::find (d, "2.0").found(), "not when up to date"); e.replaceWithText ("ab"); check (! u.complete(), "half copied is refused"); v.replaceWithText ("<html>"); check (! Update::find (d, "1.0").found(), "nonsense is ignored"); d.deleteRecursively();
    }
    if (what == "vst3")        // <plugins folder>: the finished plugins, the way a host uses them
    {
        juce::VST3PluginFormat format; juce::MemoryBlock b;
        for (auto n : { "Phenom Suite", "Phenom Suite FX" })
        {
            juce::OwnedArray<juce::PluginDescription> d; const auto t0 = juce::Time::getMillisecondCounter(); format.findAllTypesForFile (d, juce::File (arg).getChildFile (juce::String (n) + ".vst3").getFullPathName()); const auto t1 = juce::Time::getMillisecondCounter(); juce::String e; if (d.isEmpty()) { check (false, juce::String (n) + " is not found"); continue; }
            for (int round = 0; round < 2; ++round)     // the second one opens what the first one saved
            {
                auto p = format.createInstanceFromDescription (*d[0], SR, 512, e); if (p == nullptr) { check (false, e); break; } Song song; p->setPlayHead (&song); if (round == 1) p->setStateInformation (b.getData(), (int) b.getSize()); p->prepareToPlay (SR, 512); song.playing = false;
                auto run = [&] (double seconds, int wait) { const int blocks = (int) (seconds * SR / 512); Audio out (2, blocks * 512), a (2, 512); for (int i = 0; i < blocks; ++i) { a.clear(); juce::MidiBuffer m; p->processBlock (a, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, i * 512, a, c, 0, 512); if (song.playing) song.ppq += 512 / SR * 2; if (wait) pump (wait); } return out; };
                for (int i = 0; i < 40; ++i) { run (0.011, 0); pump (100); } song.playing = true; const auto x = run (6, 1); check (dB (x) > -40, juce::String (n) + (round ? " reopened " : " new ") + n1 (dB (x)) + " dB, scan " + juce::String ((int) (t1 - t0)) + " ms, " + d[0]->manufacturerName + " " + d[0]->version + (d[0]->isInstrument ? " instrument" : " effect")); p->getStateInformation (b);
                std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorIfNeeded()); check (ed != nullptr && ed->getWidth() > 600, "window " + juce::String (ed != nullptr ? ed->getWidth() : 0)); if (ed != nullptr) { ed->addToDesktop (0); ed->setVisible (true); for (int i = 0; i < 20; ++i) { redraw (*ed); pump (50); } } ed.reset(); p->setPlayHead (nullptr);
            }
        }
    }
    if (what == "oldsave" || what == "oldopen")        // <plugins folder>: saves a changed state of each plugin; a newer build must open it and sound the same
    {
        juce::VST3PluginFormat format; for (auto& s : slots)
        {
            juce::OwnedArray<juce::PluginDescription> d; format.findAllTypesForFile (d, juce::File (arg).getChildFile (juce::String (s.name) + ".vst3").getFullPathName()); juce::String e; auto p = d.isEmpty() ? nullptr : format.createInstanceFromDescription (*d[0], SR, 512, e); if (p == nullptr) { check (false, juce::String (s.name) + " " + e); continue; }
            auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (s.id) + ".old"); juce::MemoryBlock b; auto& all = p->getParameters(); p->prepareToPlay (SR, 512); pump (300); juce::String values;
            if (what == "oldsave") { juce::Random r (9); for (int i = 3; i < all.size() - 3; i += 7) if (all[i]->isAutomatable()) all[i]->setValueNotifyingHost (r.nextFloat()); Audio a (juce::jmax (2, p->getTotalNumInputChannels()), 512); for (int i = 0; i < 20; ++i) { juce::MidiBuffer m; a.clear(); p->processBlock (a, m); pump (10); } p->getStateInformation (b); file.replaceWithData (b.getData(), b.getSize()); }
            else { file.loadFileAsData (b); p->setStateInformation (b.getData(), (int) b.getSize()); pump (300); }
            juce::StringPairArray now; for (auto* q : all) { auto n = q->getName (60); if (! n.startsWith ("MIDI CC") && q->isAutomatable()) now.set (n, juce::String (q->getValue(), 3)); }
            auto list = file.withFileExtension ("txt"); if (what == "oldsave") { juce::String t; for (auto& k : now.getAllKeys()) t << k << "=" << now[k] << "\n"; list.replaceWithText (t); std::cout << "  saved " << s.name << ", " << now.size() << " settings" << std::endl; }
            else { int wrong = 0, n = 0; juce::String first; for (auto& l : juce::StringArray::fromLines (list.loadFileAsString())) if (l.containsChar ('=')) { ++n; const auto k = l.upToLastOccurrenceOf ("=", false, false); if (std::abs (now[k].getFloatValue() - l.fromLastOccurrenceOf ("=", false, false).getFloatValue()) > 0.002f) { ++wrong; first << k << " " << l.fromLastOccurrenceOf ("=", false, false) << ">" << now[k] << "; "; } } check (n > 10 && wrong == 0, juce::String (s.name) + ": " + juce::String (n) + " settings, " + juce::String (wrong) + " different " + first.substring (0, 200)); }
        }
    }
    if (what == "online")       // <address of a releases folder> [good|broken|away]
    {
        const juce::String way (argc > 3 ? argv[3] : "good"); Online::target().deleteFile(); { Online o; o.site = arg; auto wait = [&] { for (int i = 0; i < 400 && (o.stage == Online::checking || o.stage == Online::downloading); ++i) pump (50); }; o.check ("1.1.0", true); wait(); auto u = o.latest();
        if (way == "away") check (o.stage == Online::unreachable && ! u.found(), "quiet when it can't be reached");
        else { check (o.stage == Online::checked && u.found() && u.online, "finds " + u.version + ": " + u.news); o.download(); wait(); if (way == "good") check (o.stage == Online::ready && u.complete(), "downloaded and whole, " + juce::String (u.installer.getSize() / 1024) + " kB"); else check (o.stage == Online::failed && ! u.installer.exists() && ! u.installer.withFileExtension ("part").exists(), "a wrong file is refused and removed"); } }
        const auto t = juce::Time::getMillisecondCounter(); { Online o; o.site = arg; o.check ("1.1.0", true); pump (20); } check (juce::Time::getMillisecondCounter() - t < 3000, "closing during a check is quick"); { Online o; o.site = arg; o.check ("99.0", true); for (int i = 0; i < 100 && o.stage == Online::checking; ++i) pump (50); check (! o.latest().found(), "nothing when up to date"); }
        const bool was = Online::automatic(); Online::setAutomatic (false); { Online o; o.site = arg; o.check ("1.1.0", false); check (o.stage == Online::idle, "the switch turns it off"); } Online::setAutomatic (was);
    }
    if (what == "show")     // opens the window on page <arg> for a while, playing
    {
        struct Window : juce::DocumentWindow { Window() : DocumentWindow ("suite", juce::Colours::black, 0) {} void closeButtonPressed() override {} } w; auto h = std::make_unique<Host> (argc <= 3 || juce::String (argv[3]) != "fx"); h->p.page = arg.getIntValue(); if (argc > 4) h->p.online->site = argv[4]; h->ready(); std::unique_ptr<juce::AudioProcessorEditor> e (h->p.createEditor()); w.setUsingNativeTitleBar (false); w.setTitleBarHeight (0); w.setDropShadowEnabled (false); w.setContentNonOwned (e.get(), true); w.setTopLeftPosition (0, 0); w.setVisible (true);
        for (int i = 0; i < 160; ++i) { h->run (0.05); redraw (w); pump (50); } std::cout << "window " << e->getWidth() << "x" << e->getHeight() << std::endl; w.clearContentComponent(); e.reset(); pump (100); h.reset();
    }
    std::cout << (failures ? "FAILED" : "passed") << std::endl; return failures != 0;
}
