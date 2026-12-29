#include "Processor.h"

namespace pl
{
Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      Thread ("Phenom Layers sounds"), state (*this, nullptr, "PhenomLayers", createLayout())
{
    for (int p = 0; p < numParams; ++p)
    {
        params[p] = state.getParameter (specs[p].id);
        raw[p] = state.getRawParameterValue (specs[p].id);
    }
    for (auto& x : liveMod) x = 0;
    for (auto& x : liveEnv) x = 0;
    for (auto& x : liveLfo) x = 0;
    for (auto& x : livePlace) x = -1;
    for (auto& x : builtIndex) x = -1;
    loadFactoryPreset (0);      // opens on a finished sound rather than a blank one
    updateShared();
    link.usePresets (*this, factoryPresets);
    startThread (Priority::normal);
}

Processor::~Processor() { stopThread (10000); }

void Processor::setValue (int p, float v)
{
    params[p]->beginChangeGesture();
    set (p, v);
    params[p]->endChangeGesture();
}

int Processor::addModulation (int source, int dest, float amount)
{
    int slot = -1;
    for (int i = numSlots; --i >= 0;)
    {
        const int p = mod1_src + i * slotStride;
        const int s = (int) value (p), d = (int) value (p + 1);
        if (s == source && d == dest) return i;
        if (s == 0 && d == 0) slot = i;
    }
    if (slot >= 0)
    {
        const int p = mod1_src + slot * slotStride;
        setValue (p + 2, amount); setValue (p, (float) source); setValue (p + 1, (float) dest);
    }
    return slot;
}

//==============================================================================
void Processor::run()
{
    while (! threadShouldExit()) { loadSounds(); wait (25); }
}

void Processor::loadSounds()
{
    const juce::ScopedLock sl (loadLock);
    for (int l = 0; l < numLayers; ++l)
    {
        // A layer that is off does not need its sound yet.
        const int index = (int) value (lp (l, a_src)); const bool on = value (lp (l, a_on)) > 0.5f;
        if (! on || index == builtIndex[l]) continue;
        Sound::Ptr s;
        if (index == userSound) { const juce::ScopedLock dl (dataLock); s = yours[l]; } else s = library->get (index);
        const juce::ScopedLock dl (dataLock);
        if (index == userSound && s != yours[l]) continue;      // replaced meanwhile: try again
        { const juce::SpinLock::ScopedLockType tl (soundLock); std::swap (sounds[l], s); }
        if (s != nullptr) retired.push_back ({ s, processed.load() });
        builtIndex[l] = index;
    }
    // The audio thread has moved on from a replaced sound once it has processed plenty since.
    const auto now = processed.load();
    retired.erase (std::remove_if (retired.begin(), retired.end(), [now] (const Retired& r) { return now - r.at > 100000; }), retired.end());
}

void Processor::loadSoundsNow() { loadSounds(); }

Sound::Ptr Processor::currentSound (int l) const { const juce::SpinLock::ScopedLockType tl (soundLock); return builtIndex[l] == (int) value (lp (l, a_src)) ? sounds[l] : Sound::Ptr(); }
bool Processor::loading (int l) const { return value (lp (l, a_on)) > 0.5f && builtIndex[l] != (int) value (lp (l, a_src)); }

juce::String Processor::soundName (int l) const
{
    const int index = (int) value (lp (l, a_src));
    if (index != userSound) return library->list()[(size_t) index].name;
    const juce::ScopedLock sl (dataLock);
    return yours[l] != nullptr ? yours[l]->name : juce::String ("Drop a sample here");
}

bool Processor::importSample (int l, const juce::File& file, juce::String& error)
{
    auto s = Sound::fromFile (file, error);
    if (s == nullptr) return false;
    { const juce::ScopedLock dl (dataLock); yours[l] = s; builtIndex[l] = -1; }
    setValue (lp (l, a_src), (float) userSound); setValue (lp (l, a_on), 1);
    return true;
}

//==============================================================================
void Processor::prepareToPlay (double rate, int)
{
    engine.prepare (rate);
    effects.prepare (rate, 64);
    fxFresh = true;
}

void Processor::updateShared()
{
    auto& s = engine.shared;
    for (int p = 0; p < numParams; ++p) s.v[p] = raw[p]->load (std::memory_order_relaxed);
    for (int d = 1; d < numDests; ++d)
    {
        s.goal[d] = toNorm (specs[destParams[d]], s.v[destParams[d]]);
        if (fxFresh) { s.norm[d] = s.goal[d]; s.value[d] = s.v[destParams[d]]; }
    }

    std::fill (std::begin (s.modulated), std::end (s.modulated), false);
    s.activeSlots = 0;
    for (int i = 0; i < numSlots; ++i)
    {
        const int p = mod1_src + i * slotStride, src = (int) s.v[p], dst = (int) s.v[p + 1];
        if (src <= 0 || dst <= 0 || s.v[p + 2] == 0) continue;
        s.slots[s.activeSlots++] = { src, dst, s.v[p + 2] };
        s.modulated[dst] = true;
    }

    bool playing = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm()) if (*bpm > 1) s.bpm = *bpm;
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) { s.ppq = *q; playing = true; }
        }
    s.playing = playing;
    for (int i = 0; i < numLfos; ++i)
    {
        const int p = lfo1_shape + i * lfoStride; const bool sync = s.v[p + 2] > 0.5f; const double beats = divisionBeats[(int) s.v[p + 3]];
        s.lfoInc[i] = (sync ? s.bpm / 60 / beats : (double) s.v[p + 1]) / s.sampleRate;
        if (sync && playing) s.lfoCycles[i] = s.ppq / beats;    // free LFOs follow the song position
    }
    const bool sync = s.v[orb_sync] > 0.5f; const double beats = divisionBeats[(int) s.v[orb_div]];
    s.orbInc = (sync ? s.bpm / 60 / beats : (double) s.v[orb_rate]) / s.sampleRate;
    if (sync && playing) s.orbCycles = s.ppq / beats;

    const juce::SpinLock::ScopedTryLockType tl (soundLock);
    if (tl.isLocked()) for (int l = 0; l < numLayers; ++l) s.sound[l] = sounds[l].get();
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    link.process (midi, total);
    keyboard.processNextMidiBuffer (midi, 0, total, true);
    buffer.clear();
    if (isNonRealtime()) loadSoundsNow();       // an export must not miss a sound that is still loading
    if (resetWanted.exchange (false)) { engine.reset(); effects.reset(); }
    updateShared();
    auto& s = engine.shared;
    if (fxFresh) { s.orbX = s.value[destOrbX]; s.orbY = s.value[destOrbY]; }

    auto event = midi.cbegin();
    for (int start = 0; start < total; start += 64)
    {
        const int end = juce::jmin (total, start + 64);
        sends.clear();
        for (int at = start; at < end;)
        {
            while (event != midi.cend() && (*event).samplePosition <= at) { engine.midi ((*event).getMessage()); ++event; }
            const int next = event != midi.cend() ? juce::jmin (end, (*event).samplePosition) : end;
            engine.render ({ { buffer.getWritePointer (0, at), buffer.getWritePointer (1, at) },
                             { sends.getWritePointer (0, at - start), sends.getWritePointer (1, at - start) },
                             { sends.getWritePointer (2, at - start), sends.getWritePointer (3, at - start) } }, next - at);
            at = next;
        }

        // Effects are shared by all voices, so their modulation follows the newest note.
        const auto* v = engine.newest();
        auto smooth = [&] (int p)
        {
            const int d = destForParam (p); const float goal = d > 0 && s.modulated[d] ? v->modValue[d] : s.v[p];
            if (specs[p].kind != F) return goal;
            if (fxFresh) fxValue[p] = goal;
            return fxValue[p] += (goal - fxValue[p]) * 0.25f;
        };
        juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), 2, start, end - start);
        juce::AudioBuffer<float> sent (sends.getArrayOfWritePointers(), 4, 0, end - start);
        effects.process (part, sent, s.bpm, smooth);
        fxFresh = false;
    }
    // One bad sample must never reach the host or get stuck in the effects.
    if (! std::isfinite (buffer.getSample (0, total > 0 ? total - 1 : 0))) { buffer.clear(); engine.reset(); effects.reset(); fxFresh = true; }
    processed += total;

    const auto* v = engine.newest();
    for (int d = 1; d < numDests; ++d) liveMod[d].store (v->modValue[d], std::memory_order_relaxed);
    for (int i = 0; i < numEnvs; ++i) liveEnv[i].store (v->envOut[i], std::memory_order_relaxed);
    for (int i = 0; i < numLfos; ++i) liveLfo[i].store ((float) (v->lfoPhase[i] - std::floor (v->lfoPhase[i])), std::memory_order_relaxed);
    for (int l = 0; l < numLayers; ++l) livePlace[l].store (v->active ? v->layers[l].place() : -1.0f, std::memory_order_relaxed);
    liveVoice = v->active; liveOrbX = s.orbX; liveOrbY = s.orbY; liveStep = engine.arpStep;
    peak = juce::jmax (peak.load(), buffer.getMagnitude (0, total));
}

