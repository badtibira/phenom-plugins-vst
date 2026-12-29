#include "Widgets.h"
#include <BinaryData.h>

namespace pc
{
using Comp = juce::Component; using juce::Graphics; using juce::Rectangle; using juce::Point; using juce::Justification;
static void addAll (Comp& parent, std::initializer_list<Comp*> list) { for (auto* c : list) parent.addAndMakeVisible (c); }
static void bold (Comp& c) { c.getProperties().set ("bold", true); }
static void box (Graphics& g, Rectangle<int> r) { g.setColour (colour::panel); g.fillRoundedRectangle (r.toFloat(), 6); g.setColour (colour::line); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6, 1); }
static void words (Graphics& g, const juce::String& t, int x, int y, int w, int h, float size = 14, bool strong = false, juce::Colour c = colour::ink, Justification j = Justification::centredLeft) { g.setColour (c); g.setFont (font (size, strong)); g.drawText (t, x, y, w, h, j, true); }

//==============================================================================
// The full-size list used for song types and for instruments.
struct Overlay : Comp
{
    struct Item { juce::String name, note; int id = 0; bool heading = false; };
    struct List : Comp
    {
        explicit List (Overlay& o) : owner (o) {}
        int at (Point<int> p) const { const int i = p.x / owner.columnWidth * owner.rows + p.y / owner.rowHeight; return p.y / owner.rowHeight < owner.rows && i >= 0 && i < (int) owner.shown.size() && ! owner.shown[(size_t) i].heading && owner.shown[(size_t) i].id != -1 ? i : -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int n = at (e.getPosition()); if (n != over) { over = n; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { const int n = at (e.getPosition()); if (n >= 0 && e.getDistanceFromDragStart() < 8) { const auto pick = owner.onPick; const int id = owner.shown[(size_t) n].id; if (pick) pick (id); repaint(); } }
        void mouseDoubleClick (const juce::MouseEvent&) override { owner.setVisible (false); }
        void paint (Graphics& g) override
        {
            for (int i = 0; i < (int) owner.shown.size(); ++i)
            {
                const auto& it = owner.shown[(size_t) i]; const Rectangle<int> r (i / owner.rows * owner.columnWidth, i % owner.rows * owner.rowHeight, owner.columnWidth - 8, owner.rowHeight - 1);
                if (it.heading) { words (g, it.name, r.getX() + 8, r.getY(), r.getWidth(), r.getHeight(), 15, true, owner.accent); continue; }
                if (it.id == -1) continue;
                const bool now = owner.isCurrent && owner.isCurrent (it.id);
                if (now || i == over) { g.setColour (now ? colour::ink : colour::raised); g.fillRoundedRectangle (r.toFloat(), 3); }
                words (g, it.name, r.getX() + 8, r.getY(), r.getWidth() - 12, r.getHeight(), 15, false, now ? colour::panel : colour::ink);
                if (it.note.isNotEmpty()) words (g, it.note, r.getX(), r.getY(), r.getWidth() - 8, r.getHeight(), 13, false, now ? colour::panel : colour::soft, Justification::centredRight);
            }
        }
        Overlay& owner; int over = -1;
    };
    Overlay() : list (*this)
    {
        addAll (*this, { &view, &done }); view.setViewedComponent (&list, false); view.setScrollBarsShown (false, true); done.onClick = [this] { setVisible (false); };
        for (auto* b : { &one, &two }) addChildComponent (b);
        addChildComponent (option);
    }
    void show (juce::String t, juce::String h, juce::Colour c, std::vector<Item> v, int width, int height = 26, int most = 99)
    {
        title = t; hint = h; accent = c; columnWidth = width; rowHeight = height; maxRows = most; one.setVisible (false); two.setVisible (false); option.setVisible (false); items = std::move (v); layout(); setVisible (true); toFront (false); view.setViewPosition (0, 0);
    }
    void layout()
    {
        rows = juce::jlimit (4, maxRows, (view.getHeight() - 14) / rowHeight); shown.clear();
        // A category moves to the next column rather than being cut in two, when it can fit there.
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (items[i].heading)
            {
                size_t e = i + 1; while (e < items.size() && ! items[e].heading) ++e;
                const int used = (int) shown.size() % rows, need = (int) (e - i); if (used > 0 && used + need > rows && (need <= rows || used > rows - 3)) while ((int) shown.size() % rows) shown.push_back ({ {}, {}, -1 });
                else if (used > 0) shown.push_back ({ {}, {}, -1 });
                if ((int) shown.size() % rows == rows - 1) shown.push_back ({ {}, {}, -1 });
            }
            shown.push_back (items[i]);
        }
        list.setSize (juce::jmax (view.getWidth(), ((int) shown.size() + rows - 1) / rows * columnWidth), rows * rowHeight); list.repaint();
    }
    void paint (Graphics& g) override { box (g, getLocalBounds()); words (g, title, 18, 12, 330, 28, 20, true); words (g, hint, 18, 40, getWidth() - 30, 20, 14, false, colour::soft); }
    void resized() override { done.setBounds (getWidth() - 90, 13, 74, 27); one.setBounds (getWidth() - 256, 13, 158, 27); two.setBounds (getWidth() - 422, 13, 158, 27); option.setBounds (getWidth() - 440, 13, 330, 27); view.setBounds (14, 70, getWidth() - 28, getHeight() - 78); }
    void mouseDown (const juce::MouseEvent&) override {}
    juce::String title, hint; juce::Colour accent; std::vector<Item> items, shown; int columnWidth = 190, rows = 20, rowHeight = 26, maxRows = 99; std::function<void (int)> onPick; std::function<bool (int)> isCurrent;
    List list; juce::Viewport view; juce::TextButton done { "Done" }, one, two; juce::ToggleButton option;
};

//==============================================================================
struct Strip : Comp, juce::SettableTooltipClient     // the whole song, section by section
{
    explicit Strip (Processor& p) : proc (p) { setTooltip ("Click a section to work on it. Right-click to add, move or remove sections."); }
    Rectangle<float> cell (int i) const
    {
        const auto& s = proc.song(); const int bars = juce::jmax (1, s.totalBars()); const float w = (float) getWidth(); int from = 0; for (int k = 0; k < i; ++k) from += s.blocks[s.order[(size_t) k]].bars;
        return { w * (float) from / (float) bars + 1, 0, w * (float) s.blocks[s.order[(size_t) i]].bars / (float) bars - 2, (float) getHeight() };
    }
    int at (Point<float> p) const { for (int i = 0; i < (int) proc.song().order.size(); ++i) if (cell (i).expanded (1, 0).contains (p)) return i; return -1; }
    void mouseDown (const juce::MouseEvent& e) override { const int i = at (e.position); if (i < 0) return; onSelect (i); if (e.mods.isPopupMenu()) menu (i); }
    void menu (int i)
    {
        juce::PopupMenu m, add; const auto& s = proc.song(); const int n = (int) s.order.size();
        for (int k = 0; k < numKinds; ++k) add.addItem (juce::String (kindNames[k]) + (s.blocks[k].bars ? "" : "  (new)"), n < 40, false, [this, k, i] { proc.change ([k, i] (Song& x, Rng& r) { addSection (x, i + 1, k, r); }); onSelect (i + 1); });
        m.addSubMenu ("Add after this", add); m.addItem ("Repeat this section", n < 40, false, [this, i] { proc.change ([i] (Song& x, Rng&) { x.order.insert (x.order.begin() + i, x.order[(size_t) i]); }); });
        m.addItem ("Move left", i > 0, false, [this, i] { proc.change ([i] (Song& x, Rng&) { std::swap (x.order[(size_t) i], x.order[(size_t) i - 1]); }); onSelect (i - 1); });
        m.addItem ("Move right", i + 1 < n, false, [this, i] { proc.change ([i] (Song& x, Rng&) { std::swap (x.order[(size_t) i], x.order[(size_t) i + 1]); }); onSelect (i + 1); });
        m.addItem ("Remove", n > 1, false, [this, i] { proc.change ([i] (Song& x, Rng&) { x.order.erase (x.order.begin() + i); }); onSelect (juce::jmax (0, i - 1)); });
        m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withMousePosition());
    }
    void paint (Graphics& g) override
    {
        const auto& s = proc.song();
        for (int i = 0; i < (int) s.order.size(); ++i)
        {
            const int k = s.order[(size_t) i]; const auto r = cell (i); const bool on = i == selected; g.setColour (on ? colour::ink : k == s.order[(size_t) juce::jlimit (0, (int) s.order.size() - 1, selected)] ? colour::raised.brighter (0.12f) : colour::raised); g.fillRoundedRectangle (r, 4);
            const auto t = r.toNearestInt().reduced (r.getWidth() > 50 ? 8 : 3, 0); words (g, kindNames[k], t.getX(), 6, t.getWidth(), 20, 15, true, on ? colour::panel : colour::ink);
            words (g, juce::String (s.blocks[k].bars) + (r.getWidth() > 60 ? " bars" : ""), t.getX(), 25, t.getWidth(), 18, 13, false, on ? colour::panel : colour::soft);
            if (proc.loopSection == i) { g.setColour (colour::part[1]); g.fillRoundedRectangle (r.withTop (r.getBottom() - 4), 2); }
        }
        if (place >= 0) { g.setColour (colour::part[1]); g.fillRect ((float) (place / (s.totalBars() * s.barBeats())) * (float) getWidth() - 1, 0.0f, 2.0f, (float) getHeight()); }
    }
    void tick() { const double p = proc.livePosition; if (std::abs (p - place) > 0.01) { place = p; repaint(); } }
    Processor& proc; int selected = 0; double place = -1; std::function<void (int)> onSelect;
};

