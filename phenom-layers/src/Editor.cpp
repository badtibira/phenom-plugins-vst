#include "Widgets.h"
#include <BinaryData.h>

namespace pl
{
using juce::Rectangle; using Comp = juce::Component;

static void addAll (Comp& parent, std::initializer_list<Comp*> list) { for (auto* c : list) parent.addAndMakeVisible (c); }
static void bold (Comp& c) { c.getProperties().set ("bold", true); }

//==============================================================================
struct OrbPanel : Comp
{
    explicit OrbPanel (Processor& p) : proc (p), pad (p), on (p, orb_on, "Motion", colour::ink), sync (p, orb_sync, "Sync", colour::ink), path (p, orb_path), div (p, orb_div),
        rate (p, orb_rate, "Rate", colour::ink), depth (p, orb_depth, "Distance", colour::ink), blend (p, orb_blend, "Blend", colour::ink)
    {
        bold (on); addAll (*this, { &pad, &on, &sync, &path, &div, &rate, &depth, &blend });
        on.setTooltip ("Moves the orb by itself, so the sound travels between layers with no automation");
        blend.setTooltip ("How strongly the orb controls the layer levels"); depth.setTooltip ("How far the orb travels");
    }
    void tick() { pad.tick(); depth.tick(); blend.tick(); const bool s = proc.value (orb_sync) > 0.5f; div.setVisible (s); rate.setVisible (! s); }
    void resized() override
    {
        pad.setBounds (10, 10, 206, 206); const int x = 228, w = getWidth() - x - 10;
        on.setBounds (x, 12, w, 22); path.setBounds (x, 40, w, 24); sync.setBounds (x, 72, 56, 24); div.setBounds (x + 58, 72, w - 58, 24); rate.setBounds (x + 72, 66, 58, 54);
        depth.setBounds (x, 140, w / 2, 66); blend.setBounds (x + w / 2, 140, w / 2, 66);
    }
    Processor& proc; OrbView pad; Toggle on, sync; Choice path, div; Knob rate, depth, blend;
};

//==============================================================================
struct LayerCard : Comp, juce::FileDragAndDropTarget
{
    LayerCard (Processor& p, int l) : proc (p), layer (l), on (p, lp (l, a_on), juce::String::charToString ("ABCD"[l]), colour::layer[l]), view (p, l),
        level (p, lp (l, a_level), "Level", colour::layer[l]), pan (p, lp (l, a_pan), "Pan", colour::layer[l]), send (p, lp (l, a_rev), "Reverb", colour::layer[l])
    {
        bold (on); addAll (*this, { &on, &view, &name, &prev, &next, &level, &pan, &send }); view.setInterceptsMouseClicks (false, false);
        name.setTooltip ("Choose a sound"); name.onClick = [this] { choose(); onBrowse(); };
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; on.onClick = [this] { if (on.getToggleState()) choose(); };
    }
    void choose() { if (onSelect) onSelect(); }
    void step (int d)
    {
        const int n = (int) proc.library->list().size(); int i = (int) proc.value (lp (layer, a_src)) + d; if (i < 1) i = n - 1; if (i >= n) i = 1;
        proc.setValue (lp (layer, a_src), (float) i); choose();
    }
    void tick() { view.tick(); level.tick(); pan.tick(); send.tick(); const auto n = proc.soundName (layer); if (n != name.getButtonText()) name.setButtonText (n); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f); const auto c = colour::layer[layer];
        g.setColour (selected ? colour::panel.brighter (0.09f) : colour::panel); g.fillRoundedRectangle (r, 6);
        g.setColour (dropping ? colour::ink : selected ? c : colour::line); g.drawRoundedRectangle (r.reduced (selected ? 0.5f : 0), 6, selected || dropping ? 2.0f : 1.0f);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (9, 9); auto h = r.removeFromTop (24); on.setBounds (h.removeFromLeft (36)); next.setBounds (h.removeFromRight (20)); prev.setBounds (h.removeFromRight (20).translated (-3, 0)); h.removeFromRight (6); name.setBounds (h);
        auto k = r.removeFromBottom (62); const int w = k.getWidth() / 3; level.setBounds (k.removeFromLeft (w)); pan.setBounds (k.removeFromLeft (w)); send.setBounds (k);
        r.removeFromTop (8); r.removeFromBottom (8); view.setBounds (r);
    }
    void mouseDown (const juce::MouseEvent&) override { choose(); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { dropping = false; repaint(); load (juce::File (f[0])); }
    void load (const juce::File& f)
    {
        juce::String error; choose();
        if (! proc.importSample (layer, f, error))
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Sample not loaded").withMessage (error).withButton ("OK").withAssociatedComponent (this), nullptr);
    }
    Processor& proc; const int layer; bool selected = false, dropping = false; std::function<void()> onSelect, onBrowse;
    Toggle on; SoundView view; juce::TextButton name, prev { "<" }, next { ">" }; Knob level, pan, send;
};

//==============================================================================
struct LayerEditor : Comp
{
    LayerEditor (Processor& p, int l) : proc (p), layer (l), c (colour::layer[l]), ratio (p, lp (l, a_ratio)), ftype (p, lp (l, a_ftype)), arp (p, lp (l, a_arp), "Follows arp", c),
        ampView (p, lp (l, a_aa), c), filterView (p, lp (l, a_fa), c)
    {
        static const char* names[] = { "Play", "Reverse", "Grains" }; static const char* tips[] = { "Plays the sound normally", "Plays it backwards", "Breaks the sound into a cloud of tiny pieces that can hang still, drift or scatter" };
        for (int i = 0; i < 3; ++i) { auto* b = modes.add (new juce::TextButton (names[i])); b->setTooltip (tips[i]); addAndMakeVisible (b); b->onClick = [this, i] { proc.setValue (lp (layer, a_mode), (float) i); }; }
        auto add = [&] (juce::OwnedArray<Knob>& group, std::initializer_list<std::pair<int, const char*>> list) { for (auto& d : list) addAndMakeVisible (group.add (new Knob (p, lp (l, d.first), d.second, c))); };
        add (sound, { { a_pos, "Position" }, { a_size, "Size" }, { a_spray, "Spray" }, { a_fm, "FM" }, { a_oct, "Octave" }, { a_semi, "Semi" }, { a_fine, "Fine" }, { a_uni, "Unison" }, { a_det, "Detune" }, { a_width, "Width" } });
        add (filter, { { a_cut, "Cutoff" }, { a_res, "Resonance" }, { a_drv, "Drive" }, { a_fenv, "Envelope" }, { a_fkey, "Key track" } });
        add (amp, { { a_aa, "Attack" }, { a_ad, "Decay" }, { a_as, "Sustain" }, { a_ar, "Release" } }); add (fenv, { { a_fa, "Attack" }, { a_fd, "Decay" }, { a_fs, "Sustain" }, { a_fr, "Release" } });
        add (range, { { a_klo, "Low key" }, { a_khi, "High key" }, { a_dly, "Delay" }, { a_rev, "Reverb" } });
        addAll (*this, { &ratio, &ftype, &arp, &ampView, &filterView }); ratio.setTooltip ("Pitch of the FM tone, relative to the note"); arp.setTooltip ("Off: this layer holds the chord while the others are arpeggiated");
    }
    void tick()
    {
        const auto s = proc.currentSound (layer); const bool wave = s != nullptr && s->table != nullptr; const int mode = (int) proc.value (lp (layer, a_mode)); const bool grains = mode == playGrains && ! wave;
        for (int i = 0; i < 3; ++i) { modes[i]->setToggleState (mode == i && ! wave, juce::dontSendNotification); modes[i]->setEnabled (! wave); modes[i]->setAlpha (wave ? 0.35f : 1.0f); }
        // Three knobs change meaning with the kind of sound.
        sound[0]->setLabel (wave ? "Wave" : grains ? "Position" : "Start"); sound[1]->setLabel (wave ? "Sync" : "Size"); sound[2]->setLabel (wave ? "Drift" : "Spray");
        for (int i : { 1, 2 }) sound[i]->setAlpha (wave || grains ? 1.0f : 0.35f);
        sound[3]->setAlpha (grains ? 0.35f : 1.0f); ratio.setAlpha (grains ? 0.35f : 1.0f);
        for (auto* k : filter) k->setAlpha (proc.value (lp (layer, a_ftype)) > 0 || k == filter[2] ? 1.0f : 0.35f);
        filter[0]->setLabel ((int) proc.value (lp (layer, a_ftype)) == fltVowel ? "Vowel" : "Cutoff");
        for (auto* g : { &sound, &filter, &range }) for (auto* k : *g) k->tick();
        ampView.tick(); filterView.tick();
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::ink); g.setFont (font (15, true));
        g.setColour (c); g.fillRoundedRectangle (10, 11, 20, 20, 4); g.setColour (colour::face); g.drawText (juce::String::charToString ("ABCD"[layer]), 10, 11, 20, 20, juce::Justification::centred, false);
        g.setColour (colour::ink); g.drawText (proc.soundName (layer), 38, 9, 126, 24, juce::Justification::centredLeft, true);
        g.drawText ("Filter", 396, 9, 60, 24, juce::Justification::centredLeft, false); g.drawText ("Volume over time", 612, 9, 150, 24, juce::Justification::centredLeft, false);
        g.drawText ("Filter over time", 824, 9, 150, 24, juce::Justification::centredLeft, false); g.drawText ("Range and sends", 1036, 9, 130, 24, juce::Justification::centredLeft, false);
        g.setColour (colour::line); for (int x : { 385, 601, 813, 1025 }) g.fillRect (x, 12, 1, getHeight() - 24);
    }
    void resized() override
    {
        for (int i = 0; i < 3; ++i) modes[i]->setBounds (170 + i * 69, 9, 66, 24);
        const int top = 48, row = 92, kh = 74;
        for (int i = 0; i < 4; ++i) sound[i]->setBounds (10 + i * 72, top, 68, kh); ratio.setBounds (304, top + 16, 68, 24);
        for (int i = 0; i < 6; ++i) sound[4 + i]->setBounds (8 + i * 62, top + row, 60, kh);
        ftype.setBounds (446, 9, 146, 24); for (int i = 0; i < 5; ++i) filter[i]->setBounds (394 + (i % 3) * 68 + (i > 2 ? 34 : 0), top + (i / 3) * row, 66, kh);
        ampView.setBounds (612, top, 192, 84); filterView.setBounds (824, top, 192, 84);
        for (int i = 0; i < 4; ++i) { amp[i]->setBounds (610 + i * 49, top + row + 4, 48, 66); fenv[i]->setBounds (822 + i * 49, top + row + 4, 48, 66); }
        for (int i = 0; i < 4; ++i) range[i]->setBounds (1036 + (i % 2) * 66, 40 + (i / 2) * 78, 62, 70);
        arp.setBounds (1040, 200, 120, 24);
    }
    Processor& proc; const int layer; const juce::Colour c; Choice ratio, ftype; Toggle arp; EnvView ampView, filterView;
    juce::OwnedArray<juce::TextButton> modes; juce::OwnedArray<Knob> sound, filter, amp, fenv, range;
};

