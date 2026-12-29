#include "Widgets.h"
#include <BinaryData.h>

namespace pm
{
using juce::Rectangle; using Comp = juce::Component;
static void addAll (Comp& parent, std::initializer_list<Comp*> list) { for (auto* c : list) parent.addAndMakeVisible (c); }
static void frame (juce::Graphics& g, Rectangle<float> r) { r = r.reduced (0.5f); g.setColour (colour::panel); g.fillRoundedRectangle (r, 5); g.setColour (colour::line); g.drawRoundedRectangle (r, 5, 1); }
static juce::File newFile (const juce::String& name) { return Processor::exportFolder().getNonexistentChildFile (name, ".wav", true); }

struct Group : Comp     // a titled panel of knobs
{
    Group (Processor& p, juce::String t) : proc (p), name (std::move (t)) {}
    Knob& add (int param, const char* label, int x, int y, juce::Colour c, const char* tip, int w = 60) { auto* k = knobs.add (new Knob (proc, param, label, c)); addAndMakeVisible (k); k->setBounds (x, y, w, 74); k->setTooltip (tip); return *k; }
    void paint (juce::Graphics& g) override { frame (g, getLocalBounds().toFloat()); g.setColour (colour::ink); g.setFont (font (16, true)); g.drawText (name, 12, 7, 120, 24, juce::Justification::centredLeft, false); }
    Processor& proc; juce::String name; juce::OwnedArray<Knob> knobs;
};

struct ChordPanel : Group
{
    explicit ChordPanel (Processor& p) : Group (p, "Chords"), type (p, chord, "The chord built on every note"), tune (p, tuning, "The guitar's tuning. Lower is heavier.")
    {
        addAll (*this, { &type, &tune }); type.setBounds (76, 8, 140, 24); tune.setBounds (222, 8, 104, 24); const auto c = colour::rust; int x = 8;
        add (chords, "Level", x, 40, c, "How loud the guitars are"); add (mute, "Palm mute", x += 64, 40, c, "How short and thick the chugs are"); add (ring, "Ring", x += 64, 40, c, "How long open chords last"); add (pick, "Pick", x += 64, 40, c, "From a soft thumb to a hard pick"); add (strum, "Strum", x += 64, 40, c, "The time between one string and the next"); add (creep, "Creep", x += 64, 40, c, "Adds high clashing notes on top");
    }
    Choice type, tune;
};
struct WavePanel : Group
{
    explicit WavePanel (Processor& p) : Group (p, "Wave")
    {
        const auto c = colour::sea; const char* tip = p.instrument ? "How loud the raw metal wave is" : "How loud your own sound is after it goes through the amp"; int x = 8; add (wave, "Level", x, 40, c, tip); add (wave_oct, "Octave", x += 62, 40, c, "Moves the wave down for weight or up for bite"); add (wave_fifth, "Fifth", x += 62, 40, c, "Adds the second note of the chord to the wave"); add (wave_rip, "Rip", x += 62, 40, c, "Folds the wave over itself until it tears");
    }
    void paint (juce::Graphics& g) override { Group::paint (g); g.setColour (colour::soft); g.setFont (font (13.5f)); g.drawText (proc.instrument ? "a raw wave under the chords" : "your own sound, metalized", 62, 7, getWidth() - 74, 24, juce::Justification::centredRight, false); }
};
struct LowPanel : Group
{
    explicit LowPanel (Processor& p) : Group (p, "Bass") { add (bass, "Level", 8, 40, colour::moss, "A bass guitar that follows the chords"); add (grit, "Grit", 70, 40, colour::moss, "Distortion on the bass"); }
};
struct AmpPanel : Group
{
    explicit AmpPanel (Processor& p) : Group (p, "Amp"), model (p, amp, "The kind of amp"), box (p, cab, "The speaker cabinet")
    {
        addAll (*this, { &model, &box }); model.setBounds (56, 8, 112, 24); box.setBounds (174, 8, 130, 24); const auto c = colour::rust; int x = 14;
        add (gain, "Gain", x, 40, c, "How hard the amp is driven"); add (tight, "Tight", x += 79, 40, c, "Trims the low end before the distortion, for sharper chugs"); add (gate, "Gate", x += 79, 40, c, "Cuts to silence between hits"); add (low, "Low", x += 79, 40, c, "Bass after the distortion"); add (mid, "Mid", x += 79, 40, c, "Turn down for the scooped sound"); add (high, "High", x += 79, 40, c, "Treble"); add (wide, "Wide", x += 79, 40, c, "Spreads the two guitars left and right");
    }
    Choice model, box;
};
struct SpacePanel : Group
{
    explicit SpacePanel (Processor& p) : Group (p, "Effects"), wahSpeed (p, wah_div, "Wah speed"), echo (p, dly_div, "Echo time")
    {
        addAll (*this, { &wahSpeed, &echo }); wahSpeed.setBounds (76, 8, 70, 24); echo.setBounds (310, 8, 72, 24); const auto c = colour::sea; int x = 8;
        add (wah, "Wah", x, 40, c, "A wah pedal rocking in time with the song"); add (flange, "Flange", x += 78, 40, c, "A slow jet sweep"); add (radio, "Radio", x += 78, 40, c, "Squeezes everything into a small speaker, for intros"); add (dly_mix, "Echo", x += 96, 40, c, "Echo"); add (dly_fb, "Repeats", x += 78, 40, c, "How long the echo goes on"); add (rev_mix, "Reverb", x += 92, 40, c, "Reverb"); add (rev_size, "Size", x += 78, 40, c, "Size of the room");
    }
    void paint (juce::Graphics& g) override { Group::paint (g); g.setColour (colour::soft); g.setFont (font (13.5f)); g.drawText ("Echo", 266, 8, 38, 24, juce::Justification::centredRight, false); }
    Choice wahSpeed, echo;
};

struct RiffPanel : Comp
{
    explicit RiffPanel (Processor& p) : proc (p), speed (p, rate, "How long each step is"), count (p, steps, "Steps", colour::rust), grid (p)
    {
        static const char* const how[] = { "Follow", "Riff while I play", "Riff always" }; static const char* const tips[] = { "Your own sound sets the rhythm. Every hit becomes a chord.", "The riff below plays while there is sound or a key is held, on your notes.", "The riff plays the whole time the song runs." };
        for (int i = 0; i < 3; ++i) { auto* b = modes.add (new juce::TextButton (how[i])); addAndMakeVisible (b); b->setTooltip (tips[i]); b->setConnectedEdges ((i ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0)); b->onClick = [this, i] { proc.setValue (rhythm, (float) i); }; }
        for (int i = 0; i < numHits; ++i) { auto* b = brushes.add (new Brush (*this, i)); addAndMakeVisible (b); }
        addAll (*this, { &speed, &count, &grid, &pick, &shuffle }); pick.setTextWhenNothingSelected ("Choose a riff"); int id = 1; for (auto& r : riffs) pick.addItem (r.name, id++); pick.onChange = [this] { const int k = pick.getSelectedId(); if (k > 0) { proc.setRiff (riffs[(size_t) k - 1].text); wake(); pick.setSelectedId (0, juce::dontSendNotification); } };
        shuffle.onClick = [this] { proc.randomRiff(); wake(); }; shuffle.setTooltip ("Writes a new riff at random"); grid.setTooltip ("Click to paint. Drag a number up or down to move that step's note, in semitones."); pick.setTooltip ("Ready-made riffs");
    }
    void wake() { if ((int) proc.value (rhythm) == rhythmFollow) proc.setValue (rhythm, rhythmRiff); }      // choosing a riff means wanting to hear it
    struct Brush : juce::Button
    {
        Brush (RiffPanel& p, int h) : Button (choicesFor (s1_hit)[h]), panel (p), hit (h) { static const char* const tips[] = { "Silence", "A short palm-muted hit", "A ringing chord", "Lets the step before ring on", "A screaming pinched harmonic", "A muted click with no note", "A DJ scratch of what was just played" }; setTooltip (tips[h]); onClick = [this] { panel.grid.brush = hit; panel.repaint(); }; }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const bool on = panel.grid.brush == hit; const auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (on ? colour::screen : over ? colour::raised.brighter (0.4f) : colour::raised); g.fillRoundedRectangle (r, 3); g.setColour (on ? colour::screen : colour::line); g.drawRoundedRectangle (r, 3, 1);
            RiffGrid::glyph (g, hit, Rectangle<float> (8, 5, 16, r.getHeight() - 9), on ? RiffGrid::colourOf (hit) : colour::ink); g.setColour (on ? colour::bone : colour::ink); g.setFont (font (14)); g.drawText (getButtonText(), 30, 0, getWidth() - 32, getHeight(), juce::Justification::centredLeft, false);
        }
        RiffPanel& panel; const int hit;
    };
    void tick() { grid.tick(); const int m = (int) proc.value (rhythm); for (int i = 0; i < 3; ++i) modes[i]->setToggleState (i == m, juce::dontSendNotification); if (m != seen) { seen = m; repaint(); } }
    void paint (juce::Graphics& g) override { frame (g, getLocalBounds().toFloat()); g.setColour (colour::ink); g.setFont (font (16, true)); g.drawText ("Riff", 12, 9, 50, 26, juce::Justification::centredLeft, false); }
    void resized() override
    {
        modes[0]->setBounds (54, 9, 74, 26); modes[1]->setBounds (128, 9, 126, 26); modes[2]->setBounds (254, 9, 92, 26); pick.setBounds (360, 9, 146, 26); shuffle.setBounds (512, 9, 72, 26);
        for (int i = 0; i < numHits; ++i) brushes[i]->setBounds (612 + i * 80, 9, 77, 26); grid.setBounds (12, 44, getWidth() - 110, getHeight() - 56); speed.setBounds (getWidth() - 86, 46, 74, 26); count.setBounds (getWidth() - 82, 84, 66, 74);
    }
    Processor& proc; int seen = -1; Choice speed; Knob count; RiffGrid grid; juce::ComboBox pick; juce::TextButton shuffle { "Random" }; juce::OwnedArray<juce::TextButton> modes; juce::OwnedArray<Brush> brushes;
};

