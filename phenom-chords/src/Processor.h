#pragma once
#include "Sampler.h"
#include "Effects.h"
#include "Link.h"
#include <atomic>
#include <functional>

namespace pc
{
class Processor : public juce::AudioProcessor, private juce::Thread
{
public:
    Processor();
    ~Processor() override;

    const juce::String getName() const override { return "Phenom Chords"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { resetWanted = true; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 6; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Song"; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // The song. Read and change it from the window's thread only.
    const Song& song() const { return now; }
    void change (const std::function<void (Song&, Rng&)>&);     // one revision that undo can take back
    void tweak (const std::function<void (Song&)>&);            // a small setting: no undo step of its own
    void undo(); void redo();
    bool canUndo() const { return ! past.empty(); } bool canRedo() const { return ! future.empty(); }
    struct Version { juce::String name; Song song; };
    std::vector<Version> versions;                              // the ones you chose to keep
    void keepVersion(); void openVersion (int); void removeVersion (int);
    int edits = 0;                                              // goes up with every change

    void setSound (int part, SoundRef);
    void stepSound (int part, int direction);
    juce::String soundName (int part) const { return now.sounds[part].name; }
    juce::String soundError (int part) const;
    bool loading (int part) const;
    void loadSoundsNow();
    juce::SharedResourcePointer<Library> library;

    bool toggleNote (int pc);                                   // your notes, from the window
    std::atomic<bool> listening { false };                      // notes played in are added to the selection
    void collectHeard();                                        // called by the window: takes in what was played
    bool readNotesFrom (const juce::File& midi);                // selects the notes used in a MIDI file

    juce::MidiFile midi (int part, int section) const;          // section: position in the song, or -1 for all of it
    static juce::File dragFolder() { return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Phenom Chords"); }
    juce::File writeMidi (int part, int section) const;         // to a temporary file for dragging

    std::atomic<int> focus { pChords };                         // the part your keyboard plays
    std::atomic<bool> playing { false };                        // the window's own play button
    std::atomic<int> loopSection { -1 };                        // position in the song that repeats, or -1
    void restart() { rewind = true; }
    void audition (const Chord&);                               // plays one chord now

    float value (int p) const { return raw[p]->load(); }
    void setValue (int p, float v) { params[p]->beginChangeGesture(); params[p]->setValueNotifyingHost (params[p]->convertTo0to1 (v)); params[p]->endChangeGesture(); }
    juce::AudioProcessorValueTreeState state;
    phenom::Link link { *this, phenom::kindChords };            // lets the other Phenom plugins play this song

    std::atomic<double> livePosition { -1 }, liveBpm { 120 };   // beats into the song, or -1 when stopped
    std::atomic<float> peak { 0 };
    std::atomic<bool> hostPlaying { false };

private:
    void run() override;
    void loadSounds();
    void rebuild();                                             // compiles the song and hands it to the audio thread
    void push();
    void share (const Sequence&);
    void emit (juce::MidiBuffer&, const juce::MidiMessage&, int at);
    void playSong (int n, juce::MidiBuffer& out, int offset);
    void stopSong (juce::MidiBuffer& out, int offset);
    void start (const Note&, double left, juce::MidiBuffer& out, int at);
    void updateParts();
    juce::RangedAudioParameter* params[numParams] {}; std::atomic<float>* raw[numParams] {};

    Song now; std::vector<Song> past, future; Rng random; juce::CriticalSection songLock;

    // Handed across to the audio thread
    juce::SpinLock handover; Sequence::Ptr waiting, current; bool fresh = false;
    double sectionStart[65] {}; int sections = 0; double nextStart[65] {}; int nextSections = 0;
    std::vector<Note> auditionNotes; std::atomic<bool> auditionReady { false };
    struct Off { int channel, note; double left; }; std::vector<Off> offs;       // notes sent out as MIDI
    std::atomic<bool> rewind { false }, resetWanted { false }; std::atomic<int> heard { 0 };
    int taken = 0;                                              // parts that other plugins play instead
    double songBeat = 0, bpm = 120; bool running = false, jumped = true; int loopWas = -1, focusHeld[128];
    juce::MidiBuffer sent;

    struct Slot { SoundRef built; Sound::Ptr sound; juce::String error; bool ready = false; }; Slot slots[numParts];
    mutable juce::CriticalSection slotLock; juce::CriticalSection loadLock; juce::SpinLock soundLock; Sound::Ptr live[numParts];
    struct Retired { Sound::Ptr sound; juce::int64 at; }; std::vector<Retired> retired; std::atomic<juce::int64> processed { 0 };

    Sampler sampler; Effects effects; juce::AudioBuffer<float> sends { 4, Sampler::maxBlock };
};
}
