#include "Processor.h"

namespace tf
{
static const LfoPoints defaultPoints { { 0, -1, 0 }, { 0.25f, 1, 0.4f }, { 0.5f, 0, 0 }, { 0.75f, 0.5f, 0.4f }, { 1, -1, 0 } };

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "PhenomTables", createLayout())
{
    for (int p = 0; p < numParams; ++p)
    {
        params[p] = state.getParameter (specs[p].id);
        raw[p] = state.getRawParameterValue (specs[p].id);
    }
    for (auto& x : liveMod) x = 0;
    for (auto& x : liveEnv) x = 0;
    for (auto& x : liveLfo) x = 0;
    for (int i = 0; i < numLfos; ++i) setLfoPoints (i, defaultPoints);
    engine.shared.drawn = drawn;
    updateTables();
    link.usePresets (*this, factoryPresets);
    startTimer (40);
}

Processor::~Processor() { stopTimer(); }

void Processor::setValue (int p, float v)
{
    params[p]->beginChangeGesture();
    params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v));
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
void Processor::updateTables()
{
    const juce::ScopedLock sl (dataLock);
    for (int o = 0; o < 2; ++o)
    {
        const int index = (int) value (a_table + o * oscStride);
        if (index == builtIndex[o]) continue;
        auto t = index == importedTable && imported[o] != nullptr ? imported[o] : cache->get (index);
        keepAlive.addIfNotAlreadyThere (t.get());
        { const juce::SpinLock::ScopedLockType tl (tableLock); tables[o] = t; }
        builtIndex[o] = index;
    }
    // Drop tables that only this list still refers to.
    for (int i = keepAlive.size(); --i >= 0;)
        if (keepAlive.getObjectPointerUnchecked (i)->getReferenceCount() == 1) keepAlive.remove (i);
}

Wavetable::Ptr Processor::currentTable (int osc) const
{
    const juce::SpinLock::ScopedLockType tl (tableLock);
    return tables[osc];
}

bool Processor::importTable (int osc, const juce::File& file, juce::String& error)
{
    auto t = Wavetable::fromAudioFile (file, error);
    if (t == nullptr) return false;
    { const juce::ScopedLock sl (dataLock); shared[osc] = {}; imported[osc] = t; builtIndex[osc] = -1; }
    setValue (a_table + osc * oscStride, (float) importedTable);
    updateTables();
    return true;
}

bool Processor::useShared (int osc, const juce::String& name)
{
    juce::uint32 version = 0; std::vector<float> frames;
    if (! link.readTable (name, version, frames)) return false;
    auto t = Wavetable::build (name.fromFirstOccurrenceOf (": ", false, false), std::move (frames));
    { const juce::ScopedLock sl (dataLock); shared[osc] = { name, version }; imported[osc] = t; builtIndex[osc] = -1; }
    if ((int) value (a_table + osc * oscStride) != importedTable) setValue (a_table + osc * oscStride, (float) importedTable);
    updateTables();
    return true;
}
void Processor::followShared()
{
    for (int o = 0; o < 2; ++o)
    {
        Shared s; { const juce::ScopedLock sl (dataLock); s = shared[o]; }
        if (s.name.isEmpty()) continue;
        if ((int) value (a_table + o * oscStride) != importedTable) { const juce::ScopedLock sl (dataLock); shared[o] = {}; continue; }
        std::vector<float> frames;
        if (! link.readTable (s.name, s.version, frames)) continue;
        auto t = Wavetable::build (s.name.fromFirstOccurrenceOf (": ", false, false), std::move (frames));
        const juce::ScopedLock sl (dataLock);
        if (shared[o].name == s.name) { shared[o].version = s.version; imported[o] = t; builtIndex[o] = -1; }
    }
}

LfoPoints Processor::lfoPoints (int i) const { const juce::ScopedLock sl (dataLock); return points[i]; }

