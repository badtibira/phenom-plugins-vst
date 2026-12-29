#include "Link.h"
#if defined (__GNUC__)
 #pragma GCC diagnostic ignored "-Wmisleading-indentation"
#endif
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <fcntl.h>
 #include <signal.h>
 #include <sys/mman.h>
 #include <unistd.h>
#endif

namespace phenom
{
const char* const followNames[numFollows] = { "Off", "Chords and runs", "Chords", "Runs", "Held chords", "Chord roots", "Bass", "Melody", "Everything" };
static const char* const shortNames[numFollows] = { "Off", "Chords+runs", "Chords", "Runs", "Held", "Roots", "Bass", "Melody", "All" };
static const char* const kindNames[] = { "", "Phenom Tables", "Phenom Layers", "Phenom Voice", "Phenom Chords", "Phenom Metal", "Phenom Metal Keys", "Phenom Suite" };
constexpr int lastKind = kindSuite;
static bool isFollower (int kind) { return kind != kindChords && kind != kindSuite; }

//==============================================================================
// One block of memory seen by every Phenom plugin, also when the host runs some of them in a process of their own.
// It starts as zeros, and every zero means "empty". Change layoutVersion with any change to what follows.
constexpr int layoutVersion = 2, maxMembers = 64, maxSongs = 8, maxNotes = 65536, maxTables = 16, maxWaves = 256;

// A writer makes the count odd, writes, and makes it even. A reader that sees it change tries again.
struct Guard
{
    std::atomic<juce::uint32> count { 0 };
    template <typename F> void write (F f) { count.fetch_add (1, std::memory_order_acq_rel); std::atomic_thread_fence (std::memory_order_seq_cst); f(); std::atomic_thread_fence (std::memory_order_seq_cst); count.fetch_add (1, std::memory_order_release); }
    template <typename F> bool read (F f, juce::uint32* version = nullptr) const
    {
        const auto a = count.load (std::memory_order_acquire); if (a & 1) return false;
        std::atomic_thread_fence (std::memory_order_seq_cst); f(); std::atomic_thread_fence (std::memory_order_seq_cst);
        if (count.load (std::memory_order_acquire) != a) return false; if (version != nullptr) *version = a; return true;
    }
};
struct SharedMember
{
    std::atomic<int> state;                 // 0 free, 1 being set up, 2 in use
    std::atomic<juce::uint32> process; std::atomic<int> kind, number, part, replace, songSlot, want;       // want: a part asked for by Phenom Chords, plus one
    std::atomic<juce::int64> lastRun;       // when it last processed sound
    std::atomic<int> group, waiting;        // group: plugins inside one Phenom Suite, or 0. waiting: 0 no command, 1 being written, 2 ready
    Guard labelGuard; char label[64], command[96];
};
struct SharedSong { std::atomic<int> owner; Guard guard, liveGuard; SongInfo info; Live live; int count; SharedNote notes[maxNotes]; };      // owner: member plus one
struct SharedTable { std::atomic<int> owner; int index; Guard guard; int waves; char name[64]; juce::int16 data[maxWaves * Link::waveSize]; };
struct Shared { SharedMember members[maxMembers]; SharedSong songs[maxSongs]; SharedTable tables[maxTables]; };
static_assert (std::atomic<juce::int64>::is_always_lock_free && std::atomic<int>::is_always_lock_free, "shared memory needs lock-free atomics");
static_assert (sizeof (SharedNote) == 16, "plugins must agree on the layout");

static juce::uint32 thisProcess()
{
   #if JUCE_WINDOWS
    return (juce::uint32) GetCurrentProcessId();
   #else
    return (juce::uint32) getpid();
   #endif
}
static bool processRuns (juce::uint32 id)
{
    if (id == thisProcess()) return true;
   #if JUCE_WINDOWS
    HANDLE h = OpenProcess (SYNCHRONIZE, FALSE, (DWORD) id); if (h == nullptr) return GetLastError() == ERROR_ACCESS_DENIED;
    const bool runs = WaitForSingleObject (h, 0) == WAIT_TIMEOUT; CloseHandle (h); return runs;
   #else
    return kill ((pid_t) id, 0) == 0 || errno == EPERM;
   #endif
}

struct Memory
{
    Memory()
    {
        const juce::String name = "PhenomLink-" + juce::String (layoutVersion) + "-" + juce::String ((int) sizeof (Shared));
       #if JUCE_WINDOWS
        handle = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD) sizeof (Shared), ("Local\\" + name).toWideCharPointer());
        if (handle != nullptr) s = static_cast<Shared*> (MapViewOfFile (handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof (Shared)));
       #else
        const int f = shm_open (("/" + name).toRawUTF8(), O_RDWR | O_CREAT, 0600);
        if (f >= 0) { if (ftruncate (f, sizeof (Shared)) == 0) { void* p = mmap (nullptr, sizeof (Shared), PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); if (p != MAP_FAILED) s = static_cast<Shared*> (p); } close (f); }
       #endif
        // Without shared memory each plugin still works, just alone.
        if (s == nullptr) { alone.calloc (1, sizeof (Shared)); s = reinterpret_cast<Shared*> (alone.get()); }
    }
    ~Memory()
    {
       #if JUCE_WINDOWS
        if (alone == nullptr) UnmapViewOfFile (s);
        if (handle != nullptr) CloseHandle (handle);
       #else
        if (alone == nullptr) munmap (s, sizeof (Shared));
       #endif
    }
    void release (int member)
    {
        // A crash in the middle of writing leaves a count odd, which would lock the slot for good.
        auto settle = [] (Guard& g) { if (g.count & 1) ++g.count; };
        for (auto& t : s->tables) if (t.owner == member + 1 || t.owner == -1 - member) { settle (t.guard); t.owner = 0; }
        for (auto& q : s->songs) if (q.owner == member + 1) { settle (q.guard); settle (q.liveGuard); q.owner = 0; }
        settle (s->members[member].labelGuard); s->members[member].state = 0;
    }
    Shared* s = nullptr; juce::HeapBlock<char> alone;
   #if JUCE_WINDOWS
    HANDLE handle = nullptr;
   #endif
};

