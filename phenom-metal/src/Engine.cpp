#include "Engine.h"

namespace pm
{
static constexpr float twoPi = juce::MathConstants<float>::twoPi;
static float decibels (float x) { return std::pow (10.0f, x / 20); }

static float readTape (const std::vector<float>& t, double at)      // at counts samples since the start
{
    const auto k = (juce::int64) std::floor (at); const float f = (float) (at - (double) k); const auto mask = (juce::int64) t.size() - 1;
    const float a = t[(size_t) ((k - 1) & mask)], b = t[(size_t) (k & mask)], c = t[(size_t) ((k + 1) & mask)], d = t[(size_t) ((k + 2) & mask)];
    return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
}

void Shifter::process (const std::vector<float>* tape, juce::int64 end, float* l, float* r, int n, float ratio, float period, float early)
{
    // Both taps sit a whole number of cycles apart, so a steady note stays smooth while they swap.
    float want = 0.04f * (float) sr; if (period > 0) want = 2 * period * juce::jmax (1.0f, std::round (want / (2 * period))); want = juce::jmin (want, (float) (maxSeconds * sr));
    const bool still = std::abs (ratio - 1) < 0.0004f;
    for (int i = 0; i < n; ++i)
    {
        window += (want - window) * 0.004f; if (still) phase += (0.5f - phase) * 0.002f; else phase += (1 - ratio) / window; phase -= std::floor (phase);
        for (int k = 0; k < 2; ++k)
        {
            float p = phase + 0.5f * (float) k; if (p >= 1) p -= 1; const float g = 0.5f - 0.5f * std::cos (twoPi * p); if (g < 1.0e-5f) continue;
            const double at = (double) (end + i) - 3 - p * window + juce::jmin (early, window * 0.5f);
            l[i] += g * readTape (tape[0], at); r[i] += g * readTape (tape[1], at);
        }
    }
}

//==============================================================================
void Engine::prepare (double rate)
{
    sr = rate; tracker.prepare (rate); found.reserve (256); strikes.reserve (256); keys.reserve (512); bars.assign (64, 0);
    for (auto& t : tape) t.assign ((size_t) juce::nextPowerOfTwo ((int) (rate * 0.4)), 0.0f); for (auto& t : dirt) t.assign ((size_t) juce::nextPowerOfTwo ((int) (rate * 0.6)), 0.0f); for (auto& t : flangeLine) t.assign ((size_t) juce::nextPowerOfTwo ((int) (rate * 0.02)), 0.0f);
    for (int c = 0; c < 2; ++c) { for (int i = 0; i < 4; ++i) strings[c][i].prepare (rate, 11 + c * 40 + i); creepString[c].prepare (rate, 91 + c); } bassString.prepare (rate, 77);
    amps.prepare (rate); effects.prepare (rate); shiftRoot.prepare (rate); shiftFifth.prepare (rate); radioSet = false; reset();
}
void Engine::reset()
{
    tracker.reset(); found.clear(); strikes.clear(); keys.clear(); time = 0; for (auto& t : tape) std::fill (t.begin(), t.end(), 0.0f); for (auto& t : dirt) std::fill (t.begin(), t.end(), 0.0f); for (auto& t : flangeLine) std::fill (t.begin(), t.end(), 0.0f);
    for (auto& c : strings) for (auto& s : c) s.clear(); for (auto& s : creepString) s.clear(); bassString.clear(); amps.reset(); effects.reset(); shiftRoot.reset(); shiftFifth.reset();
    for (int c = 0; c < 2; ++c) { wahBand[c].clear(); radioHigh[c].clear(); radioLow[c].clear(); waveLp[c] = oscLp[c] = 0; }
    numHeld = 0; guide = -1; lastKey = lastStrike = sinceHit = -100000; stepAt = -1; kind = hitRest; active = false; inEnv = aheadEnv = hush = inTop = gateWave = gateGoal = oscEnv = scratchMix = 0; scratchT = -1; dirtAt = 0; gateUntil = 0; heardNote = -1; fresh = true; barCount = 0; show.step = -1;
}

int Engine::fold (float note, bool fromKeys) const
{
    const int low = lowNotes[(int) value (tuning)]; int own = 0; for (int i = 0; i < 12; ++i) if (value (note0 + i) > 0.5f) own |= 1 << i;
    const int n = snapNote (juce::roundToInt (note), noteMask ((int) value (key), (int) value (scale), own)); return low + ((n - low) % 12 + 12) % 12 + (fromKeys && n >= 60 ? 12 : 0);
}
int Engine::chordNotes (int* out) const
{
    const int c = (int) value (chord); if (c < numChords - 1 || numHeld < 2) { std::copy_n (chordTypes[c].notes, 4, out); return chordTypes[c].count; }
    int sorted[16]; for (int i = 0; i < numHeld; ++i) sorted[i] = held[i].note; std::sort (sorted, sorted + numHeld); int n = 0;
    for (int i = 0; i < numHeld && n < 4; ++i) { const int d = juce::jmin (24, sorted[i] - sorted[0]); if (n == 0 || out[n - 1] != d) out[n++] = d; }
    return n;
}
void Engine::setRoot (int r, bool retune)
{
    root = r; if (! retune || kind == hitRest || kind == hitDead || kind == hitScratch) return;
    int low = r + offset; const int floor = lowNotes[(int) value (tuning)]; while (low < floor) low += 12; if (low == lastPlayed && (int) value (chord) != numChords - 1) return;
    int c[4]; const int n = chordNotes (c); for (auto& g : strings) for (int i = 0; i < n; ++i) g[i].slide ((float) (low + c[i])); bassString.slide ((float) (low - 12 >= 26 ? low - 12 : low)); lastPlayed = low; show.root = low; show.count = n; for (int i = 0; i < n; ++i) show.notes[i] = c[i];
}

void Engine::hit (int what, float velocity, double seconds)
{
    kind = what; sinceHit = time; ++show.strikes; show.hit = what; velocity = 0.45f + 0.55f * velocity;
    if (root < 0) root = fold ((float) (int) value (key), false);
    int low = root + offset; const int floor = lowNotes[(int) value (tuning)]; while (low < floor) low += 12;
    if ((int) value (scale) != 0) { int own = 0; for (int i = 0; i < 12; ++i) if (value (note0 + i) > 0.5f) own |= 1 << i; low = snapNote (low, noteMask ((int) value (key), (int) value (scale), own)); if (low < floor) low += 12; }
    int c[4]; int n = chordNotes (c); lastPlayed = low; show.root = low; show.count = n; for (int i = 0; i < n; ++i) show.notes[i] = c[i];
    const float hard = value (pick), soft = value (mute); const double ms = sr / 1000;
    if (what == hitChug || what == hitDead) n = juce::jmin (n, 2);
    down = what == hitChug || ! down; const int gap = (int) (value (strum) * sr / juce::jmax (1, n));
    for (int g = 0; g < 2; ++g)
    {
        // The second guitar is a second take: a touch late and a hair out of tune.
        const int late = g ? (int) ((3 + 5 * random.nextFloat()) * ms) : 0; const float cents = (g ? 0.045f : -0.02f) + 0.02f * random.nextFloat();
        for (int i = 0; i < 4; ++i)
        {
            auto& s = strings[g][i]; if (i >= n) { s.damp (0.03f, 0.3f); continue; }
            const int wait = late + gap * (down ? i : n - 1 - i); const float note = (float) (low + c[i]) + cents, vel = velocity * (i == 0 ? 1.0f : i == 1 ? 0.85f : 0.65f);
            if (what == hitChug) s.pluck (note, vel * 1.15f, hard * 0.8f, 0.07f + 0.5f * (1 - soft) * (1 - soft), 0.62f - 0.34f * soft, wait);
            else if (what == hitDead) s.pluck (note + 12, vel * 0.8f, hard, 0.018f, 0.45f, wait);
            else if (what == hitSqueal) { if (i == 0) s.pluck (note + 31, velocity * 0.9f, 1, 5, 0.98f, late); else s.damp (0.05f, 0.3f); }
            else s.pluck (note, vel, 0.25f + 0.75f * hard, 1.2f + 9 * value (ring) * value (ring), 0.72f + 0.2f * hard, wait);
        }
    }
    const float bassNote = (float) (low - 12 >= 26 ? low - 12 : low); if (what != hitDead) bassString.pluck (bassNote, velocity, 0.35f + 0.5f * hard, what == hitChug ? 0.25f + 0.4f * (1 - soft) : 4, what == hitChug ? 0.45f : 0.62f, 0);
    if (value (creep) > 0.001f && (what == hitOpen || what == hitSqueal || (what == hitChug && random.nextInt (4) == 0)))
    {
        // High clashing notes that never settle: flat nine, flat five, minor sixth, octave.
        static const int uneasy[] = { 13, 18, 12, 20, 13, 19, 15, 18 }; creepString[creepAt & 1].pluck ((float) (low + 12 + uneasy[creepAt & 7]), 0.8f, 0.8f, 3.5f, 0.85f, (int) (30 * ms)); ++creepAt;
    }
    gateGoal = what == hitDead ? 0.0f : what == hitChug ? 0.9f : 1.0f; waveCut = what == hitChug ? 0.45f - 0.3f * soft : 1.0f; gateUntil = what == hitChug && seconds > 0 ? time + (juce::int64) (seconds * sr * (0.85 - 0.4 * soft)) : std::numeric_limits<juce::int64>::max();
}
void Engine::release()
{
    kind = hitRest; for (auto& g : strings) for (auto& s : g) s.damp (0.045f, 0.35f); bassString.damp (0.07f, 0.35f); gateGoal = 0; show.hit = hitRest;
}

void Engine::keyPressed (const KeyEvent& e)
{
    if (e.velocity < 0) { if (e.velocity < -1.5f) { if (guide == e.note) guide = -1; } else { guide = e.note; if (numHeld == 0) setRoot (fold ((float) guide, false), active && (int) value (rhythm) == rhythmFollow); } return; }
    if (e.note < 0) numHeld = 0;
    else if (e.velocity <= 0) { int k = 0; for (int i = 0; i < numHeld; ++i) if (held[i].note != e.note) held[k++] = held[i]; const bool gone = k != numHeld; numHeld = k; if (! gone) return; }
    else
    {
        int k = 0; for (int i = 0; i < numHeld; ++i) if (held[i].note != e.note) held[k++] = held[i]; numHeld = k; if (numHeld == 16) { for (int i = 1; i < 16; ++i) held[i - 1] = held[i]; --numHeld; }
        held[numHeld++] = { e.note, e.velocity, e.at };
    }
    if (numHeld == 0) { if ((int) value (rhythm) == rhythmFollow) release(); return; }
    // The newest note leads. Notes pressed together count as one chord, led by its lowest note.
    int lead = numHeld - 1; for (int i = 0; i < numHeld; ++i) if (held[numHeld - 1].at - held[i].at < (juce::int64) (0.04 * sr) && held[i].note < held[lead].note) lead = i;
    if ((int) value (chord) == numChords - 1) for (int i = 0; i < numHeld; ++i) if (held[i].note < held[lead].note) lead = i;
    const bool together = e.velocity > 0 && e.at - lastKey < (juce::int64) (0.04 * sr) && numHeld > 1; if (e.velocity > 0 && ! together) lastKey = e.at;
    const int next = fold ((float) held[lead].note, true); heardNote = (float) held[lead].note; oscNote = (float) next; const bool follow = (int) value (rhythm) == rhythmFollow;
    if (follow && e.velocity > 0 && ! together) { offset = 0; setRoot (next, false); hit (e.velocity < 0.45f ? hitChug : hitOpen, e.velocity, 0.16); }
    else if (follow && together && kind != hitChug && (int) value (chord) == numChords - 1) { setRoot (next, false); const auto was = sinceHit; hit (hitOpen, e.velocity, 0); sinceHit = was; }
    else if (next != root) setRoot (next, follow || time - sinceHit < (juce::int64) (0.06 * sr));
}

//==============================================================================
void Engine::process (const float* inL, const float* inR, float* l, float* r, int n, const float* values, const Clock& c, bool instrument)
{
    v = values; clock = c; synth = instrument; if (! synth && value (rhythm) != rhythmAlways && ! clock.playing && ! active) freeBeat = 0;
    float mono[64]; const float g = decibels (value (in_gain)); const auto mask = (juce::int64) tape[0].size() - 1;
    for (int i = 0; i < n; ++i)
    {
        float a = inL != nullptr ? inL[i] * g : 0.0f, b = inR != nullptr ? inR[i] * g : a; if (! std::isfinite (a) || ! std::isfinite (b)) a = b = 0; a = juce::jlimit (-4.0f, 4.0f, a); b = juce::jlimit (-4.0f, 4.0f, b);
        tape[0][(size_t) ((time + i) & mask)] = a; tape[1][(size_t) ((time + i) & mask)] = b; mono[i] = 0.5f * (a + b);
    }
    if (! synth)
    {
        found.clear(); tracker.process (mono, n, value (sens), found);
        for (auto& e : found)
        {
            if (e.strike) { if (strikes.size() < strikes.capacity()) strikes.push_back (e); continue; }
            bool waiting = false; for (auto& s : strikes) if (s.at == e.at) { s.note = e.note; waiting = true; }
            if (! waiting && numHeld == 0) { heardNote = e.note; const int next = fold (guide >= 0 ? (float) guide : e.note, false); if (next != root) setRoot (next, time - sinceHit < (juce::int64) (0.12 * sr) || (int) value (rhythm) == rhythmFollow); }
        }
        show.heard = tracker.note;
    }
    // Work up to the next thing that happens, so every strike lands on its exact sample.
    for (int at = 0; at < n;)
    {
        const juce::int64 now = time + at - delay; int until = n;
        while (! keys.empty() && keys.front().at <= now) { const auto e = keys.front(); keys.erase (keys.begin()); const auto keep = time; time += at; keyPressed (e); time = keep; }
        if (! keys.empty()) until = juce::jmin (until, at + (int) juce::jmin ((juce::int64) n, keys.front().at - now));
        while (! strikes.empty() && strikes.front().at <= now)
        {
            const auto e = strikes.front(); strikes.erase (strikes.begin()); if (numHeld > 0) continue; const auto keep = time; time += at;
            if (e.note >= 0) heardNote = e.note;
            if (guide >= 0 || e.note >= 0) setRoot (fold (guide >= 0 ? (float) guide : e.note, false), false);
            const double gap = (double) (e.at - lastStrike) / sr; lastStrike = e.at; inTop = e.level;
            if ((int) value (rhythm) == rhythmFollow) { offset = 0; hit (gap < 0.19 ? hitChug : hitOpen, juce::jlimit (0.0f, 1.0f, std::sqrt (e.level * 1.6f)), 0.17); }
            active = true; quietSince = time; time = keep;
        }
        if (! strikes.empty()) until = juce::jmin (until, at + (int) juce::jmin ((juce::int64) n, strikes.front().at - now));
        // The rhythm grid
        const double perSample = clock.bpm / 60 / sr, beat = clock.playing ? clock.ppq + (at - delay) * perSample : freeBeat; const int how = (int) value (rhythm);
        if (clock.playing) { const double b = beat / clock.bar, next = (std::floor (b + 1.0e-7) + 1) * clock.bar; const int left = (int) std::ceil ((next - beat) / perSample); if (left > 0) until = juce::jmin (until, at + left);
            const double into = beat - std::floor (b + 1.0e-7) * clock.bar; if (into >= -1.0e-9 && into < perSample * 0.999) { const int k = barCount; bars[(size_t) (k & 63)] = time + at; barCount = k + 1; } }
        const bool playing = how == rhythmAlways ? (clock.playing || numHeld > 0 || active) : how == rhythmRiff && (numHeld > 0 || active);
        if (playing)
        {
            const double size = stepBeats[(int) value (rate)], pos = beat / size + 1.0e-6; const auto whole = (juce::int64) std::floor (pos); const int count = (int) value (steps), step = (int) (((whole % count) + count) % count);
            const int left = (int) std::ceil (((double) (whole + 1) * size - beat) / perSample - 1.0e-6); if (left > 0) until = juce::jmin (until, at + left);
            const int id = (int) (whole & 0x3fffffff);
            if (id != stepAt)
            {
                const bool late = stepAt == -1 && pos - (double) whole > 0.5; stepAt = id; show.step = step; const auto keep = time; time += at; const int p = s1_hit + step * 2, what = (int) value (p); const double seconds = size * 60 / clock.bpm;
                if (what == hitRest || late) release();
                else if (what == hitScratch) { release(); kind = hitScratch; show.hit = hitScratch; ++show.strikes; int len = 1; while (len < count - step && (int) value (p + len * 2) == hitHold) ++len; scratchLen = juce::jmax (64, (int) (seconds * len * sr)); scratchT = 0; scratchFrom = dirtAt; }
                else if (what != hitHold) { offset = (int) value (p + 1); hit (what, step % 4 == 0 ? 1.0f : 0.78f, seconds); }
                time = keep;
            }
        }
        else if (stepAt != -1) { stepAt = -1; show.step = -1; release(); }
        until = juce::jlimit (at + 1, n, until); part (at, until - at, l + at, r + at);
        if (! clock.playing) freeBeat += (until - at) * perSample; at = until;
    }
    if (numHeld == 0 && ! active && ! clock.playing && value (rhythm) != rhythmAlways) freeBeat = 0;
    effects.process (l, r, n, clock.bpm, [this] (int p) { return v[p]; });
    time += n; fresh = false;
}

void Engine::part (int from, int n, float* l, float* r)
{
    const juce::int64 now = time + from; const auto mask = (juce::int64) tape[0].size() - 1; const float sf = (float) sr; float x[Amps::count][64] {};
    // How loud the incoming sound is at the moment being heard, and whether it has stopped.
    const float fall = std::exp (-1 / (0.025f * sf)); float dl[64], dr[64]; const int ahead = juce::jmin (delay, (int) (0.07 * sr));     // looking ahead lets a chord stop exactly when the sound does
    for (int i = 0; i < n; ++i) { dl[i] = tape[0][(size_t) ((now + i - delay) & mask)]; dr[i] = tape[1][(size_t) ((now + i - delay) & mask)]; const float a = juce::jmax (std::abs (dl[i]), std::abs (dr[i])); inEnv = juce::jmax (a, inEnv * fall); const auto q = (size_t) ((now + i - delay + ahead) & mask); aheadEnv = juce::jmax (std::abs (tape[0][q]), std::abs (tape[1][q]), aheadEnv * fall); inTop = juce::jmax (inTop, a); }
    inTop *= std::exp (-(float) n / (1.5f * sf)); const float least = juce::jmax (0.0008f, 0.004f * (1 - value (sens)));
    if (! synth && numHeld == 0)
    {
        const float line = juce::jmax (least, inTop * 0.06f); if (active ? aheadEnv > line : inEnv > line) { quietSince = now; if ((int) value (rhythm) == rhythmRiff && ! active && inEnv > least * 3) active = true; }
        if (active && now - quietSince > (juce::int64) ((value (rhythm) == rhythmFollow ? 0.015 : 0.15) * sr)) { active = false; if ((int) value (rhythm) == rhythmFollow) release(); }
    }

    // Guitars and bass
    float bassOut[64], creepOut[2][64]; const float detune = kind == hitSqueal ? 1 : 0; const float t = (float) (now - sinceHit) / sf, vib = detune * std::exp2 (juce::jmin (1.0f, t * 2.5f) * 0.45f / 12 * std::sin (twoPi * 5.6f * t));
    for (auto& g : strings) g[0].bend (detune > 0 ? vib : 1.0f);
    float ringing = 0;
    for (int g = 0; g < 2; ++g) for (int k = 0; k < 4; ++k) { auto& s = strings[g][k]; if (s.energy() < 1.0e-5f && now - sinceHit > (juce::int64) (0.2 * sr)) continue; for (int i = 0; i < n; ++i) x[g][i] += s.next(); ringing = juce::jmax (ringing, s.energy()); }
    for (int i = 0; i < n; ++i) { bassOut[i] = bassString.next(); creepOut[0][i] = creepString[0].next(); creepOut[1][i] = creepString[1].next(); x[0][i] *= 0.5f; x[1][i] *= 0.5f; }
    show.ringing = ringing;

    // The wave: the incoming sound, moved onto the chord, or a raw wave of its own when keys are held.
    if (now >= gateUntil) gateGoal = 0;
    const bool follow = (int) value (rhythm) == rhythmFollow, still = follow && numHeld == 0 && ! synth; const float swing = still ? 1.0f : gateGoal, cutTo = still ? 1.0f : waveCut; const float want = (float) (int) value (wave_oct) * 12;
    float shift = want; if (heardNote >= 0 && lastPlayed >= 0) { shift = (float) (follow && root >= 0 ? root : lastPlayed) - heardNote; shift += 12 * std::round ((want - shift) / 12); }
    int c[4]; const int count = chordNotes (c); const float second = count > 1 ? (float) c[1] : 7.0f, goals[2] = { std::exp2 (shift / 12), std::exp2 ((shift + second) / 12) }; const float glide = 1 - std::exp (-(float) n / (0.006f * sf));
    for (int k = 0; k < 2; ++k) ratioNow[k] += (goals[k] - ratioNow[k]) * (fresh ? 1.0f : glide);
    const float level = value (wave), fifth = value (wave_fifth);
    if (level > 0.0005f)
    {
        float a[2][64] {}, b[2][64] {};
        if (! synth)
        {
            const float period = heardNote >= 0 ? sf / (440 * std::exp2 ((heardNote - 69) / 12)) : 0.0f; shiftRoot.process (tape, now - delay, a[0], a[1], n, ratioNow[0], period, (float) delay); shiftFifth.process (tape, now - delay, b[0], b[1], n, ratioNow[1], period, (float) delay);
            // Quiet and loud sources drive the amp alike.
            const float lift = 0.35f / juce::jmax (0.05f, inTop), open = inEnv > least ? 1.0f : 0.0f; for (int i = 0; i < n; ++i) { hush += (open - hush) * (open > hush ? 0.02f : 0.001f); for (int s = 0; s < 2; ++s) x[2 + s][i] = (a[s][i] + b[s][i] * fifth) * lift * hush; }
        }
        const float goal = numHeld > 0 ? 1.0f : 0.0f, up = 1 - std::exp (-1 / (0.002f * sf)), out = 1 - std::exp (-1 / (0.03f * sf));
        if (goal > 0 || oscEnv > 1.0e-4f)
        {
            const float base = (float) (follow ? root : lastPlayed) + want + 12; const double hz = 440 * std::exp2 ((base - 69) / 12);
            for (int s = 0; s < 2; ++s)
            {
                const double step[3] = { hz * (s ? 1.004 : 0.997) / sr, hz * (s ? 0.996 : 1.003) / sr, hz * std::exp2 (second / 12) / sr }; float e = oscEnv;
                for (int i = 0; i < n; ++i)
                {
                    e += (goal - e) * (goal > e ? up : out); float y = 0;
                    for (int k = 0; k < 3; ++k) { double& p = oscPhase[s][k]; p += step[k]; if (p >= 1) p -= 1; const double q = step[k]; float saw = (float) (2 * p - 1); if (p < q) { const double z = p / q; saw -= (float) (z + z - z * z - 1); } else if (p > 1 - q) { const double z = (p - 1) / q; saw -= (float) (z * z + z + z + 1); } y += saw * (k == 2 ? fifth : 0.7f); }
                    x[2 + s][i] += y * e * 0.16f;
                }
                if (s == 1) oscEnv = e;
            }
        }
        const float ease = 1 - std::exp (-1 / (0.0025f * sf)), cut = 1 - std::exp (-twoPi * 300 * std::pow (55.0f, cutTo) / sf);
        for (int i = 0; i < n; ++i) { gateWave += (swing - gateWave) * ease; for (int s = 0; s < 2; ++s) { waveLp[s] += (x[2 + s][i] - waveLp[s]) * juce::jmin (1.0f, cut); x[2 + s][i] = waveLp[s] * gateWave; } }
    }
    for (int i = 0; i < n; ++i) x[4][i] = bassOut[i];
    float* ch[Amps::count] = { x[0], x[1], x[2], x[3], x[4] };
    amps.process (ch, n, { (int) value (amp), (int) value (cab), value (gain), value (tight), value (gate), value (low), value (mid), value (high), value (grit), value (wave_rip) });

    // Into the mix
    const float w = value (wide), near = 0.5f + 0.5f * w, far = 0.5f - 0.5f * w, tame = 1 / std::sqrt (near * near + far * far), goalsMix[5] = { value (chords) * value (chords) * 1.7f, level * level * 0.85f, value (bass) * value (bass) * 3.6f, value (creep) * value (creep) * 1.4f, value (dry) * value (dry) };
    float mid0[5]; for (int k = 0; k < 5; ++k) { mid0[k] = fresh ? goalsMix[k] : mixNow[k]; mixNow[k] = goalsMix[k]; } auto mix = [&] (int k, int i) { return mid0[k] + (goalsMix[k] - mid0[k]) * (float) (i + 1) / (float) n; };
    for (int i = 0; i < n; ++i)
    {
        const float g = mix (0, i) * tame, q = mix (1, i) * tame; l[i] = (x[0][i] * near + x[1][i] * far) * g + (x[2][i] * near + x[3][i] * far) * q; r[i] = (x[1][i] * near + x[0][i] * far) * g + (x[3][i] * near + x[2][i] * far) * q;
    }

    // A hand on the record: the last moments of the riff are pushed and pulled under the needle.
    { const auto dm = (juce::int64) dirt[0].size() - 1;
      for (int i = 0; i < n; ++i)
      {
          const bool on = scratchT >= 0 && scratchT < scratchLen; scratchMix += ((on ? 1.0f : 0.0f) - scratchMix) * 0.02f;
          if (on || scratchMix > 0.001f)
          {
              const double p = juce::jmin (1.0, (double) scratchT / scratchLen), moves = scratchLen > sr * 0.3 ? 4 : 2, reach = juce::jmin (0.16 * sr, scratchLen * 0.42 * 2 / moves), at = (double) scratchFrom - reach - 40 + reach * std::sin (3.14159265 * 2 * moves * p) * 0.98; const float cutIn = (float) std::pow (std::abs (std::sin (3.14159265 * 2 * moves * p)), 0.35) ;
              for (int s = 0; s < 2; ++s) { float& o = s ? r[i] : l[i]; o += (readTape (dirt[s], at) * 1.25f * cutIn - o) * scratchMix; }
              if (scratchT >= 0 && ++scratchT >= scratchLen) scratchT = -1;
          }
          else { dirt[0][(size_t) (dirtAt & dm)] = l[i]; dirt[1][(size_t) (dirtAt & dm)] = r[i]; ++dirtAt; }
      } }

    // Creep notes sit outside the distortion, wide and shaky.
    if (goalsMix[3] > 0.0001f) for (int i = 0; i < n; ++i) { const float a = creepOut[0][i], b = creepOut[1][i], k = mix (3, i); l[i] += (std::tanh (a * 2.5f) + 0.35f * std::tanh (b * 2.5f)) * 0.3f * k; r[i] += (std::tanh (b * 2.5f) + 0.35f * std::tanh (a * 2.5f)) * 0.3f * k; }

    const float wa = value (wah), fl = value (flange), ra = value (radio);
    if (wa > 0.001f)
    {
        const double beats = divisionBeats[(int) value (wah_div)], at = clock.playing ? clock.ppq + (from - delay) * clock.bpm / 60 / sr : wahPhase; wahPhase += n * clock.bpm / 60 / sr; const float m = 0.5f - 0.5f * std::cos (twoPi * (float) (at / beats - std::floor (at / beats)));
        for (int s = 0; s < 2; ++s) { wahBand[s].set (Biquad::BandPass, 380 * std::pow (6.0f, m), 2.6, 0, sr); auto* d = s ? r : l; for (int i = 0; i < n; ++i) d[i] += (wahBand[s] (d[i]) * 3.2f - d[i]) * wa * 0.9f; }
    }
    if (fl > 0.001f)
    {
        const int fm = (int) flangeLine[0].size() - 1;
        for (int i = 0; i < n; ++i)
        {
            flangePhase += 0.23 / sr; if (flangePhase >= 1) flangePhase -= 1; flangeAt = (flangeAt + 1) & fm;
            for (int s = 0; s < 2; ++s) { const float m = 0.5f + 0.5f * std::sin (twoPi * ((float) flangePhase + 0.2f * (float) s)), d = (0.0004f + 0.0052f * m * m) * sf; const int k = (int) d; const float f = d - (float) k; auto& line = flangeLine[s]; const float y = line[(size_t) ((flangeAt - 1 - k) & fm)] * (1 - f) + line[(size_t) ((flangeAt - 2 - k) & fm)] * f; float& o = s ? r[i] : l[i]; line[(size_t) flangeAt] = o + y * 0.55f * fl; o = (o + y * fl) * (1 - 0.3f * fl); }
        }
    }
    for (int i = 0; i < n; ++i) { const float b = x[4][i] * mix (2, i); l[i] += b; r[i] += b; }
    if (ra > 0.001f)
    {
        if (! radioSet) { for (int s = 0; s < 2; ++s) { radioHigh[s].set (Biquad::HighPass, 480, 0.9, 0, sr); radioLow[s].set (Biquad::LowPass, 2600, 1.2, 0, sr); } radioSet = true; } const int every = juce::jmax (1, (int) (sr / 9000));
        for (int i = 0; i < n; ++i) { const bool take = ++radioCount >= every; if (take) radioCount = 0; for (int s = 0; s < 2; ++s) { float& o = s ? r[i] : l[i]; if (take) radioHold[s] = std::round (o * 24) / 24; o += (std::tanh (radioLow[s] (radioHigh[s] (radioHold[s])) * 2.4f) - o) * ra; } }
    }
    if (goalsMix[4] > 0.00001f || mid0[4] > 0.00001f) for (int i = 0; i < n; ++i) { l[i] += dl[i] * mix (4, i); r[i] += dr[i] * mix (4, i); }
}
}
