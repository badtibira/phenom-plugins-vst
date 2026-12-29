#include "Widgets.h"
#include <BinaryData.h>

namespace pl
{
using juce::Graphics; using juce::Path; using juce::Rectangle; using juce::Point; using juce::Colour;
static constexpr float pi = juce::MathConstants<float>::pi;

Colour sourceColour (int s)
{
    if (s >= srcEnv1 && s <= srcEnv2) return Colour (0xffe8d06f);
    if (s >= srcLfo1 && s <= srcLfo4) return Colour (0xffa9b0ff);
    if (s >= srcMacro1 && s <= srcMacro4) return Colour (0xfff58fb8);
    return Colour (0xff7fd1a6);
}

static juce::Typeface::Ptr face (bool bold)
{
    static const auto medium = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize);
    static const auto semi = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize);
    return bold ? semi : medium;
}
juce::Font font (float size, bool bold) { return juce::Font (face (bold)).withHeight (size); }

//==============================================================================
Look::Look()
{
    setColourScheme (getDarkColourScheme());
    setColour (juce::ComboBox::textColourId, colour::ink);
    setColour (juce::Label::textColourId, colour::ink);
    setColour (juce::ToggleButton::textColourId, colour::ink);
    setColour (juce::TextButton::textColourOffId, colour::ink);
    setColour (juce::TextButton::textColourOnId, colour::panel);
    setColour (juce::PopupMenu::backgroundColourId, colour::raised);
    setColour (juce::PopupMenu::textColourId, colour::ink);
    setColour (juce::PopupMenu::headerTextColourId, colour::soft);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::ink);
    setColour (juce::PopupMenu::highlightedTextColourId, colour::panel);
    setColour (juce::TextEditor::backgroundColourId, colour::screen);
    setColour (juce::TextEditor::textColourId, colour::ink);
    setColour (juce::TextEditor::highlightColourId, colour::line);
    setColour (juce::TextEditor::highlightedTextColourId, colour::ink);
    setColour (juce::TextEditor::outlineColourId, colour::line);
    setColour (juce::TextEditor::focusedOutlineColourId, colour::ink);
    setColour (juce::CaretComponent::caretColourId, colour::ink);
    setColour (juce::TooltipWindow::backgroundColourId, colour::ink);
    setColour (juce::TooltipWindow::textColourId, colour::panel);
}
juce::Typeface::Ptr Look::getTypefaceForFont (const juce::Font& f) { return f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() ? face (f.isBold()) : LookAndFeel_V4::getTypefaceForFont (f); }

void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? colour::raised.brighter (0.15f) : colour::raised); g.fillRoundedRectangle (r, 3);
    g.setColour (box.hasKeyboardFocus (true) ? colour::ink : colour::line); g.drawRoundedRectangle (r, 3, 1);
    Path p; const float x = (float) w - 11, y = (float) h / 2;
    p.startNewSubPath (x - 3.5f, y - 1.75f); p.lineTo (x, y + 1.75f); p.lineTo (x + 3.5f, y - 1.75f);
    g.setColour (colour::soft); g.strokePath (p, juce::PathStrokeType (1.5f));
}
void Look::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (3, 0, box.getWidth() - 20, box.getHeight()); l.setFont (getComboBoxFont (box)); l.setBorderSize ({ 0, 4, 0, 0 }); l.setMinimumHorizontalScale (0.8f);
}
void Look::drawButtonBackground (Graphics& g, juce::Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? colour::ink : down ? colour::line : over ? colour::raised.brighter (0.15f) : colour::raised);
    g.fillRoundedRectangle (r, 3);
    g.setColour (b.getToggleState() ? colour::ink : colour::line); g.drawRoundedRectangle (r, 3, 1);
}
void Look::drawToggleButton (Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float h = (float) b.getHeight();
    const Rectangle<float> box (1, h / 2 - 6, 12, 12);
    const auto c = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (b.getToggleState() ? c : colour::face); g.fillRoundedRectangle (box, 2.5f);
    g.setColour (b.getToggleState() ? c.darker (0.25f) : over ? colour::ink : colour::soft); g.drawRoundedRectangle (box, 2.5f, 1.1f);
    g.setColour (b.isEnabled() ? colour::ink : colour::soft); g.setFont (font (14, b.getProperties()["bold"]));
    g.drawText (b.getButtonText(), 19, 0, b.getWidth() - 19, b.getHeight(), juce::Justification::centredLeft, false);
}
void Look::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const Rectangle<float> r ((float) x, (float) y + 2, (float) w, (float) h - 4);
    g.setColour (colour::face); g.fillRoundedRectangle (r, 2);
    const float mid = r.getCentreX(), at = r.getX() + r.getWidth() * (float) s.valueToProportionOfLength (s.getValue());
    juce::ignoreUnused (pos);
    g.setColour (s.findColour (juce::Slider::trackColourId)); g.fillRect (juce::jmin (mid, at), r.getY(), std::abs (at - mid), r.getHeight());
    g.setColour (colour::ink); g.setFont (font (13));
    g.drawText (juce::String (juce::roundToInt (s.getValue() * 100)) + "%", r, juce::Justification::centred, false);
}