struct Cells : Comp, juce::SettableTooltipClient     // the chords of one section
{
    explicit Cells (Processor& p) : proc (p) { setTooltip ("Click a chord to hear it and change it. Right-click for other chords that fit."); }
    const Block& block() const { return proc.song().blocks[kind]; }
    int perRow() const { return block().bars <= 4 ? juce::jmax (1, block().bars) : (block().bars + 1) / 2; }
    Rectangle<float> cell (int i) const
    {
        const auto& c = block().chords[(size_t) i]; const int per = perRow(), rows = block().bars <= 4 ? 1 : 2; const int row = juce::jmin (rows - 1, (int) ((c.start + 1.0e-6) / per)); const float w = (float) getWidth() / (float) per, h = (float) (getHeight() - (rows - 1) * 6) / (float) rows;
        const double x = c.start - row * per; return { (float) x * w + 1, (float) row * (h + 6), (float) juce::jmin (c.length, per - x) * w - 4, h };
    }
    void mouseDown (const juce::MouseEvent& e) override { for (int i = 0; i < (int) block().chords.size(); ++i) if (cell (i).contains (e.position)) { onSelect (i); if (e.mods.isPopupMenu()) onMenu (i); else proc.audition (block().chords[(size_t) i]); return; } }
    void paint (Graphics& g) override
    {
        const auto& s = proc.song(); const auto& b = block();
        for (int i = 0; i < (int) b.chords.size(); ++i)
        {
            const auto& c = b.chords[(size_t) i]; const auto r = cell (i); const bool on = i == selected, broken = ! isWhole (c.play); const auto tint = colour::part[broken ? 1 : 0];
            g.setColour (i == sounding ? colour::raised.brighter (0.25f) : colour::raised); g.fillRoundedRectangle (r, 5); g.setColour (on ? colour::ink : colour::line); g.drawRoundedRectangle (r.reduced (on ? 1.0f : 0.5f), 5, on ? 2.0f : 1.0f);
            const auto t = r.toNearestInt().reduced (8, 6); const auto name = s.chordName (c); const float size = r.getWidth() > 85 ? 22.0f : 16.0f; g.setColour (colour::ink); g.setFont (font (size, true)); g.drawFittedText (name, t.withHeight (26), Justification::centredLeft, 1, 0.6f);
            // The notes it plays, whole or broken, as a small picture
            const auto pic = Rectangle<float> ((float) t.getX(), (float) t.getY() + 30, (float) t.getWidth(), (float) t.getHeight() - 50);
            if (pic.getHeight() > 12)
            {
                const double a = s.startOf (order) + s.beatsAt (c.start), e = s.startOf (order) + s.beatsAt (c.start + c.length); int lo = 127, hi = 0; std::vector<Note> v; for (auto& n : notes) if (n.part <= pRuns && n.beat >= a - 0.001 && n.beat < e - 0.001) { v.push_back (n); lo = juce::jmin (lo, n.note); hi = juce::jmax (hi, n.note); }
                const float span = (float) juce::jmax (12, hi - lo + 1);
                for (auto& n : v) { g.setColour (colour::part[n.part].withAlpha (n.part == pChords && broken ? 0.35f : 0.95f)); g.fillRect (pic.getX() + (float) ((n.beat - a) / (e - a)) * pic.getWidth(), pic.getBottom() - (float) (n.note - lo + 1) / span * pic.getHeight(), juce::jmax (1.5f, (float) (n.length / (e - a)) * pic.getWidth() - 1), juce::jmax (2.0f, pic.getHeight() / span - 0.5f)); }
            }
            juce::String how = playNames[c.play]; if (broken && r.getWidth() > 110) how << "  " << gridNames[c.grid];
            words (g, how, t.getX(), t.getBottom() - 16, t.getWidth() - (c.locked ? 14 : 0), 16, 13, false, tint);
            if (c.locked) { const float x = r.getRight() - 17, y = r.getBottom() - 18; g.setColour (colour::ink); g.fillRoundedRectangle (x, y + 4, 10, 8, 1.5f); g.drawEllipse (x + 2, y, 6, 8, 1.4f); }
        }
    }
    void tick()
    {
        const double p = proc.livePosition; int now = -1; const auto& s = proc.song();
        if (p >= 0) for (int o = 0; o < (int) s.order.size(); ++o) if (s.order[(size_t) o] == kind) { const double a = p - s.startOf (o); for (int i = 0; i < (int) block().chords.size(); ++i) { const auto& c = block().chords[(size_t) i]; if (a >= s.beatsAt (c.start) && a < s.beatsAt (c.start + c.length)) now = i; } }
        if (now != sounding) { sounding = now; repaint(); }
    }
    Processor& proc; int kind = kVerse, order = 0, selected = 0, sounding = -1; std::vector<Note> notes; std::function<void (int)> onSelect, onMenu;
};

