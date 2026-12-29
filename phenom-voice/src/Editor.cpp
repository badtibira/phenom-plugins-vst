#include "Widgets.h"
#include <BinaryData.h>

namespace pv
{
using juce::Rectangle; using Comp = juce::Component;
static void addAll (Comp& parent, std::initializer_list<Comp*> list) { for (auto* c : list) parent.addAndMakeVisible (c); }
static void bold (Comp& c) { c.getProperties().set ("bold", true); }
static void frame (juce::Graphics& g, const Comp& c, juce::Colour edge = colour::line) { const auto r = c.getLocalBounds().toFloat().reduced (0.5f); g.setColour (colour::panel); g.fillRoundedRectangle (r, 6); g.setColour (edge); g.drawRoundedRectangle (r, 6, 1); }
static juce::File newFile (const juce::String& name) { return Processor::exportFolder().getNonexistentChildFile (name, ".wav", true); }

//==============================================================================
struct InputPanel : Comp
{
    explicit InputPanel (Processor& p) : proc (p), hearing (p, hear, "Hear yourself", colour::record), print (p, rec_print, "Record the changed voice"), scope (p), length (p, rec_len), start (p, rec_start), from (p, in_from),
        gain (p, in_gain, "Mic gain", colour::neutral), late (p, timing, "Timing", colour::neutral)
    {
        bold (hearing); addAll (*this, { &hearing, &print, &scope, &length, &start, &from, &gain, &late, &measure });
        hearing.setTooltip ("Plays your live voice. Use headphones, or the speakers will feed back into the mic."); print.setTooltip ("On: loops keep the voice changer's sound. Off: loops are recorded clean.");
        length.setTooltip ("How long new loops are"); start.setTooltip ("When recording begins after you press Record"); late.setTooltip ("Corrects loops for the delay of your sound card. Measure sets it for you."); from.setTooltip ("Which side of the input your mic is on");
        measure.setTooltip ("Plays six clicks and listens for them. Hold the mic near your speaker or headphones."); measure.onClick = [this] { proc.measure(); };
    }
    void tick()
    {
        scope.tick(); if (const auto m = proc.takeMessage(); m.isNotEmpty()) { note = m; showFor = 30 * 9; }
        juce::String t; const float hz = proc.liveHz, level = proc.inPeak.exchange (0); quiet = level > 0.0005f ? 0 : quiet + 1;
        if (proc.measuring()) t = "Listening for the clicks..."; else if (showFor > 0) { --showFor; t = note; }
        else if (hz > 0) { const int n = juce::roundToInt (69 + 12 * std::log2 (hz / 440)); t = "You're singing " + juce::MidiMessage::getMidiNoteName (n, true, true, 5); }
        else t = quiet > 60 ? "No sound yet. Pick your mic as this mixer track's input." : "Mic is on";
        if (t != text) { text = t; repaint(); }
    }
    void paint (juce::Graphics& g) override { frame (g, *this); g.setColour (showFor > 0 ? colour::ink : colour::soft); g.setFont (font (13)); g.drawFittedText (text, 10, 80, getWidth() - 20, 30, juce::Justification::centredLeft, 2, 0.9f); }
    void resized() override
    {
        hearing.setBounds (10, 8, 140, 24); scope.setBounds (10, 36, getWidth() - 20, 42); length.setBounds (10, 114, 96, 24); start.setBounds (110, 114, getWidth() - 120, 24); print.setBounds (10, 143, 200, 24);
        gain.setBounds (8, 170, 60, 66); late.setBounds (70, 170, 60, 66); from.setBounds (140, 174, 86, 24); measure.setBounds (140, 204, 86, 24);
    }
    Processor& proc; Toggle hearing, print; ScopeView scope; Choice length, start, from; Knob gain, late; juce::TextButton measure { "Measure" }; juce::String text, note; int showFor = 0, quiet = 0;
};

//==============================================================================
struct RecordButton : juce::Button
{
    explicit RecordButton (Processor& p, int k) : Button ("Record loop " + juce::String (k + 1)), proc (p), loop (k) { setTooltip ("Record. While it plays, press again to sing another layer on top."); }
    void mouseDown (const juce::MouseEvent& e) override { Button::mouseDown (e); proc.setValue (lp (loop, l1_rec), 1); }
    void mouseUp (const juce::MouseEvent& e) override { Button::mouseUp (e); proc.setValue (lp (loop, l1_rec), 0); }
    bool keyPressed (const juce::KeyPress& k) override { if (k != juce::KeyPress::returnKey && k != juce::KeyPress::spaceKey) return false; proc.setValue (lp (loop, l1_rec), 1); proc.setValue (lp (loop, l1_rec), 0); return true; }
    void tick() { auto& l = proc.looper.loops[loop]; const int s = l.state + (l.layering ? 10 : 0); if (s != seen || s == loopWaiting) { seen = s; blink = (blink + 1) % 20; repaint(); } }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool hot = seen == loopRecording || seen >= 10; g.setColour (hot ? colour::record : over ? colour::raised.brighter (0.15f) : colour::raised); g.fillRoundedRectangle (r, 4); g.setColour (hot ? colour::record : colour::line); g.drawRoundedRectangle (r, 4, 1);
        const Rectangle<float> dot (10, r.getCentreY() - 5.5f, 11, 11); g.setColour (hot ? colour::face : seen == loopWaiting && blink > 10 ? colour::line : colour::record); if (hot) g.fillRect (dot.reduced (0.5f)); else g.fillEllipse (dot);
        g.setColour (hot ? colour::face : colour::ink); g.setFont (font (15, true)); g.drawText (seen == loopEmpty ? "Record" : seen == loopWaiting ? "Cancel" : seen == loopRecording ? "Stop" : seen >= 10 ? "Finish" : "Add layer", r.withTrimmedLeft (27), juce::Justification::centredLeft, false);
    }
    Processor& proc; const int loop; int seen = -1, blink = 0;
};