//==============================================================================
struct ModPanel : Comp
{
    explicit ModPanel (Processor& p) : proc (p)
    {
        for (int i = 0; i < numEnvs; ++i)
        {
            auto* c = chips.add (new SourceChip (srcEnv1 + i, "Env " + juce::String (i + 1))); addAndMakeVisible (c); c->onClick = [this, i] { env = i; show(); };
            addChildComponent (envs.add (new EnvView (p, env1_a + i * envStride, sourceColour (srcEnv1)))); const char* names[] = { "Attack", "Decay", "Sustain", "Release" };
            for (int k = 0; k < 4; ++k) addChildComponent (envKnobs.add (new Knob (p, env1_a + i * envStride + k, names[k], sourceColour (srcEnv1))));
        }
        for (int i = 0; i < numLfos; ++i)
        {
            auto* c = chips.add (new SourceChip (srcLfo1 + i, "LFO " + juce::String (i + 1))); addAndMakeVisible (c); c->onClick = [this, i] { lfo = i; show(); }; const int b = lfo1_shape + i * lfoStride;
            addChildComponent (lfos.add (new LfoView (p, i))); addChildComponent (shapes.add (new Choice (p, b))); addChildComponent (modes.add (new Choice (p, b + 4))); addChildComponent (divs.add (new Choice (p, b + 3)));
            addChildComponent (syncs.add (new Toggle (p, b + 2, "Sync", sourceColour (srcLfo1)))); addChildComponent (rates.add (new Knob (p, b + 1, "Rate", sourceColour (srcLfo1))));
        }
        for (int i = 0; i < 4; ++i) { addAndMakeVisible (macros.add (new Knob (p, macro1 + i, "Macro " + juce::String (i + 1), sourceColour (srcMacro1)))); auto* c = more.add (new SourceChip (srcMacro1 + i, juce::String (i + 1))); addAndMakeVisible (c); }
        for (auto& m : std::initializer_list<std::pair<int, const char*>> { { srcVelocity, "Velocity" }, { srcKey, "Key" }, { srcWheel, "Wheel" }, { srcPressure, "Pressure" }, { srcRandom, "Random" }, { srcOrbX, "Orb X" }, { srcOrbY, "Orb Y" } }) addAndMakeVisible (more.add (new SourceChip (m.first, m.second)));
        for (auto* c : more) c->selected = false;
        show();
    }
    void show()
    {
        for (int i = 0; i < numEnvs; ++i) { chips[i]->selected = i == env; envs[i]->setVisible (i == env); for (int k = 0; k < 4; ++k) envKnobs[i * 4 + k]->setVisible (i == env); }
        for (int i = 0; i < numLfos; ++i) { const bool v = i == lfo; chips[numEnvs + i]->selected = v; for (Comp* x : std::initializer_list<Comp*> { lfos[i], shapes[i], modes[i], syncs[i] }) x->setVisible (v); divs[i]->setVisible (false); rates[i]->setVisible (false); }
        tick(); repaint();
    }
    void tick() { for (auto* e : envs) if (e->isVisible()) e->tick(); lfos[lfo]->tick(); const bool s = proc.value (lfo1_sync + lfo * lfoStride) > 0.5f; divs[lfo]->setVisible (s); rates[lfo]->setVisible (! s); }
    void resized() override
    {
        for (int i = 0; i < 2; ++i) { chips[i]->setBounds (10 + i * 66, 4, 62, 22); envs[i]->setBounds (10, 34, 158, 98); for (int k = 0; k < 4; ++k) envKnobs[i * 4 + k]->setBounds (174 + k * 50, 50, 49, 66); }
        for (int i = 0; i < 4; ++i)
        {
            chips[2 + i]->setBounds (398 + i * 66, 4, 62, 22); lfos[i]->setBounds (398, 34, 176, 98); shapes[i]->setBounds (582, 38, 104, 24); modes[i]->setBounds (582, 68, 104, 24); syncs[i]->setBounds (582, 100, 56, 24); divs[i]->setBounds (640, 100, 76, 24); rates[i]->setBounds (650, 94, 56, 44);
            macros[i]->setBounds (742 + i * 62, 6, 60, 70); more[i]->setBounds (753 + i * 62, 82, 38, 22);
        }
        for (int i = 0; i < 7; ++i) more[4 + i]->setBounds (1000 + (i % 2) * 86, 6 + (i / 2) * 28, 80, 23);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::line); for (int x : { 386, 728, 990 }) g.fillRect (x, 6, 1, getHeight() - 14);
        g.setColour (colour::soft); g.setFont (font (13)); g.drawText ("Drag a tab or chip onto any knob to move it.", 742, 112, 240, 20, juce::Justification::centredLeft, true);
    }
    Processor& proc; int env = 0, lfo = 0; juce::OwnedArray<SourceChip> chips, more; juce::OwnedArray<EnvView> envs; juce::OwnedArray<LfoView> lfos; juce::OwnedArray<Knob> envKnobs, rates, macros; juce::OwnedArray<Choice> shapes, modes, divs; juce::OwnedArray<Toggle> syncs;
};

