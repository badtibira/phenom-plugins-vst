#include "Processor.h"

namespace pc
{
Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), Thread ("Phenom Chords sounds"), state (*this, nullptr, "PhenomChords", createLayout())
{
    for (int p = 0; p < numParams; ++p) { params[p] = state.getParameter (specs()[(size_t) p].id); raw[p] = state.getRawParameterValue (specs()[(size_t) p].id); }
    std::fill (std::begin (focusHeld), std::end (focusHeld), -1); offs.reserve (512); sent.ensureSize (4096);
    // Opens on a finished song, so the first press of Play already makes music.
    now.type = juce::jmax (0, findType ("Pop anthem")); now.notes = (1 << 0) | (1 << 4) | (1 << 7) | (1 << 9);
    newSong (now, random); rebuild(); startThread (Priority::normal);
    link.label = [this] { return juce::String (songTypes[(size_t) now.type].name); };
    link.onCommand = [this] (const juce::String& c)
    {
        auto make = [this] (int type) { change ([type] (Song& s, Rng& r) { s.type = type; newSong (s, r); }); }; const int n = (int) songTypes.size();
        if (c == "new") make (now.type); else if (c == "next") make ((now.type + 1) % n); else if (c == "previous") make ((now.type + n - 1) % n);
        else if (c == "play") playing = ! playing; else if (c == "undo") undo();
        else if (c.startsWith ("preset:")) { const int t = findType (c.substring (7)); if (t >= 0) make (t); }
    };
}
Processor::~Processor() { stopThread (10000); }