//==============================================================================
Knob::Knob (Processor& p, int i, juce::String l, Colour c)
    : param (i), proc (p), dest (destForParam (i)), label (std::move (l)), colour (c), attachment (p.state, specs[i].id, *this)
{
    setSliderStyle (RotaryHorizontalVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setRotaryParameters (-0.75f * pi, 0.75f * pi, true);
    setMouseDragSensitivity (specs[i].kind == I || specs[i].kind == C ? 130 : 190);
    setTitle (specs[i].name);
}
Rectangle<float> Knob::dial() const
{
    const float d = juce::jmin ((float) getHeight() - 17, (float) getWidth() - 8);
    return { ((float) getWidth() - d) / 2, 0, d, d };
}
Rectangle<float> Knob::dot() const { const auto d = dial(); return { d.getRight() - 6, 0, 9, 9 }; }
int Knob::firstSlot() const
{
    if (dest > 0)
        for (int i = 0; i < numSlots; ++i)
            if ((int) proc.value (mod1_dst + i * slotStride) == dest && proc.value (mod1_src + i * slotStride) > 0) return i;
    return -1;
}
void Knob::paint (Graphics& g)
{
    const auto r = dial(); const auto c = r.getCentre(); const float rad = r.getWidth() / 2;
    auto angle = [] (float n) { return (-0.75f + 1.5f * n) * pi; };
    auto arc = [&] (float from, float to, float radius, float width, Colour col)
    {
        Path p; p.addCentredArc (c.x, c.y, radius, radius, 0, angle (from), angle (to), true);
        g.setColour (col); g.strokePath (p, { width, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
    };
    const float n = (float) valueToProportionOfLength (getValue());
    const bool centred = specs[param].lo < 0 && param != master;
    const float zero = centred ? 0.5f : 0.0f;

    arc (0, 1, rad - 2, 3, colour::face);
    if (std::abs (n - zero) > 0.002f) arc (juce::jmin (zero, n), juce::jmax (zero, n), rad - 2, 3, colour);
    g.setColour (over ? colour.withAlpha (0.45f) : hover ? colour::raised.brighter (0.2f) : colour::raised); g.fillEllipse (Rectangle<float> (rad * 1.36f, rad * 1.36f).withCentre (c));
    g.setColour (colour::ink);
    g.drawLine ({ c.getPointOnCircumference (rad * 0.22f, angle (n)), c.getPointOnCircumference (rad * 0.58f, angle (n)) }, 2.2f);

    const int slot = firstSlot();
    if (slot >= 0)
    {
        const int s = mod1_src + slot * slotStride;
        const float amt = proc.value (s + 2); const auto col = sourceColour ((int) proc.value (s));
        const float to = juce::jlimit (0.0f, 1.0f, n + amt);
        arc (juce::jmin (n, to), juce::jmax (n, to), rad - 2, 3, col);
        if (proc.liveVoice && lastLive >= 0)
        {
            g.setColour (colour::ink); g.fillEllipse (Rectangle<float> (5, 5).withCentre (c.getPointOnCircumference (rad - 2, angle (lastLive))));
        }
        g.setColour (col); g.fillEllipse (dot());
        g.setColour (colour::panel); g.drawEllipse (dot(), 1);
    }
    juce::String text = label;
    if (dragAmount && slot >= 0) text = juce::String (juce::roundToInt (proc.value (mod1_amt + slot * slotStride) * 100)) + "%";
    else if (hover || isMouseButtonDown()) text = formatValue (param, (float) getValue());
    g.setColour (colour::ink); g.setFont (font (13.0f));
    g.drawText (text, -4, getHeight() - 16, getWidth() + 8, 16, juce::Justification::centred, false);
}
void Knob::mouseDown (const juce::MouseEvent& e)
{
    dragAmount = false;
    if (e.mods.isPopupMenu()) { menu(); return; }
    const int slot = firstSlot();
    if (slot >= 0 && dot().expanded (3).contains (e.position))
    {
        dragAmount = true; amountAtStart = proc.value (mod1_amt + slot * slotStride);
        proc.param (mod1_amt + slot * slotStride).beginChangeGesture();
        return;
    }
    Slider::mouseDown (e);
}
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (dragAmount)
    {
        const int slot = firstSlot(); if (slot < 0) return;
        auto& p = proc.param (mod1_amt + slot * slotStride);
        p.setValueNotifyingHost (p.convertTo0to1 (juce::jlimit (-1.0f, 1.0f, amountAtStart - (float) e.getDistanceFromDragStartY() / 120)));
        repaint();
    }
    else if (! e.mods.isPopupMenu()) Slider::mouseDrag (e);
}
void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (dragAmount) { const int slot = firstSlot(); if (slot >= 0) proc.param (mod1_amt + slot * slotStride).endChangeGesture(); dragAmount = false; repaint(); }
    else if (! e.mods.isPopupMenu()) Slider::mouseUp (e);
}
void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int slot = firstSlot();
    if (slot >= 0 && dot().expanded (3).contains (e.position)) return;
    proc.setValue (param, specs[param].def);
}
void Knob::itemDropped (const SourceDetails& d)
{
    over = false;
    const int source = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue();
    const float n = (float) valueToProportionOfLength (getValue());
    proc.addModulation (source, dest, n > 0.65f ? -0.35f : 0.35f);
    repaint();
}
void Knob::menu()
{
    juce::PopupMenu m;
    m.addSectionHeader (specs[param].name);
    m.addItem ("Type a value...", [this] { typeValue(); });
    m.addItem ("Reset", [this] { proc.setValue (param, specs[param].def); });
    if (dest > 0)
    {
        juce::PopupMenu add;
        for (int s = 1; s < numSources; ++s) add.addItem (sourceNames[s], [this, s] { proc.addModulation (s, dest, 0.35f); repaint(); });
        m.addSubMenu ("Modulate with", add);
        for (int i = 0; i < numSlots; ++i)
        {
            const int s = mod1_src + i * slotStride; const int src = (int) proc.value (s);
            if (src > 0 && (int) proc.value (s + 1) == dest)
                m.addItem (juce::String ("Remove ") + sourceNames[src] + " (" + juce::String (juce::roundToInt (proc.value (s + 2) * 100)) + "%)",
                           [this, s] { proc.setValue (s, 0); proc.setValue (s + 1, 0); proc.setValue (s + 2, 0); repaint(); });
        }
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this));
}
void Knob::typeValue()
{
    entry = std::make_unique<juce::TextEditor>();
    entry->setFont (font (14)); entry->setJustification (juce::Justification::centred);
    entry->setBounds (0, getHeight() / 2 - 11, getWidth(), 22);
    entry->setText (formatValue (param, (float) getValue()), false);
    addAndMakeVisible (*entry); entry->selectAll(); entry->grabKeyboardFocus();
    auto close = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Knob> (this)] { if (safe != nullptr) safe->entry = nullptr; }); };
    entry->onReturnKey = [this, close]
    {
        auto& p = proc.param (param);
        const auto t = entry->getText();
        proc.setValue (param, specs[param].kind == F ? p.convertFrom0to1 (p.getValueForText (t)) : juce::jlimit (specs[param].lo, specs[param].hi, (float) t.getIntValue()));
        close();
    };
    entry->onEscapeKey = close; entry->onFocusLost = close;
}
void Knob::tick()
{
    if (dest == 0) return;
    const int slot = firstSlot();
    const int hash = slot < 0 ? 0 : 1 + slot + 100 * (int) proc.value (mod1_src + slot * slotStride) + 10000 * juce::roundToInt (proc.value (mod1_amt + slot * slotStride) * 100 + 200);
    const float live = slot >= 0 && proc.liveVoice ? toNorm (specs[param], proc.liveMod[dest]) : -1.0f;
    if (hash != lastSlotHash || std::abs (live - lastLive) > 0.004f) { lastSlotHash = hash; lastLive = live; repaint(); }
}