static const char* const groupVariable = "PHENOM_LINK_GROUP";
static juce::int64 nowTicks() { return juce::Time::getHighResolutionTicks(); }
static double since (juce::int64 ticks) { return juce::Time::highResolutionTicksToSeconds (nowTicks() - ticks); }
template <size_t N> static void copyText (char (&to)[N], const juce::String& from) { from.copyToUTF8 (to, N); }

//==============================================================================
// Plays the followed part of the shared song. Everything here belongs to the audio thread, except what waiting guards.
struct Link::Player
{
    struct Song { std::vector<SharedNote> notes; SongInfo info; };
    juce::SpinLock handover; std::unique_ptr<Song> waiting, current; bool fresh = false;       // the replaced song is freed on the message thread
    juce::uint32 version = 0; int slot = -1; bool have = false;                                // which song was read last. Message thread

    struct Off { int note; double left; }; Off offs[128]; int numOffs = 0;
    Live live; double beat = 0, bpm = 120, wasFrom = -1; bool running = false, jumped = true, wasHost = false; int wasPart = followOff;

    static bool wants (int part, const SharedNote& n, const Live& l)
    {
        switch (part)
        {
            case followChordsRuns: return n.part == shChords || n.part == shRuns;
            case followChords:     return n.part == shChords;
            case followRuns:       return n.part == shRuns;
            case followHeld:       return n.part == shHeld;
            case followRoots:      return n.part == shRoots;
            case followBass:       return n.part == shBass;
            case followMelody:     return n.part == shMelody;
            case followAll:        return n.part < 4 && l.on[n.part] != 0;
            default:               return false;
        }
    }
    void stop (juce::MidiBuffer& out, int at) { for (int i = 0; i < numOffs; ++i) out.addEvent (juce::MidiMessage::noteOff (channel, offs[i].note), at); numOffs = 0; }
    void start (const SharedNote& n, double beatsLeft, juce::MidiBuffer& out, int at, int total, double rate)
    {
        const int octave = n.part < 4 ? live.octave[n.part] : n.part == shHeld ? live.octave[shChords] : 0; int note = n.note + 12 * octave; while (note < 12) note += 12; while (note > 119) note -= 12;
        double end = at + juce::jmax (1.0, beatsLeft * 60 / bpm * rate);
        // Two parts may share a note: the second strike ends the first, and the longer of the two decides when it stops.
        for (int i = 0; i < numOffs; ++i) if (offs[i].note == note) { out.addEvent (juce::MidiMessage::noteOff (channel, note), at); end = juce::jmax (end, offs[i].left); offs[i] = offs[--numOffs]; break; }
        if (numOffs >= 128) return;
        out.addEvent (juce::MidiMessage::noteOn (channel, note, (juce::uint8) juce::jlimit (1, 127, (int) n.velocity)), at); offs[numOffs++] = { note, end };
        juce::ignoreUnused (total);
    }
    // Ends notes that stop before the given sample.
    void end (juce::MidiBuffer& out, int before) { for (int i = 0; i < numOffs;) { if (offs[i].left < before) { out.addEvent (juce::MidiMessage::noteOff (channel, offs[i].note), juce::jlimit (0, before - 1, (int) offs[i].left)); offs[i] = offs[--numOffs]; } else ++i; } }

