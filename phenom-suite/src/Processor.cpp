#include "Processor.h"

namespace ps
{
using namespace phenom;
// Chords, Layers, Tables, Voice, Metal Keys, Metal. A part of -1 leaves the plugin off.
const std::vector<Setup> setups
{
    { "Neon drive", "Synthwave with a wavetable lead", "Synthwave", { { 0, "", 0.8f, toMix }, { followChordsRuns, "Analog Dusk", 0.8f, toMix }, { followMelody, "Wide Horizon", 0.9f, toMix }, { -1, "", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Nu-metal band", "Detuned guitars under a dark choir", "Metal", { { 0, "", 0.62f, toMix }, { followHeld, "Night Choir Hall", 0.58f, toMix }, { followMelody, "Razor Line", 0.86f, toMix }, { -1, "", 0.8f, toMix }, { followRoots, "Baggy Bounce", 0.6f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Late night lo-fi", "Soft keys and a small pluck", "Lo-fi", { { 0, "", 0.8f, toMix }, { followChordsRuns, "Midnight Tines", 0.82f, toMix }, { followMelody, "Paper Boat", 0.95f, toMix }, { -1, "", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Trap night", "Deep bass and cold strings", "Trap", { { 0, "", 0.76f, toMix }, { followHeld, "Cathedral Mist", 0.72f, toMix }, { followBass, "Distorted Sub", 0.78f, toMix }, { -1, "", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Big festival", "Wide plucks over a bright pad", "Future bass", { { 0, "", 0.9f, toMix }, { followHeld, "Shimmer Vault", 0.64f, toMix }, { followChordsRuns, "Festival Pluck", 0.82f, toMix }, { -1, "", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Film trailer", "Full orchestra with a wavetable underneath", "Epic", { { 0, "", 0.8f, toMix }, { followHeld, "Full Section", 0.76f, toMix }, { followBass, "Low Tide", 0.9f, toMix }, { -1, "", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Haunted machine", "Tense drones, bells and slow guitars", "Dark and tense", { { 0, "", 0.72f, toMix }, { followHeld, "Sleeping Reactor", 0.76f, toMix }, { followMelody, "Bronze Bell", 0.95f, toMix }, { -1, "", 0.8f, toMix }, { followRoots, "Grey Sky Verse", 0.62f, toMix }, { -1, "", 0.7f, toMix } } },
    { "Piano through a metal amp", "A ballad whose piano drives Phenom Metal", "Ballad", { { 0, "", 0.74f, toMix }, { followChordsRuns, "Plain Grand", 0.8f, toMetal }, { followMelody, "Glass Whistle", 0.9f, toMix }, { -1, "", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { followRoots, "Nu-Metalize", 0.64f, toMix } } },
    { "Talking synths", "Layers speaks through Phenom Voice", "Synth pop", { { 0, "", 0.78f, toMix }, { followHeld, "Vowel Weather", 0.8f, toVoice }, { followMelody, "Felt Electric", 1.0f, toMix }, { 0, "Wobble Mouth", 0.8f, toMix }, { -1, "", 0.7f, toMix }, { -1, "", 0.7f, toMix } } },
};

const juce::StringArray& Processor::ids()
{
    static const juce::StringArray all = [] { juce::StringArray s; const char* const each[] = { "on", "level", "pan", "mute", "solo", "keys", "route" }; for (auto& x : slots) for (auto* e : each) s.add (juce::String (x.id) + "_" + e); for (int i = 1; i <= numMacros; ++i) s.add ("macro" + juce::String (i)); s.addArray ({ "master", "in_level", "in_route" }); return s; }(); return all;
}
static juce::AudioProcessorValueTreeState::ParameterLayout layout (bool instrument)
{
    using namespace juce; AudioProcessorValueTreeState::ParameterLayout l; auto id = [] (int p) { return ParameterID (Processor::ids()[p], 1); }; const StringArray routes { "Mix", "Phenom Voice", "Phenom Metal" };
    const auto percent = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + "%"; }), level = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.001f ? String ("Off") : String (Decibels::gainToDecibels (gainOf (v)), 1) + " dB"; }),
               pan = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const int x = roundToInt (v * 100); return x == 0 ? String ("Center") : String (std::abs (x)) + (x < 0 ? " L" : " R"); });
    for (int i = 0; i < numSlots; ++i)
    {
        const String n = String (slots[i].name).fromFirstOccurrenceOf ("Phenom ", false, false) + " "; const bool on = i <= slTables || (! instrument && i == slVoice);
        l.add (std::make_unique<AudioParameterBool> (id (sp (i, a_on)), n + "on", on), std::make_unique<AudioParameterFloat> (id (sp (i, a_level)), n + "level", NormalisableRange<float> (0, 1), i >= slKeys ? 0.65f : 0.8f, level), std::make_unique<AudioParameterFloat> (id (sp (i, a_pan)), n + "pan", NormalisableRange<float> (-1, 1), 0.0f, pan),
               std::make_unique<AudioParameterBool> (id (sp (i, a_mute)), n + "mute", false), std::make_unique<AudioParameterBool> (id (sp (i, a_solo)), n + "solo", false), std::make_unique<AudioParameterBool> (id (sp (i, a_keys)), n + "plays your keys", i == slLayers), std::make_unique<AudioParameterChoice> (id (sp (i, a_route)), n + "goes to", routes, 0));
    }
    for (int i = 0; i < numMacros; ++i) l.add (std::make_unique<AudioParameterFloat> (id (macro1 + i), "Macro " + String (i + 1), NormalisableRange<float> (0, 1), 0.0f, percent));
    l.add (std::make_unique<AudioParameterFloat> (id (master), "Master", NormalisableRange<float> (0, 1), 0.8f, level), std::make_unique<AudioParameterFloat> (id (in_level), "Input level", NormalisableRange<float> (0, 1), 0.8f, level), std::make_unique<AudioParameterChoice> (id (in_route), "Input goes to", routes, (int) toVoice)); return l;
}

Processor::Processor (bool keys)
    : AudioProcessor (keys ? BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true) : BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)), instrument (keys), state (*this, nullptr, "PhenomSuite", layout (keys))
{
    for (int p = 0; p < numParams; ++p) { params[p] = state.getParameter (ids()[p]); raw[p] = state.getRawParameterValue (ids()[p]); }
    for (auto& x : peaks) x = 0;
    for (auto& x : macroWas) x = -1;
    startTimerHz (20);
}
Processor::~Processor() { stopTimer(); std::unique_ptr<Rack> old; { const juce::SpinLock::ScopedLockType sl (rackLock); std::swap (old, rack); } }
bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false; if (instrument) return true; const auto in = l.getMainInputChannelSet(); return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

