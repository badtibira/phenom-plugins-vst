#include "Sounds.h"

namespace pc
{
namespace
{
// The parts of a SoundFont file that matter for playing it. Samples stay on disk until a preset needs them.
struct Font
{
    struct Bag { int gen; }; struct Gen { int op; juce::int16 amount; };
    struct Head { juce::String name; int bank, program, bag; }; struct Inst { int bag; };
    struct Sample { juce::uint32 start, end, loopStart, loopEnd, rate; int root, cents, link, type; };
    std::vector<Head> presets; std::vector<Inst> insts; std::vector<Bag> pbags, ibags; std::vector<Gen> pgens, igens; std::vector<Sample> samples;
    juce::int64 dataAt = 0, dataSize = 0;

    static juce::String text (const char* p) { char b[21] {}; std::memcpy (b, p, 20); juce::String s; for (int i = 0; i < 20 && b[i]; ++i) s << juce::String::charToString ((juce::juce_wchar) (b[i] >= 32 && b[i] < 127 ? b[i] : '?')); return s.trim(); }

    bool read (const juce::File& f, juce::String& error)
    {
        juce::FileInputStream in (f); error = "That file is not a SoundFont (.sf2) this plugin can read.";
        if (! in.openedOk()) { error = "That file could not be opened."; return false; }
        char id[5] {}; if (in.read (id, 4) != 4 || juce::String (id) != "RIFF") return false;
        in.readInt(); in.read (id, 4); if (juce::String (id) != "sfbk") return false;
        const juce::int64 total = in.getTotalLength(); std::map<juce::String, juce::MemoryBlock> tables;
        while (in.getPosition() + 8 <= total)
        {
            if (in.read (id, 4) != 4) break;
            const auto size = (juce::int64) (juce::uint32) in.readInt(); const auto at = in.getPosition(); const juce::String list (id);
            if (list != "LIST") { in.setPosition (at + size + (size & 1)); continue; }
            in.read (id, 4); const juce::String kind (id);
            while (in.getPosition() + 8 <= juce::jmin (total, at + size))
            {
                if (in.read (id, 4) != 4) break;
                const auto n = (juce::int64) (juce::uint32) in.readInt(); const auto here = in.getPosition(); const juce::String name (id);
                if (name == "smpl") { dataAt = here; dataSize = juce::jmin (n, total - here); }
                if (kind == "pdta") { if (n > 64 * 1024 * 1024) return false; in.readIntoMemoryBlock (tables[name], (ssize_t) n); }
                in.setPosition (here + n + (n & 1));
            }
            in.setPosition (at + size + (size & 1));
        }
        auto each = [&] (const char* name, size_t width, auto&& use) { const auto& b = tables[name]; const auto* p = static_cast<const char*> (b.getData()); for (size_t i = 0; i + width <= b.getSize(); i += width) use (p + i); };
        auto u16 = [] (const char* p) { return (int) juce::ByteOrder::littleEndianShort (p); }; auto u32 = [] (const char* p) { return juce::ByteOrder::littleEndianInt (p); };
        each ("phdr", 38, [&] (const char* p) { presets.push_back ({ text (p), u16 (p + 22), u16 (p + 20), u16 (p + 24) }); });
        each ("inst", 22, [&] (const char* p) { insts.push_back ({ u16 (p + 20) }); });
        each ("pbag", 4, [&] (const char* p) { pbags.push_back ({ u16 (p) }); }); each ("ibag", 4, [&] (const char* p) { ibags.push_back ({ u16 (p) }); });
        each ("pgen", 4, [&] (const char* p) { pgens.push_back ({ u16 (p), (juce::int16) u16 (p + 2) }); }); each ("igen", 4, [&] (const char* p) { igens.push_back ({ u16 (p), (juce::int16) u16 (p + 2) }); });
        each ("shdr", 46, [&] (const char* p) { samples.push_back ({ u32 (p + 20), u32 (p + 24), u32 (p + 28), u32 (p + 32), u32 (p + 36), (juce::uint8) p[40], (juce::int8) p[41], u16 (p + 42), u16 (p + 44) }); });
        if (presets.size() < 2 || insts.size() < 2 || samples.size() < 2 || dataAt == 0) return false;
        presets.pop_back(); error.clear(); return true;      // the last one only marks the end
    }

