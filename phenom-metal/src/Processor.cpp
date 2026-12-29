#include "Processor.h"

namespace pm
{
Processor::Processor (bool keys)
    : AudioProcessor (keys ? BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true) : BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      instrument (keys), state (*this, nullptr, "PhenomMetal", createLayout())
{
    for (int p = 0; p < numParams; ++p) { params[p] = state.getParameter (specs[p].id); raw[p] = state.getRawParameterValue (specs[p].id); }
    for (auto& x : scopeIn) x = 0;
    for (auto& x : scopeOut) x = 0;
    link.onKey = [this] (int root, int scaleMask, int usedMask)
    {
        // Shown on the key and scale menus, so it is clear what is in use and it stays in the project.
        scaleMask |= usedMask;      // a chord from outside the scale must keep its root
        int which = scaleCustom; for (int i = 1; i < scaleCustom; ++i) if (noteMask (root, i, 0) == scaleMask) { which = i; break; }
        if (which == scaleCustom) for (int i = 0; i < 12; ++i) setValue (note0 + i, (float) (scaleMask >> i & 1));
        setValue (key, (float) root); setValue (scale, (float) which);
    };
    loadFactoryPreset (0); link.usePresets (*this, factoryPresets); startTimerHz (10);
}
bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false; if (instrument) return true;
    const auto in = l.getMainInputChannelSet(); return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}
void Processor::setValue (int p, float x) { params[p]->beginChangeGesture(); set (p, x); params[p]->endChangeGesture(); }
int Processor::mask() const { int own = 0; for (int i = 0; i < 12; ++i) if (value (note0 + i) > 0.5f) own |= 1 << i; return noteMask ((int) value (key), (int) value (scale), own); }
void Processor::toggleNote (int note)
{
    const int now = mask() ^ (1 << note); if (now == 0) return;
    for (int i = 0; i < 12; ++i) setValue (note0 + i, (float) (now >> i & 1));
    setValue (scale, (float) scaleCustom);
}

