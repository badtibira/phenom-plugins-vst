#include "Widgets.h"
#include <BinaryData.h>

namespace pv
{
using juce::Graphics; using juce::Path; using juce::Rectangle; using juce::Point; using juce::Colour;
static constexpr float pi = juce::MathConstants<float>::pi;

Colour sourceColour (int s)
{
    if (s == srcLfo1 || s == srcLfo2) return Colour (0xffc3a6ff);
    if (s == srcVoice || s == srcVoicePitch) return Colour (0xffff9a6b);
    return Colour (0xff8fd6c4);
}
void screen (Graphics& g, Rectangle<float> r) { g.setColour (colour::screen); g.fillRoundedRectangle (r, 4); }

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
        if (lastLive >= 0)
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
    const float live = slot >= 0 ? toNorm (specs[param], proc.liveMod[dest]) : -1.0f;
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
void ScopeView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); const auto r = getLocalBounds().toFloat().reduced (5, 4); const int bars = juce::jmin (Processor::scopeSize, (int) (r.getWidth() / 2)); const int at = proc.scopeAt; const bool live = proc.value (hear) > 0.5f;
    g.setColour (colour::grid); g.fillRect (r.getX(), r.getCentreY() - 0.5f, r.getWidth(), 1.0f);
    for (int i = 0; i < bars; ++i)
    {
        const float v = proc.scope[(at - bars + i + Processor::scopeSize * 2) % Processor::scopeSize], h = std::pow (juce::jmin (1.0f, v), 0.6f) * r.getHeight(); if (h < 1) continue;
        g.setColour (v > 0.98f ? colour::record : live ? colour::ink : colour::soft); g.fillRect (Rectangle<float> (1.3f, h).withCentre ({ r.getX() + ((float) i + 0.5f) * r.getWidth() / (float) bars, r.getCentreY() }));
    }
}