//==============================================================================
void SourceChip::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const auto c = sourceColour (source);
    g.setColour (selected ? c : isMouseOver() ? c.withAlpha (0.25f) : colour::chassis); g.fillRoundedRectangle (r, 3);
    g.setColour (c); g.drawRoundedRectangle (r, 3, 1);
    g.setColour (selected ? colour::face : colour::ink);
    for (int i = 0; i < 6; ++i) g.fillEllipse (6 + 4.0f * (float) (i % 2), r.getCentreY() - 5 + 4.0f * (float) (i / 2), 2, 2);
    g.setFont (font (13.5f, true)); g.drawText (text, 17, 0, getWidth() - 19, getHeight(), juce::Justification::centredLeft, false);
}
void SourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! c->isDragAndDropActive()) c->startDragging ("source:" + juce::String (source), this);
}

//==============================================================================
static void screen (Graphics& g, Rectangle<float> r) { g.setColour (colour::screen); g.fillRoundedRectangle (r, 4); }

void EnvView::points (Point<float>* p) const
{
    const auto r = getLocalBounds().toFloat().reduced (8, 8); const float seg = r.getWidth() / 3.4f;
    auto n = [&] (int i) { return toNorm (specs[base + i], proc.value (base + i)); };
    const float sy = r.getBottom() - r.getHeight() * proc.value (base + 2);
    p[0] = r.getBottomLeft(); p[1] = { r.getX() + seg * n (0), r.getY() }; p[2] = { p[1].x + 6 + seg * n (1), sy };
    p[3] = { p[2].x + seg * 0.4f, sy }; p[4] = { juce::jmin (r.getRight(), p[3].x + 6 + seg * n (3)), r.getBottom() };
}
void EnvView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat());
    Point<float> p[5]; points (p);
    auto curve = [] (Path& path, Point<float> a, Point<float> b) { path.quadraticTo (a.x + (b.x - a.x) * 0.25f, a.y + (b.y - a.y) * 0.85f, b.x, b.y); };
    Path s; s.startNewSubPath (p[0]); s.lineTo (p[1]); curve (s, p[1], p[2]); s.lineTo (p[3]); curve (s, p[3], p[4]);
    Path f (s); f.closeSubPath(); g.setColour (colour.withAlpha (0.16f)); g.fillPath (f);
    g.setColour (colour); g.strokePath (s, juce::PathStrokeType (2, juce::PathStrokeType::curved));
    for (int i : { 1, 2, 4 })
    {
        g.setColour (i == handle ? juce::Colours::white : colour); g.fillEllipse (Rectangle<float> (8, 8).withCentre (p[i]));
        g.setColour (colour::screen); g.fillEllipse (Rectangle<float> (3.5f, 3.5f).withCentre (p[i]));
    }
}
int EnvView::hit (Point<float> at) const
{
    Point<float> p[5]; points (p); int best = -1; float d = 18;
    for (int i : { 4, 2, 1 }) if (p[i].getDistanceFrom (at) < d) { d = p[i].getDistanceFrom (at); best = i; }
    return best;
}
void EnvView::mouseMove (const juce::MouseEvent& e) { const int h = hit (e.position); if (h != handle) { handle = h; repaint(); } }
void EnvView::mouseDown (const juce::MouseEvent& e)
{
    handle = hit (e.position); if (handle < 0) return;
    const int p = timeParam(); start[0] = toNorm (specs[p], proc.value (p)); start[1] = proc.value (base + 2);
    proc.param (p).beginChangeGesture(); if (handle == 2) proc.param (base + 2).beginChangeGesture();
}
void EnvView::mouseDrag (const juce::MouseEvent& e)
{
    if (handle < 0) return;
    proc.param (timeParam()).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start[0] + (float) e.getDistanceFromDragStartX() / ((float) (getWidth() - 16) / 3.4f)));
    if (handle == 2) proc.param (base + 2).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start[1] - (float) e.getDistanceFromDragStartY() / (float) (getHeight() - 16)));
}
void EnvView::mouseUp (const juce::MouseEvent&)
{
    if (handle < 0) return;
    proc.param (timeParam()).endChangeGesture(); if (handle == 2) proc.param (base + 2).endChangeGesture();
}
void EnvView::tick()
{
    bool same = true; for (int i = 0; i < 4; ++i) { const float v = proc.value (base + i); same = same && std::abs (v - seen[i]) < 0.0005f; seen[i] = v; }
    if (! same) repaint();
}

