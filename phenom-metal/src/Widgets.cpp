#include "Widgets.h"
#include <BinaryData.h>

namespace pm
{
using juce::Graphics; using juce::Path; using juce::Rectangle; using juce::Point; using juce::Colour;
static constexpr float pi = juce::MathConstants<float>::pi;
void screen (Graphics& g, Rectangle<float> r) { g.setColour (colour::screen); g.fillRoundedRectangle (r, 3); }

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
    setColourScheme (getLightColourScheme());
    setColour (juce::ComboBox::textColourId, colour::ink);
    setColour (juce::Label::textColourId, colour::ink);
    setColour (juce::ToggleButton::textColourId, colour::ink);
    setColour (juce::TextButton::textColourOffId, colour::ink);
    setColour (juce::TextButton::textColourOnId, colour::bone);
    setColour (juce::PopupMenu::backgroundColourId, colour::raised);
    setColour (juce::PopupMenu::textColourId, colour::ink);
    setColour (juce::PopupMenu::headerTextColourId, colour::soft);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::ink);
    setColour (juce::PopupMenu::highlightedTextColourId, colour::bone);
    setColour (juce::TextEditor::backgroundColourId, colour::screen);
    setColour (juce::TextEditor::textColourId, colour::bone);
    setColour (juce::TextEditor::highlightColourId, colour::rust);
    setColour (juce::TextEditor::highlightedTextColourId, colour::bone);
    setColour (juce::TextEditor::outlineColourId, colour::line);
    setColour (juce::TextEditor::focusedOutlineColourId, colour::ink);
    setColour (juce::CaretComponent::caretColourId, colour::bone);
    setColour (juce::TooltipWindow::backgroundColourId, colour::ink);
    setColour (juce::TooltipWindow::textColourId, colour::bone);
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
    g.setColour (b.getToggleState() ? colour::rust : colour::raised); g.fillRoundedRectangle (box, 2);
    g.setColour (over ? colour::ink : colour::soft); g.drawRoundedRectangle (box, 2, 1.1f);
    { auto* t = dynamic_cast<Toggle*> (&b); g.setColour (t != nullptr && t->onDark ? colour::bone : colour::ink); } g.setFont (font (14, b.getProperties()["bold"]));
    g.drawText (b.getButtonText(), 19, 0, b.getWidth() - 19, b.getHeight(), juce::Justification::centredLeft, false);
}

//==============================================================================
Knob::Knob (Processor& p, int i, juce::String l, Colour c) : param (i), proc (p), label (std::move (l)), colour (c), attachment (p.state, specs[i].id, *this)
{
    setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, true, 0, 0); setRotaryParameters (-0.75f * pi, 0.75f * pi, true); setMouseDragSensitivity (specs[i].kind == I ? 110 : 190); setTitle (specs[i].name);
}
void Knob::paint (Graphics& g)
{
    const float d = juce::jmin ((float) getHeight() - 17, (float) getWidth() - 8); const auto r = Rectangle<float> (((float) getWidth() - d) / 2, 0, d, d); const auto c = r.getCentre(); const float rad = d / 2;
    auto angle = [] (float n) { return (-0.75f + 1.5f * n) * pi; };
    auto arc = [&] (float from, float to, Colour col) { Path p; p.addCentredArc (c.x, c.y, rad - 2, rad - 2, 0, angle (from), angle (to), true); g.setColour (col); g.strokePath (p, { 3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt }); };
    const float n = (float) valueToProportionOfLength (getValue()), zero = specs[param].lo < 0 && param != master ? toNorm (specs[param], 0) : 0.0f;
    arc (0, 1, onDark ? colour::soft : colour::face); if (std::abs (n - zero) > 0.002f) arc (juce::jmin (zero, n), juce::jmax (zero, n), colour);
    const auto cap = Rectangle<float> (rad * 1.4f, rad * 1.4f).withCentre (c); g.setColour (onDark ? (hover ? colour::soft : juce::Colour (0xff333a3b)) : hover ? juce::Colour (0xff333a3b) : colour::ink); g.fillEllipse (cap);
    g.setColour (colour::bone); g.drawLine ({ c.getPointOnCircumference (rad * 0.2f, angle (n)), c.getPointOnCircumference (rad * 0.6f, angle (n)) }, 2.4f);
    g.setColour (onDark ? colour::bone : colour::ink); g.setFont (font (13.5f)); g.drawText (hover || isMouseButtonDown() ? formatValue (param, (float) getValue()) : label, -4, getHeight() - 16, getWidth() + 8, 16, juce::Justification::centred, false);
}
void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) { Slider::mouseDown (e); return; }
    juce::PopupMenu m; m.addSectionHeader (specs[param].name); m.addItem ("Type a value...", [this] { typeValue(); }); m.addItem ("Reset", [this] { proc.setValue (param, specs[param].def); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this));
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