//==============================================================================
// Hosts create a plugin briefly just to look at it, so the six inside are loaded only once sound, a project or the window needs them.
bool Processor::wake()
{
    const juce::ScopedLock ll (loadLock); if (rack != nullptr) return true;
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread()) { wanted = true; return false; }
    auto r = std::make_unique<Rack>(); r->load (rate, block, head); if (link == nullptr) { Link::setGroup (r->group); link = std::make_unique<Link> (*this, kindSuite); Link::setGroup (0); } { const juce::SpinLock::ScopedLockType sl (rackLock); std::swap (rack, r); }
    if (pending != nullptr) openStates(); else if (blank) { blank = false; apply (setups.front()); }
    matchDelay(); return true;
}
void Processor::prepareToPlay (double r, int n)
{
    const juce::ScopedLock ll (loadLock); const juce::SpinLock::ScopedLockType sl (rackLock);
    rate = r; block = juce::jmax (16, n); work.setSize (2, block); mix.setSize (2, block); for (auto& b : into) b.setSize (2, block); late.setSize (2, juce::nextPowerOfTwo ((int) (r * 0.5))); late.clear(); lateAt = 0; notes.ensureSize (4096); prepared = true;
    if (rack != nullptr) rack->prepare (rate, block); else wanted = true;
}
void Processor::reset() { const juce::SpinLock::ScopedTryLockType sl (rackLock); if (sl.isLocked() && rack != nullptr) for (int i = 0; i < numSlots; ++i) if (auto* p = rack->plugin (i)) p->reset(); late.clear(); }

