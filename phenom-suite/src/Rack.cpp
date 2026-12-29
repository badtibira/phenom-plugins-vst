#include "Rack.h"

namespace ps
{
const SlotInfo slots[numSlots] =
{
    { "Phenom Chords", "chords", phenom::kindChords, 0xffff7a5c }, { "Phenom Layers", "layers", phenom::kindLayers, 0xfff4b942 }, { "Phenom Tables", "tables", phenom::kindTables, 0xff52c8dc },
    { "Phenom Voice", "voice", phenom::kindVoice, 0xfff58bb0 }, { "Phenom Metal Keys", "keys", phenom::kindMetalKeys, 0xffff8a3d }, { "Phenom Metal", "metal", phenom::kindMetal, 0xffb4bec4 },
};

Rack::Rack() : group (phenom::Link::newGroup()) {}
Rack::~Rack() { for (auto& p : plugins) if (p != nullptr) { p->removeListener (this); p->setPlayHead (nullptr); } }

juce::File Rack::folder()
{
    // The plugins are installed side by side: <folder>/Phenom Suite.vst3/Contents/x86_64-win/Phenom Suite.vst3
    const auto own = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getParentDirectory().getParentDirectory().getParentDirectory();
    if (own.getChildFile ("Phenom Chords.vst3").exists()) return own;
   #if JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files\\VST3");
   #else
    return own;
   #endif
}

void Rack::load (double rate, int block, Head& head)
{
    const auto from = folder(); phenom::Link::setGroup (group);
    for (int i = 0; i < numSlots; ++i)
    {
        if (plugins[i] != nullptr) continue; const auto file = from.getChildFile (juce::String (slots[i].name) + ".vst3");
        if (! file.exists()) { problems[i] = "Not installed. Run Phenom-Plugins-Setup again."; continue; }
        juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, file.getFullPathName()); if (found.isEmpty()) { problems[i] = "Could not be opened. Run Phenom-Plugins-Setup again."; continue; }
        juce::String error; auto p = format.createInstanceFromDescription (*found[0], rate, block, error); if (p == nullptr) { problems[i] = error; continue; }
        problems[i] = {}; p->setPlayHead (&head); p->setRateAndBufferSizeDetails (rate, block); p->prepareToPlay (rate, block); p->addListener (this); plugins[i] = std::move (p);
    }
    phenom::Link::setGroup (0);
}
void Rack::prepare (double rate, int block) { for (auto& p : plugins) if (p != nullptr) { p->releaseResources(); p->setRateAndBufferSizeDetails (rate, block); p->prepareToPlay (rate, block); } }

int Rack::member (int slot, const phenom::Link& link) const { for (auto& p : link.peers()) if (p.group == group && p.kind == slots[slot].kind) return p.member; return -1; }
void Rack::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor* p, int index) { for (int i = 0; i < numSlots; ++i) if (plugins[i].get() == p) touched = i << 16 | index; }
juce::AudioProcessorParameter* Rack::param (Touch t) const
{
    if (! juce::isPositiveAndBelow (t.slot, (int) numSlots) || plugins[t.slot] == nullptr) return nullptr; auto& all = plugins[t.slot]->getParameters(); return juce::isPositiveAndBelow (t.param, all.size()) ? all[t.param] : nullptr;
}
}