//==============================================================================
void WaveView::tick()
{
    const auto& ring = out ? proc.scopeOut : proc.scopeIn; constexpr int size = Processor::scopeSize; const int at = proc.scopeAt; float top = 0; auto s = [&] (int k) { return ring[(k + size * 2) & (size - 1)].load(); };
    int start = at - 1300; for (int i = 0; i < 1200; ++i) if (s (at - 2700 + i) <= 0 && s (at - 2699 + i) > 0 && s (at - 2690 + i) > 0.005f) { start = at - 2700 + i; break; }
    float now[300]; for (int i = 0; i < 300; ++i) { now[i] = s (start + i * 4); top = juce::jmax (top, std::abs (now[i])); }
    const bool still = top < 0.0015f; if (still && quiet && ++counter % 15) return; quiet = still; std::copy_n (now, 300, y); repaint();
}
void WaveView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); const auto r = getLocalBounds().toFloat().reduced (8, 24).withTrimmedBottom (-14); const auto c = out ? colour::ember : colour::ice; g.setColour (colour::grid); g.fillRect (r.getX(), r.getCentreY() - 0.5f, r.getWidth(), 1.0f);
    float top = 0.02f; for (float v : y) top = juce::jmax (top, std::abs (v)); const float scale = juce::jmin (6.0f, 0.95f / top); Path p;
    for (int i = 0; i < 300; ++i) { const Point<float> q (r.getX() + r.getWidth() * (float) i / 299, r.getCentreY() - y[i] * scale * r.getHeight() / 2); if (i) p.lineTo (q); else p.startNewSubPath (q); }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (out ? 1.8f : 1.6f, juce::PathStrokeType::beveled)); g.setFont (font (14, true)); g.setColour (colour::bone); g.drawText (out ? "Comes out" : "Goes in", getLocalBounds().reduced (9, 6), juce::Justification::topLeft, false);
    if (! out) { const float n = proc.engine.show.heard; g.setFont (font (14)); g.setColour (colour::dust); g.drawText (quiet ? "No sound" : n >= 0 ? "Hears " + noteName (juce::roundToInt (n)) : juce::String ("No clear note"), getLocalBounds().reduced (9, 6), juce::Justification::topRight, false); }
}