//==============================================================================
void LoopView::tick()
{
    auto& l = proc.looper.loops[loop]; const int state = l.state, version = l.version, written = l.written; const float now[4] = { l.place, proc.value (lp (loop, l1_from)), proc.value (lp (loop, l1_to)), proc.value (lp (loop, l1_play)) + 2 * (float) l.layering + 4 * proc.value (tab_src) };
    const bool fresh = version != seenVersion || state != seenState || (state == loopRecording && written != seenWritten) || (l.layering && ++seenWritten % 6 == 0);
    if (fresh)
    {
        const int size = state == loopRecording ? (l.target < proc.looper.maxLength ? (int) l.target : juce::jmax (written, (int) proc.looper.sr * 4)) : l.length.load(), bars = 90; peaks.assign (bars, 0.0f);
        if (state >= loopRecording && size > bars)
        {
            const juce::ScopedLock sl (proc.dataLock);
            for (int b = 0; b < bars; ++b) { const int from = (int) ((juce::int64) b * size / bars), to = juce::jmin (written, (int) ((juce::int64) (b + 1) * size / bars), (int) l.data.size()), step = juce::jmax (1, (to - from) / 200); float m = 0; for (int i = from; i < to; i += step) m = juce::jmax (m, std::abs (l.data[(size_t) i])); peaks[(size_t) b] = m; }
        }
        if (! l.layering) seenWritten = written;
    }
    bool same = ! fresh; for (int i = 0; i < 4; ++i) { same = same && std::abs (now[i] - seen[i]) < 0.0008f; seen[i] = now[i]; }
    seenVersion = version; seenState = state; if (! same) repaint();
}
void LoopView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); const auto r = area(); const auto c = colour::loop[loop];
    if (seenState <= loopWaiting)
    {
        g.setColour (seenState == loopWaiting ? c : colour::soft); g.setFont (font (14)); const int when = (int) proc.value (rec_start);
        g.drawFittedText (seenState == loopWaiting ? (when == startVoice ? "Listening. Sing to start." : "Starting on the next bar...") : "Press Record and sing,\nor drop an audio file here", getLocalBounds().reduced (8), juce::Justification::centred, 2); return;
    }
    const float a = juce::jmin (seen[1], seen[2]), b = juce::jmax (seen[1], seen[2]); const bool rec = seenState == loopRecording, playing = proc.value (lp (loop, l1_play)) > 0.5f, chosen = (int) proc.value (tab_src) == loop; float most = 0.05f; for (float p : peaks) most = juce::jmax (most, p);
    const float w = r.getWidth() / (float) peaks.size();
    for (size_t i = 0; i < peaks.size(); ++i)
    {
        const float x = ((float) i + 0.5f) / (float) peaks.size(), h = juce::jmax (1.5f, std::pow (peaks[i] / most, 0.7f) * (r.getHeight() - 8)); const bool in = x >= a && x <= b;
        g.setColour (rec ? colour::record.withAlpha (peaks[i] > 0 ? 1.0f : 0.25f) : c.withAlpha ((in ? 1.0f : 0.32f) * (playing ? 1.0f : 0.55f))); g.fillRect (Rectangle<float> (w * 0.66f, h).withCentre ({ r.getX() + x * r.getWidth(), r.getCentreY() }));
    }
    if (rec) return;
    if (playing) { g.setColour (proc.looper.loops[loop].layering ? colour::record : colour::ink); g.fillRect (r.getX() + seen[0] * r.getWidth() - 0.75f, r.getY(), 1.5f, r.getHeight()); }
    for (int i = 0; i < 2; ++i)
    {
        const float x = r.getX() + seen[1 + i] * r.getWidth(); const auto col = chosen ? colour::ink : colour::soft; g.setColour (col.withAlpha (0.55f)); g.fillRect (x - 0.5f, r.getY(), 1.0f, r.getHeight());
        Path p; p.addTriangle (x - 5, (float) getHeight(), x + 5, (float) getHeight(), x, (float) getHeight() - 9); g.setColour (col); g.fillPath (p);
    }
}
void LoopView::mouseDown (const juce::MouseEvent& e)
{
    if (seenState != loopReady) return; const float x = (e.position.x - area().getX()) / area().getWidth(); dragging = std::abs (x - seen[1]) < std::abs (x - seen[2]) || (seen[1] == seen[2] && x < seen[1]) ? 0 : 1;
    proc.param (lp (loop, dragging ? l1_to : l1_from)).beginChangeGesture(); mouseDrag (e);
}
void LoopView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return; float x = juce::jlimit (0.0f, 1.0f, (e.position.x - area().getX()) / area().getWidth()); x = dragging ? juce::jmax (x, seen[1] + 0.02f) : juce::jmin (x, seen[2] - 0.02f);
    proc.param (lp (loop, dragging ? l1_to : l1_from)).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, x));
}
void LoopView::mouseUp (const juce::MouseEvent&) { if (dragging >= 0) proc.param (lp (loop, dragging ? l1_to : l1_from)).endChangeGesture(); dragging = -1; }