    void play (int part, juce::MidiBuffer& out, int n, double rate, double from, double to)
    {
        const auto& notes = current->notes; const double perSample = bpm / 60 / rate, total = n * perSample; double done = 0;
        auto sampleAt = [&] (double beats) { return juce::jlimit (0, n - 1, (int) (beats / perSample + 1.0e-6)); };
        while (done < total - 1.0e-12)
        {
            if (jumped)     // pick up notes that are already sounding at this point
            {
                const int at = sampleAt (done); end (out, at + 1); stop (out, at); jumped = false;
                for (auto& q : notes) { if (q.beat >= beat - 1.0e-9) break; const double left = q.beat + q.length - beat; if (left > 0.2 && wants (part, q, live)) start (q, left, out, at, n, rate); }
            }
            const double until = juce::jmin (beat + total - done, to);
            for (auto it = std::lower_bound (notes.begin(), notes.end(), beat - 1.0e-9, [] (const SharedNote& a, double b) { return a.beat < b; }); it != notes.end() && it->beat < until - 1.0e-9; ++it)
                if (wants (part, *it, live)) { const int at = sampleAt (done + it->beat - beat); end (out, at + 1); start (*it, juce::jmin ((double) it->length, to - it->beat), out, at, n, rate); }
            done += until - beat; beat = until; if (beat >= to - 1.0e-7) beat = from;
        }
    }
};

//==============================================================================
Link::Link (juce::AudioProcessor& p, Kind k) : owner (p), kind (k), player (std::make_unique<Player>())
{
    auto& s = *memory->s;
    for (int i = 0; i < maxMembers; ++i) if (s.members[i].state == 2 && ! processRuns (s.members[i].process)) memory->release (i);     // left behind by a crash
    for (int i = 0; i < maxMembers && self < 0; ++i) { int empty = 0; if (s.members[i].state.compare_exchange_strong (empty, 1)) self = i; }
    if (self < 0) return;
    int number = 1; for (bool again = true; again;) { again = false; for (int i = 0; i < maxMembers; ++i) if (i != self && s.members[i].state == 2 && s.members[i].kind == kind && s.members[i].number == number) { ++number; again = true; } }
    auto& m = s.members[self]; m.process = thisProcess(); m.kind = kind; m.number = number; m.part = followOff; m.replace = 1; m.songSlot = -1; m.want = 0; m.lastRun = 0; m.waiting = 0; m.label[0] = 0; mine = juce::SystemStats::getEnvironmentVariable (groupVariable, "0").getIntValue(); m.group = mine; m.state = 2;
    if (kind == kindChords) for (int i = 0; i < maxSongs; ++i) { int none = 0; if (s.songs[i].owner.compare_exchange_strong (none, self + 1)) { s.songs[i].guard.write ([&] { s.songs[i].count = 0; s.songs[i].info = {}; }); m.songSlot = i; break; } }
    startTimerHz (20);
}
Link::~Link() { stopTimer(); if (self >= 0) memory->release (self); }

