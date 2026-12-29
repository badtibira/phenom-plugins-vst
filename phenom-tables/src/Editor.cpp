#include "Widgets.h"
#include <BinaryData.h>

namespace tf
{
using juce::Rectangle;

struct OscPanel : juce::Component
{
    OscPanel (Processor& p, int o) : proc (p), osc (o), c (o == 0 ? colour::a : colour::b), on (p, a_on + o * oscStride, o == 0 ? "A" : "B", c), warp (p, a_warp + o * oscStride),
        toFilter (p, a_filt + o * oscStride, "Filter", c), view (p, o)
    {
        on.getProperties().set ("bold", true);
        static const std::pair<int, const char*> defs[] = { { a_pos, "Position" }, { a_warpamt, "Warp" }, { a_uni, "Unison" }, { a_det, "Detune" }, { a_blend, "Blend" }, { a_width, "Width" }, { a_pan, "Pan" },
            { a_oct, "Octave" }, { a_semi, "Semi" }, { a_fine, "Fine" }, { a_phase, "Phase" }, { a_rand, "Random" }, { a_level, "Level" } };
        for (auto& d : defs) addAndMakeVisible (knobs.add (new Knob (p, d.first + o * oscStride, d.second, c)));
        for (juce::Component* x : { (juce::Component*) &on, (juce::Component*) &warp, (juce::Component*) &toFilter, (juce::Component*) &view, (juce::Component*) &name, (juce::Component*) &prev, (juce::Component*) &next }) addAndMakeVisible (x);
        prev.setTitle ("Previous wavetable"); next.setTitle ("Next wavetable"); warp.setTooltip ("How the Warp knob bends the wave");
        toFilter.setTooltip ("Send this oscillator through the filter");
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; name.onClick = [this] { menu(); };
    }
    void step (int by)
    {
        const int id = a_table + osc * oscStride, n = tableNames().size() - 1;
        const int now = juce::jmax (1, (int) proc.value (id));
        proc.setValue (id, (float) (1 + (now - 1 + by + n) % n));
    }
    void menu()
    {
        juce::PopupMenu m; const auto names = tableNames(); const int id = a_table + osc * oscStride, now = (int) proc.value (id);
        for (int i = 1; i < names.size(); ++i) m.addItem (names[i], true, i == now, [this, id, i] { proc.setValue (id, (float) i); });
        const auto theirs = proc.link.tables();
        if (! theirs.isEmpty())
        {
            m.addSeparator(); m.addSectionHeader ("From your other Phenom plugins"); const auto from = proc.sharedName (osc);
            for (auto& t : theirs) m.addItem (t, true, t == from, [this, t] { proc.useShared (osc, t); });
        }
        m.addSeparator();
        m.addItem ("Import a wavetable (WAV)...", [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Import a wavetable", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safe = juce::Component::SafePointer<OscPanel> (this)] (const juce::FileChooser& f) { if (safe != nullptr && f.getResult().existsAsFile()) safe->view.load (f.getResult()); });
        });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name).withDeletionCheck (*this));
    }
    void tick() { view.tick(); if (auto t = proc.currentTable (osc)) name.setButtonText (t->name); for (auto* k : knobs) k->tick(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8); auto h = r.removeFromTop (24);
        on.setBounds (h.removeFromLeft (42)); prev.setBounds (h.removeFromLeft (22)); h.removeFromLeft (3); name.setBounds (h.removeFromLeft (126)); h.removeFromLeft (3); next.setBounds (h.removeFromLeft (22));
        toFilter.setBounds (h.removeFromRight (62)); h.removeFromRight (8); warp.setBounds (h.removeFromRight (84));
        r.removeFromTop (7); view.setBounds (r.removeFromTop (r.getHeight() - 134)); r.removeFromTop (8);
        const int w = r.getWidth() / 7;
        for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (r.getX() + (i % 7) * w + (i >= 7 ? w / 2 : 0), r.getY() + (i / 7) * 64, w, 60);
    }
    Processor& proc; const int osc; juce::Colour c; Toggle on; Choice warp; Toggle toFilter; TableView view;
    juce::TextButton name, prev { "<" }, next { ">" }; juce::OwnedArray<Knob> knobs; std::unique_ptr<juce::FileChooser> chooser;
};

