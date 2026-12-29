#include "Song.h"

namespace pc
{
const char* const partNames[numParts] = { "Chords", "Runs", "Bass", "Melody" };
const char* const playNames[numPlays] = { "Held", "In rhythm", "Strummed", "Arp up", "Arp down", "Arp up-down", "Arp random", "Rolling", "Scale up", "Scale down", "Scale wave", "Thirds", "Phrase" };
const char* const gridNames[numGrids] = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const double gridBeats[numGrids] = { 2, 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
const Meter meters[numMeters] = { { "4/4", 4, 4, 1 }, { "3/4", 3, 3, 1 }, { "6/8", 3, 6, 1.5 }, { "5/4", 5, 5, 1 }, { "7/8", 3.5, 7, 1 }, { "2/4", 2, 2, 1 }, { "12/8", 6, 12, 1.5 } };
const char* const kindNames[numKinds] = { "Intro", "Verse", "Pre-chorus", "Chorus", "Drop", "Bridge", "Solo", "Outro" };
static const char* const kindLetters = "ivpcdbso";

//==============================================================================
static juce::String pick (const juce::String& list, const char* separator, Rng& r)
{
    auto a = juce::StringArray::fromTokens (list, separator, ""); a.removeEmptyStrings();
    return a[r.nextInt (juce::jmax (1, a.size()))].trim();
}
static bool chance (Rng& r, double p) { return r.nextDouble() < p; }

// Breaking a chord down: the letters used in the song type table.
static int breakLetter (char c)
{
    switch (c)
    {
        case 'a': return plUp;       case 'd': return plDown;     case 'c': return plUpDown;  case 'r': return plRandom;  case 'b': return plBroken;
        case 'u': return plScaleUp;  case 'w': return plScaleWave; case 't': return plThirds; case 'p': return plPhrase;  default:  return plScaleDown;
    }
}

double Song::beatsAt (double bars) const
{
    const double whole = std::floor (bars + 1.0e-6), part = juce::jmax (0.0, bars - whole);
    return whole * barBeats() + (part < 1.0e-6 ? 0.0 : std::round (part * barBeats() * 2) / 2);
}
juce::String Song::chordName (const Chord& c) const
{
    const bool flats = prefersFlats (root, scale) || ! has (scaleMask (root, scales[(size_t) scale].parent), c.root);
    if (c.quality >= 0) return noteName (c.root, flats) + qualities[(size_t) c.quality].suffix;
    juce::StringArray s; for (int i = 0; i < 12; ++i) if (has (c.shape, c.root + i)) s.add (noteName (c.root + i, flats));
    return s.joinIntoString (" ");
}

//==============================================================================
// Choosing a key: the scale that holds the most selected notes, leaning towards the song type's moods.
static void chooseKey (Song& s, Rng& r)
{
    const auto& t = songTypes[(size_t) s.type]; const juce::String modes (t.modes);
    static const char* const letters = "Mmdxlph"; static const int modeOf[] = { scMajor, scMinor, scDorian, scMixolydian, scLydian, scPhrygian, scHarmonicMinor };
    double best = -1.0e9; int root = 0, scale = 0;
    for (int sc = 0; sc < (int) scales.size(); ++sc)
    {
        if (s.scaleChoice >= 0 ? sc != s.scaleChoice : sc >= 7) continue;      // the rarer scales are only used when asked for
        for (int k = 0; k < 12; ++k)
        {
            if (s.keyChoice >= 0 && k != s.keyChoice) continue;
            const int mask = scaleMask (k, scales[(size_t) sc].parent); double score = r.nextDouble() * 0.9;
            score += 6.0 * (count (s.notes & mask) - count (s.notes));
            if (s.notes != 0) { score += has (s.notes, k) ? 0.8 : -0.8; score += 0.35 * count (s.notes & chordMask (k, scales[(size_t) sc].minorish ? qMin : qMaj)); }
            if (s.scaleChoice < 0) { double w = 0; for (int i = 0; i < 7; ++i) if (modeOf[i] == sc) w = modes.retainCharacters (juce::String::charToString ((juce::juce_wchar) letters[i])).length() / (double) modes.length(); score += w > 0 ? 1.4 * w : -1.6; }
            if (score > best) { best = score; root = k; scale = sc; }
        }
    }
    s.root = root; s.scale = scale;
}

static int richness (const Song& s) { return s.richChoice >= 0 ? s.richChoice : songTypes[(size_t) s.type].richness; }
static int qualityFor (int root, int mask, const std::vector<int>& order) { for (int q : order) if ((chordMask (root, q) & ~mask) == 0) return q; return -1; }

// The chord on one degree of the scale, as rich as asked.
static Chord degreeChord (const Song& s, int degree, int rich)
{
    const auto& sc = scales[(size_t) scales[(size_t) s.scale].parent]; Chord c;
    c.root = wrap12 (s.root + sc.steps[(size_t) (degree % 7)]); const int mask = scaleMask (s.root, scales[(size_t) s.scale].parent);
    static const std::vector<int> triads { qMaj, qMin, qDim, qAug, qSus4 }, sevenths { qMaj7, q7, qMin7, qHalfDim, qDim7, qMinMaj7, qMaj, qMin, qDim, qAug }, ninths { qMaj9, q9, qMin9, qMaj7, q7, qMin7, qHalfDim, qDim7, qMinMaj7, qMaj, qMin, qDim, qAug };
    if (rich < 0) { c.quality = has (mask, c.root + 7) ? (int) q5 : (int) qDim; return c; }
    c.quality = qualityFor (c.root, mask, rich == 0 ? triads : rich <= 2 ? sevenths : ninths);
    return c;
}

// Every chord that can be built from nothing but the selected notes.
static std::vector<Chord> strictChords (const Song& s, int rich)
{
    static const std::vector<int> simple { qMaj, qMin, qSus4, qSus2, qAdd9, qMinAdd9, qDim, qAug, q5 }, full { qMaj9, qMin9, q9, qMaj7, qMin7, q7, q6, qMin6, qAdd9, qMinAdd9, qHalfDim, qMaj, qMin, q7sus4, qSus4, qSus2, qDim, qAug, q5 };
    std::vector<Chord> v; std::vector<int> pcs; for (int i = 0; i < 12; ++i) if (has (s.notes, i)) pcs.push_back (i);
    const int n = (int) pcs.size(); bool named = false;
    for (int p : pcs)
    {
        int found = 0; Chord c; c.root = p;
        for (int q : rich < 0 ? std::vector<int> { q5 } : rich >= 2 ? full : simple)
            if ((chordMask (p, q) & ~s.notes) == 0 && found < 2 && ! (q == q5 && found > 0)) { c.quality = q; v.push_back (c); ++found; named = named || q != q5; }
    }
    if ((named && v.size() >= 2) || (rich < 0 && v.size() >= 2)) return v;
    // Too few notes for ordinary chords: stack every other selected note instead.
    for (int i = 0; i < n; ++i)
    {
        Chord c; c.root = pcs[(size_t) i]; c.quality = -1; c.shape = 1 << c.root;
        for (int k = 1; k < juce::jmin (3, n); ++k) c.shape |= 1 << pcs[(size_t) ((i + k * (n > 4 ? 2 : 1)) % n)];
        bool same = false; for (auto& o : v) same = same || o.mask() == c.mask();
        if (! same) v.push_back (c);
    }
    return v;
}

static double fitness (const Song& s, const Chord& c)
{
    if (s.notes == 0) return 0.5;
    const int m = c.mask(); return (double) count (m & s.notes) / juce::jmax (1, count (m)) + (has (s.notes, c.root) ? 0.25 : 0);
}

//==============================================================================
// Progressions as scale degrees, 1 to 7. Lower rows are for minor keys.
struct Pool { const char* name; const char* major; const char* minor; };
static const Pool pools[] =
{
    { "pop",    "1564 6415 1645 4156 1465 4565 1364 1546 6451 1454",         "1637 1647 1465 6713 1376 1764 6374 1453 4671" },
    { "dark",   "1614 6463 1361 6141",                                       "1614 1641 1617 1465 1615 1461 6151 1264" },
    { "soul",   "2516 1645 4316 1425 6251 4536",                             "1475 1465 6751 1364 4175 1637" },
    { "jazz",   "2516 1625 3625 1436 2511 4325 1473 4736",                   "2511 1625 4736 1451 6251 1465 4731" },
    { "gospel", "1456 4316 1652 4536 1346 6251 1425 4125",                   "1465 6451 4751 1364" },
    { "vamp",   "1414 1245 1212 4141 1515",                                  "1414 1747 1717 4147 1474 1615" },
    { "club",   "6415 4156 1564 6451 4516",                                  "1637 6713 1647 6317 1675 4637 1376" },
    { "float",  "1412 1514 4151 1642 4316 1215",                             "1614 1747 1374 6417 1413 1734" },
    { "rock",   "1454 1545 1415 1564 4151 1745 1645 5414",                   "1767 1637 1474 1674 1373 1764" },
    { "metal",  "1545 1451 1415",                                            "1671 1217 1657 1712 1637 1625 6712" },
    { "blues",  "1111 4411 5415",                                            "1111 4411 5415" },
    { "epic",   "1564 6415 4156 1346 6451 1645",                             "1637 6713 1467 1647 1673 4617 1376 6175" },
};
static const Pool& poolFor (const char* name) { for (auto& p : pools) if (juce::String (p.name) == name) return p; return pools[0]; }

static std::vector<int> randomDegrees (const Song& s, int kind, int n, Rng& r)
{
    const auto& t = songTypes[(size_t) s.type]; std::vector<int> d;
    if (chance (r, 0.72))
    {
        const auto& p = poolFor (t.pool); const auto q = pick (scales[(size_t) s.scale].minorish ? p.minor : p.major, " ", r);
        for (int i = 0; i < n; ++i) d.push_back (q[i % q.length()] - '1');
        if (n > 4 && chance (r, 0.6)) { const auto alt = pick (scales[(size_t) s.scale].minorish ? p.minor : p.major, " ", r); for (int i = 4; i < n; ++i) if ((i / 4) & 1) d[(size_t) i] = alt[i % alt.length()] - '1'; }
    }
    else
    {
        // A walk: from each chord, where songs usually go next.
        static const int next[7][7] = { { 0, 2, 1, 5, 4, 4, 1 }, { 1, 0, 1, 2, 6, 1, 1 }, { 1, 1, 0, 4, 1, 5, 0 }, { 5, 2, 1, 0, 6, 2, 1 }, { 6, 0, 1, 3, 0, 4, 0 }, { 2, 3, 2, 5, 4, 0, 1 }, { 4, 0, 3, 1, 1, 2, 0 } };
        int at = chance (r, 0.6) ? 0 : chance (r, 0.5) ? 5 : 3; if (kind == kBridge) at = chance (r, 0.5) ? 3 : 5;
        for (int i = 0; i < n; ++i) { d.push_back (at); int sum = 0; for (int w : next[at]) sum += w; int q = r.nextInt (sum), k = 0; while (q >= next[at][k]) q -= next[at][k++]; at = k; }
    }
    if (kind == kPre && n > 1) d[(size_t) n - 1] = scales[(size_t) s.scale].minorish && chance (r, 0.5) ? 6 : 4;
    if (kind == kBridge && d[0] == 0) d[0] = chance (r, 0.5) ? 3 : 5;
    if (kind == kOutro) d[(size_t) n - 1] = 0;
    return d;
}

static Chord spice (const Song& s, Chord c, int degree, int nextRoot, Rng& r)
{
    const auto& t = songTypes[(size_t) s.type]; const int rich = richness (s); const bool minorish = scales[(size_t) s.scale].minorish; const juce::String pool (t.pool);
    if (rich < 0) return c;
    // A minor key usually wants a major chord on its fifth degree to lead home.
    if (minorish && degree == 4 && s.scaleChoice < 0 && wrap12 (nextRoot - s.root) == 0 && chance (r, pool == "vamp" || pool == "dark" ? 0.2 : 0.55)) c.quality = rich >= 3 ? (int) q7b9 : rich >= 1 ? (int) q7 : (int) qMaj;
    if ((pool == "jazz" || pool == "gospel" || pool == "soul") && nextRoot >= 0 && degree != 0 && s.keyChoice < 0 && s.scaleChoice < 0 && chance (r, 0.14)) { c.root = wrap12 (nextRoot + 7); c.quality = rich >= 3 ? (int) q9 : (int) q7; }
    if (rich == 0 && c.quality <= qMin && chance (r, 0.12)) { const int q = chance (r, 0.5) ? qSus2 : c.quality == qMaj ? qAdd9 : qMinAdd9; if ((chordMask (c.root, q) & ~s.allowed()) == 0) c.quality = q; }
    if (rich == 1 && (c.quality == qMaj7 || c.quality == qMin7 || c.quality == q7) && chance (r, 0.5)) c.quality = c.quality == qMin7 ? qMin : qMaj;
    // A diminished triad on its own sounds out of place in most styles.
    if (c.quality == qDim && pool != "dark" && pool != "metal" && pool != "jazz") c = degreeChord (s, minorish ? 3 : 4, rich);
    return c;
}

static std::vector<Chord> progression (const Song& s, int kind, int n, Rng& r)
{
    const int rich = richness (s);
    if (s.onlyNotes && s.notes != 0)
    {
        const auto all = strictChords (s, rich); std::vector<Chord> v; int home = -1;
        for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].root == s.root && home < 0) home = i;
        const int loop = n >= 8 ? 4 : n;
        for (int i = 0; i < n; ++i)
        {
            if (i >= loop && i < n - 1) { v.push_back (v[(size_t) (i - loop)]); continue; }
            int k = r.nextInt ((int) all.size());
            if (home >= 0 && ((i == 0 && kind != kBridge) || (i == n - 1 && kind == kOutro))) k = home;
            for (int tries = 0; tries < 8 && all.size() > 1 && ! v.empty() && all[(size_t) k].mask() == v.back().mask(); ++tries) k = r.nextInt ((int) all.size());
            v.push_back (all[(size_t) k]);
        }
        return v;
    }
    std::vector<Chord> best; double top = -1.0e9;
    for (int attempt = 0; attempt < 28; ++attempt)
    {
        const auto d = randomDegrees (s, kind, n, r); std::vector<Chord> v; int seen = 0; double score = 0; int repeats = 0;
        for (size_t i = 0; i < d.size(); ++i)
        {
            const int next = i + 1 < d.size() ? degreeChord (s, d[i + 1], 0).root : -1;
            v.push_back (spice (s, degreeChord (s, d[i], rich), d[i], next, r));
            score += fitness (s, v.back()) / (double) n; seen |= v.back().mask(); repeats += i > 0 && v[i - 1].mask() == v[i].mask();
        }
        score += 0.12 * count (seen & s.notes) - 0.25 * repeats + r.nextDouble() * 0.55;
        if (score > top) { top = score; best = v; }
    }
    return best;
}