struct Meter : Comp
{
    explicit Meter (Processor& p) : proc (p) {}
    void tick() { const float now = juce::jmax (proc.peak.exchange (0), level * 0.86f); if (std::abs (now - level) > 0.0005f) { level = now; repaint(); } }
    void paint (juce::Graphics& g) override { const auto r = getLocalBounds().toFloat(); screen (g, r); const float n = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level) + 48) / 48); g.setColour (colour::ember); g.fillRect (r.reduced (2).withTop (r.getBottom() - 2 - (r.getHeight() - 4) * n)); }
    Processor& proc; float level = 0;
};
struct Keys : juce::MidiKeyboardComponent
{
    explicit Keys (Processor& p) : MidiKeyboardComponent (p.keyboard, horizontalKeyboard)
    {
        setAvailableRange (36, 84); setOctaveForMiddleC (5); setWantsKeyboardFocus (false); setScrollButtonsVisible (false); setBlackNoteLengthProportion (0.6f); setVelocity (0.9f, true); setTitle ("Keyboard");
        setColour (whiteNoteColourId, colour::bone); setColour (blackNoteColourId, colour::ink); setColour (keySeparatorLineColourId, colour::soft); setColour (keyDownOverlayColourId, colour::ember); setColour (mouseOverKeyOverlayColourId, colour::ember.withAlpha (0.35f)); setColour (textLabelColourId, colour::soft); setColour (shadowColourId, juce::Colours::transparentBlack);
    }
    void resized() override { setKeyWidth ((float) getWidth() / 29.0f); MidiKeyboardComponent::resized(); }
};