struct LoopCard : Comp, juce::FileDragAndDropTarget
{
    LoopCard (Processor& p, int k) : proc (p), loop (k), view (p, k), record (p, k), tune (p, tune1 + k), way (p, lp (k, l1_way)), changer (p, lp (k, l1_fx), "Changer", colour::loop[k]), level (p, lp (k, l1_level), "Level", colour::loop[k]), pan (p, lp (k, l1_pan), "Pan", colour::loop[k]),
        drag ("Drag out", [this] { auto f = newFile ("Loop " + juce::String (loop + 1)); return proc.exportLoop (loop, f) ? f : juce::File(); })
    {
        addAll (*this, { &view, &record, &tune, &way, &changer, &level, &pan, &play, &undo, &clear, &drag });
        tune.setTooltip ("Moves the whole loop to a note by one fixed step. Your own slides and wobbles stay."); changer.setTooltip ("Sends this loop through the voice changer below"); drag.setTooltip ("Drag this loop into the playlist as audio");
        play.onClick = [this] { const int q = lp (loop, l1_play); proc.setValue (q, proc.value (q) > 0.5f ? 0.0f : 1.0f); }; undo.onClick = [this] { proc.undoLoop (loop); }; undo.setTooltip ("Takes the last layer off, or puts it back");
        clear.onClick = [this] { proc.clearLoop (loop); proc.setValue (lp (loop, l1_from), 0); proc.setValue (lp (loop, l1_to), 1); proc.setValue (lp (loop, l1_play), 1); }; clear.setTooltip ("Empties this loop");
    }
    void tick()
    {
        view.tick(); record.tick(); level.tick(); pan.tick(); auto& l = proc.looper.loops[loop]; const bool ready = l.state == loopReady; play.setButtonText (proc.value (lp (loop, l1_play)) > 0.5f ? "Pause" : "Play");
        for (Comp* c : std::initializer_list<Comp*> { &play, &clear, &drag }) c->setEnabled (ready); undo.setEnabled (l.canUndo); for (Comp* c : std::initializer_list<Comp*> { &play, &clear, &drag, &undo }) c->setAlpha (c->isEnabled() ? 1.0f : 0.4f);
        const float n = proc.loopNote[loop]; juce::String t = l.state == loopRecording ? "Recording" : l.layering ? "Adding a layer" : ready ? juce::String (l.len / proc.loopRate(), 1) + " s" + (n > 0 ? ", " + juce::MidiMessage::getMidiNoteName (juce::roundToInt (n), true, true, 5) : juce::String()) : juce::String(); if (t != text) { text = t; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        frame (g, *this, dropping ? colour::ink : colour::line); g.setColour (colour::loop[loop]); g.fillRoundedRectangle (10, 9, 22, 22, 4); g.setColour (colour::face); g.setFont (font (16, true)); g.drawText (juce::String (loop + 1), 10, 9, 22, 22, juce::Justification::centred, false);
        g.setColour (text.startsWith ("Rec") || text.startsWith ("Add") ? colour::record : colour::ink); g.setFont (font (14)); g.drawText (text, 40, 8, 92, 24, juce::Justification::centredLeft, true);
    }
    void resized() override
    {
        const int w = getWidth(); tune.setBounds (w - 92, 8, 82, 24); view.setBounds (10, 38, w - 20, 78); record.setBounds (10, 122, 98, 30); play.setBounds (112, 122, 50, 30); undo.setBounds (166, 122, w - 176, 30);
        way.setBounds (10, 158, 112, 24); changer.setBounds (132, 158, 86, 24); level.setBounds (8, 188, 52, 50); pan.setBounds (62, 188, 52, 50); clear.setBounds (w - 104, 187, 94, 22); drag.setBounds (w - 104, 212, 94, 22);
    }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { dropping = false; repaint(); juce::String e; if (proc.importLoop (loop, juce::File (f[0]), e)) proc.setValue (tab_src, (float) loop); else proc.say (e); }
    Processor& proc; const int loop; bool dropping = false; juce::String text; LoopView view; RecordButton record; Choice tune, way; Toggle changer; Knob level, pan; juce::TextButton play { "Pause" }, undo { "Undo" }, clear { "Clear" }; DragOut drag;
};

//==============================================================================
struct Knobs : Comp     // a panel that holds a row of knobs
{
    explicit Knobs (Processor& p) : proc (p) {}
    Knob& add (int param, const char* label, int x, int y, int w = 60, int h = 74, juce::Colour c = colour::neutral, const char* tip = nullptr) { auto* k = knobs.add (new Knob (proc, param, label, c)); addAndMakeVisible (k); k->setBounds (x, y, w, h); if (tip != nullptr) k->setTooltip (tip); return *k; }
    void title (juce::Graphics& g, const char* t, int x, int y, int w) { g.setColour (colour::ink); g.setFont (font (15, true)); g.drawText (t, x, y, w, 24, juce::Justification::centredLeft, false); }
    void rule (juce::Graphics& g, int x) { g.setColour (colour::line); g.fillRect (x, 12, 1, getHeight() - 24); }
    virtual void tick() { for (auto* k : knobs) k->tick(); }
    Processor& proc; juce::OwnedArray<Knob> knobs;
};

struct ChangerPanel : Knobs
{
    explicit ChangerPanel (Processor& p) : Knobs (p), on (p, chr_on, "Voice changer", colour::neutral), filter (p, flt_type), div (p, chop_div)
    {
        bold (on); addAll (*this, { &on, &filter, &div }); on.setBounds (10, 7, 130, 24); const int y = 38; const auto c = colour::neutral;
        add (pitch, "Pitch", 10, y, 62, 74, c, "Moves your voice up or down by a fixed amount. It is never pulled to notes."); add (size, "Formant", 74, y, 62, 74, c, "Size of the throat: left for a giant, right for a mouse. The note stays."); add (robot, "Robot", 146, y, 62, 74, c, "Flattens the voice to one note. Hold a key to choose the note, or set it beside this.");
        add (robot_note, "Robot note", 210, y, 62, 74, c); add (whisper, "Whisper", 274, y, 62, 74, c, "Takes the tone out and leaves the breath");
        add (ring, "Ring", 352, y); add (ring_hz, "Ring tone", 414, y); add (drive, "Drive", 476, y); add (crush, "Crush", 538, y);
        filter.setBounds (616, 7, 124, 24); add (flt_cut, "Cutoff", 616, y); add (flt_res, "Resonance", 680, y); div.setBounds (762, 7, 72, 24); add (chop, "Chop", 768, y, 60, 74, c, "Cuts the voice on and off in time with the song");
        add (vocode, "Talk", 858, y, 60, 74, c, "Your voice speaks through the synth. Hold a key and talk."); add (cho_mix, "Chorus", 936, y, 56); div2 = std::make_unique<Choice> (p, dly_div); addAndMakeVisible (*div2); div2->setBounds (996, 7, 72, 24);
        add (dly_mix, "Echo", 992, y, 56); add (dly_fb, "Repeats", 1048, y, 56); add (rev_mix, "Reverb", 1112, y, 56);
    }
    void tick() override { Knobs::tick(); const float a = proc.value (chr_on) > 0.5f ? 1.0f : 0.4f; for (int i = 0; i < 12; ++i) knobs[i]->setAlpha (i == 9 || i == 10 ? (proc.value (flt_type) > 0 ? a : 0.4f) : a); }
    void paint (juce::Graphics& g) override { frame (g, *this); for (int x : { 344, 607, 751, 844, 927 }) rule (g, x); title (g, "Synth", 860, 7, 60); title (g, "Space", 940, 7, 60); }
    Toggle on; Choice filter, div; std::unique_ptr<Choice> div2;
};

struct TablePanel : Knobs
{
    explicit TablePanel (Processor& p) : Knobs (p), view (p), style (p, tab_style), move (p, tab_move), mono (p, syn_mono, "One note at a time"),
        drag ("Drag wavetable out", [this] { auto f = newFile ("Voice Wavetable"); auto t = proc.currentTable(); return t != nullptr && t->writeWav (f) ? f : juce::File(); })
    {
        for (int i = 0; i < numLoops; ++i) { auto* b = from.add (new juce::TextButton (juce::String (i + 1))); addAndMakeVisible (b); b->setBounds (12, 38 + i * 38, 32, 32); b->setTooltip ("Play loop " + juce::String (i + 1) + " as a wavetable"); b->onClick = [this, i] { proc.setValue (tab_src, (float) i); }; }
        addAll (*this, { &view, &style, &move, &mono, &save, &drag }); view.setBounds (52, 38, 504, 146); const auto c = colour::loop[1];
        const int y = 10, y2 = 104; add (tab_pos, "Position", 573, y, 60, 74, c, "Which wave is played, from the first to the last"); add (tab_speed, "Speed", 635, y, 60, 74, c, "1.00x speaks as fast as you did"); add (syn_oct, "Octave", 697, y); add (syn_uni, "Unison", 759, y); add (syn_det, "Detune", 821, y); add (syn_sub, "Sub", 883, y); add (syn_glide, "Glide", 945, y);
        add (syn_a, "Attack", 573, y2); add (syn_d, "Decay", 635, y2); add (syn_s, "Sustain", 697, y2); add (syn_r, "Release", 759, y2); add (syn_cut, "Cutoff", 821, y2); add (syn_res, "Resonance", 883, y2); add (syn_level, "Level", 945, y2);
        move.setBounds (1026, 12, 136, 24); style.setBounds (1026, 42, 136, 24); mono.setBounds (1026, 74, 136, 24); save.setBounds (1026, 124, 136, 26); drag.setBounds (1026, 156, 136, 26);
        move.setTooltip ("How the sound travels through your recording while a key is held"); style.setTooltip ("Smooth is clean, Natural keeps more of the voice, Gritty is raw"); drag.setTooltip ("Drag onto Phenom Tables, Serum or any synth that loads wavetables");
        save.onClick = [this] { auto t = proc.currentTable(); const auto f = newFile ("Voice Wavetable"); proc.say (t != nullptr && t->writeWav (f) ? "Saved " + f.getFileName() + " in Documents, Phenom Voice Recordings." : "The wavetable could not be saved."); };
    }
    void tick() override { Knobs::tick(); view.tick(); const int now = (int) proc.value (tab_src); for (int i = 0; i < 4; ++i) from[i]->setToggleState (i == now, juce::dontSendNotification); knobs[1]->setAlpha (proc.value (tab_move) > 0 ? 1.0f : 0.4f); }
    void paint (juce::Graphics& g) override { frame (g, *this); title (g, "Your voice as a synth", 12, 8, 220); g.setFont (font (13)); g.setColour (colour::soft); g.drawText ("Pick a loop, then play the keys", 300, 8, 256, 24, juce::Justification::centredRight, true); rule (g, 566); rule (g, 1012); }
    TableView view; Choice style, move; Toggle mono; juce::TextButton save { "Save wavetable" }; DragOut drag; juce::OwnedArray<juce::TextButton> from;
};

// A slim bar for a rate: drag sideways to change it.
struct RateBar : Comp
{
    RateBar (Processor& p, int q) : proc (p), param (q) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); setTitle (specs[q].name); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (colour::face); g.fillRoundedRectangle (r, 3); g.setColour (sourceColour (srcLfo1).withAlpha (0.35f)); g.fillRoundedRectangle (r.withWidth (juce::jmax (4.0f, r.getWidth() * toNorm (specs[param], seen))), 3);
        g.setColour (colour::ink); g.setFont (font (14)); g.drawText (formatValue (param, seen), r, juce::Justification::centred, false);
    }
    void mouseDown (const juce::MouseEvent&) override { start = toNorm (specs[param], proc.value (param)); proc.param (param).beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { proc.param (param).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / 180)); tick(); }
    void mouseUp (const juce::MouseEvent&) override { proc.param (param).endChangeGesture(); }
    void tick() { const float v = proc.value (param); if (v != seen) { seen = v; repaint(); } }
    Processor& proc; const int param; float seen = 1, start = 0;
};