//==============================================================================
static void dress (Song& s, int kind, Rng& r)       // rhythm, bass line and melody for one section
{
    const auto& t = songTypes[(size_t) s.type]; auto& b = s.blocks[kind];
    b.rhythm = pick (t.rhythms, " ", r); b.bass = pick (t.basses, " ", r); b.melodySeed = r.nextInt (1 << 30) + 1;
    const int whole = kind == kIntro || kind == kBridge || kind == kOutro ? (t.whole == plStrum ? (int) plStrum : chance (r, 0.6) ? (int) plHeld : t.whole) : t.whole;
    for (auto& c : b.chords) if (! c.locked) { if (isWhole (c.play)) c.play = whole; c.seed = r.nextInt (1 << 30) + 1; c.grid = t.grid; }
}
static int barsFor (const Song& s, int kind) { const auto& t = songTypes[(size_t) s.type]; if (juce::String (t.pool) == "blues") return kind == kIntro || kind == kOutro ? 4 : 12; return kind == kIntro || kind == kPre || kind == kOutro ? 4 : t.barsPerChord < 1 ? 4 : 8; }

static void makeBlock (Song& s, int kind, Rng& r)
{
    const auto& t = songTypes[(size_t) s.type]; auto& b = s.blocks[kind];
    if (b.bars == 0) b.bars = barsFor (s, kind);
    std::vector<Chord> locked; for (auto& c : b.chords) if (c.locked) locked.push_back (c);
    double each = t.barsPerChord; if (each > 1 && (b.bars <= 4 || chance (r, 0.35))) each = 1; if (each > b.bars) each = b.bars;
    const int n = juce::jmax (1, (int) std::ceil (b.bars / each - 1.0e-6));
    std::vector<Chord> v;
    if (juce::String (t.pool) == "blues" && b.bars == 12 && ! s.onlyNotes)
    {
        const char* forms[] = { "111144115411", "141144115415", "141144115145" }; const char* f = forms[r.nextInt (3)];
        for (int i = 0; i < 12; ++i) { v.push_back (degreeChord (s, f[i] - '1', 2)); if (! scales[(size_t) s.scale].minorish) v.back().quality = richness (s) >= 3 ? q9 : q7; }
        each = 1;
    }
    else v = progression (s, kind, n, r);
    b.chords.clear();
    for (size_t i = 0; i < v.size(); ++i) { v[i].start = (double) i * each; v[i].length = juce::jmin (each, b.bars - v[i].start); b.chords.push_back (v[i]); }
    // Sections that repeat a four-chord loop get a small turn at the end.
    if (! s.onlyNotes && b.chords.size() >= 8 && juce::String (t.pool) != "blues" && chance (r, 0.35)) { auto& c = b.chords.back(); const auto o = degreeChord (s, 4, richness (s)); c.root = o.root; c.quality = o.quality; }
    for (auto& c : b.chords) c.play = t.whole;
    dress (s, kind, r);
    for (auto& l : locked)      // a locked chord goes back exactly where it was
    {
        std::vector<Chord> kept; const double a = l.start, e = l.start + l.length; if (a >= b.bars) continue;
        for (auto c : b.chords)
        {
            const double ce = c.start + c.length;
            if (ce <= a + 1.0e-6 || c.start >= e - 1.0e-6) { kept.push_back (c); continue; }
            if (c.start < a - 1.0e-6) { auto x = c; x.length = a - c.start; kept.push_back (x); }
            if (ce > e + 1.0e-6) { auto x = c; x.start = e; x.length = ce - e; kept.push_back (x); }
        }
        kept.push_back (l); std::sort (kept.begin(), kept.end(), [] (const Chord& x, const Chord& y) { return x.start < y.start; }); b.chords = kept;
    }
}