//==============================================================================
void NeckView::tick()
{
    auto& s = proc.engine.show; const float ringing = juce::jlimit (0.0f, 1.0f, s.ringing * 3); int now = s.root * 64 + (int) proc.value (tuning) * 100000 + (int) proc.value (chord) * 7; for (int i = 0; i < s.count; ++i) now += s.notes[i] * (i + 3) * 131; const int hits = s.strikes; if (hits != strikes) glow = 1; else glow *= 0.86f; strikes = hits;
    const float level = juce::jmax (glow, std::sqrt (ringing)); if (now != seen || level > 0.02f || lit > 0.02f) { seen = now; lit = level; repaint(); }
}
void NeckView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); auto& s = proc.engine.show; const int root = s.root, count = s.count, low = lowNotes[(int) proc.value (tuning)], step = (int) proc.value (tuning) == 0 ? 5 : 7;
    // Every tuning but the first drops the lowest string, so one finger makes a power chord.
    const int open[6] = { low, low + step, low + step + 5, low + step + 10, low + step + 14, low + step + 19 }; const auto r = getLocalBounds().toFloat().withTrimmedLeft (34).withTrimmedRight (12).withTrimmedTop (34).withTrimmedBottom (12); constexpr int frets = 15; const float w = r.getWidth() / (frets + 0.6f);
    for (int f = 0; f <= frets; ++f) { g.setColour (f == 0 ? colour::bone : colour::grid.brighter (0.25f)); g.fillRect (r.getX() + w * (float) f - (f ? 0.5f : 1.5f), r.getY() - 2, f ? 1.0f : 3.0f, r.getHeight() + 4); }
    g.setColour (colour::grid.brighter (0.1f)); for (int f : { 3, 5, 7, 9, 12, 15 }) g.fillEllipse (Rectangle<float> (7, 7).withCentre ({ r.getX() + w * ((float) f - 0.5f), r.getCentreY() }));
    const float gap = r.getHeight() / 5; int used[4] { -1, -1, -1, -1 }, fret[4] {}; int from = 0;
    if (root >= 0) for (int i = 0; i < count; ++i) for (int k = from; k < 6; ++k) { const int f = root + s.notes[i] - open[k]; if (f >= 0 && f <= frets && (k == 5 || root + s.notes[i] < open[k + 1] + (i ? 5 : 100) )) { used[i] = k; fret[i] = f; from = k + 1; break; } }
    for (int k = 0; k < 6; ++k)
    {
        const float y = r.getBottom() - gap * (float) k; bool on = false; for (int u : used) on = on || u == k; g.setColour (on && lit > 0.05f ? colour::dust.interpolatedWith (colour::ember, juce::jmin (1.0f, lit)) : colour::dust.withAlpha (0.55f)); g.fillRect (r.getX(), y - (2.2f - 0.3f * (float) k) / 2, r.getWidth(), 2.2f - 0.3f * (float) k);
        g.setColour (colour::dust); g.setFont (font (13)); g.drawText (noteNames[open[k] % 12], 6, (int) y - 8, 22, 16, juce::Justification::centredRight, false);
    }
    for (int i = 0; i < 4; ++i) if (used[i] >= 0) { const float y = r.getBottom() - gap * (float) used[i], x = fret[i] ? r.getX() + w * ((float) fret[i] - 0.5f) : r.getX(); const auto dot = Rectangle<float> (14, 14).withCentre ({ x, y }); g.setColour (colour::ember.interpolatedWith (colour::bone, 0.6f * glow)); if (fret[i]) g.fillEllipse (dot); else { g.setColour (colour::screen); g.fillEllipse (dot.reduced (1.5f)); g.setColour (colour::ember); g.drawEllipse (dot.reduced (1.5f), 2); } }
    const int type = (int) proc.value (chord); juce::String name = root < 0 ? "Play something" : noteNames[root % 12] + juce::String (chordTypes[type].suffix); g.setColour (colour::bone); g.setFont (font (21, true)); g.drawText (name, 10, 4, 170, 26, juce::Justification::centredLeft, false);
    g.setColour (colour::dust); g.setFont (font (14)); g.drawText (choicesFor (tuning)[(int) proc.value (tuning)] + ", " + choicesFor (chord)[type].toLowerCase(), getLocalBounds().reduced (12, 7), juce::Justification::topRight, false);
}