struct FilterPanel : juce::Component
{
    explicit FilterPanel (Processor& p) : on (p, flt_on, "Filter", juce::Colour (0xffc58a08)), type (p, flt_type), view (p)
    {
        on.getProperties().set ("bold", true); for (juce::Component* x : { (juce::Component*) &on, (juce::Component*) &type, (juce::Component*) &view }) addAndMakeVisible (x);
        for (auto& d : std::initializer_list<std::pair<int, const char*>> { { flt_cut, "Cutoff" }, { flt_res, "Resonance" }, { flt_drive, "Drive" }, { flt_key, "Key track" }, { flt_mix, "Mix" } })
            addAndMakeVisible (knobs.add (new Knob (p, d.first, d.second, colour::neutral)));
    }
    void tick() { view.tick(); for (auto* k : knobs) k->tick(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8); auto h = r.removeFromTop (24); type.setBounds (h.removeFromRight (104)); on.setBounds (h.removeFromLeft (90));
        auto k = r.removeFromBottom (66); const int w = k.getWidth() / knobs.size();
        for (auto* x : knobs) x->setBounds (k.removeFromLeft (w));
        r.removeFromTop (7); r.removeFromBottom (8); view.setBounds (r);
    }
    Toggle on; Choice type; FilterView view; juce::OwnedArray<Knob> knobs;
};

// Moves both wavetables from one control, with no automation or modulation to set up.
struct MotionPanel : juce::Component
{
    struct Track : juce::Component
    {
        explicit Track (Processor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat(); g.setColour (colour::screen); g.fillRoundedRectangle (r, 4);
            const juce::Colour ca (0xffff7757), cb (0xff45c4d6); const float left = 24, w = r.getWidth() - 40;
            const bool on = proc.value (mot_on) > 0.5f; const int mode = (int) proc.value (mot_mode);
            const float amount = proc.liveVoice ? proc.liveMod[destForParam (mot_amt)].load() : proc.value (mot_amt), m = proc.liveMotion;
            auto rail = [&] (float y, float at, juce::Colour c)
            {
                g.setColour (colour::grid); g.fillRoundedRectangle (left, y - 1.5f, w, 3, 1.5f);
                g.setColour (on ? c : colour::soft); g.fillEllipse (Rectangle<float> (9, 9).withCentre ({ left + w * at, y }));
            };
            g.setFont (font (13, true)); const float h = r.getHeight();
            auto letter = [&] (const char* t, float x, float y, juce::Colour c) { g.setColour (on ? c : colour::soft); g.drawText (t, Rectangle<float> (14, 14).withCentre ({ x, y }), juce::Justification::centred, false); };
            if (mode == motMorph)
            {
                const float x = 0.5f + 0.5f * amount * m;
                letter ("A", 13, h / 2, ca); letter ("B", r.getWidth() - 8, h / 2, cb); rail (h / 2, on ? x : 0.0f, ca.interpolatedWith (cb, x));
            }
            else
                for (int o = 0; o < 2; ++o)
                {
                    const float y = h * (o == 0 ? 0.3f : 0.7f), base = proc.value (a_pos + o * oscStride);
                    const float at = on ? motionPosition (base, amount, o == 1 && mode == motOpposite ? -m : m) : base;
                    letter (o == 0 ? "A" : "B", 13, y, o == 0 ? ca : cb); rail (y, at, o == 0 ? ca : cb);
                }
        }
        Processor& proc;
    };
    explicit MotionPanel (Processor& p) : proc (p), on (p, mot_on, "Motion", juce::Colour (0xff4d7a3a)), sync (p, mot_sync, "Sync", juce::Colour (0xff4d7a3a)), shape (p, mot_shape), div (p, mot_div),
        rate (p, mot_rate, "Rate", colour::neutral), amount (p, mot_amt, "Amount", juce::Colour (0xff4d7a3a)), track (p)
    {
        on.getProperties().set ("bold", true); on.setTooltip ("Sweeps both wavetables on their own, in time with the song");
        // Motion needs both oscillators, so switching it on by hand brings in B.
        on.onClick = [this] { if (on.getToggleState()) for (int id : { a_on, b_on }) if (proc.value (id) < 0.5f) proc.setValue (id, 1); };
        static const char* tips[] = { "Both tables sweep the same way", "One table sweeps up while the other sweeps down", "The sound blends from A to B and back" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = modes.add (new juce::TextButton (choicesFor (mot_mode)[i])); addAndMakeVisible (b); b->setTooltip (tips[i]);
            b->onClick = [this, i] { proc.setValue (mot_mode, (float) i); tick(); };
        }
        for (juce::Component* x : std::initializer_list<juce::Component*> { &on, &sync, &shape, &div, &rate, &amount, &track }) addAndMakeVisible (x);
    }
    void tick()
    {
        for (int i = 0; i < 3; ++i) modes[i]->setToggleState ((int) proc.value (mot_mode) == i, juce::dontSendNotification);
        const bool s = proc.value (mot_sync) > 0.5f; div.setVisible (s); rate.setVisible (! s); amount.tick();
        const float now = proc.liveMotion + 10 * proc.value (mot_on) + 100 * proc.value (mot_mode) + proc.value (mot_amt) * 7 + proc.value (a_pos) * 3 + proc.value (b_pos) * 5;
        if (std::abs (now - seen) > 0.002f || (proc.liveVoice && proc.value (mot_on) > 0.5f)) { seen = now; track.repaint(); }
    }
    void resized() override
    {
        on.setBounds (10, 16, 74, 24); for (int i = 0; i < 3; ++i) modes[i]->setBounds (90 + i * 75, 16, 72, 24);
        shape.setBounds (326, 16, 94, 24); sync.setBounds (432, 16, 56, 24); div.setBounds (492, 16, 74, 24); rate.setBounds (500, 3, 58, 52);
        amount.setBounds (574, 3, 60, 52); track.setBounds (644, 8, 170, 40);
    }
    Processor& proc; Toggle on, sync; Choice shape, div; Knob rate, amount; Track track; juce::OwnedArray<juce::TextButton> modes; float seen = -1;
};