struct Roll : Comp      // every part of the section, as in a piano roll
{
    explicit Roll (Processor& p) : proc (p) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); g.setColour (colour::screen); g.fillRoundedRectangle (r, 5); const auto& s = proc.song(); if (order >= (int) s.order.size()) return;
        const auto& b = s.blocks[s.order[(size_t) order]]; const double from = s.startOf (order), length = b.bars * s.barBeats(); const auto area = r.reduced (6, 6); auto x = [&] (double beat) { return area.getX() + (float) ((beat - from) / length) * area.getWidth(); };
        for (double k = 0; k <= length + 0.01; k += meters[s.meter].pulse) { const bool bar = std::fmod (k + 0.001, s.barBeats()) < 0.01; g.setColour (bar ? colour::line : colour::grid); g.fillRect (x (from + k), r.getY() + 2, 1.0f, r.getHeight() - 4); }
        int lo = 127, hi = 0; auto up = [&] (const Note& n) { return n.note + 12 * (int) proc.value (pp (n.part, a_octave)); }; auto seen = [&] (const Note& n) { return n.beat >= from - 0.001 && n.beat < from + length - 0.001 && proc.value (pp (n.part, a_on)) > 0.5f; };
        for (auto& n : notes) if (seen (n)) { lo = juce::jmin (lo, up (n)); hi = juce::jmax (hi, up (n)); }
        const float span = (float) juce::jmax (12, hi - lo + 1), h = area.getHeight() / span;
        for (auto& n : notes) if (seen (n)) { g.setColour (colour::part[n.part].withAlpha (0.45f + 0.55f * n.velocity)); g.fillRect (x (n.beat), area.getBottom() - (float) (up (n) - lo + 1) * h, juce::jmax (1.5f, (float) (n.length / length) * area.getWidth() - 1), juce::jmax (1.6f, h - 0.4f)); }
        if (place >= from && place < from + length) { g.setColour (colour::ink); g.fillRect (x (place), r.getY() + 2, 1.5f, r.getHeight() - 4); }
    }
    void tick() { const double p = proc.livePosition; float h = 0; for (int i = 0; i < numParts; ++i) h += (float) (i + 1) * (proc.value (pp (i, a_on)) + 7 * proc.value (pp (i, a_octave))); if (p != place || h != look) { place = p; look = h; repaint(); } }
    Processor& proc; int order = 0; std::vector<Note> notes; double place = -1; float look = 0;
};

//==============================================================================
struct PartStrip : Comp, juce::FileDragAndDropTarget
{
    PartStrip (Processor& p, int n) : proc (p), part (n), on (p, pp (n, a_on), partNames[n], colour::part[n]), drag ("Drag MIDI", colour::part[n], [this] { return proc.writeMidi (part, proc.loopSection); })
    {
        bold (on); addAll (*this, { &on, &drag, &name, &prev, &next, &keys }); name.onClick = [this] { onBrowse(); }; name.setTooltip ("Choose an instrument, load your own sample, or open a SoundFont library");
        prev.onClick = [this] { proc.stepSound (part, -1); }; next.onClick = [this] { proc.stepSound (part, 1); }; keys.onClick = [this] { proc.focus = part; }; keys.setTooltip ("Your MIDI keyboard plays this part");
        drag.setTooltip ("Drag onto a channel in FL Studio to drop this part's notes there. While a section is looping, only that section is dropped.");
        const std::pair<int, const char*> d[] = { { a_level, "Level" }, { a_pan, "Pan" }, { a_octave, "Octave" }, { a_tone, "Tone" }, { a_drive, "Drive" }, { a_attack, "Attack" }, { a_release, "Release" }, { a_delay, "Echo" }, { a_reverb, "Reverb" } };
        for (auto& x : d) { auto* k = dials.add (new Dial (x.second, colour::part[part])); k->attach (p, pp (part, x.first)); addAndMakeVisible (k); }
    }
    void tick()
    {
        const auto e = proc.soundError (part); auto t = e.isNotEmpty() ? e : proc.soundName (part); if (e.isEmpty() && proc.loading (part)) t = "Loading..."; if (t != name.getButtonText()) name.setButtonText (t);
        keys.setToggleState (proc.focus == part, juce::dontSendNotification); const bool live = proc.value (pp (part, a_on)) > 0.5f; if (live != was) { was = live; for (auto* k : dials) k->setAlpha (live ? 1.0f : 0.45f); }
    }
    void paint (Graphics& g) override { box (g, getLocalBounds()); g.setColour (colour::part[part]); g.fillRoundedRectangle (0, 10, 3, (float) getHeight() - 20, 1.5f); if (over) { g.setColour (colour::part[part].withAlpha (0.25f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6); } }
    void resized() override
    {
        on.setBounds (12, 6, 80, 22); keys.setBounds (100, 6, 78, 22); drag.setBounds (getWidth() - 100, 6, 92, 22); prev.setBounds (12, 33, 24, 24); next.setBounds (getWidth() - 32, 33, 24, 24); name.setBounds (39, 33, getWidth() - 74, 24);
        for (int i = 0; i < 9; ++i) { const int w = (getWidth() - 16) / (i < 5 ? 5 : 4); dials[i]->setBounds (8 + (i < 5 ? i : i - 5) * w + (w - 50) / 2, i < 5 ? 62 : 110, 50, 45); }
    }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && (f[0].endsWithIgnoreCase (".sf2") || juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { over = false; repaint(); onFile (juce::File (f[0])); }
    Processor& proc; const int part; bool was = true, over = false; std::function<void()> onBrowse; std::function<void (juce::File)> onFile;
    Toggle on; DragChip drag; juce::TextButton name, prev { "<" }, next { ">" }, keys { "My keyboard" }; juce::OwnedArray<Dial> dials;
};

struct Meters : Comp
{
    explicit Meters (Processor& p) : proc (p) {}
    void tick() { const float now = juce::jmax (proc.peak.exchange (0), level * 0.86f); if (std::abs (now - level) > 0.0005f) { level = now; repaint(); } }
    void paint (Graphics& g) override { const auto r = getLocalBounds().toFloat(); g.setColour (colour::screen); g.fillRoundedRectangle (r, 2); const float n = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level) + 48) / 48); g.setColour (juce::Colour (0xff7fd1a6)); g.fillRoundedRectangle (r.reduced (2).withTop (r.getBottom() - 2 - (r.getHeight() - 4) * n), 1.5f); }
    Processor& proc; float level = 0;
};