//==============================================================================
Path TableView::wave (float place, bool closed) const
{
    const auto r = getLocalBounds().toFloat().reduced (14, 12); const float dx = r.getWidth() * 0.2f, dy = r.getHeight() * 0.5f; const auto box = r.withTrimmedRight (dx).withTrimmedTop (dy).translated (dx * place, -dy * place);
    const Wavetable::Level* level = &table->levels[0]; for (auto& l : table->levels) if (l.harmonics >= 90) level = &l;
    const float f = place * (float) (table->numFrames - 1); const int k = juce::jmin ((int) f, table->numFrames - 1); const float m = f - (float) k; const float* a = level->frame (k); const float* b = level->frame (juce::jmin (k + 1, table->numFrames - 1)); Path p;
    if (closed) p.startNewSubPath (box.getX(), box.getCentreY());
    for (int i = 0; i <= 200; ++i) { const int s = i * level->size / 200; const Point<float> q (box.getX() + box.getWidth() * (float) i / 200, box.getCentreY() - juce::jlimit (-1.0f, 1.0f, a[s] + (b[s] - a[s]) * m) * box.getHeight() * 0.62f); if (i == 0 && ! closed) p.startNewSubPath (q); else p.lineTo (q); }
    if (closed) { p.lineTo (box.getRight(), box.getCentreY()); p.closeSubPath(); }
    return p;
}
void TableView::tick()
{
    auto t = proc.currentTable(); const float play = proc.livePlace, at = play >= 0 ? play : proc.value (tab_pos); const int l = proc.tableIsStarter() ? -1 : (int) proc.value (tab_src);
    if (t != table || l != seenLoop) { table = t; seenLoop = l; stack = {}; repaint(); }
    if (std::abs (at - shown) > 0.001f) { shown = at; repaint(); }
}
void TableView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat()); if (table == nullptr) return; const auto c = seenLoop < 0 ? colour::soft : colour::loop[seenLoop];
    if (stack.isNull())
    {
        stack = juce::Image (juce::Image::ARGB, getWidth() * 2, getHeight() * 2, true); Graphics s (stack); s.addTransform (juce::AffineTransform::scale (2)); const int lines = juce::jmin (28, table->numFrames);
        for (int i = lines; --i >= 0;) { const float p = lines == 1 ? 0.0f : (float) i / (float) (lines - 1); s.setColour (colour::screen.withAlpha (0.5f)); s.fillPath (wave (p, true)); s.setColour (c.withAlpha (0.55f - 0.3f * p)); s.strokePath (wave (p, false), juce::PathStrokeType (0.9f)); }
    }
    g.drawImage (stack, getLocalBounds().toFloat()); const float p = juce::jlimit (0.0f, 1.0f, shown);
    g.setColour (c.withAlpha (0.25f)); g.fillPath (wave (p, true)); g.setColour (c.interpolatedWith (juce::Colours::white, 0.45f)); g.strokePath (wave (p, false), juce::PathStrokeType (2, juce::PathStrokeType::curved));
    g.setColour (colour::soft); g.setFont (font (13));
    g.drawText (seenLoop < 0 ? "Built-in voice. Record a loop to replace it." : "Wave " + juce::String (juce::roundToInt (p * (float) (table->numFrames - 1)) + 1) + " of " + juce::String (table->numFrames), getLocalBounds().reduced (9, 5), juce::Justification::topLeft, false);
}

//==============================================================================
void NoteStrip::paint (Graphics& g)
{
    const float w = (float) getWidth() / 12; const int mask = seen & 0xfff, root = seen >> 12;
    for (int i = 0; i < 12; ++i)
    {
        const auto r = Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (1.5f, 0.5f); const bool on = mask >> i & 1;
        g.setColour (on ? (i == root ? colour::neutral : colour::ink) : colour::face); g.fillRoundedRectangle (r, 3); g.setColour (on ? colour::ink : colour::line); g.drawRoundedRectangle (r, 3, 1);
        g.setColour (on ? colour::face : colour::soft); g.setFont (font (14, on)); g.drawText (noteNames[i], r, juce::Justification::centred, false);
    }
}

void DragOut::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const auto c = colour::neutral; g.setColour (isMouseOver() ? c.withAlpha (0.25f) : colour::chassis); g.fillRoundedRectangle (r, 3); g.setColour (c); g.drawRoundedRectangle (r, 3, 1); g.setColour (colour::ink);
    for (int i = 0; i < 6; ++i) g.fillEllipse (6 + 4.0f * (float) (i % 2), r.getCentreY() - 5 + 4.0f * (float) (i / 2), 2, 2);
    g.setFont (font (13.5f)); g.drawText (text, 17, 0, getWidth() - 19, getHeight(), juce::Justification::centredLeft, false);
}
void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (busy || e.getDistanceFromDragStart() < 5) return; busy = true; const auto f = make();
    if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
}