//==============================================================================
void LfoView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); const auto r = getLocalBounds().toFloat().reduced (8, 9); const auto c = sourceColour (srcLfo1);
    g.setColour (colour::grid); g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    for (int i = 0; i <= 4; ++i) g.drawVerticalLine (juce::roundToInt (r.getX() + r.getWidth() * (float) i / 4), r.getY(), r.getBottom());
    const int shape = (int) proc.value (lfo1_shape + index * lfoStride); Path p;
    static const float steps[9] = { 0.3f, -0.6f, 0.85f, -0.1f, 0.5f, -0.9f, 0.1f, 0.7f, 0.3f };
    for (int i = 0; i <= 160; ++i)
    {
        const float x = (float) i / 160, q = juce::jmin (7.999f, x * 8); const int k = (int) q; const float t = q - (float) k;
        const float v = shape == lfoRandom ? steps[k] : shape == lfoSmooth ? steps[k] + (steps[k + 1] - steps[k]) * t * t * (3 - 2 * t) : lfoShapeValue (shape, juce::jmin (0.9999f, x));
        const Point<float> at (r.getX() + x * r.getWidth(), r.getCentreY() - v * r.getHeight() / 2);
        if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
    }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (2, juce::PathStrokeType::curved));
    if (seenPhase >= 0 && shape < lfoRandom) { g.setColour (colour::ink.withAlpha (0.7f)); g.fillRect (r.getX() + r.getWidth() * seenPhase - 0.75f, r.getY(), 1.5f, r.getHeight()); }
}
void LfoView::tick()
{
    const float ph = proc.liveVoice ? proc.liveLfo[index].load() : -1; const int s = (int) proc.value (lfo1_shape + index * lfoStride);
    if (ph != seenPhase || s != seenShape) { seenPhase = ph; seenShape = s; repaint(); }
}