struct MixPanel : juce::Component     // sub oscillator and noise
{
    explicit MixPanel (Processor& p) : subOn (p, sub_on, "Sub", colour::neutral), noiseOn (p, noise_on, "Noise", colour::neutral), subFilter (p, sub_filt, "Filter", colour::neutral), noiseFilter (p, noise_filt, "Filter", colour::neutral),
        shape (p, sub_shape), octave (p, sub_oct, "Octave", colour::neutral), level (p, sub_level, "Level", colour::neutral), color (p, noise_color, "Color", colour::neutral), noise (p, noise_level, "Level", colour::neutral)
    {
        subOn.getProperties().set ("bold", true); noiseOn.getProperties().set ("bold", true);
        for (juce::Component* x : std::initializer_list<juce::Component*> { &subOn, &noiseOn, &subFilter, &noiseFilter, &shape, &octave, &level, &color, &noise }) addAndMakeVisible (x);
    }
    void tick() { level.tick(); color.tick(); noise.tick(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8); auto l = r.removeFromLeft (r.getWidth() / 2 + 6); r.removeFromLeft (10);
        subOn.setBounds (l.removeFromTop (24)); noiseOn.setBounds (r.removeFromTop (24));
        subFilter.setBounds (l.removeFromBottom (22)); noiseFilter.setBounds (r.removeFromBottom (22));
        l.removeFromTop (4); shape.setBounds (l.removeFromTop (24).withTrimmedRight (6)); l.removeFromTop (10);
        auto k = l.removeFromTop (58); octave.setBounds (k.removeFromLeft (k.getWidth() / 2)); level.setBounds (k);
        r.removeFromTop (2); const int h = (r.getHeight() - 4) / 2; color.setBounds (r.removeFromTop (h)); r.removeFromTop (4); noise.setBounds (r);
    }
    Toggle subOn, noiseOn, subFilter, noiseFilter; Choice shape; Knob octave, level, color, noise;
};