// Hearing a note takes a moment. Outside Live, the host is told about that wait and lines everything up again.
void Processor::matchDelay()
{
    const int want = instrument || value (live) > 0.5f ? 0 : (int) std::ceil ((Tracker::settle + 0.008) * hostRate); delayWanted = want; if (want != getLatencySamples()) setLatencySamples (want);
}
void Processor::prepareToPlay (double r, int)
{
    hostRate = r; engine.prepare (r); matchDelay(); engine.setDelay (delayWanted); for (auto& t : kept) t.assign ((size_t) (r * 40), 0.0f); taken = 0; fresh = true;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples(); link.process (midi, total); keyboard.processNextMidiBuffer (midi, 0, total, true); if (total == 0) return;
    if (isNonRealtime()) delayWanted = getLatencySamples();
    if (resetWanted.exchange (false)) engine.reset();
    if (delayWanted == getLatencySamples()) engine.setDelay (delayWanted);
    Engine::Clock clock;
    if (auto* head = getPlayHead()) if (auto pos = head->getPosition())
    {
        if (auto b = pos->getBpm()) if (*b > 1) bpm = *b;
        if (auto sig = pos->getTimeSignature()) if (sig->numerator > 0 && sig->denominator > 0) barBeats = sig->numerator * 4.0 / sig->denominator;
        if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) { clock.ppq = *q; clock.playing = true; }
    }
    clock.bpm = bpm; clock.bar = barBeats; hostPlaying = clock.playing;
    const bool hears = ! instrument && getTotalNumInputChannels() > 0; const float* a = hears ? buffer.getReadPointer (0) : nullptr; const float* b = hears && getTotalNumInputChannels() > 1 ? buffer.getReadPointer (1) : a;
    auto event = midi.cbegin(); int s = scopeAt; const auto size = (juce::int64) kept[0].size(); auto t = taken.load(); float top = 0;
    for (int start = 0; start < total; start += 64)
    {
        const int n = juce::jmin (64, total - start); float l[64], r[64];
        for (int p = 0; p < numParams; ++p) { const float goal = value (p); v[p] = specs[p].kind != F || fresh ? goal : v[p] + (goal - v[p]) * 0.3f; } fresh = false;
        while (event != midi.cend() && (*event).samplePosition < start + n)
        {
            const auto m = (*event).getMessage(); const int at = juce::jlimit (0, n - 1, (*event).samplePosition - start); ++event;
            // On a mixer track your own sound keeps the rhythm, and the song's chord roots only say which chord to play.
            if (! instrument && link.follow() == phenom::followRoots && m.getChannel() == phenom::Link::channel) { if (m.isNoteOn()) engine.guideOn (m.getNoteNumber(), at); else if (m.isNoteOff()) engine.guideOff (m.getNoteNumber(), at); }
            else if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), at); else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), at); else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allOff();
        }
        for (int i = 0; i < n; ++i) { const float x = a != nullptr ? 0.5f * (a[start + i] + b[start + i]) : 0.0f; scopeIn[(s + i) & (scopeSize - 1)] = x; top = juce::jmax (top, std::abs (x)); }
        engine.process (a != nullptr ? a + start : nullptr, b != nullptr ? b + start : nullptr, l, r, n, v, clock, instrument); clock.ppq += n * bpm / 60 / hostRate;
        if (! std::isfinite (l[n - 1]) || ! std::isfinite (r[n - 1])) { std::fill_n (l, n, 0.0f); std::fill_n (r, n, 0.0f); engine.reset(); }     // one bad sample must never reach the host
        for (int i = 0; i < n; ++i) { scopeOut[(s + i) & (scopeSize - 1)] = 0.5f * (l[i] + r[i]); const auto k = (size_t) ((t + i) % size); kept[0][k] = l[i]; kept[1][k] = r[i]; }
        s = (s + n) & (scopeSize - 1); t += n; std::copy_n (l, n, buffer.getWritePointer (0, start)); if (buffer.getNumChannels() > 1) std::copy_n (r, n, buffer.getWritePointer (1, start));
    }
    taken = t; scopeAt = s; inPeak = juce::jmax (inPeak.load(), top); peak = juce::jmax (peak.load(), buffer.getMagnitude (0, total));
}

//==============================================================================
static bool writeStereo (const juce::File& file, juce::AudioBuffer<float>& b, double rate)
{
    file.getParentDirectory().createDirectory(); file.deleteFile(); auto* stream = new juce::FileOutputStream (file); if (! stream->openedOk()) { delete stream; return false; }
    std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (stream, rate, 2, 24, {}, 0)); if (w == nullptr) { delete stream; return false; } return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
bool Processor::saveTake (const juce::File& file, juce::String& error)
{
    const auto end = taken.load(), size = (juce::int64) kept[0].size(); if (size == 0) { error = "Nothing has been played yet."; return false; }
    const int want = takeBars[(int) value (pm::take)]; const double bar = barBeats * 60 / bpm * hostRate; juce::int64 to = end, from = end - (juce::int64) (bar * want);
    // While the song plays, cut exactly on its bar lines. Engine time and take time differ only by resets, so work backwards from now.
    const int marks = engine.barCount; if (marks > want)
    {
        const auto last = engine.bars[(size_t) ((marks - 1) & 63)], first = engine.bars[(size_t) ((marks - 1 - want) & 63)]; const auto shift = end - engine.time;
        if (std::abs ((double) (last - first) - bar * want) < bar * 0.02 && end - (last + shift) < bar * 2.0) { from = first + shift; to = last + shift; }
    }
    from = juce::jmax (from, end - size + (juce::int64) (hostRate * 0.5), (juce::int64) 0); const int n = (int) (to - from); if (n < 1000) { error = "Nothing has been played yet."; return false; }
    juce::AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, kept[c][(size_t) ((from + i) % size)]);
    if (b.getMagnitude (0, n) < 0.0005f) { error = "The last bars were silent. Play something first."; return false; }
    const int f = 64; for (int c = 0; c < 2; ++c) { b.applyGainRamp (c, 0, f, 0, 1); b.applyGainRamp (c, n - f, f, 1, 0); }
    if (writeStereo (file, b, hostRate)) return true; error = "The file could not be written."; return false;
}

