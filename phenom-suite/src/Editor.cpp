#include "Processor.h"
#include "Look.h"
#include <BinaryData.h>

namespace ps
{
using juce::Graphics; using juce::Rectangle; using juce::Colour; using juce::String;
constexpr int W = 1200, H = 934, headH = 56;
using SliderLink = juce::AudioProcessorValueTreeState::SliderAttachment; using ButtonLink = juce::AudioProcessorValueTreeState::ButtonAttachment; using BoxLink = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
static Colour slotColour (int i) { return Colour (slots[i].colour); }
static String shortName (int i) { return String (slots[i].name).fromFirstOccurrenceOf ("Phenom ", false, false); }

struct Meter : juce::Component
{
    float level = 0; Colour colour; explicit Meter (Colour c) : colour (c) { setInterceptsMouseClicks (false, false); }
    void feed (float x) { const float dB = juce::jmap (juce::Decibels::gainToDecibels (x, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f), to = juce::jmax (juce::jlimit (0.0f, 1.1f, dB), level - 0.03f); if (std::abs (to - level) > 0.002f) { level = to; repaint(); } }
    void paint (Graphics& g) override { auto r = getLocalBounds().toFloat(); g.setColour (colour::face); g.fillRoundedRectangle (r, 2.5f); g.setColour (level > 1 ? colour::warn : colour); g.fillRoundedRectangle (r.withWidth (r.getWidth() * juce::jmin (1.0f, level)), 2.5f); }
};

// One plugin on the rack page.
class Row : public juce::Component
{
public:
    Row (Processor& p, int s, std::function<void (int)> open) : proc (p), slot (s)
    {
        for (juce::Component* c : { (juce::Component*) &power, (juce::Component*) &name, (juce::Component*) &sound, (juce::Component*) &back, (juce::Component*) &next, (juce::Component*) &part, (juce::Component*) &route, (juce::Component*) &keys, (juce::Component*) &level, (juce::Component*) &pan, (juce::Component*) &mute, (juce::Component*) &solo, (juce::Component*) &meter }) addAndMakeVisible (c);
        const String n = slots[s].name; name.setButtonText (n); name.onClick = sound.onClick = [open, s] { open (s); }; name.setTooltip ("Open " + n); sound.setTooltip ("Open " + n + " to change its sound"); power.setTooltip ("Switch " + n + " on or off");
        back.onClick = [this] { proc.tell (slot, "previous"); }; next.onClick = [this] { proc.tell (slot, "next"); }; back.setTooltip (s == slChords ? "Previous song type" : "Previous sound"); next.setTooltip (s == slChords ? "Next song type" : "Next sound");
        for (int f = 0; f < phenom::numFollows; ++f) part.addItem (f == 0 ? "Nothing" : phenom::followNames[f], f + 1);
        part.onChange = [this] { proc.give (slot, part.getSelectedId() - 1); asked = 40; }; part.setVisible (s != slChords); part.setTooltip ("What " + n + " plays from the song");
        for (int r = 0; r < numRoutes; ++r) if (allowed (r)) route.addItem (StringArray { "Mix", "Phenom Voice", "Phenom Metal" }[r], r + 1); route.setTooltip ("Where this sound goes");
        route.onChange = [this] { proc.setValue (sp (slot, a_route), (float) (route.getSelectedId() - 1)); };
        keys.setButtonText ("Your keys"); keys.setColour (juce::ToggleButton::tickColourId, slotColour (s)); keys.setTooltip ("Plays when you play your keyboard or the piano roll");
        mute.setClickingTogglesState (true); solo.setClickingTogglesState (true); mute.setTooltip ("Mute"); solo.setTooltip ("Solo"); level.setTooltip ("Level"); pan.setTooltip ("Left and right");
        auto& st = p.state; auto id = [s] (int x) { return Processor::ids()[sp (s, x)]; };
        links.push_back (std::make_unique<ButtonLink> (st, id (a_on), power)); links.push_back (std::make_unique<ButtonLink> (st, id (a_keys), keys)); links.push_back (std::make_unique<ButtonLink> (st, id (a_mute), mute)); links.push_back (std::make_unique<ButtonLink> (st, id (a_solo), solo));
        sliders.push_back (std::make_unique<SliderLink> (st, id (a_level), level)); sliders.push_back (std::make_unique<SliderLink> (st, id (a_pan), pan)); level.setDoubleClickReturnValue (true, 0.8); pan.setDoubleClickReturnValue (true, 0);
        for (juce::Slider* x : { (juce::Slider*) &level, (juce::Slider*) &pan }) x->setPopupDisplayEnabled (true, false, nullptr);
    }
    void paint (Graphics& g) override
    {
        g.setColour (colour::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 5); g.setColour (slotColour (slot).withAlpha (lit ? 1.0f : 0.3f)); g.fillRoundedRectangle (0, 0, 5, (float) getHeight(), 2.5f); g.setFont (font (15));
        if (slot == slChords) { g.setColour (colour::soft); g.drawText ("Writes the song", part.getBounds(), juce::Justification::centredLeft, false); }
        if (problem.isNotEmpty()) { g.setColour (colour::warn); g.drawFittedText (problem, sound.getX(), 0, 640, getHeight(), juce::Justification::centredLeft, 2); }
    }
    void resized() override
    {
        const int h = getHeight(), y = h / 2 - 14; auto at = [&] (juce::Component& c, int x, int w) { c.setBounds (x, y, w, 28); };
        at (power, 14, 30); at (name, 52, 146); at (back, 210, 24); at (sound, 238, 168); at (next, 410, 24); at (part, 450, 144); at (route, 606, 124); at (keys, 744, 88); at (level, 838, 130); at (pan, 974, 74); at (mute, 1054, 26); at (solo, 1084, 26); meter.setBounds (1116, h / 2 - 4, 34, 8);
    }
    void tick()
    {
        const auto* p = proc.peer (slot); const bool there = proc.rack != nullptr && proc.rack->plugin (slot) != nullptr; const String bad = proc.rack != nullptr && ! there ? proc.rack->problem (slot) : String();
        for (juce::Component* c : { (juce::Component*) &back, (juce::Component*) &sound, (juce::Component*) &next, (juce::Component*) &route, (juce::Component*) &keys, (juce::Component*) &level }) c->setVisible (bad.isEmpty()); part.setVisible (bad.isEmpty() && slot != slChords);
        const bool on = there && proc.value (sp (slot, a_on)) > 0.5f; if (on != lit || bad != problem) { lit = on; problem = bad; repaint(); } for (juce::Component* c : { (juce::Component*) &sound, (juce::Component*) &part, (juce::Component*) &route, (juce::Component*) &keys, (juce::Component*) &level, (juce::Component*) &pan }) c->setAlpha (on ? 1.0f : 0.5f);
        const String l = p != nullptr && p->label.isNotEmpty() ? p->label : there ? "Your own sound" : "Loading"; if (l != sound.getButtonText()) sound.setButtonText (l);
        if (asked > 0) --asked; if (p != nullptr && asked == 0 && ! part.isPopupActive() && part.getSelectedId() != p->follow + 1) part.setSelectedId (p->follow + 1, juce::dontSendNotification);
        const int r = (int) proc.value (sp (slot, a_route)); if (! route.isPopupActive() && route.getSelectedId() != r + 1) route.setSelectedId (allowed (r) ? r + 1 : 1, juce::dontSendNotification);
        meter.feed (proc.peaks[slot].exchange (0));
    }
private:
    using StringArray = juce::StringArray;
    bool allowed (int r) const { return r == toMix || (r == toVoice && slot != slVoice && slot != slMetal) || (r == toMetal && slot != slMetal); }
    Processor& proc; const int slot; bool lit = false; String problem; int asked = 0;
    Power power { slotColour (slot) }; juce::TextButton name, sound; Small back { "Previous", slotColour (slot), -1 }, next { "Next", slotColour (slot), 1 }; juce::ComboBox part, route; juce::ToggleButton keys;
    Fader level { slotColour (slot), false }, pan { slotColour (slot), true }; Small mute { "M", colour::warn }, solo { "S", colour::electric }; Meter meter { slotColour (slot) };
    std::vector<std::unique_ptr<ButtonLink>> links; std::vector<std::unique_ptr<SliderLink>> sliders;
};

class Panel : public juce::Component
{
public:
    std::function<void (int)> open;
    explicit Panel (Processor& p) : proc (p)
    {
        for (int i = -1; i < numSlots; ++i) { auto* t = tabs.add (new juce::TextButton (i < 0 ? String ("Rack") : shortName (i))); addAndMakeVisible (t); t->onClick = [this, i] { open (i); }; }
        for (auto* c : { &start, &fresh, &play, &share }) { addAndMakeVisible (c); page.push_back (c); }
        start.setTooltip ("Sets up the whole suite: a song type, the sounds, and who plays what"); start.onClick = [this] { showSetups(); }; fresh.setTooltip ("Writes a new song of the same type"); fresh.onClick = [this] { proc.tell (slChords, "new"); };
        play.setTooltip ("Plays the song while FL Studio is stopped"); play.onClick = [this] { proc.tell (slChords, "play"); }; share.setTooltip ("Gives every plugin that is on a part of the song"); share.onClick = [this] { proc.shareOut(); };
        for (int i = 0; i < numSlots; ++i) { auto* r = rows.add (new Row (p, i, [this] (int s) { open (s); })); addAndMakeVisible (r); page.push_back (r); }
        for (int m = 0; m < numMacros; ++m)
        {
            auto* d = dials.add (new Dial (colour::copper)); auto* n = names.add (new juce::TextButton()); dialLinks.add (new SliderLink (p.state, Processor::ids()[macro1 + m], *d)); d->setTooltip ("Macro " + String (m + 1) + ". FL Studio can automate it."); n->setTooltip ("Choose which knob this one turns"); n->onClick = [this, m] { macroMenu (m); };
            for (juce::Component* c : { (juce::Component*) d, (juce::Component*) n }) { addAndMakeVisible (c); page.push_back (c); }
        }
        addAndMakeVisible (master); page.push_back (&master); dialLinks.add (new SliderLink (p.state, Processor::ids()[ps::master], master)); master.setTooltip ("Level of the whole suite"); master.setDoubleClickReturnValue (true, 0.8); master.setPopupDisplayEnabled (true, false, nullptr); addAndMakeVisible (out); page.push_back (&out);
        if (! p.instrument)
        {
            for (juce::Component* c : { (juce::Component*) &inLevel, (juce::Component*) &inRoute, (juce::Component*) &inMeter }) { addAndMakeVisible (c); page.push_back (c); } inRoute.addItemList ({ "Mix", "Phenom Voice", "Phenom Metal" }, 1); boxLink = std::make_unique<BoxLink> (p.state, Processor::ids()[in_route], inRoute); dialLinks.add (new SliderLink (p.state, Processor::ids()[in_level], inLevel)); inLevel.setDoubleClickReturnValue (true, 0.8); inLevel.setPopupDisplayEnabled (true, false, nullptr); inRoute.setTooltip ("Where the sound of this mixer track goes");
        }
        addAndMakeVisible (about); about.setTooltip ("Version and updates"); about.onClick = [this] { aboutMenu(); };
        addChildComponent (update); update.onClick = [this] { updateMenu(); }; update.setColour (juce::TextButton::textColourOffId, colour::copper);
        setSize (W, H); show (p.page);
    }
    int rowsTop() const { return headH + 104; }
    int rowStep() const { return proc.instrument ? 84 : 70; }
    void resized() override
    {
        int x = 150; for (int i = 0; i < tabs.size(); ++i) { const int w = i == 0 ? 90 : i == tabs.size() - 2 ? 116 : 100; tabs[i]->setBounds (x, 13, w, 30); x += w + 6; }
        update.setBounds (904, 13, 142, 30); about.setBounds (W - 220, 29, 200, 20); const int y = headH + 18; start.setBounds (20, y, 200, 36); fresh.setBounds (230, y, 110, 36); play.setBounds (350, y, 90, 36); share.setBounds (450, y, 170, 36);
        for (int i = 0; i < numSlots; ++i) rows[i]->setBounds (20, rowsTop() + i * rowStep(), W - 40, rowStep() - 8);
        const int in = rowsTop() + numSlots * rowStep(); inRoute.setBounds (626, in + 14, 124, 28); inLevel.setBounds (858, in + 14, 130, 28); inMeter.setBounds (1136, in + 24, 34, 8);
        const int top = H - 270 + 44; for (int m = 0; m < numMacros; ++m) { dials[m]->setBounds (38 + m * 126, top + 40, 92, 92); names[m]->setBounds (28 + m * 126, top + 144, 116, 44); } master.setBounds (1070, top + 40, 96, 92); out.setBounds (1066, top + 162, 104, 8);
    }
    void paint (Graphics& g) override
    {
        g.fillAll (colour::chassis); g.setColour (colour::panel); g.fillRect (0, 0, W, headH);
        const float size = g.getInternalContext().getPhysicalPixelScaleFactor(); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (logo[size <= 1.2f ? 0 : size <= 2.4f ? 1 : 2], Rectangle<float> (14, 3, 92, 50), juce::RectanglePlacement::centred);
        g.setColour (colour::copper); g.setFont (font (19, true)); g.drawText (proc.instrument ? "Phenom Suite" : "Phenom Suite FX", W - 170, 7, 150, 24, juce::Justification::centredRight, false);
        if (current >= 0) return;
        g.setColour (colour::ink); g.setFont (font (20, true)); g.drawText (song, 640, headH + 14, W - 660, 26, juce::Justification::centredRight, true); g.setColour (colour::soft); g.setFont (font (15)); g.drawText (status, 640, headH + 38, W - 660, 20, juce::Justification::centredRight, true);
        const int y = rowsTop() - 24; g.setFont (font (14)); auto head = [&] (const char* t, int x) { g.drawText (t, x + 20, y, 160, 20, juce::Justification::centredLeft, false); };
        head ("Plugin", 56); head ("Sound", 240); head ("Plays", 452); head ("Goes to", 608); head ("Level", 842); head ("Pan", 978);
        if (! proc.instrument)
        {
            const int in = rowsTop() + numSlots * rowStep(); g.setColour (colour::panel); g.fillRoundedRectangle (Rectangle<int> (20, in, W - 40, rowStep() - 8).toFloat(), 5); g.setColour (colour::electric); g.fillRoundedRectangle (20, (float) in, 5, (float) rowStep() - 8, 2.5f);
            g.setColour (colour::ink); g.setFont (font (15)); g.drawText ("Your input", 82, in, 150, rowStep() - 8, juce::Justification::centredLeft, false); g.setColour (colour::soft); g.drawText (proc.value (in_route) == toVoice ? "Mic: turn on Hear yourself in Phenom Voice (use headphones)" : "The microphone or sound on this mixer track", 230, in, 390, rowStep() - 8, juce::Justification::centredLeft, false);
        }
        const int top = H - 270 + 44; g.setColour (colour::panel); g.fillRoundedRectangle (Rectangle<int> (20, top, W - 40, H - top - 20).toFloat(), 5);
        g.setColour (colour::line); g.fillRect (1048, top + 14, 1, H - top - 48); g.setColour (colour::ink); g.setFont (font (15)); g.drawText ("Master", 1060, top + 10, 116, 20, juce::Justification::centred, false); g.drawText ("Macros", 40, top + 10, 80, 20, juce::Justification::centredLeft, false); g.setColour (colour::soft); g.drawText ("Move a knob in any plugin, then click Assign to turn it from here or from an automation clip.", 104, top + 10, 800, 20, juce::Justification::centredLeft, false);
    }
    void show (int p) { current = p; for (auto* c : page) c->setVisible (p < 0); for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == p + 1, juce::dontSendNotification); repaint(); }
    void tick()
    {
        if (ticks++ % 1800 == 0) { local = Update::find (JucePlugin_VersionString); proc.online->check (JucePlugin_VersionString, false); }      // when the window opens, then once a minute
        if (ticks % 6 == 1) offer();
        if (current >= 0) return; for (auto* r : rows) r->tick(); out.feed (proc.peak.exchange (0)); if (! proc.instrument) inMeter.feed (proc.inPeak.exchange (0));
        String a = "Loading the plugins", b; phenom::SongInfo info; bool alone = false;
        if (proc.rack != nullptr) { a = "No song yet"; if (proc.link->songInfo (info, alone)) { a = String::fromUTF8 (info.keyName); const auto* p = proc.peer (slChords); if (p != nullptr && p->label.isNotEmpty()) a = p->label + " in " + a; b = alone ? "Playing by itself" : "Plays when FL Studio plays, in Song mode"; } }
        if (a != song || b != status) { song = a; status = b; repaint (600, headH, W - 600, 70); } play.setButtonText (alone ? "Stop" : "Play"); play.setToggleState (alone, juce::dontSendNotification);
        for (int m = 0; m < numMacros; ++m) { const auto& x = proc.macros[m]; const bool used = x.to.slot >= 0; const String t = used ? shortName (x.to.slot) + "\n" + x.name : String ("Assign"); if (t != names[m]->getButtonText()) names[m]->setButtonText (t); dials[m]->setEnabled (used); }
    }
    void offer()
    {
        const auto o = proc.online->latest(); const int st = proc.online->stage; news = o.found() && (! local.found() || Update::newer (o.version, local.version)) ? o : local; update.setVisible (news.found());
        const String t = news.online && st == Online::downloading ? "Downloading " + String (juce::roundToInt (proc.online->progress * 100)) + "%" : (news.online && st == Online::ready ? "Install " : "Update to ") + news.version; if (t != update.getButtonText()) { update.setButtonText (t); update.setTooltip (news.news); }
        const String v = String (JucePlugin_VersionString) + (st == Online::checking ? ", checking" : asked && st == Online::unreachable ? ", could not reach GitHub" : asked && st == Online::checked && ! news.found() ? ", up to date" : ""); if (v != about.text) { about.text = v; about.repaint(); }
    }
    void updateMenu()
    {
        const int st = proc.online->stage; if (news.online && st == Online::downloading) return; const bool fetched = ! news.online || st == Online::ready, whole = fetched && news.complete(); juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader ("Phenom Plugins " + news.version); if (news.news.isNotEmpty()) m.addItem (news.news, false, false, nullptr);
        if (news.online && ! whole) { if (st == Online::failed) m.addItem ("The download did not arrive in one piece", false, false, nullptr); m.addItem (st == Online::failed ? "Try again" : "Download it from GitHub", [o = proc.online] () mutable { o->download(); }); m.addItem ("Show the release in your browser", [u = proc.online->site + "/tag/v" + news.version] { juce::URL (u).launchInDefaultBrowser(); }); }
        else m.addItem (whole ? "Save your song, then start the update" : "The new version is still being copied. Try again in a minute.", whole, false, [u = news] { if (u.complete()) u.installer.startAsProcess (u.online ? "/UPDATE" : ""); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (update).withDeletionCheck (*this));
    }
    void aboutMenu()
    {
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader (String ("Phenom Suite ") + JucePlugin_VersionString); m.addItem ("Check for updates now", [this] { asked = true; local = Update::find (JucePlugin_VersionString); proc.online->check (JucePlugin_VersionString, true); });
        m.addItem ("Check GitHub by itself", true, Online::automatic(), [] { Online::setAutomatic (! Online::automatic()); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (about).withDeletionCheck (*this));
    }
    void showSetups()
    {
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader ("Replaces the song and the sounds"); int i = 0; for (auto& s : setups) { juce::PopupMenu::Item it (String (s.name) + ": " + s.about); it.itemID = ++i; m.addItem (it); }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (start).withDeletionCheck (*this), [this] (int r) { if (r > 0) proc.apply (setups[(size_t) r - 1]); });
    }
    void macroMenu (int m)
    {
        juce::PopupMenu menu; menu.setLookAndFeel (&getLookAndFeel()); const auto t = proc.rack != nullptr ? proc.rack->lastTouch() : Rack::Touch(); auto* p = proc.rack != nullptr ? proc.rack->param (t) : nullptr;
        if (p != nullptr) menu.addItem (1, "Turn " + shortName (t.slot) + ": " + p->getName (40)); else menu.addItem (3, "Move a knob in one of the plugins first, then come back", false); if (proc.macros[m].to.slot >= 0) menu.addItem (2, "Clear");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (names[m]).withDeletionCheck (*this), [this, m, t] (int r) { if (r == 1) proc.assign (m, t); if (r == 2) proc.assign (m, {}); });
    }
private:
    struct About : juce::Button { About() : Button ("Version") {} String text; void paintButton (Graphics& g, bool over, bool) override { g.setColour (over ? colour::ink : colour::soft); g.setFont (font (13)); g.drawText (text, getLocalBounds(), juce::Justification::centredRight, false); } } about;
    Update news, local; bool asked = false; juce::TextButton update; int ticks = 0; Processor& proc; int current = -1; String song, status; std::vector<juce::Component*> page;
    juce::OwnedArray<juce::TextButton> tabs, names; juce::TextButton start { "Starting points" }, fresh { "New song" }, play { "Play" }, share { "Share out the parts" }; juce::OwnedArray<Row> rows; juce::OwnedArray<Dial> dials; Dial master { colour::electric }; Meter out { colour::electric }, inMeter { colour::electric };
    Fader inLevel { colour::electric, false }; juce::ComboBox inRoute; juce::OwnedArray<SliderLink> dialLinks; std::unique_ptr<BoxLink> boxLink;
    const juce::Image logo[3] { juce::ImageCache::getFromMemory (BinaryData::logo_160_png, BinaryData::logo_160_pngSize), juce::ImageCache::getFromMemory (BinaryData::logo_320_png, BinaryData::logo_320_pngSize), juce::ImageCache::getFromMemory (BinaryData::logo_640_png, BinaryData::logo_640_pngSize) };
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), proc (p), panel (p)
    {
        setLookAndFeel (&look); addAndMakeVisible (panel); tips.setLookAndFeel (&look); panel.open = [this] (int s) { show (s); };
        setResizable (true, true); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2); getConstrainer()->setFixedAspectRatio ((double) W / H);
        float fit = 1; if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) fit = juce::jlimit (0.6f, 1.0f, (float) (d->userArea.getHeight() - 90) / H);
        setSize (juce::roundToInt (W * fit), juce::roundToInt (H * fit)); startTimerHz (30);
    }
    ~Editor() override { stopTimer(); child.reset(); tips.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }
    void paint (Graphics& g) override { g.fillAll (colour::chassis); }
    void paintOverChildren (Graphics& g) override { if (proc.page >= 0 && child == nullptr && proc.rack != nullptr) { g.setColour (colour::warn); g.setFont (font (18)); g.drawText (proc.rack->problem (proc.page), area(), juce::Justification::centred, false); } }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / W)); place(); }
    void childBoundsChanged (juce::Component* c) override { if (c == child.get() && ! placing) centre(); }
    void show (int s)
    {
        child.reset(); proc.page = s; panel.show (s); if (proc.rack == nullptr) return;
        if (s >= 0) if (auto* p = proc.rack->plugin (s)) { child.reset (p->createEditorIfNeeded()); if (child != nullptr) { native = child->getBounds(); addAndMakeVisible (*child); place(); } } repaint();
    }
    juce::Component* inside() const { return child.get(); }
private:
    Rectangle<int> area() const { return getLocalBounds().withTrimmedTop (juce::roundToInt ((float) headH * (float) getWidth() / W)); }
    void place()        // as large as fits, in its own shape
    {
        if (child == nullptr || native.isEmpty()) return; const juce::ScopedValueSetter<bool> sv (placing, true); const auto a = area(); const double k = juce::jmin ((double) a.getWidth() / native.getWidth(), (double) a.getHeight() / native.getHeight());
        child->setSize (juce::roundToInt (native.getWidth() * k), juce::roundToInt (native.getHeight() * k)); child->setCentrePosition (a.getCentre());
    }
    void centre() { const juce::ScopedValueSetter<bool> sv (placing, true); child->setCentrePosition (area().getCentre()); }
    void timerCallback() override
    {
        if (proc.rack == nullptr) { if (++waited > 3) proc.wake(); } else if (! ready) { ready = true; show (proc.page); }
        panel.tick();
    }
    Processor& proc; Look look; Panel panel; std::unique_ptr<juce::AudioProcessorEditor> child; Rectangle<int> native; bool placing = false, ready = false; int waited = 0; juce::TooltipWindow tips { this, 700 };
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}