struct EnvPanel : juce::Component
{
    explicit EnvPanel (Processor& p)
    {
        for (int i = 0; i < numEnvs; ++i)
        {
            auto* c = chips.add (new SourceChip (srcEnv1 + i, i == 0 ? "Env 1 Amp" : "Env " + juce::String (i + 1))); addAndMakeVisible (c); c->onClick = [this, i] { show (i); };
            addChildComponent (views.add (new EnvView (p, i)));
            const char* names[] = { "Attack", "Decay", "Sustain", "Release" };
            for (int k = 0; k < 4; ++k) addChildComponent (knobs.add (new Knob (p, env1_a + i * envStride + k, names[k], sourceColour (srcEnv1))));
        }
        show (0);
    }
    void show (int n)
    {
        for (int i = 0; i < numEnvs; ++i) { chips[i]->selected = i == n; views[i]->setVisible (i == n); for (int k = 0; k < 4; ++k) knobs[i * 4 + k]->setVisible (i == n); }
        repaint();
    }
    void tick() { for (auto* v : views) if (v->isVisible()) v->tick(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8); auto h = r.removeFromTop (24);
        for (int i = 0; i < numEnvs; ++i) { chips[i]->setBounds (h.removeFromLeft (i == 0 ? 92 : 68)); h.removeFromLeft (5); }
        auto k = r.removeFromBottom (58); const int w = k.getWidth() / 4;
        for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (k.getX() + (i % 4) * w, k.getY(), w, 58);
        r.removeFromTop (7); r.removeFromBottom (6); for (auto* v : views) v->setBounds (r);
    }
    juce::OwnedArray<SourceChip> chips; juce::OwnedArray<EnvView> views; juce::OwnedArray<Knob> knobs;
};

struct LfoPanel : juce::Component
{
    struct Page : juce::Component
    {
        Page (Processor& p, int i) : proc (p), base (lfo1_shape + i * lfoStride), view (p, i), shape (p, base), div (p, base + 3), mode (p, base + 4), sync (p, base + 2, "Sync", sourceColour (srcLfo1)), rate (p, base + 1, "Rate", sourceColour (srcLfo1))
        { for (juce::Component* x : std::initializer_list<juce::Component*> { &view, &shape, &div, &mode, &sync, &rate }) addAndMakeVisible (x); }
        void tick() { view.tick(); const bool s = proc.value (base + 2) > 0.5f; div.setVisible (s); rate.setVisible (! s); }
        void resized() override
        {
            auto r = getLocalBounds(); auto k = r.removeFromBottom (58); r.removeFromBottom (6); view.setBounds (r);
            const int w = k.getWidth();
            shape.setBounds (k.getX(), k.getY() + 2, 98, 24); mode.setBounds (k.getX(), k.getY() + 32, 98, 24);
            sync.setBounds (k.getX() + 112, k.getY() + 17, 60, 24); div.setBounds (w - 124, k.getY() + 17, 90, 24); rate.setBounds (w - 116, k.getY(), 70, 58);
        }
        Processor& proc; const int base; LfoView view; Choice shape, div, mode; Toggle sync; Knob rate;
    };
    explicit LfoPanel (Processor& p)
    {
        for (int i = 0; i < numLfos; ++i)
        {
            auto* c = chips.add (new SourceChip (srcLfo1 + i, "LFO " + juce::String (i + 1))); addAndMakeVisible (c); c->onClick = [this, i] { show (i); };
            addChildComponent (pages.add (new Page (p, i)));
        }
        show (0);
    }
    void show (int n) { for (int i = 0; i < numLfos; ++i) { chips[i]->selected = i == n; pages[i]->setVisible (i == n); } repaint(); }
    void tick() { for (auto* p : pages) if (p->isVisible()) p->tick(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8); auto h = r.removeFromTop (24);
        for (auto* c : chips) { c->setBounds (h.removeFromLeft (70)); h.removeFromLeft (5); }
        r.removeFromTop (7); for (auto* p : pages) p->setBounds (r);
    }
    juce::OwnedArray<SourceChip> chips; juce::OwnedArray<Page> pages;
};

struct MacroPanel : juce::Component
{
    explicit MacroPanel (Processor& p)
    {
        for (int i = 0; i < 4; ++i)
        {
            addAndMakeVisible (knobs.add (new Knob (p, macro1 + i, "Macro " + juce::String (i + 1), sourceColour (srcMacro1))));
            addAndMakeVisible (chips.add (new SourceChip (srcMacro1 + i, juce::String (i + 1))));
        }
        const std::pair<int, const char*> more[] = { { srcVelocity, "Velocity" }, { srcKey, "Key" }, { srcWheel, "Wheel" }, { srcPressure, "Pressure" }, { srcRandom, "Random" } };
        for (auto& m : more) addAndMakeVisible (chips.add (new SourceChip (m.first, m.second)));
        for (auto* c : chips) c->selected = false;
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8); const int w = r.getWidth() / 4;
        for (int i = 0; i < 4; ++i) { knobs[i]->setBounds (r.getX() + i * w, r.getY(), w, 62); chips[i]->setBounds (r.getX() + i * w + (w - 38) / 2, r.getY() + 66, 38, 22); }
        r.removeFromTop (100); const int cw = (r.getWidth() - 10) / 3;
        for (int i = 0; i < 5; ++i) chips[4 + i]->setBounds (r.getX() + (i % 3) * (cw + 5), r.getY() + (i / 3) * 29, cw, 24);
    }
    juce::OwnedArray<Knob> knobs; juce::OwnedArray<SourceChip> chips;
};