static void borrow (Song& s, int from, int to, Rng& r)      // intros and outros echo another section
{
    auto& a = s.blocks[from]; auto& b = s.blocks[to]; b = Block(); b.bars = juce::jmin (4, a.bars);
    for (auto c : a.chords) if (c.start < b.bars - 1.0e-6) { c.length = juce::jmin (c.length, b.bars - c.start); c.locked = false; b.chords.push_back (c); }
    dress (s, to, r);
    if (to == kOutro)
    {
        auto& c = b.chords.back(); Chord home = s.onlyNotes && s.notes ? strictChords (s, richness (s))[0] : degreeChord (s, 0, richness (s));
        if (s.onlyNotes && s.notes) for (auto& q : strictChords (s, richness (s))) if (q.root == s.root) { home = q; break; }
        c.root = home.root; c.quality = home.quality; c.shape = home.shape; c.play = plHeld;
    }
}

void newSounds (Song& s, Rng& r, const char* set)
{
    const char* const* from = songTypes[(size_t) s.type].sounds;
    if (set != nullptr) for (auto& i : instrumentSets) if (juce::String (i.name) == set) from = i.sounds;
    for (int p = 0; p < numParts; ++p)
    {
        const auto before = s.sounds[p].name; SoundRef x; int tries = 0;
        do x.name = pick (from[p], ",", r); while (x.name == before && ++tries < 6);
        s.sounds[p] = x;
    }
}

static int kindOf (juce::juce_wchar c) { for (int i = 0; i < numKinds; ++i) if ((juce::juce_wchar) kindLetters[i] == c) return i; return kVerse; }

