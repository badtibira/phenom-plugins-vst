#pragma once
// Phenom Link: lets the Phenom plugins in one project share a song, a key and wavetables.
// The same two files (Link.h, Link.cpp) are in every Phenom plugin. The master copy is in phenom-link/. Keep them identical:
// plugins built from different copies must agree on the memory layout, or carry a different layoutVersion.
//
// How it stays in time: Phenom Chords shares its whole song, not notes as they happen. Each follower works out from the
// host's own song position what to play, so it does not matter in which order the host runs the plugins.
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>

namespace phenom
{
enum Kind { kindTables = 1, kindLayers, kindVoice, kindChords, kindMetal, kindMetalKeys, kindSuite };
// What a follower plays. Saved in projects by number: only append.
enum Follow { followOff, followChordsRuns, followChords, followRuns, followHeld, followRoots, followBass, followMelody, followAll, numFollows };
extern const char* const followNames[numFollows];

// Parts of a shared song. The first four are the parts of Phenom Chords, in its order.
enum SharedPart { shChords, shRuns, shBass, shMelody, shHeld, shRoots, numShared };
struct SharedNote { double beat; float length; juce::uint8 note, velocity, part, unused; };       // velocity 0 to 127
struct SongInfo { double length = 4; int root = 0, scaleMask = 0xfff, usedMask = 0xfff; char keyName[32] {}; };     // usedMask: notes of the bass and the chord roots
struct Live { double beat = 0, bpm = 120, from = 0, to = 0; juce::int64 ticks = 0; int free = 0, withHost = 1; int octave[4] {}; int on[4] {}; };

struct Memory;

class Link : private juce::Timer
{
public:
    Link (juce::AudioProcessor&, Kind);
    ~Link() override;

    // --- Following the song (every plugin but Phenom Chords)
    void process (juce::MidiBuffer&, int samples);      // adds the followed part to the notes coming in. Audio thread, once per block, before anything reads the notes
    static constexpr int channel = 16;                  // followed notes arrive on this channel
    int follow() const { return part; }
    void setFollow (int);
    bool replaces() const { return replace; }           // whether Phenom Chords stops playing that part itself
    void setReplaces (bool);
    bool usesKey() const { return key; }
    void setUsesKey (bool);
    std::function<void (int root, int scaleMask, int usedMask)> onKey;      // set by plugins that have a key. Message thread
    bool active() const { return part != followOff; }

    // --- Sharing a song (Phenom Chords)
    void shareSong (const std::vector<SharedNote>&, const SongInfo&);
    void shareLive (const Live&);                       // audio thread, once per block
    int takenParts() const;                             // bits of the parts that followers play instead. Audio thread

    // --- Wavetables
    static constexpr int waveSize = 2048;
    void shareTable (int index, const juce::String& name, const std::vector<float>& frames);
    void removeTable (int index);
    juce::StringArray tables() const;                   // full names, such as "Phenom Voice: Loop 1"
    bool readTable (const juce::String& fullName, juce::uint32& version, std::vector<float>& frames) const;   // false when missing or unchanged

    // --- State, kept in the project but never in presets
    void save (juce::XmlElement&) const;
    void load (const juce::XmlElement&);

    void poll();                                        // what the timer does; tests call it directly
    juce::String title() const;                         // for the button
    bool lit() const;
    juce::PopupMenu menu();
    std::function<void (juce::PopupMenu&)> extraMenu;
    void shareOut();                                    // gives every follower in the same group a part
    struct Peer { juce::String name; int follow; bool asleep; int kind, member, group; juce::String label; };
    std::vector<Peer> peers() const;
    bool ask (const juce::String& name, int follow);    // asks one follower to play a part
    bool askMember (int member, int follow);

    // --- Phenom Suite runs the plugins in a group of its own and steers them with short commands
    static int newGroup();                              // plugins created while this group is set belong to it
    static void setGroup (int);                         // 0 when done
    int group() const { return mine; }
    bool command (int member, const juce::String&);     // false while the last command is still waiting
    std::function<void (const juce::String&)> onCommand; std::function<juce::String()> label;      // message thread
    bool songInfo (SongInfo&, bool& playsItself) const;
    // Most plugins understand "preset:<name>", "next" and "previous", and show the name of their preset.
    template <typename Plugin, typename List> void usePresets (Plugin& p, const List& list)
    {
        label = [&p] { return p.presetName; };
        onCommand = [&p, &list] (const juce::String& c)
        {
            const int n = (int) list.size(); int now = -1, want = -1; const auto name = c.startsWith ("preset:") ? c.substring (7) : p.presetName; for (int i = 0; i < n; ++i) if (name == list[(size_t) i].name) now = i;
            if (c.startsWith ("preset:")) want = now; else if (c == "next") want = (now + 1) % n; else if (c == "previous") want = now < 0 ? n - 1 : (now + n - 1) % n;
            if (want >= 0) p.loadFactoryPreset (want);
        };
    }

private:
    struct Player;
    void timerCallback() override { poll(); }
    void changed();
    void refreshSong();
    int songSlot() const;
    juce::String nameOf (int member) const;
    bool alive (int member) const;
    bool asleep (int member) const;
    std::vector<int> others() const;

    juce::AudioProcessor& owner; const int kind; juce::SharedResourcePointer<Memory> memory; int self = -1, polls = 0, mine = 0; juce::String shown;
    std::atomic<int> part { followOff }; std::atomic<bool> replace { true }, key { true }; int lead = 0, sentKey = -1;     // lead: which Phenom Chords, or 0 for the first
    std::unique_ptr<Player> player; juce::CriticalSection songLock, shareLock;
};

// The same small button and menu in every plugin.
class LinkButton : public juce::TextButton, private juce::Timer
{
public:
    explicit LinkButton (Link& l) : link (l) { onClick = [this] { show(); }; setTooltip ("Play along with your other Phenom plugins"); timerCallback(); startTimerHz (5); }
private:
    void timerCallback() override { const auto t = link.title(); if (t != getButtonText()) setButtonText (t); setToggleState (link.lit(), juce::dontSendNotification); }
    void show() { auto m = link.menu(); m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this)); }
    Link& link;
};
}