struct FxPanel : juce::Component
{
    explicit FxPanel (Processor& p) : proc (p), dist (p, dist_on, "Distortion"), cho (p, cho_on, "Chorus"), dly (p, dly_on, "Delay"), rev (p, rev_on, "Reverb"), sync (p, dly_sync, "Sync"), mode (p, dist_mode), div (p, dly_div)
    {
        for (juce::Component* x : std::initializer_list<juce::Component*> { &dist, &cho, &dly, &rev, &sync, &mode, &div }) addAndMakeVisible (x);
        for (auto* t : { &dist, &cho, &dly, &rev }) t->getProperties().set ("bold", true);
        for (auto& d : std::initializer_list<std::pair<int, const char*>> { { dist_drive, "Drive" }, { dist_mix, "Mix" }, { cho_rate, "Rate" }, { cho_depth, "Depth" }, { cho_mix, "Mix" },
             { dly_time, "Time" }, { dly_fb, "Feedback" }, { dly_tone, "Tone" }, { dly_mix, "Mix" }, { rev_size, "Size" }, { rev_damp, "Damping" }, { rev_mix, "Mix" } })
            addAndMakeVisible (knobs.add (new Knob (p, d.first, d.second, colour::neutral)));
    }
    void tick() { for (auto* k : knobs) k->tick(); const bool s = proc.value (dly_sync) > 0.5f; div.setVisible (s); knobs[5]->setVisible (! s); }
    void paint (juce::Graphics& g) override { g.setColour (colour::line); for (int x : { 236, 480, 868 }) g.fillRect (x, 10, 1, getHeight() - 20); }
    void resized() override
    {
        const int y = 40, h = 70; auto put = [&] (int i, int x) { knobs[i]->setBounds (x, y, 66, h); };
        dist.setBounds (12, 6, 100, 24); mode.setBounds (14, y + 18, 80, 24); put (0, 100); put (1, 166);
        cho.setBounds (250, 6, 100, 24); for (int i = 0; i < 3; ++i) put (2 + i, 256 + i * 72);
        dly.setBounds (494, 6, 100, 24); sync.setBounds (496, y + 18, 58, 24); div.setBounds (560, y + 18, 84, 24); put (5, 568); for (int i = 0; i < 3; ++i) put (6 + i, 650 + i * 70);
        rev.setBounds (882, 6, 100, 24); for (int i = 0; i < 3; ++i) put (9 + i, 892 + i * 84);
    }
    Processor& proc; Toggle dist, cho, dly, rev, sync; Choice mode, div; juce::OwnedArray<Knob> knobs;
};

struct MatrixPanel : juce::Component
{
    struct Row : juce::Component
    {
        Row (Processor& p, int i) : proc (p), base (mod1_src + i * slotStride), src (p, base), dst (p, base + 1), att (p.state, specs[base + 2].id, amt)
        {
            amt.setSliderStyle (juce::Slider::LinearHorizontal); amt.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); amt.setDoubleClickReturnValue (true, 0);
            for (juce::Component* x : std::initializer_list<juce::Component*> { &src, &dst, &amt }) addAndMakeVisible (x);
            src.setTitle ("Source"); dst.setTitle ("Target"); amt.setTitle ("Amount");
        }
        void tick() { const auto c = sourceColour ((int) proc.value (base)).withAlpha (0.55f); if (c != amt.findColour (juce::Slider::trackColourId)) { amt.setColour (juce::Slider::trackColourId, c); amt.repaint(); } }
        void resized() override { auto r = getLocalBounds(); src.setBounds (r.removeFromLeft (80)); r.removeFromLeft (3); amt.setBounds (r.removeFromRight (70)); r.removeFromRight (3); dst.setBounds (r); }
        Processor& proc; const int base; Choice src, dst; juce::Slider amt; juce::AudioProcessorValueTreeState::SliderAttachment att;
    };
    explicit MatrixPanel (Processor& p) { for (int i = 0; i < numSlots; ++i) addAndMakeVisible (rows.add (new Row (p, i))); }
    void tick() { for (auto* r : rows) r->tick(); }
    void resized() override { const int w = (getWidth() - 20 - 36) / 4; for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (10 + (i / 4) * (w + 12), 6 + (i % 4) * 28, w, 23); }
    juce::OwnedArray<Row> rows;
};