const Link::Peer* Processor::peer (int slot) const { for (auto& p : team) if (p.kind == slots[slot].kind) return &p; return nullptr; }
void Processor::timerCallback()
{
    if (wanted && prepared) { wanted = false; wake(); }
    if (reopen && rack != nullptr) { const juce::ScopedLock ll (loadLock); reopen = false; openStates(); }
    if (rack == nullptr) return;
    if (++ticks % 4 == 0 || team.empty()) { team = link->peers(); team.erase (std::remove_if (team.begin(), team.end(), [this] (const Link::Peer& p) { return p.group != rack->group; }), team.end()); }
    // Orders wait their turn: each plugin takes one at a time.
    if (! orders.empty()) { const auto o = orders.front(); const auto* p = peer (o.slot); if (p == nullptr) { if (rack->plugin (o.slot) == nullptr) orders.pop_front(); } else if (o.text.startsWith ("part:") ? link->askMember (p->member, o.text.substring (5).getIntValue()) : link->command (p->member, o.text)) orders.pop_front(); }
    // A synth sent to Phenom Voice should be heard at once. A microphone waits for Hear yourself, because it can howl.
    bool wired = false; for (int i = 0; i < numSlots; ++i) wired = wired || (value (sp (i, a_on)) > 0.5f && (int) value (sp (i, a_route)) == toVoice); if (! instrument && (int) value (in_route) == toVoice) wired = false;
    if (wired != wiredNow) if (const auto* p = peer (slVoice)) if (link->command (p->member, wired ? "wired" : "unwired")) wiredNow = wired;
    matchDelay();
}
void Processor::matchDelay()
{
    int d = 0; if (rack != nullptr && value (sp (slMetal, a_on)) > 0.5f) if (auto* m = rack->plugin (slMetal)) d = m->getLatencySamples(); d = juce::jlimit (0, late.getNumSamples() > 0 ? late.getNumSamples() - block - 1 : 0, d); if (d != getLatencySamples()) setLatencySamples (d);
}

void Processor::give (int slot, int part) { tell (slot, "part:" + juce::String (part)); if (part != followOff && value (sp (slot, a_on)) < 0.5f) setValue (sp (slot, a_on), 1); }
void Processor::shareOut()
{
    // Only the plugins that are switched on take part.
    static const int first[numSlots] = { 0, followHeld, followMelody, followHeld, followRoots, followRoots }; for (int i = slLayers; i < numSlots; ++i) if (value (sp (i, a_on)) > 0.5f) tell (i, "part:" + juce::String (first[i]));
}
void Processor::apply (const Setup& s)
{
    orders.clear(); tell (slChords, "preset:" + juce::String (s.song));
    for (int i = 0; i < numSlots; ++i)
    {
        const auto& u = s.use[i]; setValue (sp (i, a_on), u.part >= 0 ? 1.0f : 0.0f); setValue (sp (i, a_route), (float) u.route); setValue (sp (i, a_level), u.level); setValue (sp (i, a_pan), 0); setValue (sp (i, a_mute), 0); setValue (sp (i, a_solo), 0);
        if (i != slChords) { tell (i, "part:" + juce::String (juce::jmax (0, u.part))); if (u.part >= 0 && juce::String (u.preset).isNotEmpty()) tell (i, "preset:" + juce::String (u.preset)); }
    }
    if (! instrument) setValue (sp (slVoice, a_on), 1);     // the microphone's way in stays open
}
void Processor::assign (int m, Rack::Touch t)
{
    auto& x = macros[m]; x.to = t; x.name = {}; macroWas[m] = -1;
    if (rack != nullptr) if (auto* p = rack->param (t)) { x.name = p->getName (40); const float now = p->getValue(); macroWas[m] = now; params[macro1 + m]->setValueNotifyingHost (now); }     // starts where the knob is, so nothing jumps
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

//==============================================================================
void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples(); const juce::SpinLock::ScopedTryLockType sl (rackLock);
    if (! sl.isLocked() || rack == nullptr || work.getNumSamples() == 0) { buffer.clear(); midi.clear(); return; }
    head.take (getPlayHead());
    for (int at = 0; at < total;) { const int n = juce::jmin (block, total - at); head.moveTo (at / rate); run (buffer, midi, at, n); at += n; }
    midi.clear(); peak = juce::jmax (peak.load(), buffer.getMagnitude (0, total));
}