void newSong (Song& s, Rng& r)
{
    const auto& t = songTypes[(size_t) s.type];
    s.meter = s.meterChoice >= 0 ? s.meterChoice : t.meter; s.swing = (float) t.swing; s.madeFrom = s.notes;
    chooseKey (s, r);
    for (auto& b : s.blocks) b = Block();
    s.order.clear(); for (auto c : pick (t.form, " ", r)) s.order.push_back (kindOf (c));
    for (int k : s.order) if (s.blocks[k].bars == 0 && k != kIntro && k != kOutro) makeBlock (s, k, r);
    const int main = s.blocks[kChorus].bars ? kChorus : s.blocks[kDrop].bars ? kDrop : kVerse;
    for (int k : s.order) if (s.blocks[k].bars == 0) { if (chance (r, 0.7)) borrow (s, k == kIntro && chance (r, 0.5) ? (int) kVerse : main, k, r); else makeBlock (s, k, r); }
    if (! s.keepSounds) newSounds (s, r);
}

void restyle (Song& s, int type, Rng& r)
{
    s.type = type; const auto& t = songTypes[(size_t) type]; const int rich = richness (s);
    if (s.meterChoice < 0) s.meter = t.meter;
    s.swing = (float) t.swing;
    for (int k = 0; k < numKinds; ++k)
    {
        for (auto& c : s.blocks[k].chords)
        {
            if (c.locked || c.quality < 0) continue;
            // The same chords, as plain or as rich as this type likes them.
            const auto& q = qualities[(size_t) c.quality].tones; const bool minor = std::find (q.begin(), q.end(), 3) != q.end(), flat5 = std::find (q.begin(), q.end(), 6) != q.end();
            const int mask = s.allowed();
            if (rich < 0) { if (! flat5) c.quality = q5; }
            else if (c.quality == q5 || (c.quality != qSus2 && c.quality != qSus4 && ! flat5 && c.quality != qAug))
            {
                const bool m = c.quality == q5 ? has (mask, c.root + 3) && ! has (mask, c.root + 4) : minor;
                const std::vector<int> want = rich == 0 ? std::vector<int> {} : rich == 3 ? (m ? std::vector<int> { qMin9, qMin7 } : std::vector<int> { qMaj9, q9, qMaj7, q7 }) : (m ? std::vector<int> { qMin7 } : std::vector<int> { qMaj7, q7 });
                const int found = qualityFor (c.root, mask, want); c.quality = found >= 0 ? found : m ? qMin : qMaj;
                if ((chordMask (c.root, c.quality) & ~mask) != 0 && s.onlyNotes) c.quality = q5;
            }
        }
        if (s.blocks[k].bars) dress (s, k, r);
    }
    if (! s.keepSounds) newSounds (s, r);
}

void newChords (Song& s, int kind, Rng& r) { makeBlock (s, kind, r); }

std::vector<Option> options (const Song& s, int kind, int index)
{
    std::vector<Option> v; const auto& at = s.blocks[kind].chords[(size_t) index];
    auto add = [&] (int root, int quality, int shape, int group)
    {
        Chord c = at; c.root = wrap12 (root); c.quality = quality; c.shape = shape; c.inversion = -1; if (c.mask() == at.mask() && c.root == at.root) return;
        for (auto& o : v) if (o.chord.root == c.root && o.chord.mask() == c.mask()) return;
        if (group == 1 && s.notes != 0 && (c.mask() & ~s.notes) == 0) group = 0;
        v.push_back ({ c, group });
    };
    if (s.notes != 0) for (int rich : { 0, 3 }) for (auto& c : strictChords (s, rich)) add (c.root, c.quality, c.shape, 0);
    for (int rich : { 0, 2, 3 }) for (int d = 0; d < 7; ++d) { const auto c = degreeChord (s, d, rich); add (c.root, c.quality, 0, 1); }
    const int mask = scaleMask (s.root, scales[(size_t) s.scale].parent);
    for (int d = 0; d < 7; ++d) { const int root = degreeChord (s, d, 0).root; for (int q : { qSus2, qSus4, q5 }) if ((chordMask (root, q) & ~mask) == 0) add (root, q, 0, 1); }
    const auto& ch = s.blocks[kind].chords; const auto& next = ch[(size_t) (index + 1) % ch.size()];
    add (next.root + 7, q7, 0, 2); add (next.root + 1, q7, 0, 2);
    if (scales[(size_t) s.scale].minorish) { add (s.root + 7, qMaj, 0, 2); add (s.root + 5, qMaj, 0, 2); add (s.root + 1, qMaj, 0, 2); add (s.root, qMaj, 0, 2); }
    else { add (s.root + 5, qMin, 0, 2); add (s.root + 8, qMaj, 0, 2); add (s.root + 10, qMaj, 0, 2); add (s.root + 3, qMaj, 0, 2); add (s.root + 2, qMaj, 0, 2); }
    std::stable_sort (v.begin(), v.end(), [] (const Option& a, const Option& b) { return a.group < b.group; });
    return v;
}

void swapChord (Song& s, int kind, int index, Rng& r)
{
    auto& c = s.blocks[kind].chords[(size_t) index]; const int rich = richness (s); std::vector<Chord> v;
    if (s.onlyNotes && s.notes != 0) v = strictChords (s, rich);
    else { v = progression (s, kind, 4, r); for (int d = 0; d < 7; ++d) v.push_back (degreeChord (s, d, rich)); }
    for (int i = 0; i < 40; ++i)
    {
        const auto& o = v[(size_t) r.nextInt ((int) v.size())];
        if (o.mask() == c.mask() || (o.quality == qDim && i < 30) || r.nextDouble() * 1.2 > fitness (s, o) + 0.1) continue;
        c.root = o.root; c.quality = o.quality; c.shape = o.shape; c.inversion = -1; c.seed = r.nextInt (1 << 30) + 1; return;
    }
}

void vary (Song& s, int kind, Rng& r)
{
    std::vector<std::pair<int, int>> open;
    for (int k = 0; k < numKinds; ++k) if ((kind < 0 || k == kind) && s.blocks[k].bars) for (int i = 0; i < (int) s.blocks[k].chords.size(); ++i) if (! s.blocks[k].chords[(size_t) i].locked) open.push_back ({ k, i });
    if (open.empty()) return;
    const int changes = juce::jmax (1, (int) (open.size() * 0.25));
    for (int i = 0; i < changes && ! open.empty(); ++i) { const auto k = (size_t) r.nextInt ((int) open.size()); swapChord (s, open[k].first, open[k].second, r); open.erase (open.begin() + (long) k); }
    for (int k = 0; k < numKinds; ++k) if ((kind < 0 || k == kind) && s.blocks[k].bars && chance (r, 0.5)) { const auto& t = songTypes[(size_t) s.type]; s.blocks[k].rhythm = pick (t.rhythms, " ", r); s.blocks[k].bass = pick (t.basses, " ", r); s.blocks[k].melodySeed = r.nextInt (1 << 30) + 1; }
}