struct ModPanel : Knobs
{
    explicit ModPanel (Processor& p) : Knobs (p)
    {
        for (int i = 0; i < numLfos; ++i)
        {
            const int b = lfo1_shape + i * lfoStride, x = 96 + i * 316; auto put = [this] (Comp* c, int left, int w) { addAndMakeVisible (c); c->setBounds (left, 10, w, 24); };
            put (chips.add (new SourceChip (srcLfo1 + i, "LFO " + juce::String (i + 1))), x, 62); put (shapes.add (new Choice (p, b)), x + 68, 98); put (syncs.add (new Toggle (p, b + 2, "Sync", sourceColour (srcLfo1))), x + 172, 54); put (divs.add (new Choice (p, b + 3)), x + 228, 72); put (rates.add (new RateBar (p, b + 1)), x + 228, 72);
        }
        const std::tuple<int, const char*, int> more[] = { { srcVoice, "Voice level", 84 }, { srcVoicePitch, "Voice pitch", 84 }, { srcEnv, "Note shape", 84 }, { srcVelocity, "Velocity", 68 }, { srcWheel, "Wheel", 58 }, { srcRandom, "Random", 62 } }; int x = 722;
        for (auto& m : more) { auto* c = chips.add (new SourceChip (std::get<0> (m), std::get<1> (m))); c->selected = false; addAndMakeVisible (c); c->setBounds (x, 10, std::get<2> (m) - 11, 24); c->setBounds (x, 10, std::get<2> (m), 24); x += std::get<2> (m) + 1; }
    }
    void tick() override { for (int i = 0; i < numLfos; ++i) { const bool s = proc.value (lfo1_sync + i * lfoStride) > 0.5f; divs[i]->setVisible (s); rates[i]->setVisible (! s); rates[i]->tick(); } }
    void paint (juce::Graphics& g) override { frame (g, *this); title (g, "Movement", 12, 10, 80); }
    juce::OwnedArray<SourceChip> chips; juce::OwnedArray<Choice> shapes, divs; juce::OwnedArray<Toggle> syncs; juce::OwnedArray<RateBar> rates;
};