void Processor::run (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int start, int n)
{
    for (int m = 0; m < numMacros; ++m)
    {
        const float x = value (macro1 + m); if (x == macroWas[m]) continue; const bool first = macroWas[m] < 0; macroWas[m] = x;
        if (! first && macros[m].to.slot >= 0) if (auto* p = rack->param (macros[m].to)) p->setValue (x);
    }
    bool on[numSlots], anySolo = false; int route[numSlots];
    for (int i = 0; i < numSlots; ++i) { on[i] = rack->plugin (i) != nullptr && value (sp (i, a_on)) > 0.5f; anySolo = anySolo || (on[i] && value (sp (i, a_solo)) > 0.5f); into[i].clear (0, n); }
    auto resolve = [&] (int from, int r) { if (r == toVoice && (from == slVoice || from == slMetal || ! on[slVoice])) return (int) toMix; if (r == toMetal && (from == slMetal || ! on[slMetal])) return (int) toMix; return r; };
    for (int i = 0; i < numSlots; ++i) route[i] = resolve (i, (int) value (sp (i, a_route)));
    // Solo follows the signal: a soloed sound is heard through the plugin it goes to, and a soloed effect keeps its sources.
    auto target = [] (int r) { return r == toVoice ? slVoice : slMetal; }; bool heard[numSlots];
    for (int i = 0; i < numSlots; ++i)
    {
        bool ok = ! anySolo; for (int k = i, guard = 0; ! ok && guard < 3; ++guard) { ok = value (sp (k, a_solo)) > 0.5f; if (route[k] == toMix) break; k = target (route[k]); }
        for (int k = 0; ! ok && k < numSlots; ++k) if (k != i && on[k] && value (sp (k, a_solo)) > 0.5f) for (int j = k; route[j] != toMix;) { j = target (route[j]); if (j == i) { ok = true; break; } }
        heard[i] = ok && on[i] && value (sp (i, a_mute)) < 0.5f;
    }
    mix.clear (0, n);

    if (! instrument)
    {
        const int channels = getTotalNumInputChannels(); const float goal = gainOf (value (in_level)); const int r = resolve (-1, (int) value (in_route)); auto& to = r == toMix ? mix : into[target (r)];
        if (channels > 0) for (int c = 0; c < 2; ++c) to.addFromWithRamp (c, 0, buffer.getReadPointer (juce::jmin (c, channels - 1), start), n, inGain, goal); inGain = goal; inPeak = juce::jmax (inPeak.load(), channels > 0 ? buffer.getMagnitude (0, start, n) * goal : 0.0f);
    }
    static const int order[] = { slChords, slLayers, slTables, slKeys, slVoice, slMetal }; juce::AudioBuffer<float> metal (into[slMetal].getArrayOfWritePointers(), 2, n);
    for (int i : order)
    {
        float goalL = 0, goalR = 0; auto& g = gains[i];
        if (! on[i]) { g[0] = g[1] = 0; hadKeys[i] = false; if (i == slMetal) metal.clear(); continue; }
        const bool keys = value (sp (i, a_keys)) > 0.5f; notes.clear(); if (hadKeys[i] && ! keys) for (int ch = 1; ch <= 15; ++ch) notes.addEvent (juce::MidiMessage::allNotesOff (ch), 0); hadKeys[i] = keys; if (keys) notes.addEvents (midi, start, n, -start);
        auto* p = rack->plugin (i); juce::AudioBuffer<float> b (into[i].getArrayOfWritePointers(), 2, n); p->setNonRealtime (isNonRealtime()); p->processBlock (b, notes);
        if (! std::isfinite (b.getSample (0, n - 1)) || ! std::isfinite (b.getSample (1, n - 1))) { b.clear(); p->reset(); }
        if (heard[i]) { const float level = gainOf (value (sp (i, a_level))), a = (value (sp (i, a_pan)) + 1) * juce::MathConstants<float>::pi / 4; goalL = level * juce::jmin (1.0f, std::cos (a) * 1.41421356f); goalR = level * juce::jmin (1.0f, std::sin (a) * 1.41421356f); }
        b.applyGainRamp (0, 0, n, g[0], goalL); b.applyGainRamp (1, 0, n, g[1], goalR); g[0] = goalL; g[1] = goalR; peaks[i] = juce::jmax (peaks[i].load(), b.getMagnitude (0, n));
        if (i == slMetal) continue;     // it is late, so it joins last
        auto& to = route[i] == toMix ? mix : into[target (route[i])]; for (int c = 0; c < 2; ++c) to.addFrom (c, 0, b, c, 0, n);
    }
    // Phenom Metal needs a moment to hear each chord. Everything else waits for it, and the host is told.
    const int d = getLatencySamples(), mask = late.getNumSamples() - 1; const float goal = gainOf (value (master));
    for (int c = 0; c < 2; ++c)
    {
        auto* line = late.getWritePointer (c); const auto* m = mix.getReadPointer (c); auto* out = buffer.getWritePointer (c, start); const auto* x = on[slMetal] ? metal.getReadPointer (c) : nullptr;
        for (int i = 0; i < n; ++i) { line[(lateAt + i) & mask] = m[i]; out[i] = line[(lateAt + i - d) & mask] + (x != nullptr ? x[i] : 0.0f); }
    }
    lateAt = (lateAt + n) & mask; buffer.applyGainRamp (start, n, masterGain, goal); masterGain = goal;
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& out)
{
    // The plugins may only be asked on the message thread, and nothing may be locked while waiting for it.
    { const juce::ScopedLock ll (loadLock); if (pending != nullptr) { copyXmlToBinary (*pending, out); return; } }
    auto* mm = juce::MessageManager::getInstance(); if (rack != nullptr && ! mm->isThisTheMessageThread()) { struct Ask { Processor& p; juce::MemoryBlock& out; } ask { *this, out }; mm->callFunctionOnMessageThread ([] (void* a) -> void* { auto& q = *static_cast<Ask*> (a); q.p.getStateInformation (q.out); return nullptr; }, &ask); return; }
    const juce::ScopedLock ll (loadLock);
    if (pending != nullptr) { copyXmlToBinary (*pending, out); return; }      // opened but not loaded yet: hand back what was given
    juce::XmlElement x ("PhenomSuite"); x.setAttribute ("version", 1); x.setAttribute ("page", page); if (blank) x.setAttribute ("blank", 1);
    auto* list = x.createNewChildElement ("Params"); for (int p = 0; p < numParams; ++p) list->setAttribute (ids()[p], (double) value (p));
    for (int m = 0; m < numMacros; ++m) if (macros[m].to.slot >= 0) { auto* e = x.createNewChildElement ("Macro"); e->setAttribute ("index", m); e->setAttribute ("plugin", slots[macros[m].to.slot].id); e->setAttribute ("param", macros[m].to.param); e->setAttribute ("name", macros[m].name); }
    for (int i = 0; i < numSlots; ++i) if (rack != nullptr)
    {
        juce::String text = missing[i]; if (auto* p = rack->plugin (i)) { juce::MemoryBlock b; p->getStateInformation (b); text = juce::Base64::toBase64 (b.getData(), b.getSize()); }
        if (text.isNotEmpty()) { auto* e = x.createNewChildElement ("Plugin"); e->setAttribute ("id", slots[i].id); e->addTextElement (text); }
    }
    copyXmlToBinary (x, out);
}
void Processor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size); if (x == nullptr || ! x->hasTagName ("PhenomSuite") || x->getIntAttribute ("blank") != 0) return;
    const juce::ScopedLock ll (loadLock); blank = false; orders.clear(); pending = std::move (x);
    if (auto* l = pending->getChildByName ("Params")) for (int p = 0; p < numParams; ++p) if (l->hasAttribute (ids()[p])) { const double v = l->getDoubleAttribute (ids()[p]); if (std::isfinite (v)) params[p]->setValueNotifyingHost (params[p]->convertTo0to1 ((float) v)); }
    page = juce::jlimit (-1, (int) numSlots - 1, pending->getIntAttribute ("page", -1));
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread()) { reopen = wanted = true; return; }
    if (rack != nullptr) openStates(); else wake();
}
void Processor::openStates()
{
    const auto x = std::move (pending); if (x == nullptr) return; for (auto& m : macros) m = {}; for (auto& m : missing) m = {};
    for (auto* e : x->getChildWithTagNameIterator ("Plugin")) for (int i = 0; i < numSlots; ++i) if (e->getStringAttribute ("id") == slots[i].id)
    {
        if (auto* p = rack->plugin (i)) { juce::MemoryOutputStream b; if (juce::Base64::convertFromBase64 (b, e->getAllSubText())) p->setStateInformation (b.getData(), (int) b.getDataSize()); }
        else missing[i] = e->getAllSubText();       // kept, so nothing is lost if the plugin is installed later
    }
    for (auto* e : x->getChildWithTagNameIterator ("Macro"))
    {
        const int m = e->getIntAttribute ("index", -1); if (! juce::isPositiveAndBelow (m, numMacros)) continue; for (int i = 0; i < numSlots; ++i) if (e->getStringAttribute ("plugin") == slots[i].id) macros[m] = { { i, e->getIntAttribute ("param", -1) }, e->getStringAttribute ("name") };
    }
    for (int m = 0; m < numMacros; ++m) macroWas[m] = value (macro1 + m);        // the plugins already hold these values
}
}