//==============================================================================
void SoundView::tick()
{
    auto s = proc.currentSound (layer); const bool loading = proc.loading (layer); const bool live = proc.liveVoice;
    auto val = [&] (int d, int p) { return live ? proc.liveMod[ld (layer, d)].load() : proc.value (lp (layer, p)); };
    const float now[6] = { val (dPos, a_pos), val (dSpray, a_spray), proc.value (lp (layer, a_mode)), proc.value (lp (layer, a_on)), live ? proc.livePlace[layer].load() : -1.0f, val (dSize, a_size) };
    bool same = s == sound && loading == busy; for (int i = 0; i < 6; ++i) { same = same && std::abs (now[i] - seen[i]) < 0.0015f; seen[i] = now[i]; }
    sound = s; busy = loading; if (! same) repaint();
}
void SoundView::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); screen (g, all); const bool on = seen[3] > 0.5f; const auto c = on ? colour::layer[layer] : colour::soft.withAlpha (0.5f);
    auto message = [&] (const char* t) { g.setColour (colour::soft); g.setFont (font (13.5f)); g.drawText (t, getLocalBounds(), juce::Justification::centred, false); };
    if (! on) { message ("Off"); return; }
    if (busy) { message ("Loading..."); return; }
    if (sound == nullptr) { message ("Drop an audio file here"); return; }
    const auto r = all.reduced (7, 7);
    if (sound->table != nullptr)
    {
        const auto& t = *sound->table; const auto* level = &t.levels[0]; for (auto& l : t.levels) if (l.harmonics >= 120) level = &l;
        auto wave = [&] (float pos, Rectangle<float> box)
        {
            const float f = pos * (float) (t.numFrames - 1); const int k = (int) f; const float m = f - (float) k; const float* w0 = level->frame (k); const float* w1 = level->frame (juce::jmin (k + 1, t.numFrames - 1)); Path p;
            for (int i = 0; i <= 180; ++i) { const int s = i * level->size / 180; const Point<float> q (box.getX() + box.getWidth() * (float) i / 180, box.getCentreY() - juce::jlimit (-1.0f, 1.0f, w0[s] + (w1[s] - w0[s]) * m) * box.getHeight() / 2); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
            return p;
        };
        const float dx = r.getWidth() * 0.2f, dy = r.getHeight() * 0.42f; const auto box = r.withTrimmedRight (dx).withTrimmedTop (dy);
        for (int i = 9; --i >= 0;) { const float q = (float) i / 8; g.setColour (c.withAlpha (0.34f - 0.2f * q)); g.strokePath (wave (q, box.translated (dx * q, -dy * q)), juce::PathStrokeType (1)); }
        g.setColour (c); g.strokePath (wave (seen[0], box.translated (dx * seen[0], -dy * seen[0])), juce::PathStrokeType (2, juce::PathStrokeType::curved));
        return;
    }
    const bool grains = (int) seen[2] == playGrains; const int bars = juce::jmin ((int) (r.getWidth() / 3), 400);
    if (grains)
    {
        const float w = juce::jmax (4.0f, seen[1] * r.getWidth()), x = r.getX() + seen[0] * r.getWidth() - w / 2;
        g.setColour (c.withAlpha (0.22f)); g.fillRect (Rectangle<float> (x, all.getY(), w, all.getHeight()).getIntersection (all));
    }
    for (int i = 0; i < bars; ++i)
    {
        const float x = ((float) i + 0.5f) / (float) bars; float m = 0; for (int k = i * 400 / bars; k < (i + 1) * 400 / bars; ++k) m = juce::jmax (m, sound->overview[(size_t) k]);
        const float h = juce::jmax (1.5f, std::pow (m, 0.7f) * r.getHeight()); const bool lit = grains ? std::abs (x - seen[0]) < juce::jmax (0.012f, seen[1] / 2) : sound->free || x >= seen[0];
        g.setColour (lit ? c : c.withAlpha (0.35f)); g.fillRect (Rectangle<float> (2, h).withCentre ({ r.getX() + x * r.getWidth(), r.getCentreY() }));
    }
    if (! grains && seen[4] >= 0) { g.setColour (colour::ink); g.fillRect (r.getX() + seen[4] * r.getWidth() - 0.75f, all.getY() + 3, 1.5f, all.getHeight() - 6); }
}