struct ArpPanel : Comp
{
    explicit ArpPanel (Processor& p) : on (p, arp_on, "Arpeggiator", sourceColour (srcVelocity)), latch (p, arp_latch, "Latch", sourceColour (srcVelocity)), mode (p, arp_mode), div (p, arp_div), steps (p)
    {
        bold (on); latch.setTooltip ("Keeps playing after you let go"); addAll (*this, { &on, &latch, &mode, &div, &steps });
        for (auto& d : std::initializer_list<std::pair<int, const char*>> { { arp_oct, "Octaves" }, { arp_gate, "Length" }, { arp_swing, "Swing" }, { arp_len, "Steps" } }) addAndMakeVisible (knobs.add (new Knob (p, d.first, d.second, sourceColour (srcVelocity))));
    }
    void tick() { steps.tick(); }
    void resized() override
    {
        on.setBounds (10, 6, 110, 24); latch.setBounds (140, 6, 70, 24); mode.setBounds (10, 42, 116, 24); div.setBounds (134, 42, 80, 24); for (int i = 0; i < 4; ++i) knobs[i]->setBounds (228 + i * 64, 24, 62, 74); steps.setBounds (498, 6, getWidth() - 508, getHeight() - 14);
    }
    void paint (juce::Graphics& g) override { g.setColour (colour::soft); g.setFont (font (13)); g.drawText ("Turn off \"Follows arp\" on a layer to hold its chord underneath.", 10, 108, 470, 20, juce::Justification::centredLeft, true); }
    Toggle on, latch; Choice mode, div; StepView steps; juce::OwnedArray<Knob> knobs;
};