void breakDown (Song& s, int kind, Rng& r)
{
    const auto& t = songTypes[(size_t) s.type]; const juce::String ways (t.breaks); const int main = breakLetter ((char) ways[r.nextInt (ways.length())]); int other = main;
    for (int i = 0; i < 12 && other == main; ++i) other = breakLetter ((char) ways[r.nextInt (ways.length())]);
    int i = 0; for (auto& c : s.blocks[kind].chords) { if (! c.locked) { c.play = i % 4 == 3 ? other : main; c.grid = t.grid; c.seed = r.nextInt (1 << 30) + 1; } ++i; }
}

void obeyNotes (Song& s, Rng& r)
{
    if (! s.onlyNotes || s.notes == 0) return;
    for (int k = 0; k < numKinds; ++k) for (int i = 0; i < (int) s.blocks[k].chords.size(); ++i) { auto& c = s.blocks[k].chords[(size_t) i]; if (! c.locked && (c.mask() & ~s.notes) != 0) { swapChord (s, k, i, r); if ((c.mask() & ~s.notes) != 0) { const auto o = strictChords (s, richness (s))[0]; c.root = o.root; c.quality = o.quality; c.shape = o.shape; } } }
    s.madeFrom = s.notes;
}

void fitMeter (Song& s, int choice) { s.meterChoice = choice; s.meter = choice >= 0 ? choice : songTypes[(size_t) s.type].meter; }

void setKeyChoice (Song& s, Rng& r)
{
    // Move what is there rather than writing something new: shift to the new root, then bend each chord into the new scale.
    const int oldRoot = s.root, oldParent = scales[(size_t) s.scale].parent; chooseKey (s, r);
    const int shift = s.root - oldRoot, parent = scales[(size_t) s.scale].parent;
    const auto& from = scales[(size_t) oldParent].steps; const auto& to = scales[(size_t) parent].steps;
    for (auto& b : s.blocks) for (auto& c : b.chords)
    {
        if (c.quality < 0) { int m = 0; for (int i = 0; i < 12; ++i) if (has (c.shape, i)) m |= 1 << wrap12 (i + shift); c.shape = m; c.root = wrap12 (c.root + shift); continue; }
        const int rel = wrap12 (c.root - oldRoot); int degree = -1; for (int d = 0; d < 7; ++d) if (from[(size_t) d] == rel) degree = d;
        const bool inKey = degree >= 0 && (c.mask() & ~scaleMask (oldRoot, oldParent)) == 0;
        c.root = wrap12 (c.root + shift);
        if (inKey && oldParent != parent)
        {
            const int size = (int) qualities[(size_t) c.quality].tones.size(); c.root = wrap12 (s.root + to[(size_t) degree]);
            if ((chordMask (c.root, c.quality) & ~scaleMask (s.root, parent)) != 0) c.quality = degreeChord (s, degree, c.quality == q5 ? -1 : size <= 3 ? 0 : size == 4 ? 2 : 3).quality;
        }
    }
}

void addSection (Song& s, int position, int kind, Rng& r)
{
    if (s.blocks[kind].bars == 0) makeBlock (s, kind, r);
    s.order.insert (s.order.begin() + juce::jlimit (0, (int) s.order.size(), position), kind);
}
void setBars (Song& s, int kind, int bars)
{
    auto& b = s.blocks[kind]; const int old = b.bars; if (bars == old || old == 0) return;
    std::vector<Chord> v;
    for (int at = 0; at < bars; at += old) for (auto c : b.chords) { c.start += at; if (c.start >= bars - 1.0e-6) break; c.length = juce::jmin (c.length, bars - c.start); if (at) c.locked = false; v.push_back (c); }
    b.bars = bars; b.chords = v;
}
bool splitChord (Song& s, int kind, int index, Rng& r)
{
    auto& v = s.blocks[kind].chords; auto& c = v[(size_t) index]; if (c.length < 0.5 - 1.0e-6) return false;
    const double half = c.length / 2; if (s.beatsAt (c.start + half) <= s.beatsAt (c.start) || s.beatsAt (c.start + half) >= s.beatsAt (c.start + c.length)) return false;
    c.length = half; Chord n = c; n.start += half; n.locked = false; v.insert (v.begin() + index + 1, n);
    swapChord (s, kind, index + 1, r); return true;
}
bool joinChord (Song& s, int kind, int index)
{
    auto& v = s.blocks[kind].chords; if (index + 1 >= (int) v.size()) return false;
    v[(size_t) index].length += v[(size_t) index + 1].length; v.erase (v.begin() + index + 1); return true;
}

//==============================================================================
std::vector<int> voicing (const Song& s, const Chord& c, const std::vector<int>& previous)
{
    std::vector<int> tones;
    if (c.quality >= 0) tones = qualities[(size_t) c.quality].tones; else for (int i = 0; i < 12; ++i) if (has (c.shape, c.root + i)) tones.push_back (i);
    const int n = (int) tones.size(); std::vector<int> best; double top = 1.0e9;
    const bool power = c.quality == q5; const double centre = power ? 52 : 61.5;
    for (int inv = 0; inv < n; ++inv)
    {
        if (c.inversion >= 0 && inv != c.inversion % n) continue;
        for (int oct = 3; oct <= 6; ++oct)
        {
            // Ninths and above stay on top of the chord when it is turned.
            std::vector<int> v; for (int i = 0; i < n; ++i) v.push_back (oct * 12 + c.root + tones[(size_t) i] + (i < inv ? 12 : 0));
            if (power) v.push_back (oct * 12 + c.root + 12 + (inv ? 7 : 0));
            std::sort (v.begin(), v.end()); v.erase (std::unique (v.begin(), v.end()), v.end());
            double mean = 0; for (int x : v) mean += x; mean /= (double) v.size(); double cost = std::abs (mean - centre) * (previous.empty() ? 1.0 : 0.45);
            if (! previous.empty()) { double move = 0; for (int x : v) { int d = 99; for (int p : previous) d = juce::jmin (d, std::abs (x - p)); move += d; } cost += move / (double) v.size(); }
            if (inv > 0 && previous.empty()) cost += 1.0;
            for (size_t i = 1; i < v.size(); ++i) if (v[i] - v[i - 1] == 1) cost += v[0] < 55 ? 3.0 : 0.6;    // low clusters sound muddy
            if (v.front() < 43) cost += 43 - v.front();
            if (cost < top) { top = cost; best = v; }
        }
    }
    juce::ignoreUnused (s); return best;
}