    struct Settings { int v[61]; bool set[61]; Settings() { std::fill_n (v, 61, 0); std::fill_n (set, 61, false); } };
    static void take (Settings& s, const std::vector<Gen>& g, int from, int to) { for (int i = juce::jmax (0, from); i < to && i < (int) g.size(); ++i) if (g[(size_t) i].op < 61) { s.v[g[(size_t) i].op] = g[(size_t) i].amount; s.set[g[(size_t) i].op] = true; } }
    static bool covers (const Settings& s, int op, int x) { return ! s.set[op] || ((s.v[op] & 0xff) <= x && x <= ((s.v[op] >> 8) & 0xff)); }
};
constexpr int gKeys = 43, gVels = 44, gInst = 41, gSample = 53;
}

std::vector<FontPreset> readFontPresets (const juce::File& f, juce::String& error)
{
    Font font; std::vector<FontPreset> v; if (! font.read (f, error)) return v;
    for (auto& p : font.presets) v.push_back ({ p.name, p.bank, p.program });
    return v;
}

Sound::Ptr readFontPreset (const juce::File& file, int index, juce::String& error)
{
    Font font; if (! font.read (file, error)) return {};
    if (index < 0 || index >= (int) font.presets.size()) { error = "That SoundFont no longer has this preset."; return {}; }
    Sound::Ptr s = new Sound(); s->name = font.presets[(size_t) index].name;
    juce::FileInputStream in (file); juce::int64 used = 0;
    struct Side { Zone z; int pan; int low, high, link, id; }; std::vector<Side> sides;
    auto bag = [] (const std::vector<Font::Bag>& b, int i) { return i >= 0 && i < (int) b.size() ? b[(size_t) i].gen : 0; };
    const int firstBag = font.presets[(size_t) index].bag;
    // The next preset's first bag ends this one; the closing record was dropped, so the last preset runs to the end of the list.
    const int lastBag = index + 1 < (int) font.presets.size() ? font.presets[(size_t) index + 1].bag : (int) font.pbags.size() - 1;
    Font::Settings presetAll;
    for (int pb = firstBag; pb < lastBag; ++pb)
    {
        Font::Settings p = presetAll; Font::take (p, font.pgens, bag (font.pbags, pb), bag (font.pbags, pb + 1));
        if (! p.set[gInst]) { if (pb == firstBag) presetAll = p; continue; }
        if (! Font::covers (p, gVels, 90)) continue;
        const int inst = (juce::uint16) p.v[gInst]; if (inst + 1 >= (int) font.insts.size()) continue;
        Font::Settings instAll;
        for (int ib = font.insts[(size_t) inst].bag; ib < font.insts[(size_t) inst + 1].bag; ++ib)
        {
            Font::Settings g = instAll; Font::take (g, font.igens, bag (font.ibags, ib), bag (font.ibags, ib + 1));
            if (! g.set[gSample]) { if (ib == font.insts[(size_t) inst].bag) instAll = g; continue; }
            const int id = (juce::uint16) g.v[gSample]; if (! Font::covers (g, gVels, 90) || id >= (int) font.samples.size() - 1) continue;
            const auto& h = font.samples[(size_t) id]; if (h.type & 0x8000) continue;      // samples in a sound card's ROM
            const int low = juce::jmax (p.set[gKeys] ? p.v[gKeys] & 0xff : 0, g.set[gKeys] ? g.v[gKeys] & 0xff : 0), high = juce::jmin (p.set[gKeys] ? (p.v[gKeys] >> 8) & 0xff : 127, g.set[gKeys] ? (g.v[gKeys] >> 8) & 0xff : 127); if (low > high) continue;
            const auto start = (juce::int64) h.start + g.v[0] + 32768 * (juce::int64) g.v[4], end = juce::jmin ((juce::int64) h.end + g.v[1] + 32768 * (juce::int64) g.v[12], font.dataSize / 2);
            const auto ls = (juce::int64) h.loopStart + g.v[2] + 32768 * (juce::int64) g.v[45] - start, le = (juce::int64) h.loopEnd + g.v[3] + 32768 * (juce::int64) g.v[50] - start;
            if (start < 0 || end - start < 32 || h.rate < 400) continue;
            const bool loop = (g.v[54] & 1) && ls >= 0 && le > ls + 4 && le <= end - start; auto n = loop ? le : juce::jmin (end - start, (juce::int64) h.rate * 20);
            used += n * 4; if (used > (juce::int64) 1 << 30) { error = "That preset needs more than 1 GB of memory."; return {}; }
            Side side; auto& z = side.z; z.rate = h.rate; z.loopStart = loop ? (int) ls : -1; z.low = low; z.high = high;
            const int root = g.set[58] && g.v[58] >= 0 && g.v[58] <= 127 ? g.v[58] : h.root <= 127 ? h.root : 60;
            z.root = (float) root - (float) (g.v[51] + p.v[51]) - (float) (g.v[52] + p.v[52] + h.cents) / 100.0f;
            const int fall = juce::jlimit (0, 1440, g.v[37] + p.v[37]); z.sustain = juce::Decibels::decibelsToGain (-(float) fall / 10.0f); z.decay = loop && fall > 0 ? std::exp2 ((float) juce::jlimit (-12000, 8000, (g.set[36] ? g.v[36] : -12000) + p.v[36]) / 1200.0f) : 0.0f;
            const float gain = juce::Decibels::decibelsToGain (-(float) juce::jlimit (0, 1440, g.v[48] + p.v[48]) * 0.04f) / 32768.0f;
            std::vector<juce::int16> raw ((size_t) n); in.setPosition (font.dataAt + start * 2); if (in.read (raw.data(), (int) (n * 2)) != n * 2) continue;
            z.data[0].resize ((size_t) n); for (size_t i = 0; i < (size_t) n; ++i) z.data[0][i] = gain * (float) (juce::int16) juce::ByteOrder::swapIfBigEndian ((juce::uint16) raw[i]);
            side.pan = g.v[17]; side.low = low; side.high = high; side.id = id; side.link = (h.type & 6) ? h.link : -1; sides.push_back (std::move (side));
        }
    }
    // Left and right halves of a stereo recording come as two zones over the same keys.
    for (size_t i = 0; i < sides.size(); ++i)
    {
        auto& a = sides[i]; if (a.z.data[0].empty()) continue;
        for (size_t k = i + 1; k < sides.size() && ! a.z.stereo; ++k)
        {
            auto& b = sides[k]; if (b.z.data[0].empty() || a.link != b.id || a.low != b.low || a.high != b.high || std::abs (a.z.root - b.z.root) > 0.3f) continue;
            const auto n = juce::jmin (a.z.data[0].size(), b.z.data[0].size()); if (a.z.loopStart >= (int) n - 4) continue;
            if (a.pan > b.pan) std::swap (a.z.data[0], b.z.data[0]);
            a.z.data[0].resize (n); b.z.data[0].resize (n); a.z.data[1] = std::move (b.z.data[0]); b.z.data[0].clear(); a.z.stereo = true;
        }
        a.z.finish(); s->zones.push_back (std::move (a.z));
    }
    if (s->zones.empty()) { error = "That preset has no samples this plugin can play."; return {}; }
    // Bring the whole preset to the same loudness as the built-in sounds, keeping its own balance between keys.
    float loudest = 1.0e-5f;
    for (auto& z : s->zones) { double sum = 0; const int n = juce::jmin (z.length, (int) z.rate); for (int i = 0; i < n; ++i) sum += z.left()[i] * z.left()[i]; loudest = juce::jmax (loudest, (float) std::sqrt (sum / juce::jmax (1, n))); }
    const float g = juce::jmin (30.0f, 0.16f / loudest); for (auto& z : s->zones) for (auto& d : z.data) for (auto& x : d) x *= g;
    s->finish(); return s;
}
}