//==============================================================================
void OrbView::tick()
{
    const float x = proc.liveOrbX, y = proc.liveOrbY; float h = x * 3 + y * 7 + proc.value (orb_x) * 11 + proc.value (orb_y) * 13 + proc.value (orb_blend) * 17 + proc.value (orb_depth) * 19 + proc.value (orb_path) + 40 * proc.value (orb_on);
    for (int l = 0; l < numLayers; ++l) h += (float) (l + 1) * 50 * proc.value (lp (l, a_on)) + (float) (l + 2) * proc.value (lp (l, a_level));
    const bool moving = proc.value (orb_on) > 0.5f;
    if (moving) { trail.push_back ({ x, y }); if (trail.size() > 26) trail.erase (trail.begin()); } else if (! trail.empty()) { trail.erase (trail.begin()); h += 1000 + (float) trail.size(); }
    if (std::abs (h - hash) > 0.002f) { hash = h; repaint(); }
}
void OrbView::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); const auto r = pad(); const float blend = proc.value (orb_blend);
    const bool moving = proc.value (orb_on) > 0.5f; const float x = moving ? proc.liveOrbX.load() : proc.value (orb_x), y = moving ? proc.liveOrbY.load() : proc.value (orb_y);
    Path shape; shape.addRoundedRectangle (all, 6);
    {
        Graphics::ScopedSaveState save (g); g.reduceClipRegion (shape); g.fillAll (colour::screen);
        for (int l = 0; l < numLayers; ++l)
        {
            const bool on = proc.value (lp (l, a_on)) > 0.5f; if (! on) continue;
            const auto corner = place ((float) (l & 1), l & 2 ? 0.0f : 1.0f); const float amount = juce::jmin (1.0f, orbGain (l, x, y, blend) * 0.62f), rad = all.getWidth() * 0.98f;
            juce::ColourGradient fill (colour::layer[l].withAlpha (0.12f + 0.68f * amount), corner, colour::layer[l].withAlpha (0.0f), corner.translated (corner.x < all.getCentreX() ? rad : -rad, 0), true);
            fill.addColour (0.45, colour::layer[l].withAlpha ((0.12f + 0.68f * amount) * 0.34f));
            g.setGradientFill (fill); g.fillRect (all);
        }
    }
    if (moving)     // the path it will take
    {
        const float d = proc.value (orb_depth) * 0.5f, cx = proc.value (orb_x), cy = proc.value (orb_y); const int path = (int) proc.value (orb_path); Path p; const int n = path == 5 ? 600 : 96;
        for (int i = 0; i <= n; ++i)
        {
            const auto q = orbPath (path, path == 5 ? i * 0.012 : juce::jmin (0.99999, (double) i / n)); const auto s = place (juce::jlimit (0.0f, 1.0f, cx + d * q.x), juce::jlimit (0.0f, 1.0f, cy + d * q.y));
            if (i == 0) p.startNewSubPath (s); else p.lineTo (s);
        }
        g.setColour (colour::ink.withAlpha (path == 5 ? 0.13f : 0.28f)); g.strokePath (p, juce::PathStrokeType (1.2f));
    }
    for (size_t i = 0; i < trail.size(); ++i) { const float t = (float) (i + 1) / (float) trail.size(); g.setColour (colour::ink.withAlpha (0.3f * t * t)); g.fillEllipse (Rectangle<float> (12 * t, 12 * t).withCentre (place (trail[i].x, trail[i].y))); }
    for (int l = 0; l < numLayers; ++l)
    {
        const auto c = place ((float) (l & 1), l & 2 ? 0.0f : 1.0f); const bool on = proc.value (lp (l, a_on)) > 0.5f;
        g.setColour (on ? colour::ink : colour::soft.withAlpha (0.5f)); g.setFont (font (16, true));
        g.drawText (juce::String::charToString ("ABCD"[l]), Rectangle<float> (20, 20).withCentre ({ c.x + (l & 1 ? -6.0f : 6.0f), c.y + (l & 2 ? -6.0f : 6.0f) }), juce::Justification::centred, false);
    }
    const auto at = place (x, y);
    juce::ColourGradient halo (colour::ink.withAlpha (0.55f), at, colour::ink.withAlpha (0.0f), at.translated (26, 0), true); g.setGradientFill (halo); g.fillEllipse (Rectangle<float> (52, 52).withCentre (at));
    g.setColour (colour::ink); g.fillEllipse (Rectangle<float> (17, 17).withCentre (at));
    juce::ignoreUnused (r);
}
void OrbView::mouseDown (const juce::MouseEvent& e) { proc.param (orb_x).beginChangeGesture(); proc.param (orb_y).beginChangeGesture(); mouseDrag (e); }
void OrbView::mouseDrag (const juce::MouseEvent& e)
{
    const auto r = pad();
    proc.param (orb_x).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()));
    proc.param (orb_y).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()));
}
void OrbView::mouseUp (const juce::MouseEvent&) { proc.param (orb_x).endChangeGesture(); proc.param (orb_y).endChangeGesture(); }