// The scale that fits one chord: the song's scale, giving way wherever the chord steps outside it.
static int chordScale (const Song& s, const Chord& c)
{
    const int tones = c.mask(); int m = s.allowed();
    if (s.onlyNotes && s.notes != 0) return m | tones;
    for (int i = 0; i < 12; ++i) if (has (tones, i) && ! has (m, i)) for (int d : { -1, 1 }) if (has (m, i + d) && ! has (tones, i + d)) m &= ~(1 << wrap12 (i + d));
    return m | tones;
}
static int stepIn (int note, int mask, int steps)       // moves by scale steps
{
    const int d = steps < 0 ? -1 : 1; if (mask == 0) return note;
    for (int k = std::abs (steps); k > 0;) { note += d; if (has (mask, note)) --k; }
    return note;
}
static int nearest (int note, int mask) { for (int d = 0; d < 12; ++d) { if (has (mask, note - d)) return note - d; if (has (mask, note + d)) return note + d; } return note; }

// One bar pattern stretched over any meter: longer bars start it again, shorter ones cut it.
static juce::juce_wchar patternAt (const juce::String& p, int step, int perBar) { const int k = step % perBar; return p[k % p.length()]; }

struct Writer
{
    const Song& s; Sequence& q; int octaves[numParts]; juce::Random human { 4711 };
    // Swing leans every second sixteenth (or eighth, in the older styles) towards the next beat.
    double lean (double beat, bool swung) const
    {
        const auto& t = songTypes[(size_t) s.type]; if (! swung || s.swing < 0.01f || s.meter == 2 || s.meter == 6) return beat;
        const double pair = t.grid == 2 || t.grid == 3 ? 1.0 : 0.5, c = 0.5 + s.swing * 0.25, k = std::floor (beat / pair + 1.0e-9), f = beat / pair - k;
        return (k + (f < 0.5 ? f * 2 * c : c + (f - 0.5) * 2 * (1 - c))) * pair;
    }
    void add (int part, double at, double length, int note, float velocity, bool swung = true)
    {
        note += 12 * octaves[part]; while (note < 12) note += 12; while (note > 119) note -= 12;
        double a = lean (at, swung), b = lean (at + length, swung);
        const float h = s.human; const double late = h * 0.022 * human.nextDouble();
        velocity *= 1 - h * 0.28f * human.nextFloat(); a += late; b = juce::jmax (a + 0.03, b - 0.012);
        q.notes.push_back ({ a, juce::jmin (b, q.length) - a, note, juce::jlimit (0.05f, 1.0f, velocity), part });
    }
};

static void playWhole (Writer& w, const Chord& c, const juce::String& rhythm, double at, double length, const std::vector<int>& v, int play, float level)
{
    if (play == plRhythm)
    {
        const int perBar = (int) std::round (w.s.barBeats() * 4), steps = (int) std::round (length * 4), first = (int) std::round (w.s.beatsAt (c.start) * 4); bool any = false;
        for (int i = 0; i < steps; ++i)
        {
            if (patternAt (rhythm, first + i, perBar) != 'x') continue;
            int e = i + 1; while (e < steps && patternAt (rhythm, first + e, perBar) == '-') ++e;
            const bool strong = (first + i) % 4 == 0; any = true;
            for (int n : v) w.add (pChords, at + i * 0.25, (e - i) * 0.25, n, level * (strong ? 0.82f : 0.68f));
        }
        if (any) return;        // a chord too short to meet the pattern is simply held
    }
    const double lag = play == plStrum ? juce::jmin (0.045, length / 20) : 0.0; int i = 0;
    for (int n : v) { w.add (pChords, at + lag * i, length - lag * i, n, level * (0.78f - 0.02f * (float) i), false); ++i; }
}

static void playBroken (Writer& w, const Chord& c, double at, double length, const std::vector<int>& v)
{
    const double g = gridBeats[c.grid]; const int n = juce::jmax (1, (int) std::floor (length / g + 1.0e-6)); juce::Random r (c.seed), rest (c.seed ^ 0x5555);
    const int scale = chordScale (w.s, c), tones = c.mask(); std::vector<int> line; const int size = (int) v.size();
    // Two octaves of the chord to climb through
    std::vector<int> ladder = v; for (int x : v) { const int up = x + 12; if (std::find (ladder.begin(), ladder.end(), up) == ladder.end()) ladder.push_back (up); }
    std::sort (ladder.begin(), ladder.end()); const int rungs = juce::jmin ((int) ladder.size(), juce::jmax (size, n <= 8 ? size + 1 : size * 2));
    int root = v.front(); for (int x : v) if (wrap12 (x) == c.root) { root = x; break; }
    auto bounce = [] (int i, int span) { if (span < 2) return 0; const int p = i % (2 * span - 2); return p < span ? p : 2 * span - 2 - p; };
    int last = -1, at2 = root;
    for (int i = 0; i < n; ++i)
    {
        int note = root;
        switch (c.play)
        {
            case plUp:        note = ladder[(size_t) (i % rungs)]; break;
            case plDown:      note = ladder[(size_t) (rungs - 1 - i % rungs)]; break;
            case plUpDown:    note = ladder[(size_t) bounce (i, rungs)]; break;
            case plRandom:    do note = ladder[(size_t) r.nextInt (rungs)]; while (rungs > 1 && note == last); break;
            case plBroken:    { const int order[] = { 0, size - 1, size / 2, size - 1 }; note = v[(size_t) order[i % 4]]; break; }
            // Runs turn round after two octaves, so long chords stay playable.
            case plScaleUp:   note = stepIn (root, scale, n <= 15 ? i : i % 15); break;
            case plScaleDown: note = stepIn (root + (n > 8 ? 24 : 12), scale, -(n <= 15 ? i : i % 15)); break;
            case plScaleWave: note = stepIn (root, scale, bounce (i, juce::jlimit (3, 9, (n + 2) / 2))); break;
            case plThirds:    { const int k = bounce (i / 2, 8); note = stepIn (root, scale, k + (i & 1 ? 2 : 0)); break; }
            default:          // a phrase: wanders by step, and lands on the chord on every strong beat
            {
                const bool strong = std::fmod (i * g + 1.0e-6, 1.0) < 1.0e-4;
                at2 = stepIn (at2, scale, r.nextInt (5) - 2 == 0 ? 1 : r.nextInt (5) - 2);
                if (at2 > root + 19) at2 -= 12;
                if (at2 < root - 5) at2 += 12;
                if (strong || i == n - 1) at2 = nearest (at2, tones);
                note = at2; break;
            }
        }
        // With only one or two notes to choose from, steps are wide: keep the line within reach.
        while (note > root + 26) note -= 12;
        while (note < root - 12) note += 12;
        last = note;
        if (i > 0 && rest.nextFloat() < w.s.gaps * 0.7f) continue;
        const double pos = i * g; const bool beat = std::fmod (pos + 1.0e-6, w.s.barBeats() > 3.4 || w.s.meter == 1 ? 1.0 : 1.5) < 1.0e-4;
        const double len = i == n - 1 ? length - pos : g;       // the last note fills whatever is left of the chord
        w.add (pRuns, at + pos, len, note, beat ? 0.84f : 0.66f, ! isTriplet (c.grid));
    }
}

