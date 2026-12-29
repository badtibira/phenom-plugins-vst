#pragma once
// Finds a newer version of the plugins. The installer remembers the folder it was run from; a newer installer put in
// that folder, with a version.txt beside it, is offered in the window. Nothing is sent or fetched over the internet.
#include <juce_cryptography/juce_cryptography.h>

namespace ps
{
struct Update
{
    juce::String version, news; juce::File installer;
    bool found() const { return version.isNotEmpty(); }

    // version.txt: the version, the SHA-256 of the installer, then what is new.
    static Update find (const juce::File& folder, const juce::String& current)
    {
        Update u; const auto text = folder.getChildFile ("version.txt"), exe = folder.getChildFile ("Phenom-Plugins-Setup.exe"); if (! exe.existsAsFile() || text.getSize() <= 0 || text.getSize() > 65536) return u;
        const auto lines = juce::StringArray::fromLines (text.loadFileAsString()); const auto v = lines[0].trim(); if (! newer (v, current)) return u; u.version = v; u.sum = lines[1].trim(); u.news = lines[2].trim(); u.installer = exe; return u;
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
    bool complete() const { return juce::SHA256 (installer).toHexString().equalsIgnoreCase (sum); }      // false while it is still being copied
    static bool newer (const juce::String& a, const juce::String& b)
    {
        if (a.isEmpty() || ! a.containsOnly ("0123456789.")) return false; const auto x = juce::StringArray::fromTokens (a, ".", {}), y = juce::StringArray::fromTokens (b, ".", {});
        for (int i = 0; i < juce::jmax (x.size(), y.size()); ++i) if (const int d = x[i].getIntValue() - y[i].getIntValue()) return d > 0; return false;
    }
private:
    juce::String sum;
};
}