//==============================================================================
Colour RiffGrid::colourOf (int hit) { switch (hit) { case hitChug: return colour::ember; case hitOpen: case hitHold: return colour::bone; case hitSqueal: return colour::acid; case hitScratch: return colour::ice; case hitDead: return colour::dust; default: return colour::dust; } }
void RiffGrid::glyph (Graphics& g, int hit, Rectangle<float> r, Colour c)
{
    g.setColour (c); const float x = r.getX(), y = r.getCentreY(), w = r.getWidth(), h = r.getHeight(); Path p;
    switch (hit)
    {
        case hitChug: g.fillRect (Rectangle<float> (juce::jmin (w, h) * 0.52f, h * 0.78f).withCentre (r.getCentre())); break;
        case hitOpen: p.startNewSubPath (x, y - h * 0.46f); p.lineTo (x + w, y - h * 0.16f); p.lineTo (x + w, y + h * 0.16f); p.lineTo (x, y + h * 0.46f); p.closeSubPath(); g.fillPath (p); break;
        case hitHold: g.fillRect (x, y - h * 0.09f, w, h * 0.18f); break;
        case hitSqueal: p.startNewSubPath (x, y + h * 0.4f); for (int i = 1; i <= 5; ++i) p.lineTo (x + w * (float) i / 5, y + h * (i % 2 ? -0.42f : 0.2f - 0.1f * (float) i)); g.strokePath (p, juce::PathStrokeType (2.6f)); break;
        case hitDead: { const auto q = r.withSizeKeepingCentre (juce::jmin (w, h) * 0.6f, juce::jmin (w, h) * 0.6f); g.drawLine ({ q.getTopLeft(), q.getBottomRight() }, 3); g.drawLine ({ q.getBottomLeft(), q.getTopRight() }, 3); break; }
        case hitScratch: { const float d = juce::jmin (w, h) * 0.82f; const auto q = Rectangle<float> (d, d).withCentre (r.getCentre()); g.drawEllipse (q, 2.4f); g.fillEllipse (q.reduced (d * 0.36f)); p.addCentredArc (q.getCentreX(), q.getCentreY(), d * 0.32f, d * 0.32f, 0, -0.4f, 1.0f, true); g.strokePath (p, juce::PathStrokeType (1.6f)); break; }
        default: g.fillEllipse (Rectangle<float> (4, 4).withCentre (r.getCentre())); break;
    }
}
void RiffGrid::tick()
{
    juce::int64 h = proc.engine.show.step + 1 + (juce::int64) proc.value (steps) * 32 + (juce::int64) proc.value (rhythm) * 1024; for (int i = 0; i < numSteps; ++i) h = h * 31 + (juce::int64) proc.value (s1_hit + i * 2) * 32 + (juce::int64) proc.value (s1_note + i * 2) + 13; if (h != seen) { seen = h; repaint(); }
}
void RiffGrid::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); const float w = (float) getWidth() / numSteps; const int count = (int) proc.value (steps), playing = proc.engine.show.step; const bool off = (int) proc.value (rhythm) == rhythmFollow; const float h = (float) (getHeight() - lane);
    for (int i = 0; i < numSteps; ++i)
    {
        const auto r = Rectangle<float> (w * (float) i, 0, w, h).reduced (2, 3); const bool in = i < count; const int what = (int) proc.value (s1_hit + i * 2), note = (int) proc.value (s1_note + i * 2); const float a = ! in ? 0.12f : off ? 0.4f : 1.0f;
        g.setColour (i == playing ? colour::rust : (i / 4) % 2 ? colour::grid.withAlpha (0.55f) : colour::grid); g.setOpacity (in ? 1.0f : 0.25f); g.fillRoundedRectangle (r, 2);
        if (i == over && in) { g.setColour (colour::bone.withAlpha (0.12f)); g.fillRoundedRectangle (r, 2); }
        auto shape = r.reduced (11, 16); if (what == hitHold) shape = r.reduced (0, 16).expanded (2, 0); else if (what == hitOpen) shape = r.reduced (9, 16).withRight (r.getRight() + ((i + 1 < count && (int) proc.value (s1_hit + (i + 1) * 2) == hitHold) ? 2.0f : -6.0f));
        glyph (g, what, shape, colourOf (what).withAlpha (what == hitRest ? a * 0.5f : a));
        const bool plays = what != hitRest && what != hitHold && what != hitScratch && what != hitDead; g.setColour (note && plays ? colour::bone.withAlpha (a) : colour::dust.withAlpha (a * (plays ? 0.8f : 0.3f))); g.setFont (font (14.5f, note != 0)); g.drawText (note > 0 ? "+" + juce::String (note) : juce::String (note), Rectangle<float> (w * (float) i, h - 2, w, (float) lane), juce::Justification::centred, false);
    }
}
void RiffGrid::mouseMove (const juce::MouseEvent& e) { const int c = cell (e); const bool notes = e.y > getHeight() - lane; setMouseCursor (notes ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor); if (c != over) { over = c; repaint(); } }
void RiffGrid::mouseDown (const juce::MouseEvent& e)
{
    const int c = cell (e); if (e.y > getHeight() - lane) { dragNote = c; startNote = (int) proc.value (s1_note + c * 2); proc.param (s1_note + c * 2).beginChangeGesture(); return; }
    paintWith = e.mods.isPopupMenu() || (int) proc.value (s1_hit + c * 2) == brush ? (int) hitRest : brush; proc.setValue (s1_hit + c * 2, (float) paintWith); tick();
}
void RiffGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNote >= 0) { auto& p = proc.param (s1_note + dragNote * 2); p.setValueNotifyingHost (p.convertTo0to1 ((float) juce::jlimit (-12, 12, startNote - juce::roundToInt ((float) e.getDistanceFromDragStartY() / 9)))); tick(); }
    else if (paintWith >= 0) { const int c = cell (e); if ((int) proc.value (s1_hit + c * 2) != paintWith) { proc.setValue (s1_hit + c * 2, (float) paintWith); tick(); } }
}
void RiffGrid::mouseUp (const juce::MouseEvent&) { if (dragNote >= 0) proc.param (s1_note + dragNote * 2).endChangeGesture(); dragNote = paintWith = -1; }
void RiffGrid::mouseDoubleClick (const juce::MouseEvent& e) { if (e.y > getHeight() - lane) proc.setValue (s1_note + cell (e) * 2, 0); }