//==============================================================================
class Panel : public Comp, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget
{
public:
    static constexpr int W = 1200, H = 812;
    explicit Panel (Processor& p) : proc (p), picker (p), strip (p), cells (p), roll (p), meter (p), followOn (p, follow, "Plays with FL Studio", colour::neutral), midiOn (p, midi_out, "Send MIDI out", colour::neutral)
    {
        addAll (*this, { &type, &create, &varyAll, &undoB, &redoB, &keep, &versions, &play, &volume, &meter, &picker, &listen, &clear, &key, &scale, &only, &time, &rich, &swing, &human, &gaps, &room, &echoDial, &strip, &cells, &roll,
            &redo2, &vary2, &whole, &breakAll, &bars, &loop, &swap, &choose, &lock, &split, &join, &turn, &under, &toSection, &toSong, &shuffle, &sets, &keepSounds, &dragSong, &dragSection, &saveMidi, &linked, &followOn, &midiOn });
        create.setToggleState (true, juce::dontSendNotification); type.setTooltip ("Choose what kind of song to make"); create.setTooltip ("Writes a completely new song from your notes"); varyAll.setTooltip ("Changes a few chords all over the song. Locked chords stay.");
        type.onClick = [this] { if (overlay.isVisible() && overlay.option.isVisible()) overlay.setVisible (false); else browseTypes(); }; create.onClick = [this] { proc.change ([] (Song& s, Rng& r) { newSong (s, r); }); select (proc.song().order.size() > 1 ? 1 : 0); proc.restart(); };
        varyAll.onClick = [this] { proc.change ([] (Song& s, Rng& r) { vary (s, -1, r); }); }; undoB.onClick = [this] { proc.undo(); }; redoB.onClick = [this] { proc.redo(); };
        keep.onClick = [this] { proc.keepVersion(); }; keep.setTooltip ("Saves the song as it is now, so you can come back to it"); versions.onClick = [this] { versionMenu(); };
        play.onClick = [this] { proc.playing = ! proc.playing; }; volume.attach (p, master); room.attach (p, pc::room); echoDial.attach (p, echo);
        listen.onClick = [this] { proc.listening = listen.getToggleState(); }; listen.setTooltip ("Notes you play on your keyboard, or from the piano roll, are added to your selection"); clear.onClick = [this] { proc.tweak ([] (Song& s) { s.notes = 0; }); };

        key.addItem ("Any key", 1); for (int i = 0; i < 12; ++i) key.addItem (juce::String (juce::StringArray { "C", "C# / Db", "D", "D# / Eb", "E", "F", "F# / Gb", "G", "G# / Ab", "A", "A# / Bb", "B" }[i]), i + 2);
        scale.addItem ("Any scale", 1); for (int i = 0; i < (int) scales.size(); ++i) scale.addItem (scales[(size_t) i].name, i + 2);
        time.addItem ("Time: from song type", 1); for (int i = 0; i < numMeters; ++i) time.addItem (juce::String ("Time: ") + meters[i].name, i + 2);
        rich.addItemList ({ "Chords: from song type", "Chords: plain", "Chords: some sevenths", "Chords: sevenths", "Chords: rich ninths" }, 1);
        key.onChange = [this] { const int v = key.getSelectedId() - 2; proc.change ([v] (Song& s, Rng& r) { s.keyChoice = v; setKeyChoice (s, r); }); }; scale.onChange = [this] { const int v = scale.getSelectedId() - 2; proc.change ([v] (Song& s, Rng& r) { s.scaleChoice = v; setKeyChoice (s, r); }); };
        time.onChange = [this] { const int v = time.getSelectedId() - 2; proc.change ([v] (Song& s, Rng&) { fitMeter (s, v); }); }; rich.onChange = [this] { const int v = rich.getSelectedId() - 2; proc.change ([v] (Song& s, Rng& r) { s.richChoice = v; const bool k = s.keepSounds; const float w = s.swing; s.keepSounds = true; restyle (s, s.type, r); s.keepSounds = k; s.swing = w; }); };
        only.setTooltip ("Every chord and run is made from your selected notes and nothing else"); only.onClick = [this] { const bool v = only.getToggleState(); proc.change ([v] (Song& s, Rng& r) { s.onlyNotes = v; obeyNotes (s, r); }); };
        auto percent = [] (float v) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
        swing.attach ([this] { return proc.song().swing; }, [this] (float v) { proc.tweak ([v] (Song& s) { s.swing = v; }); }, 0, percent); human.attach ([this] { return proc.song().human; }, [this] (float v) { proc.tweak ([v] (Song& s) { s.human = v; }); }, 0.3f, percent);
        gaps.attach ([this] { return proc.song().gaps; }, [this] (float v) { proc.tweak ([v] (Song& s) { s.gaps = v; }); }, 0, percent); gaps.setTooltip ("Leaves random rests in broken-down chords"); human.setTooltip ("Loosens the timing and strength of each note, like a player");

        strip.onSelect = [this] (int i) { select (i); }; cells.onSelect = [this] (int i) { cells.selected = i; refresh(); }; cells.onMenu = [this] (int i) { chordMenu (i); };
        redo2.onClick = [this] { edit ([] (Song& s, int k, int, Rng& r) { newChords (s, k, r); }); }; vary2.onClick = [this] { edit ([] (Song& s, int k, int, Rng& r) { vary (s, k, r); }); };
        whole.onClick = [this] { edit ([] (Song& s, int k, int, Rng&) { const int w = songTypes[(size_t) s.type].whole; for (auto& c : s.blocks[k].chords) if (! c.locked) c.play = w; }); }; breakAll.onClick = [this] { edit ([] (Song& s, int k, int, Rng& r) { breakDown (s, k, r); }); };
        whole.setTooltip ("Plays every chord in this section as a whole chord"); breakAll.setTooltip ("Breaks every chord in this section into runs. Press again for another way.");
        bars.addItemList ({ "2 bars", "4 bars", "8 bars", "12 bars", "16 bars" }, 1); bars.onChange = [this] { const int v[] = { 2, 4, 8, 12, 16 }; const int n = v[juce::jlimit (0, 4, bars.getSelectedItemIndex())]; edit ([n] (Song& s, int k, int, Rng&) { setBars (s, k, n); }); };
        loop.onClick = [this] { proc.loopSection = loop.getToggleState() ? strip.selected : -1; strip.repaint(); }; loop.setTooltip ("Repeats only this section");
        swap.onClick = [this] { edit ([] (Song& s, int k, int i, Rng& r) { swapChord (s, k, i, r); }); hear(); }; choose.onClick = [this] { chordMenu (cells.selected); }; lock.onClick = [this] { const bool v = lock.getToggleState(); editChord ([v] (Chord& c) { c.locked = v; }); }; lock.setTooltip ("Keeps this chord when you press New chords, Vary or Break down");
        split.onClick = [this] { edit ([] (Song& s, int k, int i, Rng& r) { splitChord (s, k, i, r); }); }; join.onClick = [this] { edit ([] (Song& s, int k, int i, Rng&) { joinChord (s, k, i); }); }; split.setTooltip ("Cuts this chord in two and puts a new chord in the second half"); join.setTooltip ("Stretches this chord over the next one");
        turn.addItemList ({ "Auto inversion", "Root lowest", "1st inversion", "2nd inversion", "3rd inversion" }, 1); turn.onChange = [this] { const int v = turn.getSelectedItemIndex() - 1; editChord ([v] (Chord& c) { c.inversion = v; }); hear(); };
        under.onClick = [this] { const bool v = under.getToggleState(); editChord ([v] (Chord& c) { c.under = v; }); }; under.setTooltip ("Plays the whole chord quietly underneath the run");
        for (int i = 0; i < numPlays; ++i) { auto* b = plays.add (new juce::TextButton (playNames[i])); addAndMakeVisible (b); b->onClick = [this, i] { editChord ([i, this] (Chord& c) { if (c.play == i) c.seed = juce::Random::getSystemRandom().nextInt (1 << 30) + 1; if (isWhole (c.play) && ! isWhole (i)) c.grid = songTypes[(size_t) proc.song().type].grid; c.play = i; }); }; }
        for (int i = 0; i < numGrids; ++i) { auto* b = grids.add (new juce::TextButton (gridNames[i])); addAndMakeVisible (b); b->onClick = [this, i] { editChord ([i] (Chord& c) { c.grid = i; }); }; }
        auto spread = [this] (bool all) { edit ([all] (Song& s, int k, int i, Rng& r) { const Chord from = s.blocks[k].chords[(size_t) i]; for (int q = 0; q < numKinds; ++q) if (all || q == k) for (auto& c : s.blocks[q].chords) if (! c.locked) { c.play = from.play; c.grid = from.grid; c.under = from.under; c.seed = r.nextInt (1 << 30) + 1; } }); };
        toSection.onClick = [spread] { spread (false); }; toSong.onClick = [spread] { spread (true); }; toSection.setTooltip ("Plays every chord in this section the same way"); toSong.setTooltip ("Plays every chord in the song the same way");
        shuffle.onClick = [this] { proc.change ([] (Song& s, Rng& r) { newSounds (s, r); }); }; shuffle.setTooltip ("Picks other instruments that suit this song type"); sets.onClick = [this] { setMenu(); };
        keepSounds.onClick = [this] { const bool v = keepSounds.getToggleState(); proc.tweak ([v] (Song& s) { s.keepSounds = v; }); }; keepSounds.setTooltip ("New songs and song types leave your instruments alone");
        dragSong.setTooltip ("Drag onto a channel in FL Studio. FL Studio then asks which part to put there."); dragSection.setTooltip ("Drag onto a channel in FL Studio to drop only this section"); saveMidi.onClick = [this] { save(); };
        linked.setTooltip ("Lets Phenom Layers, Tables, Voice and Metal play the parts of this song, in time with it"); followOn.setTooltip ("The song starts, stops and moves with FL Studio. Turn this off once its notes are in your piano roll, so you don't hear them twice."); midiOn.setTooltip ("Also sends the notes out as MIDI: chords on channel 1, runs on 2, bass on 3, melody on 4");
        for (int i = 0; i < numParts; ++i) { auto* s = parts.add (new PartStrip (p, i)); addAndMakeVisible (s); s->onBrowse = [this, i] { browseSounds (i); }; s->onFile = [this, i] (juce::File f) { loadFile (i, f); }; }
        addChildComponent (overlay); setSize (W, H); select (juce::jmin (1, (int) proc.song().order.size() - 1));
    }