struct FxPanel : Comp
{
    explicit FxPanel (Processor& p) : proc (p), dist (p, dist_on, "Distortion"), cho (p, cho_on, "Chorus"), pha (p, pha_on, "Phaser"), sync (p, dly_sync, "Sync"), mode (p, dist_mode), div (p, dly_div)
    {
        for (auto* t : { &dist, &cho, &pha }) bold (*t); addAll (*this, { &dist, &cho, &pha, &sync, &mode, &div });
        for (auto& d : std::initializer_list<std::pair<int, const char*>> { { dist_drive, "Drive" }, { dist_mix, "Mix" }, { cho_rate, "Rate" }, { cho_depth, "Depth" }, { cho_mix, "Mix" }, { pha_rate, "Rate" }, { pha_depth, "Depth" }, { pha_fb, "Feedback" }, { pha_mix, "Mix" },
            { dly_time, "Time" }, { dly_fb, "Feedback" }, { dly_tone, "Tone" }, { dly_level, "Level" }, { rev_size, "Size" }, { rev_damp, "Damping" }, { rev_shim, "Shimmer" }, { rev_level, "Level" }, { eq_low, "Low" }, { eq_high, "High" } }) addAndMakeVisible (knobs.add (new Knob (p, d.first, d.second, colour::neutral)));
    }
    void tick() { for (auto* k : knobs) k->tick(); const bool s = proc.value (dly_sync) > 0.5f; div.setVisible (s); knobs[9]->setVisible (! s); }
    void resized() override
    {
        dist.setBounds (12, 4, 90, 24); mode.setBounds (108, 4, 66, 24); cho.setBounds (202, 4, 90, 24); pha.setBounds (372, 4, 90, 24); sync.setBounds (672, 4, 56, 24); div.setBounds (590, 60, 66, 24);
        const int xs[] = { 22, 96, 198, 252, 306, 368, 422, 476, 530, 594, 664, 718, 772, 836, 890, 944, 998, 1064, 1118 }; for (int i = 0; i < 19; ++i) knobs[i]->setBounds (xs[i], 42, 54, 72);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::ink); g.setFont (font (14, true)); g.drawText ("Delay", 594, 4, 60, 24, juce::Justification::centredLeft, false); g.drawText ("Reverb", 840, 4, 80, 24, juce::Justification::centredLeft, false); g.drawText ("Tone", 1068, 4, 80, 24, juce::Justification::centredLeft, false);
        g.setColour (colour::line); for (int x : { 188, 363, 586, 829, 1057 }) g.fillRect (x, 6, 1, getHeight() - 14);
    }
    Processor& proc; Toggle dist, cho, pha, sync; Choice mode, div; juce::OwnedArray<Knob> knobs;
};