//==============================================================================
std::unique_ptr<juce::XmlElement> Processor::toXml()
{
    auto xml = std::make_unique<juce::XmlElement> ("PhenomLayers");
    xml->setAttribute ("version", 1); xml->setAttribute ("preset", presetName);
    auto* list = xml->createNewChildElement ("Params");
    for (int p = 0; p < numParams; ++p)
    {
        // Sounds are saved by name as well, so the list can grow without disturbing old projects.
        list->setAttribute (specs[p].id, (double) value (p));
        if (juce::String (specs[p].id).endsWith ("_src") && p < orb_x) list->setAttribute (juce::String (specs[p].id) + "_name", library->list()[(size_t) (int) value (p)].name);
    }
    const juce::ScopedLock sl (dataLock);
    for (int l = 0; l < numLayers; ++l)
    {
        if (yours[l] == nullptr || (int) value (lp (l, a_src)) != userSound) continue;
        // Your own samples travel with the project, so it still opens if the file moves.
        const auto& z = yours[l]->zones[0];
        juce::MemoryBlock block;
        {
            juce::AudioBuffer<float> b (z.stereo ? 2 : 1, z.length);
            for (int c = 0; c < b.getNumChannels(); ++c) b.copyFrom (c, 0, z.data[c].data(), z.length);
            std::unique_ptr<juce::AudioFormatWriter> w (juce::FlacAudioFormat().createWriterFor (new juce::MemoryOutputStream (block, false), z.rate, (unsigned) b.getNumChannels(), 16, {}, 5));
            if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, z.length);
        }
        auto* e = xml->createNewChildElement ("Sample");
        e->setAttribute ("layer", l); e->setAttribute ("name", yours[l]->name); e->setAttribute ("root", (double) z.root);
        e->addTextElement (juce::Base64::toBase64 (block.getData(), block.getSize()));
    }
    return xml;
}

