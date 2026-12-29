#pragma once
// Finds a newer version of the plugins, in two places: the folder the installer was last run from, and the latest
// release on GitHub. The online check only reads one small public file. A download starts only when someone asks for it,
// and it is run only if its SHA-256 matches.
#include <juce_cryptography/juce_cryptography.h>
#include <juce_events/juce_events.h>

namespace ps
{
struct Update
{
    juce::String version, news, sum; juce::File installer; bool online = false;
    bool found() const { return version.isNotEmpty(); }

    // version.txt: the version, the SHA-256 of the installer, then what is new.
    static Update parse (const juce::String& text, const juce::String& current)
    {
        Update u; const auto lines = juce::StringArray::fromLines (text); const auto v = lines[0].trim(), s = lines[1].trim(); if (! newer (v, current) || s.length() != 64 || ! s.containsOnly ("0123456789abcdefABCDEF")) return u; u.version = v; u.sum = s; u.news = lines[2].trim().substring (0, 200); return u;
    }
    static Update find (const juce::File& folder, const juce::String& current)
    {
        const auto text = folder.getChildFile ("version.txt"), exe = folder.getChildFile (setupName); if (! exe.existsAsFile() || text.getSize() <= 0 || text.getSize() > 65536) return {}; auto u = parse (text.loadFileAsString(), current); u.installer = exe; return u;
    }
    static Update find (const juce::String& current)
    {
       #if JUCE_WINDOWS
        const auto folder = juce::WindowsRegistry::getValue ("HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PhenomPlugins\\Source", {}, juce::WindowsRegistry::WoW64_64bit); if (juce::File::isAbsolutePath (folder)) return find (juce::File (folder), current);
       #else
        juce::ignoreUnused (current);
       #endif
        return {};
    }
    bool complete() const { return installer.existsAsFile() && juce::SHA256 (installer).toHexString().equalsIgnoreCase (sum); }      // false while it is still being copied
    static bool newer (const juce::String& a, const juce::String& b)
    {
        if (a.isEmpty() || a.length() > 20 || ! a.containsOnly ("0123456789.")) return false; const auto x = juce::StringArray::fromTokens (a, ".", {}), y = juce::StringArray::fromTokens (b, ".", {});
        for (int i = 0; i < juce::jmax (x.size(), y.size()); ++i) if (const int d = x[i].getIntValue() - y[i].getIntValue()) return d > 0; return false;
    }
    static constexpr const char* setupName = "Phenom-Plugins-Setup.exe";
};

// The online part. One for all the suites in a project; it works on a thread of its own so that nothing waits for the network.
class Online : private juce::Thread
{
public:
    enum Stage { idle, checking, checked, unreachable, downloading, ready, failed };
    Online() : Thread ("Phenom Suite updates") {}
    ~Online() override { signalThreadShouldExit(); { const juce::ScopedLock sl (lock); if (stream != nullptr) stream->cancel(); } stopThread (20000); }

    static juce::File offSwitch() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Phenom Suite").getChildFile ("no-online-check"); }
    static bool automatic() { return ! offSwitch().exists(); }
    static void setAutomatic (bool on) { if (on) offSwitch().deleteFile(); else offSwitch().create(); }

    void check (const juce::String& current, bool asked)      // by itself at most every six hours
    {
        const auto now = juce::Time::currentTimeMillis(); if (isThreadRunning() || stage == ready || (! asked && (! automatic() || (last != 0 && now - last < 6 * 3600 * 1000)))) return; last = now; have = current; fetching = false; stage = checking; startThread();
    }
    void download() { if (isThreadRunning() || ! latest().found()) return; progress = 0; fetching = true; stage = downloading; startThread(); }
    Update latest() const { const juce::ScopedLock sl (lock); return news; }
    std::atomic<int> stage { idle }; std::atomic<float> progress { 0 };
    juce::String site { "https://github.com/badtibira/phenom-plugins-vst/releases" };       // tests point it elsewhere
    static juce::File target() { return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Phenom Plugins update").getChildFile (Update::setupName); }

private:
    void run() override
    {
        if (! fetching)
        {
            juce::MemoryOutputStream text; if (! fetch (site + "/latest/download/version.txt", text, 65536)) { stage = unreachable; return; }
            auto u = Update::parse (text.toUTF8(), have); u.online = true; u.installer = target(); { const juce::ScopedLock sl (lock); news = u; } stage = checked; return;
        }
        auto u = latest(); if (u.complete()) { stage = ready; return; }      // fetched before
        const auto file = target(), part = file.withFileExtension ("part"); part.deleteFile(); bool ok = file.getParentDirectory().createDirectory().wasOk();
        if (ok) { juce::FileOutputStream out (part); ok = out.openedOk() && fetch (site + "/download/v" + u.version + "/" + Update::setupName, out, 256 << 20); out.flush(); ok = ok && out.getStatus().wasOk(); }
        u.installer = part; ok = ok && u.complete() && file.deleteFile() && part.moveFileTo (file); if (! ok) part.deleteFile(); stage = ok ? ready : failed;
    }
    bool fetch (const juce::String& address, juce::OutputStream& out, juce::int64 most)
    {
        { const juce::ScopedLock sl (lock); if (threadShouldExit()) return false; stream = std::make_unique<juce::WebInputStream> (juce::URL (address), false); stream->withConnectionTimeout (10000).withNumRedirectsToFollow (8); }
        bool ok = stream->connect (nullptr) && stream->getStatusCode() == 200; const auto size = stream->getTotalLength(); juce::int64 got = 0; juce::HeapBlock<char> b (65536);
        while (ok && ! threadShouldExit() && ! stream->isExhausted()) { const int n = stream->read (b, 65536); if (n < 0) ok = false; if (n <= 0) break; got += n; ok = got <= most && out.write (b, (size_t) n); if (size > 0) progress = (float) got / (float) size; }
        ok = ok && ! threadShouldExit() && got > 0 && (size <= 0 || got == size); const juce::ScopedLock sl (lock); stream.reset(); return ok;
    }
    juce::CriticalSection lock; Update news; juce::String have; std::unique_ptr<juce::WebInputStream> stream; bool fetching = false; juce::int64 last = 0;
};
}