//==============================================================================
void StepView::tick()
{
    float h = proc.value (arp_len) * 31 + (float) proc.liveStep * 57 + 300 * proc.value (arp_on); for (int i = 0; i < numSteps; ++i) h += proc.value (st1 + i) * (float) (i + 2);
    if (std::abs (h - hash) > 0.002f) { hash = h; repaint(); }
}
void StepView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); const auto r = getLocalBounds().toFloat().reduced (6, 6); const float w = r.getWidth() / numSteps; const int len = (int) proc.value (arp_len), now = proc.liveStep; const bool on = proc.value (arp_on) > 0.5f;
    for (int i = 0; i < numSteps; ++i)
    {
        const auto col = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.5f, 0); const float v = proc.value (st1 + i);
        g.setColour (i % 4 == 0 ? colour::grid.brighter (0.12f) : colour::grid); g.fillRoundedRectangle (col, 2);
        const auto c = ! on || i >= len ? colour::soft.withAlpha (0.4f) : i == now ? colour::ink : sourceColour (srcVelocity);
        if (v > 0.02f) { g.setColour (c); g.fillRoundedRectangle (col.withTop (col.getBottom() - col.getHeight() * v), 2); }
    }
}
void StepView::edit (const juce::MouseEvent& e)
{
    const auto r = getLocalBounds().toFloat().reduced (6, 6); const int i = juce::jlimit (0, numSteps - 1, (int) ((e.position.x - r.getX()) / r.getWidth() * numSteps));
    float v = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()); if (v < 0.06f) v = 0;
    proc.setValue (st1 + i, v);
}
}