void Processor::fromXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("PhenomLayers")) return;
    Sound::Ptr mine[numLayers];
    for (auto* e : xml.getChildWithTagNameIterator ("Sample"))
    {
        juce::MemoryOutputStream data; const int l = e->getIntAttribute ("layer", -1);
        if (! juce::isPositiveAndBelow (l, numLayers) || ! juce::Base64::convertFromBase64 (data, e->getAllSubText())) continue;
        std::unique_ptr<juce::AudioFormatReader> r (juce::FlacAudioFormat().createReaderFor (new juce::MemoryInputStream (data.getData(), data.getDataSize(), false), true));
        if (r == nullptr || r->lengthInSamples < 64 || r->lengthInSamples > 192000 * 31) continue;
        juce::AudioBuffer<float> b (juce::jmin (2, (int) r->numChannels), (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        mine[l] = Sound::fromAudio (e->getStringAttribute ("name"), std::move (b), r->sampleRate, (float) e->getDoubleAttribute ("root", 60));
    }
    {
        const juce::ScopedLock ll (loadLock), sl (dataLock);
        for (int l = 0; l < numLayers; ++l) if (yours[l] != mine[l]) { yours[l] = mine[l]; if (builtIndex[l] == userSound) builtIndex[l] = -1; }
    }
    presetName = xml.getStringAttribute ("preset", "Init");
    const auto* list = xml.getChildByName ("Params"); const auto names = Library::names();
    for (int p = 0; p < numParams; ++p)
    {
        double v = list != nullptr ? list->getDoubleAttribute (specs[p].id, specs[p].def) : specs[p].def;
        const juce::String name = juce::String (specs[p].id) + "_name";
        if (list != nullptr && list->hasAttribute (name)) { const int i = names.indexOf (list->getStringAttribute (name)); if (i >= 0) v = i; }
        set (p, (float) v);
    }
    notify();
}

void Processor::getStateInformation (juce::MemoryBlock& out) { auto x = toXml(); link.save (*x); copyXmlToBinary (*x, out); }
void Processor::setStateInformation (const void* data, int size) { if (auto xml = getXmlFromBinary (data, size)) { fromXml (*xml); if (xml->hasTagName ("PhenomLayers")) link.load (*xml); } }

juce::File Processor::presetFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Phenom Layers Presets"); }
juce::Array<juce::File> Processor::savedPresets()
{
    auto files = presetFolder().findChildFiles (juce::File::findFiles, true, "*.phenomlayers"); files.sort(); return files;
}
bool Processor::savePreset (const juce::File& f)
{
    presetName = f.getFileNameWithoutExtension(); f.getParentDirectory().createDirectory();
    return toXml()->writeTo (f);
}
bool Processor::loadPreset (const juce::File& f)
{
    auto xml = juce::parseXML (f);
    if (xml == nullptr || ! xml->hasTagName ("PhenomLayers")) return false;
    fromXml (*xml); presetName = f.getFileNameWithoutExtension();
    return true;
}
void Processor::initialise() { fromXml (juce::XmlElement ("PhenomLayers")); }

void Processor::loadFactoryPreset (int index)
{
    initialise();
    applySettings (factoryPresets[(size_t) index].settings);
    presetName = factoryPresets[(size_t) index].name;
}

// Settings are "param=value" and "source>param=amount" pairs. Choices may be given by name.
void Processor::applySettings (const juce::String& text)
{
    int slot = 0;
    for (; slot < numSlots; ++slot) if (value (mod1_src + slot * slotStride) == 0) break;
    for (auto item : juce::StringArray::fromTokens (text, ",", ""))
    {
        const auto key = item.upToFirstOccurrenceOf ("=", false, false).trim(), val = item.fromFirstOccurrenceOf ("=", false, false).trim();
        if (key.isEmpty()) continue;
        if (key.containsChar ('>'))
        {
            const auto from = key.upToFirstOccurrenceOf (">", false, false); int src = 0;
            for (int i = 1; i < numSources; ++i) if (from == sourceIds[i]) src = i;
            const int to = findParam (key.fromFirstOccurrenceOf (">", false, false)), dst = to >= 0 ? destForParam (to) : 0;
            if (src == 0 || dst == 0 || slot >= numSlots) { DBG ("Bad setting: " + item); jassertfalse; ++badSettings; continue; }
            const int p = mod1_src + slot++ * slotStride;
            set (p, (float) src); set (p + 1, (float) dst); set (p + 2, val.getFloatValue());
            continue;
        }
        const int p = findParam (key); float v = val.getFloatValue();
        if (p >= 0 && specs[p].kind == C && ! val.containsOnly ("0123456789")) v = (float) choicesFor (p).indexOf (val, true);
        if (p < 0 || v < specs[p].lo - 0.001f || (specs[p].kind != C && v > specs[p].hi + 0.001f)) { DBG ("Bad setting: " + item); ++badSettings; continue; }
        set (p, v);
    }
    notify();
}

//==============================================================================
void Processor::remember()
{
    history.push_back (toXml());
    if (history.size() > 30) history.erase (history.begin());
}
void Processor::undo() { if (history.empty()) return; const auto xml = std::move (history.back()); history.pop_back(); fromXml (*xml); }

void Processor::vary (float amount)
{
    remember();
    juce::Random r;
    auto nudge = [&] (int p, float range)       // moves a value part of its range, never far enough to break the sound
    {
        const auto& s = specs[p]; const float n = toNorm (s, value (p));
        set (p, fromNorm (s, juce::jlimit (0.0f, 1.0f, n + (r.nextFloat() * 2 - 1) * range * amount)));
    };
    for (int l = 0; l < numLayers; ++l)
    {
        if (value (lp (l, a_on)) < 0.5f) continue;
        for (int p : { a_pos, a_size, a_spray, a_det, a_width, a_res, a_drv, a_fenv, a_dly, a_rev }) nudge (lp (l, p), 0.5f);
        for (int p : { a_level, a_pan, a_aa, a_ad, a_ar, a_fa, a_fd, a_fs, a_fr }) nudge (lp (l, p), 0.22f);
        if (value (lp (l, a_ftype)) > 0) { nudge (lp (l, a_cut), 0.3f); if ((int) value (lp (l, a_ftype)) <= fltLow24 && value (lp (l, a_cut)) < 250) set (lp (l, a_cut), 250); }
        if (value (lp (l, a_fm)) > 0) nudge (lp (l, a_fm), 0.3f);
        if (value (lp (l, a_level)) < 0.35f) set (lp (l, a_level), 0.35f);
        // Now and then, swap a sound for another of the same kind.
        const auto& list = library->list(); const int src = (int) value (lp (l, a_src));
        if (src != userSound && r.nextFloat() < 0.35f * amount)
        {
            juce::Array<int> alike; for (int i = 1; i < (int) list.size(); ++i) if (list[(size_t) i].category == list[(size_t) src].category) alike.add (i);
            set (lp (l, a_src), (float) alike[r.nextInt (alike.size())]);
        }
    }
    for (int i = 0; i < numLfos; ++i) nudge (lfo1_rate + i * lfoStride, 0.25f);
    for (int p : { orb_x, orb_y, orb_depth }) nudge (p, 0.5f);
    for (int p : { rev_size, rev_damp, rev_shim, dly_fb, dly_tone, cho_depth, pha_depth }) nudge (p, 0.25f);
    if (value (dly_fb) > 0.75f) set (dly_fb, 0.75f);
    if (! presetName.endsWith (" *")) presetName << " *";
    notify();
}

void Processor::invent()
{
    remember();
    juce::Random r; const auto& list = library->list();
    auto pick = [&] (std::initializer_list<const char*> kinds)
    {
        juce::Array<int> all; for (int i = 1; i < (int) list.size(); ++i) for (auto* k : kinds) if (list[(size_t) i].category == k) all.add (i);
        return (float) all[r.nextInt (all.size())];
    };
    auto between = [&] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    auto chance = [&] (float p) { return r.nextFloat() < p; };
    initialise();

    // Four roles that sit well together: a bed, a body that speaks, something bright above, and air.
    const bool arp = chance (0.35f);
    set (a_src, pick ({ "Pads", "Strings", "Voices" })); set (a_aa, between (0.05f, 1.6f)); set (a_ar, between (0.8f, 3.5f)); set (a_level, between (0.6f, 0.75f)); set (a_rev, between (0.2f, 0.5f));
    set (a_ftype, fltLow12); set (a_cut, between (900, 7000)); set (a_arp, 0); if (chance (0.4f)) { set (a_mode, playGrains); set (a_pos, between (0.1f, 0.8f)); set (a_size, between (0.4f, 0.9f)); }
    if (chance (0.3f)) set (a_oct, -1);
    set (b_on, 1); set (b_src, pick ({ "Keys", "Plucked", "Mallets", "Struck", "Wavetables" })); set (b_ar, between (0.3f, 2)); set (b_level, between (0.55f, 0.75f)); set (b_dly, between (0, 0.45f)); set (b_rev, between (0.1f, 0.4f));
    if (list[(size_t) (int) value (b_src)].category == "Wavetables")
    {
        set (b_pos, r.nextFloat()); set (b_uni, (float) (1 + 2 * r.nextInt (4))); set (b_det, between (0.1f, 0.4f)); set (b_ftype, fltLow24); set (b_cut, between (300, 2200)); set (b_fenv, between (0.1f, 0.45f));
        set (b_ad, between (0.4f, 3)); set (b_as, chance (0.5f) ? 0.0f : 0.7f);
    }
    const bool sparkle = chance (0.75f), air = chance (0.5f);
    if (sparkle) { set (c_on, 1); set (c_src, pick ({ "Struck", "Mallets", "Pads", "Voices", "Winds" })); set (c_oct, 1); set (c_level, between (0.35f, 0.55f)); set (c_ar, between (0.5f, 3)); set (c_dly, between (0.2f, 0.6f)); set (c_rev, between (0.3f, 0.7f)); set (c_aa, chance (0.4f) ? between (0.3f, 2) : 0.0f); set (c_ftype, fltHigh12); set (c_cut, between (200, 900)); }
    if (air) { set (d_on, 1); set (d_src, pick ({ "Textures", "Pads" })); set (d_level, between (0.25f, 0.42f)); set (d_aa, between (0.5f, 3)); set (d_ar, between (1, 4)); set (d_rev, 0.4f); set (d_arp, 0); }
    if (arp) { set (arp_on, 1); set (arp_mode, (float) r.nextInt (5)); set (arp_div, chance (0.5f) ? 11.0f : 14.0f); set (arp_oct, (float) (1 + r.nextInt (3))); for (int i = 0; i < numSteps; ++i) set (st1 + i, chance (0.18f) ? 0.0f : between (0.35f, 1)); }
    set (orb_on, chance (0.6f)); set (orb_path, (float) r.nextInt (6)); set (orb_div, (float) r.nextInt (4)); set (orb_depth, between (0.25f, 0.8f)); set (orb_blend, between (0.4f, 1));
    set (rev_size, between (0.45f, 0.9f)); set (rev_shim, chance (0.35f) ? between (0.2f, 0.6f) : 0.0f); set (dly_fb, between (0.25f, 0.6f));
    set (cho_on, chance (0.4f)); set (pha_on, chance (0.2f)); set (pha_mix, 0.35f);
    set (lfo1_shape, (float) (chance (0.5f) ? lfoSine : lfoSmooth)); set (lfo1_rate, between (0.06f, 0.5f));
    set (lfo2_rate, between (3.5f, 6)); set (lfo2_mode, 0);
    auto wire = [&, slot = 0] (int src, int to, float amount) mutable { const int p = mod1_src + slot++ * slotStride; set (p, (float) src); set (p + 1, (float) destForParam (to)); set (p + 2, amount); };
    wire (srcLfo1, a_cut, between (0.05f, 0.18f)); wire (srcLfo1, a_pos, between (0.05f, 0.3f)); wire (srcLfo1, b_pos, between (0.1f, 0.4f));
    wire (srcMacro1, a_cut, 0.35f); wire (srcMacro1, b_cut, 0.3f); wire (srcMacro2, rev_level, 0.3f); wire (srcMacro2, c_level, 0.25f); wire (srcMacro3, orb_depth, 0.5f); wire (srcMacro4, b_fm, 0.5f);
    wire (srcWheel, a_cut, 0.25f); wire (srcVelocity, b_cut, 0.15f);

    static const char* first[] { "Paper", "Amber", "Distant", "Silver", "Slow", "Hidden", "Northern", "Copper", "Quiet", "Broken", "Velvet", "Drowned", "Electric", "Salt", "Midnight", "Folded" };
    static const char* second[] { "Lantern", "Orchard", "Harbor", "Signal", "Glacier", "Theatre", "Meridian", "Garden", "Engine", "Tide", "Satellite", "Chapel", "Prairie", "Mirror", "Feather", "Canyon" };
    presetName = juce::String (first[r.nextInt (16)]) + " " + second[r.nextInt (16)];
    notify();
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new pl::Processor(); }