void Processor::setLfoPoints (int index, LfoPoints p)
{
    const juce::ScopedLock sl (dataLock);
    size_t k = 0;
    for (int i = 0; i <= lfoTableSize; ++i)
    {
        const float x = (float) i / lfoTableSize;
        while (k + 2 < p.size() && x >= p[k + 1].x) ++k;
        const auto& a = p[k]; const auto& b = p[k + 1];
        float t = b.x > a.x ? juce::jlimit (0.0f, 1.0f, (x - a.x) / (b.x - a.x)) : 1.0f;
        if (std::abs (a.bend) > 0.001f) { const float c = a.bend * 6; t = (std::exp (c * t) - 1) / (std::exp (c) - 1); }
        drawn[index][(size_t) i].store (a.y + (b.y - a.y) * t, std::memory_order_relaxed);
    }
    points[index] = std::move (p);
}

//==============================================================================
void Processor::prepareToPlay (double rate, int)
{
    engine.reset();
    engine.shared.sampleRate = rate;
    effects.prepare (rate, 64);
    fxFresh = true;
    updateTables();
}

void Processor::updateShared()
{
    auto& s = engine.shared;
    for (int p = 0; p < numParams; ++p) s.v[p] = raw[p]->load (std::memory_order_relaxed);

    std::fill (std::begin (s.modulated), std::end (s.modulated), false);
    s.activeSlots = 0;
    for (int i = 0; i < numSlots; ++i)
    {
        const int p = mod1_src + i * slotStride;
        const int src = (int) s.v[p], dst = (int) s.v[p + 1];
        if (src <= 0 || dst <= 0 || s.v[p + 2] == 0) continue;
        s.slots[s.activeSlots++] = { src, dst, s.v[p + 2] };
        s.modulated[dst] = true;
        s.norm[destParams[dst]] = toNorm (specs[destParams[dst]], s.v[destParams[dst]]);
    }

    double ppq = -1;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm()) if (*bpm > 1) s.bpm = *bpm;
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    for (int i = 0; i < numLfos; ++i)
    {
        const int p = lfo1_shape + i * lfoStride;
        const bool sync = s.v[p + 2] > 0.5f;
        const double beats = divisionBeats[(int) s.v[p + 3]];
        s.lfoInc[i] = sync ? s.bpm / 60 / beats / s.sampleRate : s.v[p + 1] / s.sampleRate;
        if (sync && ppq >= 0) s.lfoCycles[i] = ppq / beats;     // free LFOs follow the song position
    }

    {
        const double beats = divisionBeats[(int) s.v[mot_div]]; const bool sync = s.v[mot_sync] > 0.5f;
        s.playing = ppq >= 0;
        s.motionInc = sync ? s.bpm / 60 / beats / s.sampleRate : s.v[mot_rate] / s.sampleRate;
        if (sync && s.playing) s.motionCycles = ppq / beats;
    }

    const juce::SpinLock::ScopedTryLockType tl (tableLock);
    if (tl.isLocked()) for (int o = 0; o < 2; ++o) playing[o] = tables[o];
    for (int o = 0; o < 2; ++o) s.table[o] = playing[o].get();
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    link.process (midi, buffer.getNumSamples());
    updateShared();
    auto& s = engine.shared;
    if (s.table[0] == nullptr || s.table[1] == nullptr) return;

    const int total = buffer.getNumSamples();
    auto event = midi.cbegin();
    for (int start = 0; start < total; start += 64)
    {
        const int end = juce::jmin (total, start + 64);
        for (int at = start; at < end;)
        {
            while (event != midi.cend() && (*event).samplePosition <= at) { engine.midi ((*event).getMessage()); ++event; }
            const int next = event != midi.cend() ? juce::jmin (end, (*event).samplePosition) : end;
            engine.render (buffer.getWritePointer (0, at), buffer.getWritePointer (1, at), next - at);
            at = next;
        }

        // Effects are shared by all voices, so their modulation follows the newest note.
        const auto* v = engine.newest();
        auto smooth = [&] (int p)
        {
            const int d = destTable[(size_t) p];
            float goal = d > 0 && s.modulated[d] ? v->modValue[d] : s.v[p];
            if (specs[p].kind != F) return goal;
            if (fxFresh) fxValue[p] = goal;
            return fxValue[p] += (goal - fxValue[p]) * 0.25f;
        };
        juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), 2, start, end - start);
        effects.process (part, s.bpm, smooth);
        const float g0 = fxValue[master], g1 = smooth (master);
        part.applyGainRamp (0, end - start, juce::Decibels::decibelsToGain (fxFresh ? g1 : g0), juce::Decibels::decibelsToGain (g1));
        fxFresh = false;
    }

    const auto* v = engine.newest();
    for (int d = 1; d < numDests; ++d) liveMod[d].store (v->modValue[d], std::memory_order_relaxed);
    for (int i = 0; i < numEnvs; ++i) liveEnv[i].store (v->envOut[i], std::memory_order_relaxed);
    for (int i = 0; i < numLfos; ++i) liveLfo[i].store ((float) (v->lfoPhase[i] - std::floor (v->lfoPhase[i])), std::memory_order_relaxed);
    liveVoice = v->active; liveMotion = s.motion;
    peak = juce::jmax (peak.load(), buffer.getMagnitude (0, total));
}