static void playBass (Writer& w, const Chord& c, const Chord& next, const juce::String& pattern, double at, double length)
{
    const int scale = chordScale (w.s, c); int root = 24 + c.root; if (root < 28) root += 12; if (root > 40) root -= 12;
    const int tones = c.mask(); const int fifth = has (tones, c.root + 7) ? 7 : has (tones, c.root + 6) ? 6 : has (tones, c.root + 8) ? 8 : 0, third = has (tones, c.root + 3) ? 3 : has (tones, c.root + 4) ? 4 : fifth;
    if (pattern == "W")     // walking: a note a beat, leading into the next chord
    {
        const int n = juce::jmax (1, (int) std::round (length)); int goal = 24 + next.root; if (goal < 28) goal += 12; if (goal > 40) goal -= 12;
        juce::Random r (c.seed); int note = root;
        for (int i = 0; i < n; ++i)
        {
            if (i == n - 1 && n > 1) note = w.s.onlyNotes ? stepIn (goal, scale, r.nextBool() ? 1 : -1) : goal + (r.nextBool() ? 1 : -1);
            else if (i > 0) note = i % 2 == 0 ? root + (r.nextBool() ? fifth : third) : stepIn (note, scale, goal > note ? 1 : r.nextBool() ? 2 : -1);
            while (note > 50) note -= 12;
            while (note < 26) note += 12;
            w.add (pBass, at + i * length / n, length / n * 0.95, note, i == 0 ? 0.85f : 0.74f);
        }
        return;
    }
    const int perBar = (int) std::round (w.s.barBeats() * 4), steps = (int) std::round (length * 4), first = (int) std::round (w.s.beatsAt (c.start) * 4); bool any = false;
    for (int i = 0; i < steps; ++i)
    {
        auto p = patternAt (pattern, first + i, perBar); if (p == '.' || p == '-') { if (i > 0 || p == '.') continue; p = 'R'; }
        int e = i + 1; while (e < steps && patternAt (pattern, first + e, perBar) == '-') ++e;
        int note = root; if (p == '5') note += fifth; else if (p == '3') note += third; else if (p == '8') note += 12; else if (p == '6') note = has (scale, root + 9) ? root + 9 : root + fifth;
        w.add (pBass, at + i * 0.25, (e - i) * 0.25, note, (first + i) % 4 == 0 ? 0.84f : 0.72f); any = true;
    }
    if (! any) w.add (pBass, at, length, root, 0.8f);
}

static void playMelody (Writer& w, const Block& b, double at)
{
    juce::Random r (b.melodySeed); const double bar = w.s.barBeats(); const int steps = (int) std::round (bar * 2);
    // Two one-bar rhythms, used in the order A B A C so the ear has something to hold on to
    std::vector<int> rhythm[3]; const float busy[3] = { 0.42f, 0.5f, 0.25f };
    for (int k = 0; k < 3; ++k) for (int i = 0; i < steps; ++i) if (i == (k == 1 ? 1 : 0) || r.nextFloat() < busy[k] * (i % 2 ? 0.8f : 1.2f)) rhythm[k].push_back (i);
    std::vector<int> motif; for (int i = 0; i < 16; ++i) motif.push_back (r.nextInt (5) - 2);
    int note = 74;
    for (int m = 0; m < b.bars; ++m)
    {
        const int k = (m % 4) == 3 ? 2 : m & 1; const auto& line = rhythm[k];
        for (size_t i = 0; i < line.size(); ++i)
        {
            const double pos = m * bar + line[i] * 0.5; const Chord* c = &b.chords.front(); for (auto& x : b.chords) if (w.s.beatsAt (x.start) <= pos + 1.0e-6) c = &x;
            const int scale = chordScale (w.s, *c), tones = c->mask(), move = motif[(size_t) ((i + (size_t) k * 5) % 16)];
            note = stepIn (note, scale, move == 0 ? (i & 1 ? 1 : -1) : move); if (note > 86) note -= 7; if (note < 65) note += 7;
            while (note > 88) note -= 12;
            while (note < 62) note += 12;
            note = nearest (note, line[i] % 2 == 0 ? tones : scale);
            const double end = i + 1 < line.size() ? line[i + 1] * 0.5 : bar;
            w.add (pMelody, at + pos, juce::jmin (end - line[i] * 0.5, 2.0) * 0.94, note, line[i] % 2 == 0 ? 0.82f : 0.7f);
        }
    }
}

Sequence::Ptr compile (const Song& s, int octaves[numParts])
{
    Sequence::Ptr q = new Sequence(); q->length = juce::jmax (1.0, s.totalBars() * s.barBeats());
    Writer w { s, *q, { octaves[0], octaves[1], octaves[2], octaves[3] } };
    double at = 0; std::vector<int> previous;
    for (size_t o = 0; o < s.order.size(); ++o)
    {
        const auto& b = s.blocks[s.order[o]]; const auto* after = &s.blocks[s.order[(o + 1) % s.order.size()]];
        for (size_t i = 0; i < b.chords.size(); ++i)
        {
            const auto& c = b.chords[i]; const double a = s.beatsAt (c.start), length = s.beatsAt (c.start + c.length) - a; if (length <= 0) continue;
            const auto v = voicing (s, c, previous); previous = v; const float level = v.size() > 4 ? 0.9f : 1.0f;
            if (isWhole (c.play)) playWhole (w, c, b.rhythm, at + a, length, v, c.play, level);
            else { playBroken (w, c, at + a, length, v); if (c.under) playWhole (w, c, b.rhythm, at + a, length, v, plHeld, level * 0.8f); }
            playBass (w, c, i + 1 < b.chords.size() ? b.chords[i + 1] : after->chords.front(), b.bass, at + a, length);
        }
        if (! b.chords.empty()) playMelody (w, b, at);
        at += b.bars * s.barBeats();
    }
    // The same key struck again before it is let go would leave a note hanging in some hosts.
    std::stable_sort (q->notes.begin(), q->notes.end(), [] (const Note& a, const Note& b) { return a.beat < b.beat; });
    std::map<int, Note*> open; for (auto& n : q->notes) { auto& last = open[n.part * 128 + n.note]; if (last != nullptr && last->beat + last->length > n.beat - 0.004) last->length = juce::jmax (0.01, n.beat - last->beat - 0.004); last = &n; }
    return q;
}

