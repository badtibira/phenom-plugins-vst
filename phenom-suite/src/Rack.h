#pragma once
// Runs the installed Phenom plugins inside this one.
#include <juce_audio_processors/juce_audio_processors.h>
#include "Link.h"

namespace ps
{
// Saved by number: only append.
enum Slot { slChords, slLayers, slTables, slVoice, slKeys, slMetal, numSlots };
struct SlotInfo { const char* name; const char* id; int kind; juce::uint32 colour; };
extern const SlotInfo slots[numSlots];
enum Route { toMix, toVoice, toMetal, numRoutes };

// Hands the host's song position to the plugins inside. It is a copy, so it stays valid whatever the host does.
struct Head : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> now; juce::Optional<PositionInfo> getPosition() const override { return now; }
    void take (juce::AudioPlayHead* host) { now = host != nullptr ? host->getPosition() : juce::Optional<PositionInfo>(); start = now; }
    void moveTo (double seconds)        // later in the same block
    {
        now = start; if (! now || ! now->getIsPlaying()) return;
        if (auto q = now->getPpqPosition()) if (auto b = now->getBpm()) now->setPpqPosition (*q + seconds * *b / 60);
        if (auto t = now->getTimeInSeconds()) now->setTimeInSeconds (*t + seconds);
    }
private:
    juce::Optional<PositionInfo> start;
};

class Rack : private juce::AudioProcessorListener
{
public:
    Rack();
    ~Rack() override;

    static juce::File folder();                                 // where the plugins are installed
    void load (double rate, int block, Head&);                  // message thread
    void prepare (double rate, int block);
    juce::AudioPluginInstance* plugin (int slot) const { return plugins[slot].get(); }
    juce::String problem (int slot) const { return problems[slot]; }
    int member (int slot, const phenom::Link&) const;           // this slot's place in the link, or -1
    const int group;

    // The knob that was moved last inside any plugin, for assigning it to a macro.
    struct Touch { int slot = -1, param = -1; }; std::atomic<int> touched { -1 };
    Touch lastTouch() const { const int t = touched; return t < 0 ? Touch() : Touch { t >> 16, t & 0xffff }; }
    juce::AudioProcessorParameter* param (Touch) const;

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override;
    juce::VST3PluginFormat format; std::unique_ptr<juce::AudioPluginInstance> plugins[numSlots]; juce::String problems[numSlots];
};
}