    //==========================================================================
    int kind() const { const auto& o = proc.song().order; return o[(size_t) juce::jlimit (0, (int) o.size() - 1, strip.selected)]; }
    const Chord* chord() const { const auto& v = proc.song().blocks[kind()].chords; return v.empty() ? nullptr : &v[(size_t) juce::jlimit (0, (int) v.size() - 1, cells.selected)]; }
    void edit (std::function<void (Song&, int, int, Rng&)> f) { if (chord() == nullptr) return; const int k = kind(), i = juce::jlimit (0, (int) proc.song().blocks[k].chords.size() - 1, cells.selected); proc.change ([&] (Song& s, Rng& r) { f (s, k, i, r); }); refresh(); }
    void editChord (std::function<void (Chord&)> f) { edit ([&] (Song& s, int k, int i, Rng&) { f (s.blocks[k].chords[(size_t) i]); }); }
    void hear() { if (auto* c = chord()) if (proc.livePosition < 0) proc.audition (*c); }
    void select (int i) { strip.selected = juce::jlimit (0, (int) proc.song().order.size() - 1, i); cells.selected = 0; if (proc.loopSection >= 0) proc.loopSection = strip.selected; refresh(); }

    void refresh()      // brings everything on screen in line with the song
    {
        seen = proc.edits; const auto& s = proc.song(); strip.selected = juce::jlimit (0, (int) s.order.size() - 1, strip.selected); const int k = kind(); cells.kind = k; cells.order = roll.order = strip.selected; cells.selected = juce::jlimit (0, juce::jmax (0, (int) s.blocks[k].chords.size() - 1), cells.selected);
        int zero[numParts] {}; auto q = compile (s, zero); cells.notes = roll.notes = q->notes;
        const auto& t = songTypes[(size_t) s.type]; type.setButtonText (juce::String ("Song type:  ") + t.name); undoB.setEnabled (proc.canUndo()); redoB.setEnabled (proc.canRedo()); undoB.setAlpha (proc.canUndo() ? 1.0f : 0.4f); redoB.setAlpha (proc.canRedo() ? 1.0f : 0.4f); versions.setButtonText ("Versions (" + juce::String ((int) proc.versions.size()) + ")");
        const auto quiet = juce::dontSendNotification; key.setSelectedId (s.keyChoice + 2, quiet); scale.setSelectedId (s.scaleChoice + 2, quiet); time.setSelectedId (s.meterChoice + 2, quiet); rich.setSelectedId (s.richChoice + 2, quiet); only.setToggleState (s.onlyNotes, quiet); keepSounds.setToggleState (s.keepSounds, quiet); loop.setToggleState (proc.loopSection >= 0, quiet);
        const int n = s.blocks[k].bars; bars.setSelectedId (n == 2 ? 1 : n == 4 ? 2 : n == 8 ? 3 : n == 12 ? 4 : n == 16 ? 5 : 0, quiet); if (n != 2 && n != 4 && n != 8 && n != 12 && n != 16) bars.setText (juce::String (n) + " bars", quiet);
        if (auto* c = chord())
        {
            lock.setToggleState (c->locked, quiet); turn.setSelectedItemIndex (juce::jlimit (0, 4, c->inversion + 1), quiet); under.setToggleState (c->under, quiet); const bool broken = ! isWhole (c->play);
            for (int i = 0; i < numPlays; ++i) plays[i]->setToggleState (c->play == i, quiet);
            for (int i = 0; i < numGrids; ++i) { grids[i]->setToggleState (broken && c->grid == i, quiet); grids[i]->setEnabled (broken); grids[i]->setAlpha (broken ? 1.0f : 0.35f); }
            under.setEnabled (broken); under.setAlpha (broken ? 1.0f : 0.35f); join.setEnabled (cells.selected + 1 < (int) s.blocks[k].chords.size()); join.setAlpha (join.isEnabled() ? 1.0f : 0.4f);
        }
        for (Comp* c : std::initializer_list<Comp*> { &swing, &human, &gaps }) static_cast<Dial*> (c)->tick();
        if (overlay.isVisible()) overlay.list.repaint();
        repaint();
    }
    void tick()
    {
        if (proc.listening) proc.collectHeard();
        if (seen != proc.edits) refresh();
        const bool stop = proc.playing; if (play.getButtonText() != (stop ? "Stop" : "Play")) play.setButtonText (stop ? "Stop" : "Play"); play.setToggleState (stop, juce::dontSendNotification);
        listen.setToggleState (proc.listening, juce::dontSendNotification); strip.tick(); cells.tick(); roll.tick(); meter.tick(); for (auto* x : parts) x->tick();
        const int b = juce::roundToInt (proc.liveBpm.load()); if (b != bpm) { bpm = b; repaint (12, 78, 1176, 118); }
    }