int Link::newGroup() { return 1 + juce::Random::getSystemRandom().nextInt (0x3fffffff); }
void Link::setGroup (int g)
{
   #if JUCE_WINDOWS
    SetEnvironmentVariableW (L"PHENOM_LINK_GROUP", g != 0 ? juce::String (g).toWideCharPointer() : nullptr);
   #else
    if (g != 0) setenv (groupVariable, juce::String (g).toRawUTF8(), 1); else unsetenv (groupVariable);
   #endif
}
bool Link::command (int i, const juce::String& c)
{
    if (! juce::isPositiveAndBelow (i, maxMembers) || ! alive (i)) return true; auto& m = memory->s->members[i]; int none = 0; if (! m.waiting.compare_exchange_strong (none, 1)) return false;
    copyText (m.command, c); m.waiting = 2; return true;
}
bool Link::songInfo (SongInfo& info, bool& playsItself) const
{
    const int slot = songSlot(); if (slot < 0) return false; auto& q = memory->s->songs[slot]; Live l; if (! q.guard.read ([&] { info = q.info; }) || ! q.liveGuard.read ([&] { l = q.live; })) return false; playsItself = l.free != 0 && since (l.ticks) < 0.5; return true;
}

bool Link::alive (int i) const { return memory->s->members[i].state == 2; }
bool Link::asleep (int i) const { return since (memory->s->members[i].lastRun) > 3; }
juce::String Link::nameOf (int i) const { const auto& m = memory->s->members[i]; const int n = m.number, k = juce::jlimit (0, lastKind, m.kind.load()); return juce::String (kindNames[k]) + (n > 1 ? " " + juce::String (n) : juce::String()); }
std::vector<int> Link::others() const { std::vector<int> v; for (int i = 0; i < maxMembers; ++i) if (i != self && alive (i)) v.push_back (i); std::sort (v.begin(), v.end(), [&] (int a, int b) { auto& m = memory->s->members; return std::make_pair (m[a].kind.load(), m[a].number.load()) < std::make_pair (m[b].kind.load(), m[b].number.load()); }); return v; }

int Link::songSlot() const
{
    int best = -1, lowest = 1 << 20; auto& s = *memory->s;
    for (int i = 0; i < maxMembers; ++i) if (alive (i) && s.members[i].kind == kindChords && s.members[i].songSlot >= 0) { const int n = s.members[i].number + (s.members[i].group == mine ? 0 : 1 << 16); if (lead > 0 ? s.members[i].number == lead : n < lowest)     // the song in its own Phenom Suite comes first
            { lowest = n; best = s.members[i].songSlot; } }
    return best;
}

void Link::changed() { if (self >= 0) { auto& m = memory->s->members[self]; m.part = part.load(); m.replace = replace ? 1 : 0; } }
void Link::setFollow (int f) { part = juce::jlimit (0, numFollows - 1, f); sentKey = -1; changed(); poll(); owner.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); }
void Link::setReplaces (bool b) { replace = b; changed(); owner.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); }
void Link::setUsesKey (bool b) { key = b; sentKey = -1; poll(); owner.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); }

void Link::refreshSong()
{
    if (kind == kindChords || self < 0) return; const juce::ScopedLock sl (songLock);
    auto& s = *memory->s; auto& p = *player; const int slot = songSlot(); if (part != followOff) s.members[self].songSlot = slot;
    if (slot < 0 || part == followOff)
    {
        if (p.have || p.slot >= 0) { std::unique_ptr<Player::Song> none; { const juce::SpinLock::ScopedLockType hl (p.handover); std::swap (p.waiting, none); p.fresh = true; } p.have = false; p.slot = -1; }
        return;
    }
    auto& q = s.songs[slot]; if (p.have && p.slot == slot && q.guard.count.load() == p.version) return;
    auto next = std::make_unique<Player::Song>(); juce::uint32 version = 0;
    if (! q.guard.read ([&] { next->info = q.info; next->notes.assign (q.notes, q.notes + juce::jlimit (0, maxNotes, q.count)); }, &version)) return;      // being written: the next poll gets it
    { const juce::SpinLock::ScopedLockType hl (p.handover); std::swap (p.waiting, next); p.fresh = true; }
    p.version = version; p.slot = slot; p.have = true;
}