juce::MidiFile toMidi (const Sequence& q, int part, double from, double to)
{
    juce::MidiFile f; f.setTicksPerQuarterNote (960); if (to <= from) { from = 0; to = q.length; }
    for (int p = 0; p < numParts; ++p)
    {
        if (part >= 0 && p != part) continue;
        juce::MidiMessageSequence t; bool any = false; t.addEvent (juce::MidiMessage::textMetaEvent (3, partNames[p]), 0);
        for (auto& n : q.notes)
        {
            if (n.part != p || n.beat < from - 1.0e-6 || n.beat >= to - 1.0e-6) continue;
            const double a = std::round ((n.beat - from) * 960), b = juce::jmax (a + 1, std::round ((juce::jmin (n.beat + n.length, to) - from) * 960)); any = true;
            t.addEvent (juce::MidiMessage::noteOn (p + 1, n.note, n.velocity), a); t.addEvent (juce::MidiMessage::noteOff (p + 1, n.note), b);
        }
        t.updateMatchedPairs(); t.addEvent (juce::MidiMessage::endOfTrack(), (to - from) * 960);
        if (any || part >= 0) f.addTrack (t);
    }
    return f;
}

//==============================================================================
std::unique_ptr<juce::XmlElement> Song::toXml() const
{
    auto x = std::make_unique<juce::XmlElement> ("Song");
    x->setAttribute ("notes", notes); x->setAttribute ("keyChoice", keyChoice); x->setAttribute ("scaleChoice", scaleChoice); x->setAttribute ("meterChoice", meterChoice); x->setAttribute ("richChoice", richChoice);
    x->setAttribute ("onlyNotes", onlyNotes); x->setAttribute ("keepSounds", keepSounds); x->setAttribute ("type", songTypes[(size_t) type].name); x->setAttribute ("swing", swing); x->setAttribute ("human", human); x->setAttribute ("gaps", gaps);
    x->setAttribute ("madeFrom", madeFrom); x->setAttribute ("root", root); x->setAttribute ("scale", scale); x->setAttribute ("meter", meter);
    juce::String form; for (int k : order) form << kindLetters[k]; x->setAttribute ("form", form);
    for (int k = 0; k < numKinds; ++k)
    {
        const auto& b = blocks[k]; if (b.bars == 0) continue;
        auto* e = x->createNewChildElement ("Section"); e->setAttribute ("kind", kindNames[k]); e->setAttribute ("bars", b.bars); e->setAttribute ("rhythm", b.rhythm); e->setAttribute ("bass", b.bass); e->setAttribute ("melody", b.melodySeed);
        for (auto& c : b.chords)
        {
            auto* h = e->createNewChildElement ("Chord"); h->setAttribute ("root", c.root); h->setAttribute ("quality", c.quality); h->setAttribute ("shape", c.shape); h->setAttribute ("start", c.start); h->setAttribute ("length", c.length);
            h->setAttribute ("inversion", c.inversion); h->setAttribute ("locked", c.locked); h->setAttribute ("play", c.play); h->setAttribute ("grid", c.grid); h->setAttribute ("seed", c.seed); h->setAttribute ("under", c.under);
        }
    }
    for (int p = 0; p < numParts; ++p) { auto* e = x->createNewChildElement ("Sound"); e->setAttribute ("part", p); e->setAttribute ("source", sounds[p].source); e->setAttribute ("name", sounds[p].name); e->setAttribute ("file", sounds[p].file); e->setAttribute ("preset", sounds[p].preset); }
    return x;
}
Song Song::fromXml (const juce::XmlElement& x)
{
    // Everything is held to its range, so a damaged project cannot take FL Studio down.
    auto num = [] (const juce::XmlElement& e, const char* n, int def, int lo, int hi) { return juce::jlimit (lo, hi, e.getIntAttribute (n, def)); };
    auto real = [] (const juce::XmlElement& e, const char* n, double def, double lo, double hi) { const double v = e.getDoubleAttribute (n, def); return std::isfinite (v) ? juce::jlimit (lo, hi, v) : def; };
    Song s; s.notes = num (x, "notes", 0, 0, 4095); s.keyChoice = num (x, "keyChoice", -1, -1, 11); s.scaleChoice = num (x, "scaleChoice", -1, -1, (int) scales.size() - 1); s.meterChoice = num (x, "meterChoice", -1, -1, numMeters - 1); s.richChoice = num (x, "richChoice", -1, -1, 3);
    s.onlyNotes = x.getBoolAttribute ("onlyNotes"); s.keepSounds = x.getBoolAttribute ("keepSounds"); s.type = juce::jmax (0, findType (x.getStringAttribute ("type")));
    s.swing = (float) real (x, "swing", 0, 0, 1); s.human = (float) real (x, "human", 0.3, 0, 1); s.gaps = (float) real (x, "gaps", 0, 0, 1);
    s.madeFrom = num (x, "madeFrom", s.notes, 0, 4095); s.root = num (x, "root", 0, 0, 11); s.scale = num (x, "scale", 0, 0, (int) scales.size() - 1); s.meter = num (x, "meter", 0, 0, numMeters - 1);
    for (auto* e : x.getChildWithTagNameIterator ("Section"))
    {
        int k = -1; for (int i = 0; i < numKinds; ++i) if (e->getStringAttribute ("kind") == kindNames[i]) k = i;
        if (k < 0) continue;
        auto& b = s.blocks[k]; b.bars = num (*e, "bars", 4, 1, 32); b.rhythm = e->getStringAttribute ("rhythm"); b.bass = e->getStringAttribute ("bass"); b.melodySeed = e->getIntAttribute ("melody", 1);
        if (b.rhythm.isEmpty()) b.rhythm = "x---------------";
        if (b.bass.isEmpty()) b.bass = "R---------------";
        double end = 0;
        for (auto* h : e->getChildWithTagNameIterator ("Chord"))
        {
            Chord c; c.root = num (*h, "root", 0, 0, 11); c.quality = num (*h, "quality", 0, -1, (int) qualities.size() - 1); c.shape = num (*h, "shape", 0, 0, 4095) | 1 << c.root; c.start = real (*h, "start", 0, 0, 32); c.length = real (*h, "length", 1, 0.0625, 32);
            c.inversion = num (*h, "inversion", -1, -1, 5); c.locked = h->getBoolAttribute ("locked"); c.play = num (*h, "play", 0, 0, numPlays - 1); c.grid = num (*h, "grid", 2, 0, numGrids - 1); c.seed = h->getIntAttribute ("seed", 1); c.under = h->getBoolAttribute ("under");
            if (c.start < end - 1.0e-6 || c.start >= b.bars) continue;
            c.length = juce::jmin (c.length, b.bars - c.start); end = c.start + c.length; b.chords.push_back (c);
        }
        if (b.chords.empty()) b = Block();
    }
    for (auto ch : x.getStringAttribute ("form")) { const int k = kindOf (ch); if (s.blocks[k].bars && s.order.size() < 64) s.order.push_back (k); }
    for (auto* e : x.getChildWithTagNameIterator ("Sound")) { auto& r = s.sounds[num (*e, "part", 0, 0, numParts - 1)]; r.source = num (*e, "source", 0, 0, 2); r.name = e->getStringAttribute ("name"); r.file = e->getStringAttribute ("file"); r.preset = num (*e, "preset", 0, 0, 1 << 24); }
    return s;
}
}