struct Meter : Comp
{
    explicit Meter (Processor& p) : proc (p) {}
    void tick() { const float now = juce::jmax (proc.peak.exchange (0), level * 0.86f); if (std::abs (now - level) > 0.0005f) { level = now; repaint(); } }
    void paint (juce::Graphics& g) override { const auto r = getLocalBounds().toFloat(); g.setColour (colour::screen); g.fillRoundedRectangle (r, 2); const float n = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level) + 48) / 48); g.setColour (colour::loop[1]); g.fillRoundedRectangle (r.reduced (2).withTop (r.getBottom() - 2 - (r.getHeight() - 4) * n), 1.5f); }
    Processor& proc; float level = 0;
};

struct Keys : juce::MidiKeyboardComponent
{
    explicit Keys (Processor& p) : MidiKeyboardComponent (p.keyboard, horizontalKeyboard), proc (p)
    {
        setAvailableRange (24, 96); setOctaveForMiddleC (5); setWantsKeyboardFocus (false); setScrollButtonsVisible (false); setBlackNoteLengthProportion (0.62f); setVelocity (0.8f, true); setTitle ("Keyboard");
        setColour (whiteNoteColourId, colour::ink); setColour (blackNoteColourId, colour::face); setColour (keySeparatorLineColourId, colour::soft); setColour (keyDownOverlayColourId, colour::loop[0]); setColour (mouseOverKeyOverlayColourId, colour::loop[0].withAlpha (0.35f)); setColour (textLabelColourId, colour::panel); setColour (shadowColourId, juce::Colours::transparentBlack);
    }
    void drawWhiteNote (int n, juce::Graphics& g, Rectangle<float> r, bool down, bool over, juce::Colour line, juce::Colour text) override { MidiKeyboardComponent::drawWhiteNote (n, g, r, down, over, line, text); dot (n, g, r, colour::panel); }
    void drawBlackNote (int n, juce::Graphics& g, Rectangle<float> r, bool down, bool over, juce::Colour fill) override { MidiKeyboardComponent::drawBlackNote (n, g, r, down, over, fill); dot (n, g, r, colour::ink); }
    // With a key chosen, small dots mark its notes.
    void dot (int n, juce::Graphics& g, Rectangle<float> r, juce::Colour c) { if (seen != 0xfff && (seen >> (n % 12) & 1)) { g.setColour (c.withAlpha (0.75f)); g.fillEllipse (Rectangle<float> (5, 5).withCentre ({ r.getCentreX(), r.getBottom() - (n % 12 == 0 ? 20.0f : 9.0f) })); } }
    void tick() { const int m = proc.mask(); if (m != seen) { seen = m; repaint(); } }
    void resized() override { setKeyWidth ((float) getWidth() / 43.0f); MidiKeyboardComponent::resized(); }
    Processor& proc; int seen = 0xfff;
};