void Link::poll()
{
    if (self < 0) return; auto& s = *memory->s; auto& me = s.members[self];
    if (++polls % 40 == 0) for (int i = 0; i < maxMembers; ++i) if (s.members[i].state == 2 && ! processRuns (s.members[i].process)) memory->release (i);
    if (label != nullptr) { const auto t = label(); if (t != shown || polls == 1) { shown = t; me.labelGuard.write ([&] { copyText (me.label, t); }); } }
    if (me.waiting == 2) { me.command[sizeof (me.command) - 1] = 0; const auto c = juce::String::fromUTF8 (me.command); me.waiting = 0; if (onCommand != nullptr) onCommand (c); }
    if (kind == kindChords) return;
    if (const int w = me.want.exchange (0); w > 0) { part = juce::jlimit (0, numFollows - 1, w - 1); sentKey = -1; changed(); owner.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); }
    refreshSong();
    if (onKey != nullptr && key && part != followOff && player->have && player->slot >= 0)
    {
        SongInfo info; if (! s.songs[player->slot].guard.read ([&] { info = s.songs[player->slot].info; })) return;
        const int id = info.root | info.scaleMask << 4 | info.usedMask << 16; if (id != sentKey) { sentKey = id; onKey (info.root, info.scaleMask & 0xfff, info.usedMask & 0xfff); }
    }
}

void Link::process (juce::MidiBuffer& midi, int n)
{
    if (self < 0 || n <= 0) return; auto& s = *memory->s; auto& p = *player; s.members[self].lastRun = nowTicks();
    if (owner.isNonRealtime()) refreshSong();       // an export must not miss the song
    { const juce::SpinLock::ScopedTryLockType hl (p.handover); if (hl.isLocked() && p.fresh) { std::swap (p.current, p.waiting); p.fresh = false; } }
    const int now = part, slot = s.members[self].songSlot; const double rate = owner.getSampleRate();
    bool hostRuns = false; double hostBeat = 0, bpm = 0;
    if (auto* head = owner.getPlayHead()) if (auto pos = head->getPosition()) { if (auto b = pos->getBpm()) if (*b > 1) bpm = *b; if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) { hostRuns = true; hostBeat = *q; } }
    if (now != followOff && slot >= 0 && slot < maxSongs) { Live l; for (int i = 0; i < 4; ++i) if (s.songs[slot].liveGuard.read ([&] { l = s.songs[slot].live; })) { p.live = l; break; } }
    const auto& l = p.live; p.bpm = bpm > 1 ? bpm : l.bpm;
    bool run = now != followOff && slot >= 0 && p.current != nullptr && ! p.current->notes.empty() && rate > 0;
    if (run) run = hostRuns ? l.withHost != 0 : l.free != 0 && since (l.ticks) < 0.5;
    const double from = l.to > l.from ? l.from : 0, to = l.to > l.from ? l.to : run ? p.current->info.length : 0, span = to - from; if (span < 0.1) run = false;
    if (! run) { if (p.running) p.stop (midi, 0); p.running = false; p.wasPart = now; return; }

    if (! p.running || now != p.wasPart || from != p.wasFrom || hostRuns != p.wasHost) p.jumped = true;
    // While the host plays, its position is exact. Otherwise Phenom Chords plays by itself and says where it is now and then.
    const double raw = hostRuns ? hostBeat : l.beat + since (l.ticks) * p.bpm / 60 - from, want = from + std::fmod (std::fmod (raw, span) + span, span), gap = std::abs (want - p.beat), off = juce::jmin (gap, std::abs (span - gap));
    if (off > (hostRuns ? 0.02 : 0.15 * p.bpm / 60)) p.jumped = true;
    if (hostRuns || p.jumped) p.beat = want >= to - 1.0e-7 ? from : want;
    p.wasPart = now; p.wasFrom = from; p.wasHost = hostRuns; p.running = true;
    p.play (now, midi, n, rate, from, to); p.end (midi, n); for (int i = 0; i < p.numOffs; ++i) p.offs[i].left -= n;
}

