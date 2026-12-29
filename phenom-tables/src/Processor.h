#pragma once
#include "Engine.h"
#include "Effects.h"
#include "Link.h"

namespace tf
{
struct LfoPoint { float x, y, bend; };      // x 0..1, y -1..1; bend curves the line to the next point
using LfoPoints = std::vector<LfoPoint>;

struct FactoryPreset { const char* category; const char* name; const char* settings; };
extern const std::vector<FactoryPreset> factoryPresets;

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    const juce::String getName() const override { return "Phenom Tables"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); effects.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return link.active() ? std::numeric_limits<double>::infinity() : 8; }     // while following a song the host must not put it to sleep
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Presets
    void loadFactoryPreset (int index);
    void initialise();
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    static juce::File presetFolder();
    static juce::Array<juce::File> savedPresets();
    juce::String presetName { "Init" };

    // Drawn LFO shapes and imported tables, which are not host parameters
    LfoPoints lfoPoints (int index) const;
    void setLfoPoints (int index, LfoPoints);
    bool importTable (int osc, const juce::File&, juce::String& error);
    Wavetable::Ptr currentTable (int osc) const;
    // A wavetable that another Phenom plugin shares. It keeps following that plugin until another table is chosen.
    bool useShared (int osc, const juce::String& name);
    juce::String sharedName (int osc) const { const juce::ScopedLock sl (dataLock); return (int) value (a_table + osc * oscStride) == importedTable ? shared[osc].name : juce::String(); }
    void followShared();

    float value (int param) const { return raw[param]->load(); }
    juce::RangedAudioParameter& param (int p) const { return *params[p]; }
    void setValue (int p, float v);         // as a complete edit gesture
    int addModulation (int source, int dest, float amount);     // returns the slot, or -1 when full

    juce::AudioProcessorValueTreeState state;
    phenom::Link link { *this, phenom::kindTables };

    // Live values for the interface
    std::atomic<float> liveMod[numDests], liveEnv[numEnvs], liveLfo[numLfos], peak { 0 }, liveMotion { -1 };
    std::atomic<bool> liveVoice { false };

private:
    void timerCallback() override { updateTables(); if (++ticks % 8 == 0) followShared(); }
    void updateTables();
    std::unique_ptr<juce::XmlElement> toXml();
    void fromXml (const juce::XmlElement&);
    void applySettings (const juce::String&);
    void updateShared();

    juce::RangedAudioParameter* params[numParams] {};
    std::atomic<float>* raw[numParams] {};
    Engine engine;
    Effects effects;
    float fxValue[numParams] {}; bool fxFresh = true;

    juce::SharedResourcePointer<TableCache> cache;
    juce::CriticalSection dataLock;             // guards everything below, never taken on the audio thread
    LfoPoints points[numLfos];
    Wavetable::Ptr imported[2];
    struct Shared { juce::String name; juce::uint32 version = 0; } shared[2]; int ticks = 0;
    int builtIndex[2] { -1, -1 };
    juce::ReferenceCountedArray<Wavetable> keepAlive;   // so the audio thread never frees a table

    mutable juce::SpinLock tableLock;
    Wavetable::Ptr tables[2], playing[2];
    DrawnLfo drawn[numLfos];
};
}