struct MatrixPanel : Comp
{
    struct Row : Comp
    {
        Row (Processor& p, int i) : proc (p), base (mod1_src + i * slotStride), src (p, base), dst (p, base + 1), att (p.state, specs[base + 2].id, amt)
        {
            amt.setSliderStyle (juce::Slider::LinearHorizontal); amt.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); amt.setDoubleClickReturnValue (true, 0);
            addAll (*this, { &src, &dst, &amt }); src.setTitle ("Source"); dst.setTitle ("Target"); amt.setTitle ("Amount");
        }
        void tick() { const auto c = sourceColour ((int) proc.value (base)).withAlpha (0.45f); if (c != amt.findColour (juce::Slider::trackColourId)) { amt.setColour (juce::Slider::trackColourId, c); amt.repaint(); } }
        void resized() override { auto r = getLocalBounds(); src.setBounds (r.removeFromLeft (82)); r.removeFromLeft (3); amt.setBounds (r.removeFromRight (62)); r.removeFromRight (3); dst.setBounds (r); }
        Processor& proc; const int base; Choice src, dst; juce::Slider amt; juce::AudioProcessorValueTreeState::SliderAttachment att;
    };
    explicit MatrixPanel (Processor& p) { for (int i = 0; i < numSlots; ++i) addAndMakeVisible (rows.add (new Row (p, i))); }
    void tick() { for (auto* r : rows) r->tick(); }
    void resized() override { const int w = (getWidth() - 20 - 30) / 4; for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (10 + (i / 6) * (w + 10), 1 + (i % 6) * 45 / 2, w, 21); }
    juce::OwnedArray<Row> rows;
};