//==============================================================================
void Processor::rebuild()
{
    int level[numParts] {}; auto q = compile (now, level); share (*q);
    double starts[65] {}; int n = 0;
    for (int i = 0; i <= (int) now.order.size() && i < 65; ++i) { starts[i] = now.startOf (i); n = i; }
    { const juce::SpinLock::ScopedLockType sl (handover); std::swap (waiting, q); std::copy_n (starts, 65, nextStart); nextSections = n; fresh = true; }
    ++edits;        // the sequence that was replaced is freed here, never on the audio thread
}
void Processor::share (const Sequence& q)
{
    std::vector<phenom::SharedNote> notes; phenom::SongInfo info; info.length = q.length; int low = 0;
    auto add = [&] (double beat, double length, int note, float velocity, int part) { notes.push_back ({ beat, (float) length, (juce::uint8) juce::jlimit (0, 127, note), (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (velocity * 127)), (juce::uint8) part, 0 }); if (part == phenom::shBass || part == phenom::shRoots) low |= 1 << (note % 12); };
    for (auto& n : q.notes) add (n.beat, n.length, n.note, n.velocity, n.part);
    // Two parts of its own for pads and guitars: every chord held whole, and its root alone.
    std::vector<int> previous; double at = 0;
    for (int k : now.order)
    {
        for (auto& c : now.blocks[k].chords)
        {
            const double a = now.beatsAt (c.start), length = now.beatsAt (c.start + c.length) - a; if (length <= 0) continue;
            const auto v = voicing (now, c, previous); previous = v; for (int n : v) add (at + a, length - 0.01, n, 0.75f, phenom::shHeld);
            add (at + a, length - 0.01, 36 + wrap12 (c.root), 0.85f, phenom::shRoots);
        }
        at += now.blocks[k].bars * now.barBeats();
    }
    std::stable_sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.beat < b.beat; });
    info.root = now.root; info.scaleMask = scaleMask (now.root, now.scale); info.usedMask = low; keyName (now.root, now.scale).copyToUTF8 (info.keyName, sizeof (info.keyName));
    link.shareSong (notes, info);
}
void Processor::push() { past.push_back (now); if (past.size() > 100) past.erase (past.begin()); future.clear(); }
void Processor::change (const std::function<void (Song&, Rng&)>& f)
{
    push(); Song next = now; f (next, random);
    { const juce::ScopedLock sl (songLock); now = std::move (next); } rebuild();
    if (loopSection >= (int) now.order.size()) loopSection = -1;
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
void Processor::tweak (const std::function<void (Song&)>& f) { { const juce::ScopedLock sl (songLock); f (now); } rebuild(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
void Processor::undo() { if (past.empty()) return; { const juce::ScopedLock sl (songLock); future.push_back (now); now = past.back(); past.pop_back(); } loopSection = -1; rebuild(); }
void Processor::redo() { if (future.empty()) return; { const juce::ScopedLock sl (songLock); past.push_back (now); now = future.back(); future.pop_back(); } loopSection = -1; rebuild(); }
void Processor::keepVersion()
{
    const juce::ScopedLock sl (songLock); int n = 1; for (auto& v : versions) n = juce::jmax (n, v.name.upToFirstOccurrenceOf (".", false, false).getIntValue() + 1);
    if (versions.size() >= 40) versions.erase (versions.begin());
    versions.push_back ({ juce::String (n) + ". " + songTypes[(size_t) now.type].name + " in " + keyName (now.root, now.scale), now }); ++edits;
}
void Processor::openVersion (int i) { if (i < 0 || i >= (int) versions.size()) return; const Song s = versions[(size_t) i].song; loopSection = -1; change ([&] (Song& x, Rng&) { x = s; }); }

void Processor::removeVersion (int i) { const juce::ScopedLock sl (songLock); if (i >= 0 && i < (int) versions.size()) versions.erase (versions.begin() + i); ++edits; }

bool Processor::toggleNote (int pc) { tweak ([pc] (Song& s) { s.notes ^= 1 << pc; }); return has (now.notes, pc); }
void Processor::collectHeard() { const int m = heard.exchange (0); if (m & ~now.notes) tweak ([m] (Song& s) { s.notes |= m; }); }
bool Processor::readNotesFrom (const juce::File& f)
{
    juce::FileInputStream in (f); juce::MidiFile m; if (! in.openedOk() || ! m.readFrom (in)) return false;
    int mask = 0; for (int t = 0; t < m.getNumTracks(); ++t) for (auto* e : *m.getTrack (t)) if (e->message.isNoteOn() && e->message.getChannel() != 10) mask |= 1 << (e->message.getNoteNumber() % 12);
    if (mask == 0) return false;
    tweak ([mask] (Song& s) { s.notes = mask; }); return true;
}
juce::MidiFile Processor::midi (int part, int section) const
{
    int oct[numParts]; for (int p = 0; p < numParts; ++p) oct[p] = (int) value (pp (p, a_octave));
    auto q = compile (now, oct); if (section < 0 || section >= (int) now.order.size()) section = -1;
    // Parts that are switched off are left out of "everything".
    if (part < 0) q->notes.erase (std::remove_if (q->notes.begin(), q->notes.end(), [this] (const Note& n) { return value (pp (n.part, a_on)) < 0.5f; }), q->notes.end());
    return section < 0 ? toMidi (*q, part, 0, 0) : toMidi (*q, part, now.startOf (section), now.startOf (section + 1));
}
juce::File Processor::writeMidi (int part, int section) const
{
    auto dir = dragFolder(); dir.createDirectory();
    // Old drags are cleared out after a day; newer ones may still be in use.
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.mid")) if (juce::Time::getCurrentTime() - f.getLastModificationTime() > juce::RelativeTime::days (1)) f.deleteFile();
    const juce::String what = part < 0 ? juce::String ("Song") : juce::String (partNames[part]), where = section < 0 ? juce::String() : juce::String (" ") + kindNames[now.order[(size_t) section]];
    auto f = dir.getNonexistentChildFile (juce::File::createLegalFileName (juce::String (songTypes[(size_t) now.type].name) + where + " " + what), ".mid", false);
    juce::FileOutputStream o (f); if (! o.openedOk() || ! midi (part, section).writeTo (o)) return {};
    return f;
}
void Processor::audition (const Chord& c)
{
    const auto v = voicing (now, c, {}); if (auditionReady) return;     // the last one has not been picked up yet
    auditionNotes.clear(); for (int n : v) auditionNotes.push_back ({ 0, 1.6, juce::jlimit (12, 119, n + 12 * (int) value (pp (pChords, a_octave))), 0.75f, pChords }); auditionReady = true;
}

//==============================================================================
void Processor::setSound (int part, SoundRef r) { change ([&] (Song& s, Rng&) { s.sounds[part] = r; }); }
void Processor::stepSound (int part, int d)
{
    const auto& ref = now.sounds[part];
    if (ref.source == 2)
    {
        juce::String e; const auto list = readFontPresets (juce::File (ref.file), e); if (list.empty()) return;
        SoundRef r = ref; r.preset = (ref.preset + d + (int) list.size()) % (int) list.size(); r.name = list[(size_t) r.preset].name; setSound (part, r); return;
    }
    const int n = (int) library->list().size(); int i = library->find (ref.name) + d; if (i < 1) i = n - 1; if (i >= n) i = 1;
    SoundRef r; r.name = library->list()[(size_t) i].name; setSound (part, r);
}
juce::String Processor::soundError (int p) const { const juce::ScopedLock sl (slotLock); return slots[p].error; }
bool Processor::loading (int p) const { const juce::ScopedLock sl (slotLock); return ! slots[p].ready || ! (slots[p].built == now.sounds[p]); }
void Processor::run() { while (! threadShouldExit()) { loadSounds(); wait (25); } }
void Processor::loadSoundsNow() { loadSounds(); }
void Processor::loadSounds()
{
    const juce::ScopedLock one (loadLock);
    for (int p = 0; p < numParts; ++p)
    {
        SoundRef want; { const juce::ScopedLock sl (songLock); want = now.sounds[p]; }
        if (slots[p].ready && slots[p].built == want) continue;
        Sound::Ptr s; juce::String error;
        if (want.source == 1) s = Sound::fromFile (juce::File (want.file), error);
        else if (want.source == 2) s = readFontPreset (juce::File (want.file), want.preset, error);
        else { const int i = library->find (want.name); if (i > 0) s = library->get (i); else error = "This sound is not in the library."; }
        if (error.isNotEmpty() && want.source > 0 && ! juce::File (want.file).existsAsFile()) error = "File missing: " + juce::File (want.file).getFileName();
        { const juce::ScopedLock sl (slotLock); slots[p] = { want, s, error, true }; }
        { const juce::SpinLock::ScopedLockType sl (soundLock); std::swap (live[p], s); }
        if (s != nullptr) retired.push_back ({ s, processed.load() });
    }
    const auto t = processed.load(); retired.erase (std::remove_if (retired.begin(), retired.end(), [t] (const Retired& r) { return t - r.at > 100000; }), retired.end());
}

//==============================================================================
void Processor::prepareToPlay (double rate, int) { sampler.prepare (rate); effects.prepare (rate); jumped = true; offs.clear(); }
void Processor::updateParts()
{
    for (int p = 0; p < numParts; ++p)
    {
        auto v = [&] (int q) { return raw[pp (p, q)]->load (std::memory_order_relaxed); }; auto& s = sampler.parts[p]; const float level = v (a_level);
        s.on = v (a_on) > 0.5f; s.gain = level * level * 1.5f; s.pan = v (a_pan); s.tone = v (a_tone); s.attack = v (a_attack); s.release = v (a_release); s.drive = v (a_drive); s.delay = v (a_delay); s.reverb = v (a_reverb);
    }
    const juce::SpinLock::ScopedTryLockType tl (soundLock); if (tl.isLocked()) for (int p = 0; p < numParts; ++p) sampler.setSound (p, live[p].get());
}
void Processor::emit (juce::MidiBuffer& out, const juce::MidiMessage& m, int at) { out.addEvent (m, at); }
void Processor::start (const Note& n, double left, juce::MidiBuffer& out, int at)
{
    if (raw[pp (n.part, a_on)]->load() < 0.5f) return;
    const double samples = left * 60 / bpm * getSampleRate(); int note = n.note + 12 * (int) raw[pp (n.part, a_octave)]->load(); while (note < 12) note += 12; while (note > 119) note -= 12;
    if (! (taken >> n.part & 1)) sampler.noteOn (n.part, note, n.velocity, samples);
    if (raw[midi_out]->load() > 0.5f && offs.size() < offs.capacity()) { emit (out, juce::MidiMessage::noteOn (n.part + 1, note, n.velocity), at); offs.push_back ({ n.part + 1, note, samples + at }); }
}
void Processor::stopSong (juce::MidiBuffer& out, int at) { sampler.releaseSong(); for (auto& o : offs) emit (out, juce::MidiMessage::noteOff (o.channel, o.note), at); offs.clear(); }

void Processor::playSong (int n, juce::MidiBuffer& out, int offset)
{
    // Plays n samples from songBeat, going back to the start (or to the start of the looped section) at the end.
    const auto& notes = current->notes; const double perSample = bpm / 60 / getSampleRate();
    const int loop = loopSection.load(); double from = 0, to = current->length; if (loop >= 0 && loop < sections) { from = sectionStart[loop]; to = sectionStart[loop + 1]; }
    if (to - from < 0.1) return;
    if (songBeat < from || songBeat >= to - 1.0e-7) { const double span = to - from; songBeat = from + std::fmod (std::fmod (songBeat - from, span) + span, span); if (songBeat >= to - 1.0e-7) songBeat = from; jumped = true; }
    double done = 0; const double total = n * perSample;
    while (done < total - 1.0e-12)
    {
        if (jumped)     // pick up notes that are already sounding at this point
        {
            stopSong (out, offset + juce::jlimit (0, n - 1, (int) (done / perSample))); jumped = false;
            for (auto& q : notes) { if (q.beat >= songBeat - 1.0e-9) break; const double left = q.beat + q.length - songBeat; if (left > 0.2) start (q, left, out, offset + juce::jlimit (0, n - 1, (int) (done / perSample))); }
        }
        const double end = juce::jmin (songBeat + total - done, to);
        for (auto it = std::lower_bound (notes.begin(), notes.end(), songBeat - 1.0e-9, [] (const Note& a, double b) { return a.beat < b; }); it != notes.end() && it->beat < end - 1.0e-9; ++it)
            start (*it, juce::jmin (it->length, to - it->beat), out, offset + juce::jlimit (0, n - 1, (int) ((done + it->beat - songBeat) / perSample)));
        done += end - songBeat; songBeat = end; if (songBeat >= to - 1.0e-7) songBeat = from;
    }
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiIn)
{
    juce::ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples(); buffer.clear();
    if (isNonRealtime()) loadSoundsNow();       // an export must not miss a sound that is still loading
    if (resetWanted.exchange (false)) { sampler.reset(); effects.reset(); jumped = true; }
    updateParts(); sent.clear(); taken = link.takenParts();
    {
        const juce::SpinLock::ScopedTryLockType tl (handover);
        if (tl.isLocked() && fresh) { std::swap (current, waiting); std::copy_n (nextStart, 65, sectionStart); sections = nextSections; fresh = false; }
    }

    // Where are we? FL Studio's position wins while it is playing; otherwise the window's own play button.
    bool hostRuns = false; double hostBeat = 0;
    if (auto* head = getPlayHead()) if (auto pos = head->getPosition())
    {
        if (auto b = pos->getBpm()) if (*b > 1) bpm = *b;
        if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) { hostBeat = *q; hostRuns = true; }
    }
    hostPlaying = hostRuns; liveBpm = bpm; const bool useHost = hostRuns && raw[follow]->load() > 0.5f, run = useHost || (playing && ! hostRuns);
    if (current != nullptr && run)
    {
        if (! running) { jumped = true; if (! useHost) { songBeat = 0; const int l = loopSection; if (l >= 0 && l < sections) songBeat = sectionStart[l]; } }
        if (rewind.exchange (false) && ! useHost) { songBeat = 0; jumped = true; }
        const int l = loopSection; if (l != loopWas && ! useHost && l >= 0 && l < sections) { songBeat = sectionStart[l]; jumped = true; }
        if (useHost)
        {
            double from = 0, span = current->length; if (l >= 0 && l < sections) { from = sectionStart[l]; span = sectionStart[l + 1] - from; }
            const double want = from + std::fmod (std::fmod (hostBeat, span) + span, span), gap = std::abs (want - songBeat);
            if (juce::jmin (gap, std::abs (span - gap)) > 0.02 || l != loopWas) jumped = true;
            songBeat = want;
        }
        loopWas = l;
    }
    else if (running) stopSong (sent, 0);
    running = run && current != nullptr;
    {
        phenom::Live l; l.beat = songBeat; l.bpm = bpm; l.free = running && ! useHost; l.withHost = raw[follow]->load() > 0.5f; const int k = loopSection;
        if (k >= 0 && k < sections) { l.from = sectionStart[k]; l.to = sectionStart[k + 1]; } else { l.from = 0; l.to = current != nullptr ? current->length : 0; }
        for (int p = 0; p < numParts; ++p) { l.octave[p] = (int) raw[pp (p, a_octave)]->load(); l.on[p] = raw[pp (p, a_on)]->load() > 0.5f; }
        link.shareLive (l);
    }

    if (auditionReady) { for (auto& n : auditionNotes) sampler.noteOn (n.part, n.note, n.velocity, n.length * 0.5 * getSampleRate()); auditionReady = false; }

    auto event = midiIn.cbegin(); const float gain = juce::Decibels::decibelsToGain (raw[master]->load()); static const double echoBeats[] = { 0.25, 0.5, 0.75, 1, 1.5, 2 };
    const float echoTime = (float) (echoBeats[juce::jlimit (0, 5, (int) raw[echo]->load())] * 60 / bpm);
    for (int at = 0; at < total;)
    {
        const int n = juce::jmin (total - at, (int) Sampler::maxBlock);
        while (event != midiIn.cend() && (*event).samplePosition < at + n)
        {
            const auto m = (*event).getMessage(); const int k = m.getNoteNumber(); ++event;
            if (m.isNoteOn()) { const int part = focus; if (focusHeld[k] >= 0) sampler.noteOff (focusHeld[k], k); focusHeld[k] = part; sampler.noteOn (part, k, m.getFloatVelocity(), 0, true); if (listening) heard.fetch_or (1 << (k % 12)); }
            else if (m.isNoteOff() && focusHeld[k] >= 0) { sampler.noteOff (focusHeld[k], k); focusHeld[k] = -1; }
            else if (m.isAllNotesOff() || m.isAllSoundOff()) for (int i = 0; i < 128; ++i) if (focusHeld[i] >= 0) { sampler.noteOff (focusHeld[i], i); focusHeld[i] = -1; }
        }
        for (size_t i = 0; i < offs.size();) { if (offs[i].left < at + n) { emit (sent, juce::MidiMessage::noteOff (offs[i].channel, offs[i].note), juce::jlimit (at, at + n - 1, (int) offs[i].left)); offs[i] = offs.back(); offs.pop_back(); } else ++i; }
        if (running) playSong (n, sent, at);
        float* out[2] { buffer.getWritePointer (0, at), buffer.getWritePointer (1, at) }; juce::AudioBuffer<float> part (out, 2, n), sendPart (sends.getArrayOfWritePointers(), 4, 0, n);
        sendPart.clear(); sampler.render (out, sendPart, n); effects.process (part, sendPart, echoTime, raw[echo_fb]->load(), raw[room]->load(), gain); at += n;
    }
    for (auto& o : offs) o.left -= total;
    if (total > 0 && ! std::isfinite (buffer.getSample (0, total - 1))) { buffer.clear(); sampler.reset(); effects.reset(); }
    processed += total; livePosition = running ? songBeat : -1.0; peak = juce::jmax (peak.load(), buffer.getMagnitude (0, total));
    midiIn.swapWith (sent);     // only the song's own notes go out, never an echo of what came in
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& block)
{
    juce::XmlElement x ("PhenomChords"); x.setAttribute ("version", 1); auto* list = x.createNewChildElement ("Params");
    for (int p = 0; p < numParams; ++p) list->setAttribute (specs()[(size_t) p].id, (double) value (p));
    const juce::ScopedLock sl (songLock); x.addChildElement (now.toXml().release());
    for (auto& v : versions) { auto* e = x.createNewChildElement ("Version"); e->setAttribute ("name", v.name); e->addChildElement (v.song.toXml().release()); }
    copyXmlToBinary (x, block);
}
void Processor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size); if (x == nullptr || ! x->hasTagName ("PhenomChords")) return;
    if (auto* l = x->getChildByName ("Params")) for (int p = 0; p < numParams; ++p) if (l->hasAttribute (specs()[(size_t) p].id)) { const double v = l->getDoubleAttribute (specs()[(size_t) p].id); if (std::isfinite (v)) params[p]->setValueNotifyingHost (params[p]->convertTo0to1 ((float) v)); }
    if (auto* s = x->getChildByName ("Song"))
    {
        auto loaded = Song::fromXml (*s); if (loaded.order.empty()) return;
        const juce::ScopedLock sl (songLock); now = std::move (loaded); past.clear(); future.clear(); versions.clear();
        for (auto* e : x->getChildWithTagNameIterator ("Version")) if (auto* q = e->getChildByName ("Song")) { auto v = Song::fromXml (*q); if (! v.order.empty()) versions.push_back ({ e->getStringAttribute ("name"), v }); }
    }
    loopSection = -1; rebuild();
}
}