//==============================================================================
struct Meter : juce::Component
{
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); g.setColour (colour::screen); g.fillRoundedRectangle (r, 2);
        const float db = juce::Decibels::gainToDecibels (level, -60.0f), n = juce::jlimit (0.0f, 1.0f, (db + 48) / 48);
        g.setColour (level >= 1 ? juce::Colour (0xffff5a4a) : juce::Colour (0xff8fcf9a)); g.fillRoundedRectangle (r.reduced (2).withTrimmedRight ((r.getWidth() - 4) * (1 - n)), 1.5f);
    }
    float level = 0;
};

class Panel : public juce::Component, public juce::DragAndDropContainer
{
public:
    static constexpr int W = 1180, H = 828;
    explicit Panel (Processor& p) : proc (p), oscA (p, 0), oscB (p, 1), filter (p), motion (p), mix (p), env (p), lfo (p), macros (p), fx (p), matrix (p),
        voice (p, voice_mode), glideKnob (p, glide, "Glide", colour::neutral), bendKnob (p, bend, "Bend", colour::neutral), masterKnob (p, master, "Master", colour::neutral)
    {
        for (juce::Component* x : std::initializer_list<juce::Component*> { &oscA, &oscB, &filter, &motion, &mix, &env, &lfo, &macros, &fx, &voice, &glideKnob, &bendKnob, &masterKnob, &preset, &prev, &next, &save, &linked, &fxTab, &matrixTab, &meter }) addAndMakeVisible (x);
        addChildComponent (matrix);
        prev.setTitle ("Previous preset"); next.setTitle ("Next preset");
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; preset.onClick = [this] { presetMenu(); }; save.onClick = [this] { savePreset(); };
        fxTab.onClick = [this] { showMatrix (false); }; matrixTab.onClick = [this] { showMatrix (true); };
        fxTab.setToggleState (true, juce::dontSendNotification);
        setSize (W, H);
    }
    void showMatrix (bool m) { fx.setVisible (! m); matrix.setVisible (m); fxTab.setToggleState (! m, juce::dontSendNotification); matrixTab.setToggleState (m, juce::dontSendNotification); }
    void step (int by)
    {
        int now = -1; const int n = (int) factoryPresets.size();
        for (int i = 0; i < n; ++i) if (proc.presetName == factoryPresets[(size_t) i].name) now = i;
        proc.loadFactoryPreset (now < 0 ? (by > 0 ? 0 : n - 1) : (now + by + n) % n);
    }
    void presetMenu()
    {
        juce::PopupMenu m; m.addItem ("Init (blank)", [this] { proc.initialise(); }); m.addSeparator();
        juce::StringArray cats; for (auto& f : factoryPresets) cats.addIfNotAlreadyThere (f.category);
        for (auto& c : cats)
        {
            juce::PopupMenu s;
            for (int i = 0; i < (int) factoryPresets.size(); ++i) if (c == factoryPresets[(size_t) i].category) s.addItem (factoryPresets[(size_t) i].name, true, proc.presetName == factoryPresets[(size_t) i].name, [this, i] { proc.loadFactoryPreset (i); });
            m.addSubMenu (c, s);
        }
        const auto files = Processor::savedPresets();
        if (! files.isEmpty()) { juce::PopupMenu s; for (auto& f : files) s.addItem (f.getFileNameWithoutExtension(), [this, f] { proc.loadPreset (f); }); m.addSubMenu ("My presets", s); }
        m.addSeparator(); m.addItem ("Open my presets folder", [] { Processor::presetFolder().createDirectory(); Processor::presetFolder().revealToUser(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset).withDeletionCheck (*this));
    }
    void savePreset()
    {
        Processor::presetFolder().createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Save preset", Processor::presetFolder().getChildFile (proc.presetName + ".phenomtables"), "*.phenomtables");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& f)
            {
                if (safe == nullptr || f.getResult() == juce::File()) return;
                if (! safe->proc.savePreset (f.getResult().withFileExtension ("phenomtables")))
                    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Preset not saved").withMessage ("That folder can't be written to. Choose another one.").withButton ("OK").withAssociatedComponent (safe), nullptr);
            });
    }
    void tick()
    {
        oscA.tick(); oscB.tick(); filter.tick(); motion.tick(); mix.tick(); env.tick(); lfo.tick(); if (fx.isVisible()) fx.tick(); else matrix.tick();
        preset.setButtonText (proc.presetName);
        const float in = proc.peak.exchange (0); const float next_ = juce::jmax (in, meter.level * 0.86f); if (std::abs (next_ - meter.level) > 1.0e-4f) { meter.level = next_; meter.repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (colour::chassis);
        for (juce::Component* x : std::initializer_list<juce::Component*> { &oscA, &oscB, &filter, &motion, &mix, &env, &lfo, &macros, &fx })
        {
            auto r = x->getBounds().toFloat(); if (x == &fx) r = r.withTop (r.getY() - 30);
            g.setColour (colour::panel); g.fillRoundedRectangle (r, 5); g.setColour (colour::line); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1);
        }
        // Pick the logo copy nearest above the size on screen, so it stays sharp at any window size.
        const juce::Rectangle<float> place (12, 7, 158, 81.4f);
        const float pixels = place.getWidth() * g.getInternalContext().getPhysicalPixelScaleFactor();
        g.drawImage (logo[pixels <= 160 ? 0 : pixels <= 320 ? 1 : 2], place, juce::RectanglePlacement::centred);
        g.setColour (colour::ink); g.setFont (font (30, true)); g.drawText ("Phenom Tables", 184, 28, 180, 40, juce::Justification::centredLeft, false);
    }
    void resized() override
    {
        prev.setBounds (376, 34, 24, 28); preset.setBounds (403, 34, 240, 28); next.setBounds (646, 34, 24, 28); save.setBounds (678, 34, 52, 28); linked.setBounds (734, 34, 106, 28);
        voice.setBounds (846, 36, 84, 24); glideKnob.setBounds (938, 20, 54, 58); bendKnob.setBounds (992, 20, 54, 58); masterKnob.setBounds (1046, 20, 54, 58); meter.setBounds (1106, 44, 62, 10);
        oscA.setBounds (12, 96, 408, 318); oscB.setBounds (428, 96, 408, 318); filter.setBounds (844, 96, 324, 382);
        motion.setBounds (12, 422, 824, 56);
        mix.setBounds (12, 486, 200, 180); env.setBounds (220, 486, 330, 180); lfo.setBounds (558, 486, 338, 180); macros.setBounds (904, 486, 264, 180);
        fxTab.setBounds (22, 680, 84, 22); matrixTab.setBounds (110, 680, 84, 22); fx.setBounds (12, 704, 1156, 116); matrix.setBounds (12, 704, 1156, 116);
    }
private:
    Processor& proc; OscPanel oscA, oscB; FilterPanel filter; MotionPanel motion; MixPanel mix; EnvPanel env; LfoPanel lfo; MacroPanel macros; FxPanel fx; MatrixPanel matrix;
    Choice voice; Knob glideKnob, bendKnob, masterKnob; juce::TextButton preset, prev { "<" }, next { ">" }, save { "Save" }, fxTab { "Effects" }, matrixTab { "Matrix" }; phenom::LinkButton linked { proc.link }; Meter meter;
    const juce::Image logo[3] { juce::ImageCache::getFromMemory (BinaryData::logo_160_png, BinaryData::logo_160_pngSize),
        juce::ImageCache::getFromMemory (BinaryData::logo_320_png, BinaryData::logo_320_pngSize), juce::ImageCache::getFromMemory (BinaryData::logo_640_png, BinaryData::logo_640_pngSize) };
    std::unique_ptr<juce::FileChooser> chooser;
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
private:
    void timerCallback() override { panel.tick(); }
    Look look; Panel panel; juce::TooltipWindow tips { this, 700 };
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}