//==============================================================================
// Covers the panels while you look for a preset or a sound. The keyboard stays in reach, so every
// click can be heard before you decide.
struct Browser : Comp
{
    struct Item { juce::String name, category; int index; juce::File file; };
    struct List : Comp
    {
        explicit List (Browser& b) : owner (b) {}
        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < (int) shown.size(); ++i)
            {
                const auto r = cell (i).toFloat().reduced (2, 1.5f); const auto& it = shown[(size_t) i];
                if (it.index == -2) { g.setColour (colour::soft); g.setFont (font (13.5f, true)); g.drawText (it.name, r.withTrimmedLeft (8), juce::Justification::centredLeft, true); continue; }
                const bool now = owner.isCurrent (it);
                if (now || i == over) { g.setColour (now ? owner.accent() : colour::raised); g.fillRoundedRectangle (r, 4); }
                g.setColour (now ? colour::face : colour::ink); g.setFont (font (15)); g.drawText (it.name, r.withTrimmedLeft (8), juce::Justification::centredLeft, true);
            }
            if (shown.empty()) { g.setColour (colour::soft); g.setFont (font (15)); g.drawText (owner.search.isEmpty() ? "Nothing saved here yet. Use Save to keep a sound." : "Nothing matches that search.", 10, 6, 400, 24, juce::Justification::centredLeft, false); }
        }
        Rectangle<int> cell (int i) const { return { (i / rowCount) * 184, (i % rowCount) * 26, 180, 26 }; }
        int at (juce::Point<int> p) const { if (p.x < 0 || p.y < 0 || p.y >= rowCount * 26) return -1; const int i = p.x / 184 * rowCount + p.y / 26; return i < (int) shown.size() && shown[(size_t) i].index != -2 ? i : -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int i = at (e.getPosition()); if (i != over) { over = i; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = at (e.getPosition()); if (i >= 0) { owner.use (shown[(size_t) i]); repaint(); } }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (at (e.getPosition()) >= 0) owner.close(); }
        Browser& owner; std::vector<Item> shown; int over = -1, rowCount = 21;
    };
    explicit Browser (Processor& p) : proc (p), list (*this)
    {
        addAll (*this, { &find, &view, &done, &file }); view.setViewedComponent (&list, false); view.setScrollBarsShown (false, true);
        find.setFont (font (15)); find.setTextToShowWhenEmpty ("Search", colour::soft); find.onTextChange = [this] { search = find.getText().trim(); fill(); };
        done.onClick = [this] { close(); }; file.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Choose a sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile() && layer >= 0) { onFile (layer, c.getResult()); close(); } });
        };
    }
    juce::Colour accent() const { return layer >= 0 ? colour::layer[layer] : colour::ink; }
    void open (int forLayer)        // -1 for presets
    {
        layer = forLayer; items.clear(); category = "All"; search = {}; find.setText ({}, false); file.setVisible (layer >= 0);
        if (layer < 0)
        {
            for (int i = 0; i < (int) factoryPresets.size(); ++i) items.push_back ({ factoryPresets[(size_t) i].name, factoryPresets[(size_t) i].category, i, {} });
            for (auto& f : Processor::savedPresets()) items.push_back ({ f.getFileNameWithoutExtension(), "Yours", -1, f });
        }
        else { const auto& all = proc.library->list(); for (int i = 1; i < (int) all.size(); ++i) items.push_back ({ all[(size_t) i].name, all[(size_t) i].category, i, {} }); }
        juce::StringArray names { "All" }; for (auto& i : items) names.addIfNotAlreadyThere (i.category);
        std::stable_sort (items.begin(), items.end(), [&names] (const Item& x, const Item& y) { return names.indexOf (x.category) < names.indexOf (y.category); });
        if (layer < 0) names.addIfNotAlreadyThere ("Yours");
        tabs.clear();
        for (auto& n : names) { auto* b = tabs.add (new juce::TextButton (n)); addAndMakeVisible (b); b->onClick = [this, n] { category = n; fill(); }; }
        resized(); fill(); setVisible (true); toFront (false); view.setViewPosition (0, 0);
    }
    void close() { setVisible (false); }
    void fill()
    {
        for (auto* b : tabs) b->setToggleState (b->getButtonText() == category, juce::dontSendNotification);
        list.shown.clear(); juce::String last;
        for (auto& i : items)
        {
            if ((category != "All" && i.category != category) || (search.isNotEmpty() && ! i.name.containsIgnoreCase (search) && ! i.category.containsIgnoreCase (search))) continue;
            if (i.category != last && category == "All") { last = i.category; if ((int) list.shown.size() % list.rowCount == list.rowCount - 1) list.shown.push_back ({ {}, {}, -2, {} }); list.shown.push_back ({ i.category, {}, -2, {} }); }
            list.shown.push_back (i);
        }
        const int columns = juce::jmax (1, ((int) list.shown.size() + list.rowCount - 1) / list.rowCount); list.setSize (juce::jmax (view.getWidth(), columns * 184), list.rowCount * 26); list.over = -1; list.repaint();
    }
    bool isCurrent (const Item& i) const { return layer >= 0 ? (int) proc.value (lp (layer, a_src)) == i.index : proc.presetName == i.name; }
    void use (const Item& i)
    {
        if (layer >= 0) { proc.setValue (lp (layer, a_src), (float) i.index); if (proc.value (lp (layer, a_on)) < 0.5f) proc.setValue (lp (layer, a_on), 1); }
        else { proc.remember(); if (i.index >= 0) proc.loadFactoryPreset (i.index); else proc.loadPreset (i.file); }
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6); g.setColour (layer >= 0 ? accent() : colour::line); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 6, 1.5f);
        g.setColour (colour::ink); g.setFont (font (19, true)); g.drawText (layer >= 0 ? "Sounds for layer " + juce::String::charToString ("ABCD"[layer]) : juce::String ("Presets"), 16, 12, 160, 28, juce::Justification::centredLeft, false);
        g.setColour (colour::soft); g.setFont (font (14)); g.drawText ("Click to try one with the keys below. Double-click to choose it and close.", 190, 12, 560, 28, juce::Justification::centredLeft, false);
        g.setColour (colour::line); g.fillRect (176, 52, 1, getHeight() - 68);
    }
    void resized() override
    {
        done.setBounds (getWidth() - 88, 13, 72, 26); file.setBounds (getWidth() - 262, 13, 164, 26); find.setBounds (16, 52, 148, 28);
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds (16, 90 + i * 31, 148, 27); view.setBounds (190, 52, getWidth() - 204, getHeight() - 64); list.rowCount = juce::jmax (1, (view.getHeight() - 14) / 26);
    }
    Processor& proc; int layer = -1; std::vector<Item> items; juce::String category { "All" }, search; std::function<void (int, juce::File)> onFile;
    List list; juce::Viewport view; juce::TextEditor find; juce::TextButton done { "Done" }, file { "Use your own sample..." }; juce::OwnedArray<juce::TextButton> tabs; std::unique_ptr<juce::FileChooser> chooser;
};

struct Meter : Comp
{
    explicit Meter (Processor& p) : proc (p) {}
    void tick() { const float now = juce::jmax (proc.peak.exchange (0), level * 0.86f); if (std::abs (now - level) > 0.0005f) { level = now; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); g.setColour (colour::screen); g.fillRoundedRectangle (r, 2); const float n = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level) + 48) / 48);
        g.setColour (sourceColour (srcVelocity)); g.fillRoundedRectangle (r.reduced (2).withTop (r.getBottom() - 2 - (r.getHeight() - 4) * n), 1.5f);
    }
    Processor& proc; float level = 0;
};