bool Processor::saveWavetable (const juce::File& file) { auto t = makeWavetable(); return t != nullptr && t->writeWav (file); }
bool Processor::shareWavetable() { auto t = makeWavetable(); if (t == nullptr) return false; link.shareTable (0, presetName, t->source); return true; }
Wavetable::Ptr Processor::makeWavetable() const
{
    // One long open chord is played with the current tone, then cut into single waves that cover the whole chord's cycle.
    const double sr = 48000; auto e = std::make_unique<Engine>(); e->prepare (sr); float s[numParams]; for (int p = 0; p < numParams; ++p) s[p] = value (p);
    s[rhythm] = rhythmFollow; s[dly_mix] = s[rev_mix] = s[flange] = s[creep] = s[dry] = 0; s[wah] = 0; s[master] = -6; s[scale] = 0; s[tuning] = 2; s[strum] = 0; const int length = 48000 * 2; std::vector<float> mono ((size_t) length); e->noteOn (48, 1, 0);
    for (int i = 0; i < length; i += 64) { float l[64], r[64]; e->process (nullptr, nullptr, l, r, 64, s, {}, true); for (int k = 0; k < 64 && i + k < length; ++k) mono[(size_t) (i + k)] = l[k]; }
    const float hz = 440 * std::exp2 ((e->show.root - 69) / 12.0f) / ((int) value (chord) < 2 ? 1.0f : 2.0f); VoiceTrack t; for (int i = 0; i < 200; ++i) { t.hz.push_back (hz); float p = 0; for (int k = 0; k < 480; ++k) p += juce::square (mono[(size_t) (i * 480 + k)]); t.level.push_back (std::sqrt (p / 480)); }
    return Wavetable::fromVoice ("Phenom Metal", mono.data(), length, sr, t, 0.04f, 0.68f, 1);
}

//==============================================================================
bool Processor::isSound (int p) { return p > sens && p != live && p != tuning && p != master && p != pm::take && ! (p >= key && p <= note11); }

std::unique_ptr<juce::XmlElement> Processor::toXml (bool everything)
{
    auto xml = std::make_unique<juce::XmlElement> ("PhenomMetal"); xml->setAttribute ("version", 1); xml->setAttribute ("preset", presetName);
    auto* list = xml->createNewChildElement ("Params"); for (int p = 0; p < numParams; ++p) if (everything || isSound (p)) list->setAttribute (specs[p].id, (double) value (p)); return xml;
}
void Processor::fromXml (const juce::XmlElement& xml, bool everything)
{
    if (! xml.hasTagName ("PhenomMetal")) return; presetName = xml.getStringAttribute ("preset", factoryPresets[0].name);
    if (const auto* list = xml.getChildByName ("Params")) for (int p = 0; p < numParams; ++p) if (everything || isSound (p)) set (p, (float) list->getDoubleAttribute (specs[p].id, specs[p].def));
}
void Processor::getStateInformation (juce::MemoryBlock& out) { auto x = toXml (true); link.save (*x); copyXmlToBinary (*x, out); }
void Processor::setStateInformation (const void* data, int bytes) { if (auto xml = getXmlFromBinary (data, bytes)) { fromXml (*xml, true); if (xml->hasTagName ("PhenomMetal")) link.load (*xml); matchDelay(); } }