//==============================================================================
std::unique_ptr<juce::XmlElement> Processor::toXml()
{
    auto xml = std::make_unique<juce::XmlElement> ("PhenomTables");
    xml->setAttribute ("version", 1);
    xml->setAttribute ("preset", presetName);
    auto* list = xml->createNewChildElement ("Params");
    for (int p = 0; p < numParams; ++p) list->setAttribute (specs[p].id, (double) value (p));

    const juce::ScopedLock sl (dataLock);
    for (int i = 0; i < numLfos; ++i)
    {
        juce::StringArray t;
        for (auto& q : points[i]) { t.add (juce::String (q.x, 4)); t.add (juce::String (q.y, 4)); t.add (juce::String (q.bend, 3)); }
        auto* e = xml->createNewChildElement ("Lfo");
        e->setAttribute ("index", i); e->setAttribute ("points", t.joinIntoString (" "));
    }
    for (int o = 0; o < 2; ++o)
    {
        // Imported waves travel with the project, so it still opens if the audio file moves.
        if (imported[o] == nullptr || (int) value (a_table + o * oscStride) != importedTable) continue;
        juce::MemoryOutputStream data;
        for (float x : imported[o]->source) data.writeShort ((short) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, x) * 32767));
        auto* e = xml->createNewChildElement ("Table");
        e->setAttribute ("osc", o); e->setAttribute ("name", imported[o]->name);
        if (shared[o].name.isNotEmpty()) e->setAttribute ("from", shared[o].name);
        e->addTextElement (juce::Base64::toBase64 (data.getData(), data.getDataSize()));
    }
    return xml;
}

// Version 0.1.0 was called Tidefold; its projects and presets still open.
static bool isOurs (const juce::XmlElement& x) { return x.hasTagName ("PhenomTables") || x.hasTagName ("Tidefold"); }

void Processor::fromXml (const juce::XmlElement& xml)
{
    if (! isOurs (xml)) return;
    {
        const juce::ScopedLock sl (dataLock);
        for (int o = 0; o < 2; ++o) { imported[o] = nullptr; shared[o] = {}; builtIndex[o] = -1; }
    }
    for (int i = 0; i < numLfos; ++i) setLfoPoints (i, defaultPoints);
    presetName = xml.getStringAttribute ("preset", "Init");
    const auto* list = xml.getChildByName ("Params");
    for (int p = 0; p < numParams; ++p)
    {
        const double v = list != nullptr ? list->getDoubleAttribute (specs[p].id, specs[p].def) : specs[p].def;
        params[p]->setValueNotifyingHost (params[p]->convertTo0to1 ((float) v));
    }
    for (auto* e : xml.getChildWithTagNameIterator ("Lfo"))
    {
        const auto t = juce::StringArray::fromTokens (e->getStringAttribute ("points"), " ", "");
        LfoPoints q;
        for (int i = 0; i + 2 < t.size(); i += 3)
            q.push_back ({ juce::jlimit (0.0f, 1.0f, t[i].getFloatValue()), juce::jlimit (-1.0f, 1.0f, t[i + 1].getFloatValue()), juce::jlimit (-1.0f, 1.0f, t[i + 2].getFloatValue()) });
        const int i = e->getIntAttribute ("index", -1);
        if (q.size() >= 2 && juce::isPositiveAndBelow (i, numLfos)) setLfoPoints (i, q);
    }
    for (auto* e : xml.getChildWithTagNameIterator ("Table"))
    {
        juce::MemoryOutputStream data;
        const int o = e->getIntAttribute ("osc", -1);
        if (! juce::isPositiveAndBelow (o, 2) || ! juce::Base64::convertFromBase64 (data, e->getAllSubText())) continue;
        juce::MemoryInputStream in (data.getData(), data.getDataSize(), false);
        std::vector<float> frames;
        while (! in.isExhausted()) frames.push_back ((float) in.readShort() / 32767);
        if (frames.size() < (size_t) Wavetable::frameSize) continue;
        auto t = Wavetable::build (e->getStringAttribute ("name"), std::move (frames));
        const juce::ScopedLock sl (dataLock);
        imported[o] = t; shared[o] = { e->getStringAttribute ("from"), 0 }; builtIndex[o] = -1;
    }
    updateTables();
}