//==============================================================================
void Link::shareSong (const std::vector<SharedNote>& notes, const SongInfo& info)
{
    if (self < 0) return; const int slot = memory->s->members[self].songSlot; if (slot < 0) return; const juce::ScopedLock sl (shareLock);
    auto& q = memory->s->songs[slot]; const int n = juce::jmin ((int) notes.size(), maxNotes); q.guard.write ([&] { q.info = info; q.count = n; std::copy_n (notes.begin(), n, q.notes); });
}
void Link::shareLive (const Live& l)
{
    if (self < 0) return; auto& me = memory->s->members[self]; me.lastRun = nowTicks(); const int slot = me.songSlot; if (slot < 0) return;
    auto& q = memory->s->songs[slot]; Live x = l; x.ticks = nowTicks(); q.liveGuard.write ([&] { q.live = x; });
}
int Link::takenParts() const
{
    if (self < 0) return 0; auto& s = *memory->s; const int slot = s.members[self].songSlot; int bits = 0; if (slot < 0) return 0;
    static const int covers[numFollows] = { 0, 1 << shChords | 1 << shRuns, 1 << shChords, 1 << shRuns, 0, 0, 1 << shBass, 1 << shMelody, 15 };
    for (int i = 0; i < maxMembers; ++i) { auto& m = s.members[i]; if (i != self && m.state == 2 && m.replace != 0 && m.songSlot == slot && m.kind != kindChords && ! asleep (i)) bits |= covers[juce::jlimit (0, numFollows - 1, m.part.load())]; }
    return bits;
}

//==============================================================================
void Link::shareTable (int index, const juce::String& name, const std::vector<float>& frames)
{
    const int waves = juce::jmin (maxWaves, (int) frames.size() / waveSize); if (self < 0 || waves < 1) return; const juce::ScopedLock sl (shareLock);
    SharedTable* use = nullptr; auto& s = *memory->s; for (auto& t : s.tables) if (t.owner == self + 1 && t.index == index) use = &t;
    if (use == nullptr) for (auto& t : s.tables) { int none = 0; if (t.owner.compare_exchange_strong (none, -1 - self)) { use = &t; break; } }
    if (use == nullptr) return;
    use->guard.write ([&] { use->index = index; use->waves = waves; copyText (use->name, nameOf (self) + ": " + name); for (int i = 0; i < waves * waveSize; ++i) use->data[i] = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, frames[(size_t) i]) * 32767); });
    use->owner = self + 1;
}
void Link::removeTable (int index) { if (self < 0) return; const juce::ScopedLock sl (shareLock); for (auto& t : memory->s->tables) if (t.owner == self + 1 && t.index == index) t.owner = 0; }
juce::StringArray Link::tables() const
{
    juce::StringArray v; for (auto& t : memory->s->tables) if (t.owner > 0 && t.owner != self + 1) { char n[64] {}; if (t.guard.read ([&] { std::copy_n (t.name, 64, n); })) { n[63] = 0; v.add (juce::String::fromUTF8 (n)); } }
    v.sort (true); return v;
}
bool Link::readTable (const juce::String& name, juce::uint32& version, std::vector<float>& frames) const
{
    for (auto& t : memory->s->tables)
    {
        if (t.owner <= 0) continue; char n[64] {}; juce::uint32 now = 0; std::vector<juce::int16> d;
        if (! t.guard.read ([&] { std::copy_n (t.name, 64, n); }, &now)) continue; n[63] = 0; if (juce::String::fromUTF8 (n) != name) continue;
        if (now == version) return false;
        if (! t.guard.read ([&] { d.assign (t.data, t.data + juce::jlimit (0, maxWaves, t.waves) * waveSize); }, &now)) return false;
        frames.resize (d.size()); for (size_t i = 0; i < d.size(); ++i) frames[i] = (float) d[i] / 32767; version = now; return ! d.empty();
    }
    return false;
}

//==============================================================================
void Link::save (juce::XmlElement& x) const { if (kind == kindChords) return; x.setAttribute ("linkPart", part.load()); x.setAttribute ("linkReplace", replace ? 1 : 0); x.setAttribute ("linkKey", key ? 1 : 0); x.setAttribute ("linkLead", lead); }
void Link::load (const juce::XmlElement& x)
{
    if (kind == kindChords) return; part = juce::jlimit (0, numFollows - 1, x.getIntAttribute ("linkPart", followOff)); replace = x.getIntAttribute ("linkReplace", 1) != 0; key = x.getIntAttribute ("linkKey", 1) != 0; lead = juce::jmax (0, x.getIntAttribute ("linkLead", 0)); sentKey = -1; changed();
}