juce::File Processor::presetFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Phenom Metal Presets"); }
juce::File Processor::exportFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Phenom Metal Recordings"); }
juce::Array<juce::File> Processor::savedPresets() { auto f = presetFolder().findChildFiles (juce::File::findFiles, true, "*.phenommetal"); f.sort(); return f; }
bool Processor::savePreset (const juce::File& f) { presetName = f.getFileNameWithoutExtension(); f.getParentDirectory().createDirectory(); return toXml (false)->writeTo (f); }
bool Processor::loadPreset (const juce::File& f)
{
    auto xml = juce::parseXML (f); if (xml == nullptr || ! xml->hasTagName ("PhenomMetal")) return false; fromXml (*xml, false); presetName = f.getFileNameWithoutExtension(); return true;
}
void Processor::loadFactoryPreset (int index)
{
    const auto& f = factoryPresets[(size_t) index]; for (int p = 0; p < numParams; ++p) if (isSound (p)) set (p, specs[p].def);
    bool found = false; for (auto& r : riffs) if (juce::String (r.name) == f.riff) { setRiff (r.text); found = true; } if (! found) ++badSettings;
    applySettings (f.settings); presetName = f.name;
}

// Settings are "param=value" pairs. Choices may be given by name.
void Processor::applySettings (const juce::String& text)
{
    for (auto item : juce::StringArray::fromTokens (text, ",", ""))
    {
        const auto name = item.upToFirstOccurrenceOf ("=", false, false).trim(), val = item.fromFirstOccurrenceOf ("=", false, false).trim(); if (name.isEmpty()) continue;
        const int p = findParam (name); float x = val.getFloatValue(); if (p >= 0 && specs[p].kind == C) x = (float) choicesFor (p).indexOf (val, true);
        if (p < 0 || ! isSound (p) || x < specs[p].lo - 0.001f || (specs[p].kind != C && x > specs[p].hi + 0.001f)) { ++badSettings; continue; } set (p, x);
    }
}

// "1/16 x . x3 O - s d @": x chug, O open, - hold, . rest, s squeal, d dead, @ scratch; a number moves that step in semitones.
void Processor::setRiff (const char* text)
{
    auto t = juce::StringArray::fromTokens (text, " ", ""); setValue (rate, (float) choicesFor (rate).indexOf (t[0])); t.remove (0); setValue (steps, (float) t.size()); if (t.size() < 2 || t.size() > numSteps) { ++badSettings; return; }
    for (int i = 0; i < numSteps; ++i)
    {
        const auto w = t[i % t.size()]; const int what = juce::String (".xO-sd@").indexOfChar (w[0]); if (what < 0) { ++badSettings; continue; } setValue (s1_hit + i * 2, (float) what); setValue (s1_note + i * 2, (float) w.substring (1).getIntValue());
    }
}
void Processor::randomRiff()
{
    auto& r = juce::Random::getSystemRandom(); const int n = (int) value (steps); static const int notes[] = { 0, 0, 0, 0, 1, 3, 6, 5, -2, 1 }; int last = hitRest, chug = 0;
    // Mostly low chugs, with a bar's strong beats more likely to ring and clashing notes kept short.
    for (int i = 0; i < n; ++i)
    {
        const float x = r.nextFloat(); int what = i == 0 ? (x < 0.6f ? hitOpen : hitChug) : i % 4 == 0 ? (x < 0.45f ? hitChug : x < 0.8f ? hitOpen : hitRest) : x < 0.42f ? hitChug : x < 0.66f ? hitRest : x < 0.8f ? (last == hitOpen || last == hitHold ? hitHold : hitRest) : x < 0.93f ? hitOpen : x < 0.97f ? hitDead : hitSqueal;
        if (last == hitOpen && i % 4 != 0 && r.nextFloat() < 0.6f) what = hitHold; if (what == hitChug && ++chug > 5) { what = hitRest; chug = 0; }
        setValue (s1_hit + i * 2, (float) what); setValue (s1_note + i * 2, (float) (i == 0 || what == hitHold || what == hitRest || what == hitDead ? 0 : what == hitOpen ? notes[r.nextInt (10)] : r.nextFloat() < 0.2f ? notes[4 + r.nextInt (6)] : 0)); last = what;
    }
}
}