//==============================================================================
struct Panel : Comp, juce::DragAndDropContainer
{
    static constexpr int W = 1200, H = 878;
    explicit Panel (Processor& p) : proc (p), input (p), changer (p), table (p), mod (p), meter (p), keys (p), key1 (p, key), scale1 (p, scale), inKey (p, in_key, "Keys stay in key"), hold (p, syn_hold, "Hold notes"), notes (p), masterKnob (p, master, "Master", colour::ink)
    {
        setOpaque (true); for (int k = 0; k < numLoops; ++k) addAndMakeVisible (loops.add (new LoopCard (p, k)));

        addAll (*this, { &input, &changer, &table, &mod, &meter, &keys, &key1, &scale1, &inKey, &hold, &notes, &masterKnob, &prev, &preset, &next, &save, &linked });
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; preset.onClick = [this] { menu(); }; save.onClick = [this] { keep(); }; preset.setTooltip ("Choose a sound. Your loops stay as they are.");
        key1.setTooltip ("Key"); scale1.setTooltip ("Scale"); inKey.setTooltip ("Wrong keys play the nearest note of the scale"); hold.setTooltip ("Notes keep sounding after you let go. Press a key again to stop it.");
        input.setBounds (12, 76, 236, 244); for (int k = 0; k < 4; ++k) loops[k]->setBounds (256 + k * 235, 76, 227, 244);
        changer.setBounds (12, 328, 1176, 120); table.setBounds (12, 456, 1176, 196); mod.setBounds (12, 660, 1176, 44);
        prev.setBounds (400, 24, 26, 28); preset.setBounds (430, 24, 230, 28); next.setBounds (664, 24, 26, 28); save.setBounds (700, 24, 62, 28); linked.setBounds (776, 24, 120, 28); masterKnob.setBounds (1098, 5, 58, 64); meter.setBounds (1172, 12, 12, 50);
        key1.setBounds (12, 714, 62, 28); scale1.setBounds (80, 714, 150, 28); notes.setBounds (240, 714, 560, 28); inKey.setBounds (816, 714, 130, 28); hold.setBounds (960, 714, 110, 28); keys.setBounds (12, 752, 1176, 114);
        const auto logos = { std::make_pair (BinaryData::logo_160_png, BinaryData::logo_160_pngSize), std::make_pair (BinaryData::logo_320_png, BinaryData::logo_320_pngSize), std::make_pair (BinaryData::logo_640_png, BinaryData::logo_640_pngSize) }; for (auto& l : logos) logo.push_back (juce::ImageCache::getFromMemory (l.first, l.second));
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (colour::chassis); const float need = 118 * g.getInternalContext().getPhysicalPixelScaleFactor(); const juce::Image* im = &logo.back(); for (auto& l : logo) if ((float) l.getWidth() >= need) { im = &l; break; }
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (*im, Rectangle<float> (12, 6, 118, 62), juce::RectanglePlacement::centred); g.setColour (colour::ink); g.setFont (font (29, true)); g.drawText ("Phenom Voice", 144, 18, 230, 40, juce::Justification::centredLeft, false);
    }
    void step (int d)
    {
        const int n = (int) factoryPresets.size(); int i = -1; for (int k = 0; k < n; ++k) if (proc.presetName == factoryPresets[(size_t) k].name) i = k; proc.loadFactoryPreset (i < 0 ? 0 : (i + d + n) % n);
    }
    void menu()
    {
        juce::PopupMenu m, group; juce::String last; for (int i = 0; i < (int) factoryPresets.size(); ++i) { const auto& f = factoryPresets[(size_t) i]; if (last != f.category && last.isNotEmpty()) { m.addSubMenu (last, group); group = {}; } last = f.category; group.addItem (f.name, true, proc.presetName == f.name, [this, i] { proc.loadFactoryPreset (i); }); } m.addSubMenu (last, group);
        const auto own = Processor::savedPresets(); m.addSeparator(); juce::PopupMenu mine; for (auto& f : own) mine.addItem (f.getFileNameWithoutExtension(), [this, f] { if (! proc.loadPreset (f)) proc.say ("That preset could not be opened."); }); m.addSubMenu ("Yours", mine, ! own.isEmpty());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset).withDeletionCheck (*this));
    }
    void keep()
    {
        Processor::presetFolder().createDirectory(); chooser = std::make_unique<juce::FileChooser> ("Save preset", Processor::presetFolder().getChildFile (proc.presetName + ".phenomvoice"), "*.phenomvoice");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) proc.say (proc.savePreset (c.getResult().withFileExtension ("phenomvoice")) ? "Preset saved." : "The preset could not be saved there."); });
    }
    void tick() { input.tick(); for (auto* l : loops) l->tick(); changer.tick(); table.tick(); mod.tick(); meter.tick(); keys.tick(); notes.tick(); if (preset.getButtonText() != proc.presetName) preset.setButtonText (proc.presetName); }
    Processor& proc; InputPanel input; juce::OwnedArray<LoopCard> loops; ChangerPanel changer; TablePanel table; ModPanel mod; Meter meter; Keys keys; Choice key1, scale1; Toggle inKey, hold; NoteStrip notes; Knob masterKnob;
    juce::TextButton prev { "<" }, preset, next { ">" }, save { "Save" }; phenom::LinkButton linked { proc.link }; std::vector<juce::Image> logo; std::unique_ptr<juce::FileChooser> chooser;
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
juce::Image drawEditor (juce::AudioProcessorEditor& e, int) { auto& ed = static_cast<Editor&> (e); ed.setSize (Panel::W, Panel::H); for (int i = 0; i < 3; ++i) ed.refresh(); return ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.5f); }
}
