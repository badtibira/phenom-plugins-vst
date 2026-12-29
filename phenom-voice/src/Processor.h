#pragma once
#include "Voice.h"
#include "Looper.h"
#include "Synth.h"
#include "Effects.h"
#include "Link.h"

namespace pv
{
struct FactoryPreset { const char* category; const char* name; const char* settings; };
extern const std::vector<FactoryPreset> factoryPresets;

class Processor : public juce::AudioProcessor, private juce::Thread, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    Processor();
    ~Processor() override;

    const juce::String getName() const override { return "Phenom Voice"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { resetWanted = true; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto in = l.getMainInputChannelSet(); return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
    }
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

    // Presets change the sound only. Loops, recording settings and the key stay as they are.
    void loadFactoryPreset (int index);
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    static juce::File presetFolder();
    static juce::File exportFolder();
    static juce::Array<juce::File> savedPresets();
    juce::String presetName { "Clean Voice" };
    int badSettings = 0;                // preset text that made no sense, for the tests

    // Loops
    Looper looper;
    void clearLoop (int k) { wantClear[k] = true; }
    void undoLoop (int k) { wantUndo[k] = true; }
    bool importLoop (int k, const juce::File&, juce::String& error);
    bool exportLoop (int k, const juce::File&);
    std::atomic<float> loopNote[numLoops];      // the middle pitch of each loop, or 0
    juce::CriticalSection dataLock;             // held while loop storage is replaced; never taken on the audio thread
    double loopRate() const { return looper.sr; }

    // Wavetables, one for each loop
    Wavetable::Ptr currentTable() const;
    bool tableIsStarter() const { const juce::SpinLock::ScopedLockType tl (tableLock); return tables[(int) value (tab_src)] == nullptr; }
    void buildTables();                         // brings all tables up to date now

    // Key and notes
    int mask() const;
    void toggleNote (int note);

    // Measures how late the microphone arrives, by playing clicks and listening for them.
    void measure() { if (measureState == 0) measureState = 1; }
    bool measuring() const { return measureState != 0; }
    juce::String takeMessage() { const juce::ScopedLock sl (messageLock); auto m = message; message = {}; return m; }
    void say (const juce::String& m) { const juce::ScopedLock sl (messageLock); message = m; }

    float value (int param) const { return raw[param]->load(); }
    juce::RangedAudioParameter& param (int p) const { return *params[p]; }
    void setValue (int p, float v);
    int addModulation (int source, int dest, float amount);     // returns the slot, or -1 when full

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboard;           // the on-screen keys
    phenom::Link link { *this, phenom::kindVoice };

    // Live values for the interface
    std::atomic<float> liveMod[numDests], liveLfo[numLfos], livePlace { -1 }, liveHz { 0 }, inPeak { 0 }, peak { 0 };
    std::atomic<bool> hostPlaying { false };
    static constexpr int scopeSize = 256; std::atomic<float> scope[scopeSize]; std::atomic<int> scopeAt { 0 };     // recent loudness of the input

private:
    void run() override;
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override;
    void finishMeasuring();
    std::unique_ptr<juce::XmlElement> toXml (bool everything);
    void fromXml (const juce::XmlElement&, bool everything);
    void applySettings (const juce::String&);
    static bool isSound (int param);            // whether presets may change it
    void set (int p, float v) { params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v)); }
    void chunk (const float* in, float* l, float* r, int n);
    Settings voiceSettings (bool on, float shift) const;

    juce::RangedAudioParameter* params[numParams] {};
    std::atomic<float>* raw[numParams] {};
    float v[numParams] {}; bool fresh = true;   // the current, modulated values
    Chain live, loopChain[numLoops]; bool chained[numLoops] {}; float duck[numLoops] {}; int prime[numLoops] {};
    Vocoder vocoder; Synth synth; Effects effects;
    std::atomic<bool> wired { false }; double lfoAt[numLfos] {}; float lfoNow[numLfos] {}, follow = 0, followHz = 0, hearNow = 0, gainNow = 1, energy[2] {}, vocodeNow = 0, tone = 0; double bpm = 120; int toneFor = 0;
    float scopeMax = 0; int scopeCount = 0;
    std::atomic<bool> resetWanted { false }, wantClear[numLoops], wantUndo[numLoops], howling { false }; std::atomic<int> wantPress[numLoops]; bool recDown[numLoops] {};
    std::atomic<int> measureState { 0 };        // 0 idle, 1 asked for, 2 running, 3 heard everything
    std::vector<float> heard; int heardAt = 0; juce::CriticalSection messageLock; juce::String message;

    juce::SpinLock engineLock;                  // the audio thread only ever tries it
    juce::AudioBuffer<float> input { 1, 64 };

    struct Built { int version = -1, style = -1; float from = -1, to = -1; VoiceTrack track; std::vector<float> audio; } built[numLoops];
    juce::CriticalSection buildLock;
    struct Retired { Wavetable::Ptr table; juce::int64 at; }; std::vector<Retired> retired; std::atomic<juce::int64> processed { 0 };
    mutable juce::SpinLock tableLock; Wavetable::Ptr tables[numLoops], starter; const Wavetable* playing = nullptr;
    struct Saved { int version = -1; juce::String text; } saved[numLoops];
};
}