//==============================================================================
struct Panel : Comp
{
    static constexpr int W = 1200, H = 800;
    explicit Panel (Processor& p) : proc (p), goes (p, false), comes (p, true), neck (p), riff (p), chordsPanel (p), wavePanel (p), low (p), ampPanel (p), space (p), meter (p), keys (p), key1 (p, key, "Key"), scale1 (p, scale, "Scale. Chords stay on its notes."), length (p, pm::take, "How much to keep"), notes (p), liveNow (p, live, "Live"),
        input (p, in_gain, "Input", colour::ice), original (p, dry, "Original", colour::ice), out (p, master, "Master", colour::ember), catching (p, sens, "Catch", colour::ice),
        riffOut ("Drag riff out", [this] { auto f = newFile ("Metal Riff"); juce::String e; if (proc.saveTake (f, e)) return f; proc.say (e); return juce::File(); }), waveOut ("Drag wavetable out", [this] { auto f = newFile ("Metal Wavetable"); if (proc.saveWavetable (f)) return f; proc.say ("The wavetable could not be written."); return juce::File(); })
    {
        setOpaque (true); addAll (*this, { &goes, &comes, &neck, &riff, &chordsPanel, &wavePanel, &low, &ampPanel, &space, &meter, &keys, &key1, &scale1, &length, &notes, &out, &riffOut, &waveOut, &prev, &preset, &next, &save, &linked }); if (! p.instrument) addAll (*this, { &input, &original, &catching, &liveNow });
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; preset.onClick = [this] { menu(); }; save.onClick = [this] { keep(); }; preset.setTooltip ("Choose a sound");
        input.setTooltip ("Level of the sound coming in"); original.setTooltip ("Mixes your untouched sound back in"); catching.setTooltip ("How easily quiet hits are noticed. Turn down if it plays too many chords."); liveNow.setTooltip ("Turn on while playing or singing live. It answers at once, but may slide into the right note. Turn off for songs that are already recorded: FL Studio then lines everything up.");
        riffOut.setTooltip ("Drag the last bars you heard into the playlist as audio"); waveOut.setTooltip ("Drag this tone into Phenom Tables, Serum or any wavetable synth");
        for (auto* k : { &input, &original, &catching, &out }) k->onDark = true; liveNow.onDark = true;
        prev.setBounds (374, 22, 24, 28); preset.setBounds (401, 22, 186, 28); next.setBounds (590, 22, 24, 28); save.setBounds (620, 22, 48, 28); linked.setBounds (674, 22, 102, 28);
        p.link.extraMenu = [this] (juce::PopupMenu& m) { m.addItem ("Send this tone to Phenom Tables", [this] { proc.say (proc.shareWavetable() ? "Sent. Pick it in Phenom Tables' wave menu." : "The tone could not be sent."); }); }; liveNow.setBounds (782, 24, 60, 24); input.setBounds (858, 4, 60, 64); catching.setBounds (922, 4, 60, 64); original.setBounds (986, 4, 60, 64); out.setBounds (1096, 4, 60, 64); meter.setBounds (1174, 10, 12, 52);
        goes.setBounds (12, 74, 330, 136); goes.setVisible (! p.instrument); neck.setBounds (p.instrument ? 12 : 350, 74, p.instrument ? 838 : 500, 136); comes.setBounds (858, 74, 330, 136); riff.setBounds (12, 218, 1176, 176);
        chordsPanel.setBounds (12, 402, 400, 122); wavePanel.setBounds (420, 402, 264, 122); low.setBounds (692, 402, 140, 122); ampPanel.setBounds (12, 532, 566, 122); space.setBounds (586, 532, 602, 122);
        key1.setBounds (12, 662, 62, 28); scale1.setBounds (80, 662, 146, 28); notes.setBounds (234, 662, 954, 28); keys.setBounds (12, 698, 1176, 90);
        length.setBounds (852, 440, 92, 28); riffOut.setBounds (952, 440, 222, 28); waveOut.setBounds (952, 478, 222, 28);
        for (auto l : { std::make_pair (BinaryData::logo_160_png, BinaryData::logo_160_pngSize), std::make_pair (BinaryData::logo_320_png, BinaryData::logo_320_pngSize), std::make_pair (BinaryData::logo_640_png, BinaryData::logo_640_pngSize) }) logo.push_back (juce::ImageCache::getFromMemory (l.first, l.second));
    }
    ~Panel() override { proc.link.extraMenu = nullptr; }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (colour::chassis); g.setColour (colour::ink); g.fillRect (0, 0, W, 66 + 2); const float need = 112 * g.getInternalContext().getPhysicalPixelScaleFactor(); const juce::Image* im = &logo.back(); for (auto& l : logo) if ((float) l.getWidth() >= need) { im = &l; break; }
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (*im, Rectangle<float> (12, 4, 112, 60), juce::RectanglePlacement::centred); g.setColour (colour::bone); g.setFont (font (28, true)); g.drawText (proc.getName(), 138, 15, 250, 40, juce::Justification::centredLeft, false);
        frame (g, { 840, 402, 348, 122 }); g.setColour (colour::ink); g.setFont (font (16, true)); g.drawText ("Keep it", 852, 409, 120, 24, juce::Justification::centredLeft, false);
        g.setFont (font (13.5f)); g.setColour (showFor > 0 ? colour::rust : colour::soft); g.drawFittedText (showFor > 0 ? note : juce::String ("Audio for the playlist"), 910, 409, 264, 24, juce::Justification::centredRight, 1);
    }
    void step (int d) { const int n = (int) factoryPresets.size(); int i = -1; for (int k = 0; k < n; ++k) if (proc.presetName == factoryPresets[(size_t) k].name) i = k; proc.loadFactoryPreset (i < 0 ? 0 : (i + d + n) % n); }
    void menu()
    {
        juce::PopupMenu m; juce::String last; for (int i = 0; i < (int) factoryPresets.size(); ++i) { const auto& f = factoryPresets[(size_t) i]; if (last != f.category) { if (i) m.addColumnBreak(); juce::String t (f.category); if (proc.instrument && i == 0) t = "Chords on every key"; m.addSectionHeader (t); last = f.category; } m.addItem (f.name, true, proc.presetName == f.name, [this, i] { proc.loadFactoryPreset (i); }); }
        const auto own = Processor::savedPresets(); if (! own.isEmpty()) { juce::PopupMenu mine; for (auto& f : own) mine.addItem (f.getFileNameWithoutExtension(), [this, f] { if (! proc.loadPreset (f)) proc.say ("That preset could not be opened."); }); m.addSeparator(); m.addSubMenu ("Yours", mine); } m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset).withDeletionCheck (*this));
    }
    void keep()
    {
        Processor::presetFolder().createDirectory(); chooser = std::make_unique<juce::FileChooser> ("Save preset", Processor::presetFolder().getChildFile (proc.presetName + ".phenommetal"), "*.phenommetal");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) proc.say (proc.savePreset (c.getResult().withFileExtension ("phenommetal")) ? "Preset saved." : "The preset could not be saved there."); });
    }
    void tick()
    {
        goes.tick(); comes.tick(); neck.tick(); riff.tick(); meter.tick(); notes.tick(); if (preset.getButtonText() != proc.presetName) preset.setButtonText (proc.presetName);
        if (const auto m = proc.takeMessage(); m.isNotEmpty()) { note = m; showFor = 240; repaint (840, 402, 348, 40); } else if (showFor > 0 && --showFor == 0) repaint (840, 402, 348, 40);
    }
    Processor& proc; WaveView goes, comes; NeckView neck; RiffPanel riff; ChordPanel chordsPanel; WavePanel wavePanel; LowPanel low; AmpPanel ampPanel; SpacePanel space; Meter meter; Keys keys; Choice key1, scale1, length; NoteStrip notes; Toggle liveNow; Knob input, original, out, catching; DragOut riffOut, waveOut;
    juce::TextButton prev { "<" }, preset, next { ">" }, save { "Save" }; phenom::LinkButton linked { proc.link }; std::vector<juce::Image> logo; std::unique_ptr<juce::FileChooser> chooser; juce::String note; int showFor = 0;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), panel (p)
    {
        setLookAndFeel (&look); addAndMakeVisible (panel); tips.setLookAndFeel (&look); setResizable (true, true); setResizeLimits (Panel::W * 6 / 10, Panel::H * 6 / 10, Panel::W * 2, Panel::H * 2); getConstrainer()->setFixedAspectRatio ((double) Panel::W / Panel::H);
        float fit = 1; if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) fit = juce::jlimit (0.6f, 1.0f, (float) (d->userArea.getHeight() - 90) / Panel::H);      // smaller when the window would not fit the screen
        panel.setSize (Panel::W, Panel::H); setSize (juce::roundToInt (Panel::W * fit), juce::roundToInt (Panel::H * fit)); panel.tick(); startTimerHz (30);
    }
    ~Editor() override { stopTimer(); tips.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / Panel::W)); }
    void refresh() { panel.tick(); }
private:
    void timerCallback() override { panel.tick(); }
    Look look; Panel panel; juce::TooltipWindow tips { this, 700 };
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

// Lets the test program draw the window without knowing how it is built.
juce::Image drawEditor (juce::AudioProcessorEditor& e) { auto& ed = static_cast<Editor&> (e); ed.setSize (Panel::W, Panel::H); ed.refresh(); return ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.5f); }
}