    //==========================================================================
    void browseTypes()
    {
        std::vector<Overlay::Item> v; for (auto* c : typeCategories) { v.push_back ({ c, {}, 0, true }); for (int i = 0; i < (int) songTypes.size(); ++i) if (juce::String (songTypes[(size_t) i].category) == c) v.push_back ({ songTypes[(size_t) i].name, juce::String (songTypes[(size_t) i].bpm) + " BPM, " + meters[songTypes[(size_t) i].meter].name, i }); }
        overlay.setBounds (12, 78, W - 24, H - 84); overlay.show ("Song types", "Click one to write a new song in that style. The tempo is a suggestion: set it in FL Studio. Double-click to choose and close.", colour::part[1], v, 286, 42, 14);
        overlay.option.setButtonText ("Keep my chords, change only the style"); overlay.option.setVisible (true);
        overlay.isCurrent = [this] (int i) { return proc.song().type == i; };
        overlay.onPick = [this] (int i) { const bool same = overlay.option.getToggleState(); proc.change ([i, same] (Song& s, Rng& r) { if (same) restyle (s, i, r); else { s.type = i; newSong (s, r); } }); if (! same) { select (proc.song().order.size() > 1 ? 1 : 0); proc.restart(); } };
    }
    void browseSounds (int part)
    {
        const auto& ref = proc.song().sounds[part]; const auto c = colour::part[part]; std::vector<Overlay::Item> v; const juce::String title = "Instrument for " + juce::String (partNames[part]).toLowerCase(); overlay.setBounds (12, 78, W - 24, H - 84);
        if (ref.source == 2)
        {
            juce::String e; const auto list = readFontPresets (juce::File (ref.file), e); v.push_back ({ juce::File (ref.file).getFileNameWithoutExtension(), {}, 0, true }); for (int i = 0; i < (int) list.size(); ++i) v.push_back ({ list[(size_t) i].name, juce::String (list[(size_t) i].bank) + ":" + juce::String (list[(size_t) i].program), i });
            overlay.show (title, "Every instrument in your SoundFont library. Click one to use it.", c, v, 230);
            overlay.isCurrent = [this, part] (int i) { return proc.song().sounds[part].source == 2 && proc.song().sounds[part].preset == i; };
            overlay.onPick = [this, part, list, file = ref.file] (int i) { SoundRef r; r.source = 2; r.file = file; r.preset = i; r.name = list[(size_t) i].name; proc.setSound (part, r); };
            overlay.two.setButtonText ("Built-in library"); overlay.two.onClick = [this, part] { builtIn (part); };
        }
        else { builtIn (part); return; }
        fileButton (part); overlay.two.setVisible (true);
    }
    void builtIn (int part)
    {
        std::vector<Overlay::Item> v; juce::StringArray groups; const auto& all = proc.library->list(); for (size_t i = 1; i < all.size(); ++i) groups.addIfNotAlreadyThere (all[i].category);
        for (auto& c : groups) { v.push_back ({ c, {}, 0, true }); for (int i = 1; i < (int) all.size(); ++i) if (all[(size_t) i].category == c) v.push_back ({ all[(size_t) i].name, {}, i }); }
        overlay.setBounds (12, 78, W - 24, H - 84); overlay.show ("Instrument for " + juce::String (partNames[part]).toLowerCase(), "Click to try one while the song plays. Double-click to choose it and close.", colour::part[part], v, 190);
        overlay.isCurrent = [this, part] (int i) { return proc.song().sounds[part].source == 0 && proc.library->list()[(size_t) i].name == proc.song().sounds[part].name; };
        overlay.onPick = [this, part] (int i) { SoundRef r; r.name = proc.library->list()[(size_t) i].name; if (! (r == proc.song().sounds[part])) proc.setSound (part, r); };
        fileButton (part);
    }
    void fileButton (int part)
    {
        overlay.one.setButtonText ("Open my own..."); overlay.one.setTooltip ("A SoundFont library (.sf2) or a single sample"); overlay.one.setVisible (true);
        overlay.one.onClick = [this, part]
        {
            chooser = std::make_unique<juce::FileChooser> ("Open a SoundFont library or a sample", juce::File(), "*.sf2;*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, part] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) loadFile (part, c.getResult()); });
        };
    }
    void tell (const juce::String& title, const juce::String& text) { juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle (title).withMessage (text).withButton ("OK").withAssociatedComponent (this), nullptr); }
    void loadFile (int part, const juce::File& f)
    {
        SoundRef r; r.file = f.getFullPathName(); juce::String e;
        if (f.hasFileExtension ("sf2")) { const auto list = readFontPresets (f, e); if (list.empty()) { tell ("Library not opened", e.isEmpty() ? juce::String ("That SoundFont has no instruments in it.") : e); return; } r.source = 2; r.name = list[0].name; proc.setSound (part, r); browseSounds (part); return; }
        if (Sound::fromFile (f, e) == nullptr) { tell ("Sample not opened", e); return; }
        r.source = 1; r.name = f.getFileNameWithoutExtension(); proc.setSound (part, r); overlay.setVisible (false);
    }
    void chordMenu (int i)
    {
        const int k = kind(); auto list = std::make_shared<std::vector<Option>> (options (proc.song(), k, i)); juce::PopupMenu m; const char* const titles[] = { "Made of your notes", "In the same key", "Outside the key" }; int group = -1, column = 0;
        for (size_t n = 0; n < list->size(); ++n)
        {
            const auto& o = (*list)[n]; if (o.group != group) { group = o.group; if (n > 0) m.addColumnBreak(); m.addSectionHeader (titles[group]); column = 0; } else if (++column % 18 == 0) m.addColumnBreak();
            m.addItem (proc.song().chordName (o.chord), [this, i, list, n] { const Chord c = (*list)[n].chord; cells.selected = i; editChord ([&c] (Chord& x) { x.root = c.root; x.quality = c.quality; x.shape = c.shape; x.inversion = -1; }); hear(); });
        }
        m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withMousePosition());
    }
    void versionMenu()
    {
        juce::PopupMenu m; if (proc.versions.empty()) m.addItem ("Press Keep to save the song as it is now", false, false, nullptr);
        for (int i = (int) proc.versions.size(); --i >= 0;) m.addItem (proc.versions[(size_t) i].name, [this, i] { proc.openVersion (i); });
        if (! proc.versions.empty()) { m.addSeparator(); juce::PopupMenu d; for (int i = (int) proc.versions.size(); --i >= 0;) d.addItem (proc.versions[(size_t) i].name, [this, i] { proc.removeVersion (i); }); m.addSubMenu ("Remove", d); }
        m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (versions).withDeletionCheck (*this));
    }
    void setMenu() { juce::PopupMenu m; for (auto& s : instrumentSets) { const char* n = s.name; m.addItem (n, [this, n] { proc.change ([n] (Song& x, Rng& r) { newSounds (x, r, n); }); }); } m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sets).withDeletionCheck (*this)); }
    void save()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save the song as MIDI", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (juce::String (songTypes[(size_t) proc.song().type].name) + " in " + keyName (proc.song().root, proc.song().scale)) + ".mid"), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c)
        {
            if (c.getResult() == juce::File()) return;
            const auto f = c.getResult().withFileExtension ("mid"); juce::TemporaryFile t (f); bool ok = false; { juce::FileOutputStream o (t.getFile()); ok = o.openedOk() && proc.midi (-1, -1).writeTo (o); } if (! ok || ! t.overwriteTargetFileWithTemporary()) tell ("MIDI not saved", "That folder could not be written to.");
        });
    }
    // A MIDI file dropped on the window selects the notes it uses.
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("mid;midi") && juce::File (f[0]).getParentDirectory() != Processor::dragFolder(); }     // never its own notes
    void filesDropped (const juce::StringArray& f, int, int) override { if (! proc.readNotesFrom (juce::File (f[0]))) tell ("No notes found", "That MIDI file has no notes in it."); }

    //==========================================================================
    void paint (Graphics& g) override
    {
        const auto& s = proc.song(); const bool flats = prefersFlats (s.root, s.scale); g.fillAll (colour::chassis);
        const float size = g.getInternalContext().getPhysicalPixelScaleFactor(); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (logo[size <= 1.2f ? 0 : size <= 2.4f ? 1 : 2], Rectangle<float> (14, 5, 118, 64), juce::RectanglePlacement::centred);
        words (g, "Phenom Chords", 144, 20, 180, 34, 25, true); box (g, { 12, 78, 1176, 118 }); box (g, { 12, 264, 1176, 242 });
        words (g, "Your notes", 24, 84, 90, 22, 16, true);
        juce::StringArray out; for (int i = 0; i < 12; ++i) if (has (s.leftOut(), i)) out.add (noteName (i, flats));
        juce::String fit = keyName (s.root, s.scale); juce::Colour tint = colour::soft;
        if (s.notes != s.madeFrom) { fit = "Press New song to use these notes"; tint = colour::part[1]; }
        else if (out.size() > 0) fit << ". Outside it: " << out.joinIntoString (", ");
        words (g, "Song key", 384, 84, 80, 22, 16, true); words (g, fit, 460, 84, 270, 22, 14, false, tint);
        const auto& t = songTypes[(size_t) s.type]; words (g, "Feel", 746, 84, 60, 22, 16, true); words (g, juce::String (meters[s.meter].name) + " at " + juce::String (bpm) + " BPM. " + t.name + " suits " + juce::String (t.bpm) + ".", 790, 84, 386, 22, 14, false, colour::soft);

        const int k = kind(); int times = 0; for (int o : s.order) times += o == k; juce::GlyphArrangement a; a.addLineOfText (font (19, true), kindNames[k], 0, 0); const int w = (int) std::ceil (a.getBoundingBox (0, -1, true).getWidth());
        words (g, kindNames[k], 24, 272, w + 4, 26, 19, true); if (times > 1) words (g, "plays " + juce::String (times) + " times", 32 + w, 273, 100, 26, 14, false, colour::soft);
        g.setColour (colour::line); g.fillRect (788, 274, 1, 222);
        if (auto* c = chord())
        {
            words (g, s.chordName (*c), 802, 272, 120, 28, 22, true); juce::StringArray n; for (int i = 0; i < 12; ++i) if (has (c->mask(), c->root + i)) n.add (noteName (c->root + i, flats));
            words (g, n.joinIntoString (" "), 924, 273, 130, 28, 14, false, colour::soft);
            words (g, "Keep whole", 802, 337, 90, 24, 14, true, colour::part[0]); words (g, "Break down", 802, 365, 90, 22, 14, true, colour::part[1]); words (g, "into notes that fill this chord's time", 892, 365, 280, 22, 13, false, colour::soft); words (g, "Note length", 802, 441, 90, 24, 14, true);
        }
        words (g, "Instruments", 14, 610, 90, 26, 16, true);
    }
    void resized() override
    {
        type.setBounds (330, 24, 210, 28); create.setBounds (546, 24, 84, 28); varyAll.setBounds (636, 24, 50, 28); undoB.setBounds (698, 24, 50, 28); redoB.setBounds (752, 24, 50, 28); keep.setBounds (814, 24, 50, 28); versions.setBounds (868, 24, 96, 28); play.setBounds (982, 24, 66, 28); volume.setBounds (1068, 8, 54, 60); meter.setBounds (1172, 12, 14, 52);
        picker.setBounds (24, 110, 340, 78); listen.setBounds (206, 84, 90, 22); clear.setBounds (312, 84, 52, 22);
        key.setBounds (384, 112, 104, 26); scale.setBounds (494, 112, 148, 26); only.setBounds (652, 112, 92, 26); time.setBounds (384, 148, 168, 26); rich.setBounds (558, 148, 172, 26);
        Dial* d[] = { &swing, &human, &gaps, &echoDial, &room }; for (int i = 0; i < 5; ++i) d[i]->setBounds (756 + i * 84, 114, 66, 72);
        strip.setBounds (12, 204, 1176, 52); cells.setBounds (24, 306, 752, 190); redo2.setBounds (246, 273, 84, 26); vary2.setBounds (334, 273, 48, 26); whole.setBounds (394, 273, 96, 26); breakAll.setBounds (494, 273, 82, 26); bars.setBounds (588, 273, 82, 26); loop.setBounds (680, 273, 96, 26);
        lock.setBounds (1120, 273, 60, 26); swap.setBounds (802, 304, 52, 26); choose.setBounds (858, 304, 66, 26); split.setBounds (928, 304, 46, 26); join.setBounds (978, 304, 46, 26); turn.setBounds (1036, 304, 140, 26);
        for (int i = 0; i < 3; ++i) plays[i]->setBounds (892 + i * 96, 337, 92, 25);
        for (int i = 3; i < numPlays; ++i) { const int c = (i - 3) % 5, r = (i - 3) / 5; plays[i]->setBounds (802 + c * 76, 388 + r * 25, 74, 23); }
        for (int i = 0; i < numGrids; ++i) grids[i]->setBounds (892 + i * 41, 442, 38, 24);
        under.setBounds (802, 473, 152, 24); toSection.setBounds (960, 473, 116, 24); toSong.setBounds (1080, 473, 100, 24); roll.setBounds (12, 514, 1176, 88);
        shuffle.setBounds (104, 610, 62, 26); sets.setBounds (170, 610, 72, 26); keepSounds.setBounds (252, 610, 130, 26); dragSong.setBounds (408, 610, 100, 26); dragSection.setBounds (514, 610, 112, 26); saveMidi.setBounds (632, 610, 92, 26); linked.setBounds (744, 610, 130, 26); followOn.setBounds (912, 610, 150, 26); midiOn.setBounds (1076, 610, 112, 26);
        for (int i = 0; i < numParts; ++i) parts[i]->setBounds (12 + i * 295, 642, 291, 160);
        overlay.setBounds (12, 78, W - 24, H - 84);
    }

    const juce::Image logo[3] { juce::ImageCache::getFromMemory (BinaryData::logo_160_png, BinaryData::logo_160_pngSize), juce::ImageCache::getFromMemory (BinaryData::logo_320_png, BinaryData::logo_320_pngSize), juce::ImageCache::getFromMemory (BinaryData::logo_640_png, BinaryData::logo_640_pngSize) };
    Processor& proc; int seen = -1, bpm = 0;
    juce::TextButton type, create { "New song" }, varyAll { "Vary" }, undoB { "Undo" }, redoB { "Redo" }, keep { "Keep" }, versions, play { "Play" }, clear { "Clear" }, redo2 { "New chords" }, vary2 { "Vary" }, whole { "Whole chords" }, breakAll { "Break down" },
        swap { "Swap" }, choose { "Choose..." }, split { "Split" }, join { "Join" }, toSection { "Use in section" }, toSong { "Use in song" }, shuffle { "Shuffle" }, sets { "Sets..." }, saveMidi { "Save MIDI..." };
    juce::ToggleButton listen { "Listen" }, only { "Only these" }, loop { "Loop section" }, lock { "Lock" }, under { "Hold chord under it" }, keepSounds { "Keep instruments" };
    juce::ComboBox key, scale, time, rich, bars, turn; NotePicker picker; Dial volume { "Master", colour::ink }, swing { "Swing", colour::neutral }, human { "Human", colour::neutral }, gaps { "Gaps", colour::neutral }, room { "Room", colour::neutral }, echoDial { "Echo time", colour::neutral };
    Strip strip; Cells cells; Roll roll; Meters meter; Toggle followOn, midiOn; phenom::LinkButton linked { proc.link }; juce::OwnedArray<juce::TextButton> plays, grids; juce::OwnedArray<PartStrip> parts;
    DragChip dragSong { "Drag song", colour::ink, [this] { return proc.writeMidi (-1, -1); } }, dragSection { "Drag section", colour::ink, [this] { return proc.writeMidi (-1, strip.selected); } };
    Overlay overlay; std::unique_ptr<juce::FileChooser> chooser;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), panel (p)
    {
        setLookAndFeel (&look); addAndMakeVisible (panel); tips.setLookAndFeel (&look); setResizable (true, true); setResizeLimits (Panel::W * 6 / 10, Panel::H * 6 / 10, Panel::W * 2, Panel::H * 2); getConstrainer()->setFixedAspectRatio ((double) Panel::W / Panel::H);
        float fit = 1;      // open smaller when the whole window would not fit on the screen
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) fit = juce::jlimit (0.6f, 1.0f, (float) (d->userArea.getHeight() - 90) / Panel::H);
        setSize (juce::roundToInt (Panel::W * fit), juce::roundToInt (Panel::H * fit)); panel.tick(); startTimerHz (30);
    }
    ~Editor() override { stopTimer(); tips.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / Panel::W)); }
    Panel& content() { return panel; }
private:
    void timerCallback() override { panel.tick(); }
    Look look; Panel panel; juce::TooltipWindow tips { this, 700 };
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

// Lets the test program draw the window without knowing how it is built. view: 0 main, 1 song types, 2 instruments.
juce::Image drawEditor (juce::AudioProcessorEditor& e, int view, int section, int chord)
{
    auto& ed = static_cast<Editor&> (e); ed.setSize (Panel::W, Panel::H); auto& p = ed.content(); p.select (section); p.cells.selected = chord; p.overlay.setVisible (false); if (view == 1) p.browseTypes(); if (view == 2) p.browseSounds (pRuns); p.refresh(); for (int i = 0; i < 3; ++i) p.tick();
    return ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.5f);
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new pc::Processor(); }