void Processor::getStateInformation (juce::MemoryBlock& out) { auto x = toXml(); link.save (*x); copyXmlToBinary (*x, out); }
void Processor::setStateInformation (const void* data, int size) { if (auto xml = getXmlFromBinary (data, size)) { fromXml (*xml); if (isOurs (*xml)) link.load (*xml); } }

juce::File Processor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Phenom Tables Presets");
}
juce::Array<juce::File> Processor::savedPresets()
{
    auto files = presetFolder().findChildFiles (juce::File::findFiles, true, "*.phenomtables");
    files.addArray (presetFolder().getSiblingFile ("Tidefold Presets").findChildFiles (juce::File::findFiles, true, "*.tidefold"));
    files.sort();
    return files;
}
bool Processor::savePreset (const juce::File& f)
{
    presetName = f.getFileNameWithoutExtension();
    f.getParentDirectory().createDirectory();
    return toXml()->writeTo (f);
}
bool Processor::loadPreset (const juce::File& f)
{
    auto xml = juce::parseXML (f);
    if (xml == nullptr || ! isOurs (*xml)) return false;
    fromXml (*xml);
    presetName = f.getFileNameWithoutExtension();
    return true;
}
void Processor::initialise() { fromXml (juce::XmlElement ("PhenomTables")); }

void Processor::loadFactoryPreset (int index)
{
    initialise();
    applySettings (factoryPresets[(size_t) index].settings);
    presetName = factoryPresets[(size_t) index].name;
}

// Settings are "param=value" and "source>param=amount" pairs, or "draw1=x y bend x y bend ...".
void Processor::applySettings (const juce::String& text)
{
    auto find = [] (const juce::String& id) { for (int p = 0; p < numParams; ++p) if (id == specs[p].id) return p; jassertfalse; return -1; };
    int slot = 0;
    for (auto item : juce::StringArray::fromTokens (text, ",", ""))
    {
        const auto key = item.upToFirstOccurrenceOf ("=", false, false).trim(), val = item.fromFirstOccurrenceOf ("=", false, false).trim();
        auto set = [this] (int p, float v) { if (p >= 0) params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v)); };
        if (key.startsWith ("draw"))
        {
            const auto t = juce::StringArray::fromTokens (val, " ", "");
            LfoPoints q;
            for (int i = 0; i + 2 < t.size(); i += 3) q.push_back ({ t[i].getFloatValue(), t[i + 1].getFloatValue(), t[i + 2].getFloatValue() });
            setLfoPoints (key.getTrailingIntValue() - 1, q);
        }
        else if (key.containsChar ('>'))
        {
            static const juce::StringArray ids { "", "env1", "env2", "env3", "lfo1", "lfo2", "lfo3", "macro1", "macro2", "macro3", "macro4", "vel", "key", "wheel", "press", "rand" };
            const int src = ids.indexOf (key.upToFirstOccurrenceOf (">", false, false)), dst = destForParam (find (key.fromFirstOccurrenceOf (">", false, false)));
            jassert (src > 0 && dst > 0 && slot < numSlots);
            const int p = mod1_src + slot++ * slotStride;
            set (p, (float) src); set (p + 1, (float) dst); set (p + 2, val.getFloatValue());
        }
        else set (find (key), val.getFloatValue());
    }
    updateTables();
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new tf::Processor(); }
