#pragma once
#include "Rack.h"
#include "Update.h"
#include <deque>

namespace ps
{
// Settings of each slot. Ids are saved in projects: only append.
enum { a_on, a_level, a_pan, a_mute, a_solo, a_keys, a_route, slotParams };
constexpr int numMacros = 8;
enum { macro1 = slotParams * numSlots, master = macro1 + numMacros, in_level, in_route, numParams };
inline int sp (int slot, int p) { return slot * slotParams + p; }
inline float gainOf (float level) { return level * level * 1.5625f; }      // 0.8 is unity

// A ready-made setup: a song type, and who plays what with which sound.
struct Setup { const char* name; const char* about; const char* song; struct Use { int part; const char* preset; float level; int route; } use[numSlots]; };
extern const std::vector<Setup> setups;

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    explicit Processor (bool instrument);
    ~Processor() override;

    const juce::String getName() const override { return instrument ? "Phenom Suite" : "Phenom Suite FX"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }      // a song may start at any moment, so it must never be put to sleep
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Suite"; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    const bool instrument;
    juce::AudioProcessorValueTreeState state;
    std::unique_ptr<phenom::Link> link;                         // made together with the rack, in its group
    std::unique_ptr<Rack> rack;                                 // the plugins inside; null until first needed
    bool wake();                                                // loads them. Message thread; true when they are there
    std::vector<phenom::Link::Peer> team;                       // the plugins inside, as the link sees them; refreshed a few times a second
    const phenom::Link::Peer* peer (int slot) const;

    void apply (const Setup&);
    void tell (int slot, const juce::String& command) { orders.push_back ({ slot, command }); }
    void give (int slot, int part);                             // who plays what
    void shareOut();

    struct Macro { Rack::Touch to; juce::String name; };
    Macro macros[numMacros];
    void assign (int macro, Rack::Touch);

    float value (int p) const { return raw[p]->load(); }
    void setValue (int p, float v) { params[p]->beginChangeGesture(); params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v)); params[p]->endChangeGesture(); }
    juce::RangedAudioParameter& param (int p) const { return *params[p]; }
    static const juce::StringArray& ids();
    std::atomic<float> peaks[numSlots], inPeak { 0 }, peak { 0 };
    juce::SharedResourcePointer<Online> online;                 // idle until a window opens
    int page = -1;                                              // the open tab: -1 is the rack

private:
    void timerCallback() override;
    void run (juce::AudioBuffer<float>&, const juce::MidiBuffer&, int start, int n);
    void openStates();
    void matchDelay();

    juce::RangedAudioParameter* params[numParams] {}; std::atomic<float>* raw[numParams] {};
    juce::SpinLock rackLock; juce::CriticalSection loadLock; Head head; double rate = 44100; int block = 512; bool wiredNow = false, wanted = false, reopen = false, blank = true, prepared = false; juce::String missing[numSlots]; int ticks = 0;
    std::unique_ptr<juce::XmlElement> pending;                  // a project's settings, waiting for the plugins to load
    struct Order { int slot; juce::String text; }; std::deque<Order> orders;
    juce::AudioBuffer<float> work, mix, into[numSlots]; juce::MidiBuffer notes; bool hadKeys[numSlots] {}; float gains[numSlots][2] {}, inGain = 0, masterGain = 0, macroWas[numMacros];
    juce::AudioBuffer<float> late; int lateAt = 0, delay = 0;
};
}