struct Keys : juce::MidiKeyboardComponent
{
    explicit Keys (Processor& p) : MidiKeyboardComponent (p.keyboard, horizontalKeyboard)
    {
        setAvailableRange (24, 108); setOctaveForMiddleC (5); setWantsKeyboardFocus (false); setScrollButtonsVisible (false); setBlackNoteLengthProportion (0.62f); setVelocity (0.8f, true);
        setColour (whiteNoteColourId, colour::ink); setColour (blackNoteColourId, colour::face); setColour (keySeparatorLineColourId, colour::soft); setColour (mouseOverKeyOverlayColourId, colour::layer[1].withAlpha (0.25f));
        setColour (keyDownOverlayColourId, colour::layer[1].withAlpha (0.85f)); setColour (textLabelColourId, colour::panel); setColour (shadowColourId, juce::Colours::transparentBlack);
    }
    void resized() override { setKeyWidth ((float) getWidth() / 50.0f); MidiKeyboardComponent::resized(); }
};

//==============================================================================
class Panel : public Comp, public juce::DragAndDropContainer
{
public:
    static constexpr int W = 1200, H = 800;
    explicit Panel (Processor& p) : proc (p), orb (p), mods (p), arp (p), fx (p), matrix (p), browser (p), meter (p), keys (p), voice (p, voice_mode), glideKnob (p, glide, "Glide", colour::ink), bendKnob (p, bend, "Bend", colour::ink), touch (p, vel_sens, "Touch", colour::ink), volume (p, master, "Master", colour::ink)
    {
        for (int l = 0; l < numLayers; ++l)
        {
            auto* c = cards.add (new LayerCard (p, l)); addAndMakeVisible (c); addChildComponent (editors.add (new LayerEditor (p, l)));
            c->onSelect = [this, l] { select (l); }; c->onBrowse = [this, l] { browser.open (l); };
        }
        browser.onFile = [this] (int l, juce::File f) { cards[l]->load (f); };
        addAll (*this, { &orb, &prev, &name, &next, &save, &vary, &invent, &undo, &linked, &voice, &glideKnob, &bendKnob, &touch, &volume, &meter, &keys });
        Comp* pages[] = { &mods, &arp, &fx, &matrix }; const char* titles[] = { "Modulate", "Arpeggiator", "Effects", "Matrix" };
        for (int i = 0; i < 4; ++i) { addChildComponent (pages[i]); auto* b = tabs.add (new juce::TextButton (titles[i])); addAndMakeVisible (b); b->onClick = [this, i] { showPage (i); }; }
        addChildComponent (browser);
        name.onClick = [this] { if (browser.isVisible() && browser.layer < 0) browser.close(); else browser.open (-1); }; name.setTooltip ("Browse presets");
        prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); }; save.onClick = [this] { savePreset(); };
        vary.onClick = [this] { proc.vary (0.6f); }; vary.setTooltip ("Makes a fresh variation of this sound. Click again to go further.");
        invent.onClick = [this] { proc.invent(); }; invent.setTooltip ("Builds a completely new sound from the library"); undo.onClick = [this] { proc.undo(); }; undo.setTooltip ("Goes back to the sound you had before");
        select (0); showPage (0); setSize (W, H);
    }
    void select (int l) { chosen = l; for (int i = 0; i < numLayers; ++i) { cards[i]->selected = i == l; editors[i]->setVisible (i == l); cards[i]->repaint(); } repaint(); }
    void showPage (int n) { page = n; Comp* pages[] = { &mods, &arp, &fx, &matrix }; for (int i = 0; i < 4; ++i) { pages[i]->setVisible (i == n); tabs[i]->setToggleState (i == n, juce::dontSendNotification); } }
    void stepPreset (int d)
    {
        const int n = (int) factoryPresets.size(); int at = d > 0 ? -1 : 0; for (int i = 0; i < n; ++i) if (proc.presetName == factoryPresets[(size_t) i].name) at = i;
        proc.remember(); proc.loadFactoryPreset ((at + d + n) % n);
    }
    void savePreset()
    {
        Processor::presetFolder().createDirectory(); chooser = std::make_unique<juce::FileChooser> ("Save preset", Processor::presetFolder().getChildFile (juce::File::createLegalFileName (proc.presetName.replace (" *", "")) + ".phenomlayers"), "*.phenomlayers");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c)
        {
            if (c.getResult() == juce::File()) return;
            if (! proc.savePreset (c.getResult().withFileExtension ("phenomlayers"))) juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Preset not saved").withMessage ("That folder could not be written to.").withButton ("OK").withAssociatedComponent (this), nullptr);
        });
    }
    void tick()
    {
        if (name.getButtonText() != proc.presetName) { name.setButtonText (proc.presetName); browser.list.repaint(); editors[chosen]->repaint(); }
        undo.setEnabled (proc.canUndo()); undo.setAlpha (proc.canUndo() ? 1.0f : 0.4f); meter.tick();
        orb.tick(); for (auto* c : cards) c->tick();
        const auto s = proc.soundName (chosen); if (s != seenSound) { seenSound = s; editors[chosen]->repaint(); browser.list.repaint(); }
        if (! browser.isVisible()) { editors[chosen]->tick(); if (page == 0) mods.tick(); else if (page == 1) arp.tick(); else if (page == 2) fx.tick(); else matrix.tick(); }
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (colour::chassis);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor(); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (logo[scale <= 1.2f ? 0 : scale <= 2.4f ? 1 : 2], Rectangle<float> (14, 5, 118, 64), juce::RectanglePlacement::centred);
        g.setColour (colour::ink); g.setFont (font (25, true)); g.drawText ("Phenom Layers", 144, 20, 170, 34, juce::Justification::centredLeft, false);
        for (auto r : { Rectangle<int> (12, 78, 380, 226), Rectangle<int> (12, 312, 1176, 240), Rectangle<int> (12, 560, 1176, 172) })
        { g.setColour (colour::panel); g.fillRoundedRectangle (r.toFloat(), 6); g.setColour (colour::line); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6, 1); }
        g.setColour (colour::layer[chosen]); g.drawRoundedRectangle (Rectangle<float> (12.75f, 312.75f, 1174.5f, 238.5f), 6, 1.5f);
    }
    void resized() override
    {
        prev.setBounds (318, 24, 24, 28); name.setBounds (345, 24, 136, 28); next.setBounds (484, 24, 24, 28); save.setBounds (514, 24, 48, 28); vary.setBounds (572, 24, 46, 28); invent.setBounds (622, 24, 82, 28); undo.setBounds (708, 24, 48, 28); linked.setBounds (766, 24, 112, 28);
        voice.setBounds (886, 26, 72, 24); glideKnob.setBounds (966, 8, 50, 62); bendKnob.setBounds (1016, 8, 50, 62); touch.setBounds (1066, 8, 50, 62); volume.setBounds (1116, 8, 50, 62); meter.setBounds (1174, 12, 12, 52);
        orb.setBounds (12, 78, 380, 226); for (int l = 0; l < numLayers; ++l) { cards[l]->setBounds (400 + l * 198, 78, 194, 226); editors[l]->setBounds (12, 312, 1176, 240); }
        for (int i = 0; i < 4; ++i) tabs[i]->setBounds (22 + i * 98, 566, 94, 24); for (Comp* c : std::initializer_list<Comp*> { &mods, &arp, &fx, &matrix }) c->setBounds (12, 594, 1176, 138);
        browser.setBounds (12, 78, 1176, 654); keys.setBounds (12, 740, 1176, 52);
    }
    // Three sizes, so the logo stays sharp at any window size.
    const juce::Image logo[3] { juce::ImageCache::getFromMemory (BinaryData::logo_160_png, BinaryData::logo_160_pngSize),
        juce::ImageCache::getFromMemory (BinaryData::logo_320_png, BinaryData::logo_320_pngSize), juce::ImageCache::getFromMemory (BinaryData::logo_640_png, BinaryData::logo_640_pngSize) };
    Processor& proc; int chosen = 0, page = 0; juce::String seenSound; OrbPanel orb; juce::OwnedArray<LayerCard> cards; juce::OwnedArray<LayerEditor> editors; ModPanel mods; ArpPanel arp; FxPanel fx; MatrixPanel matrix; Browser browser; Meter meter; Keys keys;
    juce::TextButton prev { "<" }, name, next { ">" }, save { "Save" }, vary { "Vary" }, invent { "New sound" }, undo { "Undo" }; phenom::LinkButton linked { proc.link }; juce::OwnedArray<juce::TextButton> tabs; Choice voice; Knob glideKnob, bendKnob, touch, volume; std::unique_ptr<juce::FileChooser> chooser;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), panel (p)
    {
        setLookAndFeel (&look); addAndMakeVisible (panel); tips.setLookAndFeel (&look);
        setResizable (true, true); setResizeLimits (Panel::W * 6 / 10, Panel::H * 6 / 10, Panel::W * 2, Panel::H * 2);
        getConstrainer()->setFixedAspectRatio ((double) Panel::W / Panel::H);
        float fit = 1;      // open smaller when the whole window would not fit on the screen
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) fit = juce::jlimit (0.6f, 1.0f, (float) (d->userArea.getHeight() - 90) / Panel::H);
        setSize (juce::roundToInt (Panel::W * fit), juce::roundToInt (Panel::H * fit)); panel.tick(); startTimerHz (30);
    }
    ~Editor() override { stopTimer(); tips.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / Panel::W)); }
    // For screenshots: shows a page of the lower panel, or a browser (-1 presets, 0 to 3 a layer).
    void showPage (int n, int layer) { panel.showPage (n); panel.select (layer); panel.tick(); }
    void showBrowser (int layer) { panel.browser.open (layer); }
    void refresh() { panel.tick(); }
private:
    void timerCallback() override { panel.tick(); }
    Look look; Panel panel; juce::TooltipWindow tips { this, 700 };
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

// Lets the test program draw the window without knowing how it is built.
juce::Image drawEditor (juce::AudioProcessorEditor& e, int page, int layer, int browser)
{
    auto& ed = static_cast<Editor&> (e); ed.setSize (Panel::W, Panel::H); if (browser >= -1) ed.showBrowser (browser); else ed.showPage (page, layer);
    for (int i = 0; i < 3; ++i) ed.refresh();
    return ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.5f);
}
}
