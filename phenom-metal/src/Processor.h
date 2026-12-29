#pragma once
#include "Engine.h"
#include "Wavetable.h"
#include "Link.h"

namespace pm
{
struct FactoryPreset { const char* category; const char* name; const char* riff; const char* settings; };
extern const std::vector<FactoryPreset> factoryPresets;
struct Riff { const char* name; const char* text; };        // see Processor::setRiff
extern const std::vector<Riff> riffs;

// The same plugin is built twice: as a mixer effect, and as an instrument for the Channel Rack.
class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    explicit Processor (bool instrument);
    ~Processor() override { stopTimer(); }

    const juce::String getName() const override { return instrument ? "Phenom Metal Keys" : "Phenom Metal"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { resetWanted = true; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return link.active() ? std::numeric_limits<double>::infinity() : 6; }     // while following a song the host must not put it to sleep
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Presets leave the input, key, tuning and master volume alone.
    void loadFactoryPreset (int index);
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    static juce::File presetFolder();
    static juce::File exportFolder();
    static juce::Array<juce::File> savedPresets();
    juce::String presetName;
    int badSettings = 0;                // preset text that made no sense, for the tests

    void setRiff (const char* text);
    void randomRiff();
    void toggleNote (int note);
    int mask() const;

    bool saveTake (const juce::File&, juce::String& error);     // the last bars that were heard
    bool saveWavetable (const juce::File&);                     // the current tone as single waves
    Wavetable::Ptr makeWavetable() const;
    bool shareWavetable();                                      // hands it straight to Phenom Tables
    juce::String takeMessage() { auto m = message; message = {}; return m; }
    void say (const juce::String& m) { message = m; }

    float value (int p) const { return raw[p]->load(); }
    juce::RangedAudioParameter& param (int p) const { return *params[p]; }
    void setValue (int p, float v);

    const bool instrument; bool wantsRiffNames = true;
    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboard;
    phenom::Link link { *this, instrument ? phenom::kindMetalKeys : phenom::kindMetal };
    Engine engine;

    std::atomic<float> inPeak { 0 }, peak { 0 }; std::atomic<bool> hostPlaying { false };
    static constexpr int scopeSize = 4096; std::atomic<float> scopeIn[scopeSize], scopeOut[scopeSize]; std::atomic<int> scopeAt { 0 };

private:
    void timerCallback() override { matchDelay(); }
    void matchDelay();
    std::unique_ptr<juce::XmlElement> toXml (bool everything);
    void fromXml (const juce::XmlElement&, bool everything);
    void applySettings (const juce::String&);
    static bool isSound (int param);
    void set (int p, float v) { params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v)); }

    juce::RangedAudioParameter* params[numParams]; std::atomic<float>* raw[numParams]; float v[numParams] {}; bool fresh = true;
    std::atomic<bool> resetWanted { false }; std::atomic<int> delayWanted { 0 }; double hostRate = 44100, bpm = 120, barBeats = 4;
    std::vector<float> kept[2]; std::atomic<juce::int64> taken { 0 }; juce::String message;
};
}