//==============================================================================
void NoteStrip::paint (Graphics& g)
{
    const float w = (float) getWidth() / 12; const int mask = seen & 0xfff, root = seen >> 12;
    for (int i = 0; i < 12; ++i)
    {
        const auto r = Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (1.5f, 0.5f); const bool on = mask >> i & 1;
        g.setColour (on ? (i == root ? colour::rust : colour::ink) : colour::panel); g.fillRoundedRectangle (r, 3); g.setColour (on ? colour::ink : colour::line); g.drawRoundedRectangle (r, 3, 1);
        g.setColour (on ? colour::bone : colour::soft); g.setFont (font (14, on)); g.drawText (noteNames[i], r, juce::Justification::centred, false);
    }
}

void DragOut::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const auto c = colour::ink; g.setColour (isMouseOver() ? colour::raised.brighter (0.4f) : colour::raised); g.fillRoundedRectangle (r, 3); g.setColour (c); g.drawRoundedRectangle (r, 3, 1); g.setColour (colour::ink);
    for (int i = 0; i < 6; ++i) g.fillEllipse (6 + 4.0f * (float) (i % 2), r.getCentreY() - 5 + 4.0f * (float) (i / 2), 2, 2);
    g.setFont (font (13.5f)); g.drawText (text, 17, 0, getWidth() - 19, getHeight(), juce::Justification::centredLeft, false);
}
void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (busy || e.getDistanceFromDragStart() < 5) return; busy = true; const auto f = make();
    if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
}