//==============================================================================
bool Link::lit() const
{
    if (kind != kindChords) return part != followOff; for (int i : others()) if (memory->s->members[i].part != followOff) return true; return false;
}
juce::String Link::title() const
{
    if (kind == kindChords) { int n = 0; for (int i : others()) n += memory->s->members[i].part != followOff; return n == 0 ? juce::String ("Link") : "Link: " + juce::String (n) + (n == 1 ? " plugin" : " plugins"); }
    if (part == followOff) return "Link"; if (self >= 0 && asleep (self)) return "Link: asleep"; if (songSlot() < 0) return "Link: no song"; return "Link: " + juce::String (shortNames[part]);
}
void Link::shareOut()
{
    static const int wishes[7][4] = { {}, { followMelody, followBass, followRuns, followHeld }, { followChordsRuns, followBass, followMelody, followHeld }, { followHeld, followMelody, followHeld, followHeld }, {}, { followRoots, followRoots, followRoots, followRoots }, { followRoots, followBass, followRoots, followRoots } };
    int used = 0; auto& s = *memory->s;
    for (int i : others())
    {
        const int k = juce::jlimit (0, 6, s.members[i].kind.load()); if (! isFollower (s.members[i].kind) || k == 0 || s.members[i].group != mine) continue; int choice = wishes[k][3];
        for (int w : wishes[k]) if (! (used >> w & 1)) { choice = w; break; } used |= 1 << choice; s.members[i].want = choice + 1;
    }
}
std::vector<Link::Peer> Link::peers() const { std::vector<Peer> v; for (int i : others()) { auto& m = memory->s->members[i]; char t[64] {}; m.labelGuard.read ([&] { std::copy_n (m.label, 64, t); }); t[63] = 0; v.push_back ({ nameOf (i), m.part, asleep (i), m.kind, i, m.group, juce::String::fromUTF8 (t) }); } return v; }
bool Link::askMember (int i, int f) { if (! juce::isPositiveAndBelow (i, maxMembers) || ! alive (i)) return false; memory->s->members[i].want = f + 1; return true; }
bool Link::ask (const juce::String& name, int f) { for (int i : others()) if (nameOf (i) == name) { memory->s->members[i].want = f + 1; return true; } return false; }
juce::PopupMenu Link::menu()
{
    juce::PopupMenu m; auto& s = *memory->s; const auto rest = others();
    if (kind == kindChords)
    {
        m.addSectionHeader ("Who plays this song"); int found = 0;
        for (int i : rest)
        {
            if (! isFollower (s.members[i].kind)) continue; ++found; const int now = s.members[i].part; juce::PopupMenu parts;
            for (int f = 0; f < numFollows; ++f) parts.addItem (followNames[f], true, f == now, [this, i, f] { memory->s->members[i].want = f + 1; });
            m.addSubMenu (nameOf (i) + "   " + (now == followOff ? juce::String ("not playing along") : juce::String (followNames[juce::jlimit (0, numFollows - 1, now)])) + (now != followOff && asleep (i) ? " (asleep)" : ""), parts, true, nullptr, now != followOff);
        }
        if (found == 0) m.addItem ("Add Phenom Layers, Tables, Voice or Metal to this project", false, false, nullptr);
        else { m.addSeparator(); m.addItem ("Share the parts out for me", [this] { shareOut(); }); m.addItem ("Stop them all", [this] { for (int i : others()) memory->s->members[i].want = 1; }); }
        if (extraMenu) extraMenu (m); return m;
    }
    std::vector<int> songs; for (int i : rest) if (s.members[i].kind == kindChords) songs.push_back (i);
    m.addSectionHeader ("Play along with Phenom Chords"); if (songs.empty()) m.addItem ("Add Phenom Chords to this project first", false, false, nullptr);
    if (part != followOff && self >= 0 && asleep (self)) m.addItem ("Asleep: turn off Allow smart disable (plugin settings, Processing tab)", false, false, nullptr);
    for (int f = 0; f < numFollows; ++f) m.addItem (followNames[f], true, f == part, [this, f] { setFollow (f); });
    m.addSeparator(); m.addItem ("Instead of Phenom Chords' own sound", true, replace, [this] { setReplaces (! replace); });
    if (onKey != nullptr) m.addItem ("Use its key and scale", true, key, [this] { setUsesKey (! key); });
    if (songs.size() > 1) { juce::PopupMenu which; for (int i : songs) { const int n = s.members[i].number; which.addItem (nameOf (i), true, lead == n || (lead == 0 && i == songs.front()), [this, n] { lead = n; setFollow (part); }); } m.addSubMenu ("Which song", which); }
    if (extraMenu) { m.addSeparator(); extraMenu (m); }
    return m;
}
}
