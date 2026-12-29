#pragma once
#include "Engine.h"
#include "Effects.h"
#include "Link.h"

namespace pl
{
struct FactoryPreset { const char* category; const char* name; const char* settings; };
extern const std::vector<FactoryPreset> factoryPresets;

class Processor : public juce::AudioProcessor, private juce::Thread
{
public:
    Processor();
    ~Processor() override;

    const juce::String getName() const override { return "Phenom Layers"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { resetWanted = true; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return link.active() ? std::numeric_limits<double>::infinity() : 10; }     // while following a song the host must not put it to sleep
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

    // Instant variations. Both remember the sound they replace, so undo() can bring it back.
    void vary (float amount);           // nudges the current sound
    void invent();                      // builds a new one from scratch
    void undo();
    bool canUndo() const { return ! history.empty(); }
    void remember();

    // Sounds
    juce::SharedResourcePointer<Library> library;
    Sound::Ptr currentSound (int layer) const;      // null while it is still loading
    bool loading (int layer) const;
    bool importSample (int layer, const juce::File&, juce::String& error);
    juce::String soundName (int layer) const;
    int badSettings = 0;                // preset text that made no sense, for the tests
    void loadSoundsNow();               // waits for every layer; used for offline rendering and tests

    float value (int param) const { return raw[param]->load(); }
    juce::RangedAudioParameter& param (int p) const { return *params[p]; }
    void setValue (int p, float v);     // as a complete edit gesture
    int addModulation (int source, int dest, float amount);     // returns the slot, or -1 when full

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboard;   // the on-screen keys
    phenom::Link link { *this, phenom::kindLayers };

    // Live values for the interface
    std::atomic<float> liveMod[numDests], liveEnv[numEnvs], liveLfo[numLfos], liveOrbX { 0.5f }, liveOrbY { 0.5f }, peak { 0 };
    std::atomic<float> livePlace[numLayers];        // 0..1 through the sound, or -1
    std::atomic<int> liveStep { -1 };
    std::atomic<bool> liveVoice { false };

private:
    void run() override;
    void loadSounds();
    std::unique_ptr<juce::XmlElement> toXml();
    void fromXml (const juce::XmlElement&);
    void applySettings (const juce::String&);
    void updateShared();
    void set (int p, float v) { params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v)); }

    juce::RangedAudioParameter* params[numParams] {};
    std::atomic<float>* raw[numParams] {};
    Engine engine;
    Effects effects;
    juce::AudioBuffer<float> sends { 4, 64 };
    float fxValue[numParams] {}; bool fxFresh = true;
    std::atomic<bool> resetWanted { false };

    juce::CriticalSection loadLock, dataLock;       // never taken on the audio thread
    Sound::Ptr yours[numLayers];                    // imported samples
    std::atomic<int> builtIndex[numLayers];
    struct Retired { Sound::Ptr sound; juce::int64 at; };
    std::vector<Retired> retired;                   // so the audio thread never frees or outlives a sound
    std::atomic<juce::int64> processed { 0 };
    mutable juce::SpinLock soundLock;
    Sound::Ptr sounds[numLayers];
    std::vector<std::unique_ptr<juce::XmlElement>> history;
};
}
