#include "Widgets.h"
#include <BinaryData.h>

namespace tf
{
using juce::Graphics; using juce::Path; using juce::Rectangle; using juce::Point; using juce::Colour;
static constexpr float pi = juce::MathConstants<float>::pi;

Colour sourceColour (int s)
{
    if (s >= srcEnv1 && s <= srcEnv3) return Colour (0xffc58a08);
    if (s >= srcLfo1 && s <= srcLfo3) return Colour (0xff5a63cf);
    if (s >= srcMacro1 && s <= srcMacro4) return Colour (0xffa93e76);
    return Colour (0xff4d7a3a);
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
    setColourScheme (getLightColourScheme());
    setColour (juce::ComboBox::textColourId, colour::ink);
    setColour (juce::Label::textColourId, colour::ink);
    setColour (juce::ToggleButton::textColourId, colour::ink);
    setColour (juce::TextButton::textColourOffId, colour::ink);
    setColour (juce::TextButton::textColourOnId, colour::panel);
    setColour (juce::PopupMenu::backgroundColourId, colour::panel);
    setColour (juce::PopupMenu::textColourId, colour::ink);
    setColour (juce::PopupMenu::headerTextColourId, colour::soft);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::ink);
    setColour (juce::PopupMenu::highlightedTextColourId, colour::panel);
    setColour (juce::TextEditor::backgroundColourId, colour::screen);
    setColour (juce::TextEditor::textColourId, colour::glow);
    setColour (juce::TextEditor::highlightColourId, colour::b);
    setColour (juce::TextEditor::highlightedTextColourId, colour::glow);
    setColour (juce::TextEditor::outlineColourId, colour::ink);
    setColour (juce::TextEditor::focusedOutlineColourId, colour::ink);
    setColour (juce::CaretComponent::caretColourId, colour::glow);
    setColour (juce::TooltipWindow::backgroundColourId, colour::ink);
    setColour (juce::TooltipWindow::textColourId, colour::panel);
}
juce::Typeface::Ptr Look::getTypefaceForFont (const juce::Font& f) { return f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() ? face (f.isBold()) : LookAndFeel_V4::getTypefaceForFont (f); }

void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? colour::panel.brighter (0.4f) : colour::panel.brighter (0.15f)); g.fillRoundedRectangle (r, 3);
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
    g.setColour (b.getToggleState() ? colour::ink : down ? colour::line : over ? colour::panel.brighter (0.4f) : colour::panel.brighter (0.15f));
    g.fillRoundedRectangle (r, 3);
    g.setColour (b.getToggleState() ? colour::ink : colour::line); g.drawRoundedRectangle (r, 3, 1);
}
void Look::drawToggleButton (Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float h = (float) b.getHeight();
    const Rectangle<float> box (1, h / 2 - 6, 12, 12);
    const auto c = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (b.getToggleState() ? c : colour::chassis.darker (0.08f)); g.fillRoundedRectangle (box, 2.5f);
    g.setColour (b.getToggleState() ? c.darker (0.25f) : over ? colour::ink : colour::soft); g.drawRoundedRectangle (box, 2.5f, 1.1f);
    g.setColour (colour::ink); g.setFont (font (14, b.getProperties()["bold"]));
    g.drawText (b.getButtonText(), 19, 0, b.getWidth() - 19, b.getHeight(), juce::Justification::centredLeft, false);
}
void Look::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const Rectangle<float> r ((float) x, (float) y + 2, (float) w, (float) h - 4);
    g.setColour (colour::chassis.darker (0.06f)); g.fillRoundedRectangle (r, 2);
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
    setMouseDragSensitivity (specs[i].kind == I ? 130 : 190);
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

    arc (0, 1, rad - 2, 3, colour::line);
    if (std::abs (n - zero) > 0.002f) arc (juce::jmin (zero, n), juce::jmax (zero, n), rad - 2, 3, colour);
    g.setColour (over ? colour.withAlpha (0.35f) : colour::ink); g.fillEllipse (Rectangle<float> (rad * 1.36f, rad * 1.36f).withCentre (c));
    g.setColour (over ? colour::ink : colour::glow);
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
    g.setColour (colour::ink); g.setFont (font (13.5f));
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
    g.setColour (selected ? juce::Colours::white : colour::ink);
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
static Colour onScreen (int osc) { return osc == 0 ? Colour (0xffff7757) : Colour (0xff45c4d6); }

Path TableView::wave (float position, bool closed) const
{
    const auto r = getLocalBounds().toFloat().reduced (14, 12);
    const float shiftX = r.getWidth() * 0.22f, shiftY = r.getHeight() * 0.48f, amp = r.getHeight() * 0.24f;
    const float w = r.getWidth() - shiftX, x0 = r.getX() + shiftX * position, y0 = r.getBottom() - amp - shiftY * position;
    // A mid-bandwidth copy has enough detail for the screen without ringing at the edges.
    const auto* level = &table->levels[0];
    for (auto& l : table->levels) if (l.harmonics >= 120) level = &l;
    const float f = position * (float) (table->numFrames - 1); const int k = juce::jmin (table->numFrames - 1, (int) f);
    const float* a = level->frame (k); const float* b = level->frame (juce::jmin (k + 1, table->numFrames - 1)); const float t = f - (float) k;
    Path p; const int n = juce::jmin (256, level->size);
    for (int i = 0; i <= n; ++i)
    {
        const int s = i * level->size / n;
        const Point<float> q (x0 + w * (float) i / (float) n, y0 - juce::jlimit (-1.1f, 1.1f, a[s] + (b[s] - a[s]) * t) * amp);
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    if (closed) { p.lineTo (x0 + w, y0); p.lineTo (x0, y0); p.closeSubPath(); }
    return p;
}
void TableView::tick()
{
    auto t = proc.currentTable (osc);
    const int d = destForParam (a_pos + osc * oscStride);
    const float base = proc.value (a_pos + osc * oscStride);
    float pos = proc.liveVoice ? proc.liveMod[d].load() : base;
    const int mode = (int) proc.value (mot_mode);
    if (! proc.liveVoice && proc.value (mot_on) > 0.5f && mode != motMorph)     // keep moving between notes
        pos = motionPosition (base, proc.value (mot_amt), osc == 1 && mode == motOpposite ? -proc.liveMotion : proc.liveMotion.load());
    if (t != table) { table = t; stack = {}; shown = -1; }
    if (std::abs (pos - shown) > 0.002f) { shown = pos; repaint(); }
}
void TableView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat());
    if (table == nullptr) return;
    const auto col = onScreen (osc);
    if (stack.isNull())
    {
        const float scale = 2;
        stack = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
        Graphics s (stack); s.addTransform (juce::AffineTransform::scale (scale));
        const int lines = juce::jmin (26, table->numFrames);
        for (int i = lines; --i >= 0;)
        {
            const float p = lines == 1 ? 0.0f : (float) i / (float) (lines - 1);
            s.setColour (colour::screen.withAlpha (0.55f)); s.fillPath (wave (p, true));
            s.setColour (col.withAlpha (0.42f - 0.24f * p)); s.strokePath (wave (p, false), juce::PathStrokeType (0.9f));
        }
    }
    g.drawImage (stack, getLocalBounds().toFloat());
    const float p = table->numFrames > 1 ? juce::jlimit (0.0f, 1.0f, shown) : 0.0f;
    g.setColour (col.withAlpha (0.28f)); g.fillPath (wave (p, true));
    g.setColour (col.brighter (0.5f)); g.strokePath (wave (p, false), juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
    g.setColour (colour::glow.withAlpha (0.75f)); g.setFont (font (13));
    g.drawText (table->numFrames > 1 ? "Wave " + juce::String (juce::roundToInt (p * (float) (table->numFrames - 1)) + 1) + " / " + juce::String (table->numFrames) : juce::String ("Single wave"),
                getLocalBounds().reduced (9, 5), juce::Justification::topLeft, false);
    if (dropping)
    {
        g.setColour (colour::screen.withAlpha (0.8f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4);
        g.setColour (colour::glow); g.setFont (font (16)); g.drawText ("Drop to load as a wavetable", getLocalBounds(), juce::Justification::centred, false);
    }
}
void TableView::mouseDown (const juce::MouseEvent&) { posAtStart = proc.value (a_pos + osc * oscStride); proc.param (a_pos + osc * oscStride).beginChangeGesture(); }
void TableView::mouseDrag (const juce::MouseEvent& e) { proc.param (a_pos + osc * oscStride).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, posAtStart - (float) e.getDistanceFromDragStartY() / 140)); }
void TableView::mouseUp (const juce::MouseEvent&) { proc.param (a_pos + osc * oscStride).endChangeGesture(); }
bool TableView::isInterestedInFileDrag (const juce::StringArray& f) { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac"); }
void TableView::filesDropped (const juce::StringArray& f, int, int) { dropping = false; load (juce::File (f[0])); repaint(); }
void TableView::load (const juce::File& f)
{
    juce::String error;
    if (! proc.importTable (osc, f, error))
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Wavetable not loaded").withMessage (error).withButton ("OK").withAssociatedComponent (this), nullptr);
    tick();
}

//==============================================================================
void FilterView::tick()
{
    const bool live = proc.liveVoice;
    const float now[6] = { live ? proc.liveMod[destForParam (flt_cut)].load() : proc.value (flt_cut), live ? proc.liveMod[destForParam (flt_res)].load() : proc.value (flt_res),
                           proc.value (flt_type), proc.value (flt_on), live ? proc.liveMod[destForParam (flt_mix)].load() : proc.value (flt_mix), 0 };
    bool same = true;
    for (int i = 0; i < 6; ++i) { same = same && std::abs (now[i] - seen[i]) <= 0.002f * std::abs (now[i]); seen[i] = now[i]; }
    if (! same) repaint();
}
void FilterView::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); screen (g, all);
    g.setFont (font (12));
    auto xOf = [&] (float hz) { return all.getWidth() * std::log (hz / 20) / std::log (1000.0f); };
    for (float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (colour::grid); g.drawVerticalLine (juce::roundToInt (xOf (hz)), 6, all.getBottom() - 6);
        g.setColour (colour::glow.withAlpha (0.6f)); g.drawText (hz < 1000 ? juce::String ("100") : juce::String ((int) hz / 1000) + "k", (int) xOf (hz) + 4, getHeight() - 19, 30, 14, juce::Justification::left, false);
    }
    const int type = (int) seen[2]; const bool steep = type == 1 || type == 3 || type == 5;
    const float k = 2 - 1.94f * std::sqrt (seen[1]);
    Path p;
    for (int i = 0; i <= getWidth(); ++i)
    {
        const float w = 20 * std::pow (1000.0f, (float) i / all.getWidth()) / juce::jmax (1.0f, seen[0]);
        const std::complex<float> s (0, w); std::complex<float> h = 1;
        for (int st = 0; st < (steep ? 2 : 1); ++st)
        {
            const float q = st == 0 ? k : 1.3f + 0.35f * k; const auto den = s * s + q * s + 1.0f;
            h *= (type <= 1 ? std::complex<float> (1) : type <= 3 ? s * s : type <= 5 ? q * s : s * s + 1.0f) / den;
        }
        h = 1.0f + (h - 1.0f) * seen[4];
        const float db = 20 * std::log10 (std::abs (h) + 1.0e-5f);
        const float y = juce::jlimit (-4.0f, all.getHeight() + 6, all.getHeight() * (0.36f - db / 72));
        if (i == 0) p.startNewSubPath (0, y); else p.lineTo ((float) i, y);
    }
    const bool on = seen[3] > 0.5f; const Colour c = on ? Colour (0xfff0c45a) : colour::soft;
    juce::Graphics::ScopedSaveState save (g);
    Path clip; clip.addRoundedRectangle (all, 4); g.reduceClipRegion (clip);
    Path fill (p); fill.lineTo (all.getRight(), all.getBottom() + 8); fill.lineTo (0, all.getBottom() + 8); fill.closeSubPath();
    g.setColour (c.withAlpha (0.16f)); g.fillPath (fill);
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (2, juce::PathStrokeType::curved));
    if (! on) { g.setColour (colour::glow.withAlpha (0.8f)); g.setFont (font (14)); g.drawText ("Filter off", getLocalBounds().reduced (9, 6), juce::Justification::topLeft, false); }
}
void FilterView::mouseDown (const juce::MouseEvent& e) { proc.param (flt_cut).beginChangeGesture(); proc.param (flt_res).beginChangeGesture(); if (proc.value (flt_on) < 0.5f) proc.setValue (flt_on, 1); mouseDrag (e); }
void FilterView::mouseDrag (const juce::MouseEvent& e)
{
    proc.param (flt_cut).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth()));
    if (std::abs (e.getDistanceFromDragStartY()) > 3) proc.param (flt_res).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, 1 - e.position.y / (float) getHeight()));
}
void FilterView::mouseUp (const juce::MouseEvent&) { proc.param (flt_cut).endChangeGesture(); proc.param (flt_res).endChangeGesture(); }

//==============================================================================
void EnvView::points (Point<float>* p) const
{
    const auto r = getLocalBounds().toFloat().reduced (9, 9); const int b = env1_a + index * envStride; const float seg = r.getWidth() / 3.4f;
    auto n = [&] (int i) { return toNorm (specs[b + i], proc.value (b + i)); };
    const float sy = r.getBottom() - r.getHeight() * proc.value (b + 2);
    p[0] = r.getBottomLeft(); p[1] = { r.getX() + seg * n (0), r.getY() }; p[2] = { p[1].x + 6 + seg * n (1), sy };
    p[3] = { p[2].x + seg * 0.4f, sy }; p[4] = { juce::jmin (r.getRight(), p[3].x + 6 + seg * n (3)), r.getBottom() };
}
void EnvView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat());
    Point<float> p[5]; points (p); const auto c = Colour (0xfff0b83a);
    auto curve = [] (Path& path, Point<float> a, Point<float> b) { path.quadraticTo (a.x + (b.x - a.x) * 0.25f, a.y + (b.y - a.y) * 0.85f, b.x, b.y); };
    Path s; s.startNewSubPath (p[0]); s.lineTo (p[1]); curve (s, p[1], p[2]); s.lineTo (p[3]); curve (s, p[3], p[4]);
    Path f (s); f.closeSubPath(); g.setColour (c.withAlpha (0.16f)); g.fillPath (f);
    g.setColour (c); g.strokePath (s, juce::PathStrokeType (2, juce::PathStrokeType::curved));
    for (int i : { 1, 2, 4 })
    {
        g.setColour (i == handle ? juce::Colours::white : c); g.fillEllipse (Rectangle<float> (8, 8).withCentre (p[i]));
        g.setColour (colour::screen); g.fillEllipse (Rectangle<float> (3.5f, 3.5f).withCentre (p[i]));
    }
    if (seen[4] > 0.001f)
    {
        g.setColour (colour::glow); const float h = (float) getHeight() - 18;
        g.fillRoundedRectangle ((float) getWidth() - 6, 9 + h * (1 - seen[4]), 3, h * seen[4], 1.5f);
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
    const int b = env1_a + index * envStride, p = b + (handle == 1 ? 0 : handle == 2 ? 1 : 3);
    start[0] = toNorm (specs[p], proc.value (p)); start[1] = proc.value (b + 2);
    proc.param (p).beginChangeGesture(); if (handle == 2) proc.param (b + 2).beginChangeGesture();
}
void EnvView::mouseDrag (const juce::MouseEvent& e)
{
    if (handle < 0) return;
    const int b = env1_a + index * envStride, p = b + (handle == 1 ? 0 : handle == 2 ? 1 : 3);
    proc.param (p).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start[0] + (float) e.getDistanceFromDragStartX() / ((float) (getWidth() - 18) / 3.4f)));
    if (handle == 2) proc.param (b + 2).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start[1] - (float) e.getDistanceFromDragStartY() / (float) (getHeight() - 18)));
}
void EnvView::mouseUp (const juce::MouseEvent&)
{
    if (handle < 0) return;
    const int b = env1_a + index * envStride; proc.param (b + (handle == 1 ? 0 : handle == 2 ? 1 : 3)).endChangeGesture(); if (handle == 2) proc.param (b + 2).endChangeGesture();
}
void EnvView::tick()
{
    float now[5]; for (int i = 0; i < 4; ++i) now[i] = proc.value (env1_a + index * envStride + i);
    now[4] = proc.liveEnv[index];
    bool same = true; for (int i = 0; i < 5; ++i) { same = same && std::abs (now[i] - seen[i]) < 0.0005f; }
    if (! same) { std::copy_n (now, 5, seen); repaint(); }
}

//==============================================================================
Point<float> LfoView::toScreen (float x, float y) const { const auto r = getLocalBounds().toFloat().reduced (9, 9); return { r.getX() + x * r.getWidth(), r.getCentreY() - y * r.getHeight() / 2 }; }
LfoPoint LfoView::fromScreen (Point<float> p, bool snap) const
{
    const auto r = getLocalBounds().toFloat().reduced (9, 9);
    float x = juce::jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth()), y = juce::jlimit (-1.0f, 1.0f, (r.getCentreY() - p.y) / (r.getHeight() / 2));
    if (snap) { x = std::round (x * 16) / 16; y = std::round (y * 8) / 8; }
    return { x, y, 0 };
}
int LfoView::hit (Point<float> at, const LfoPoints& pts) const
{
    int best = -1; float d = 9;
    for (int i = 0; i < (int) pts.size(); ++i) { const float q = toScreen (pts[(size_t) i].x, pts[(size_t) i].y).getDistanceFrom (at); if (q < d) { d = q; best = i; } }
    return best;
}
static float bent (const LfoPoint& a, const LfoPoint& b, float t)
{
    if (std::abs (a.bend) > 0.001f) { const float c = a.bend * 6; t = (std::exp (c * t) - 1) / (std::exp (c) - 1); }
    return a.y + (b.y - a.y) * t;
}
void LfoView::paint (Graphics& g)
{
    screen (g, getLocalBounds().toFloat());
    const auto r = getLocalBounds().toFloat().reduced (9, 9);
    g.setColour (colour::grid);
    for (int i = 0; i <= 8; ++i) g.drawVerticalLine (juce::roundToInt (r.getX() + r.getWidth() * (float) i / 8), r.getY(), r.getBottom());
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    const int shape = (int) proc.value (lfo1_shape + index * lfoStride); const auto pts = proc.lfoPoints (index); const auto c = Colour (0xff9aa2ff);
    Path p;
    if (shape == lfoDrawn)
    {
        p.startNewSubPath (toScreen (pts[0].x, pts[0].y));
        for (size_t i = 0; i + 1 < pts.size(); ++i)
            for (int k = 1; k <= 16; ++k) p.lineTo (toScreen (pts[i].x + (pts[i + 1].x - pts[i].x) * (float) k / 16, bent (pts[i], pts[i + 1], (float) k / 16)));
    }
    else if (shape == lfoRandom)
    {
        static const float steps[8] = { 0.3f, -0.6f, 0.85f, -0.1f, 0.5f, -0.9f, 0.1f, 0.7f };
        for (int i = 0; i < 8; ++i) { const auto a = toScreen ((float) i / 8, steps[i]), b = toScreen ((float) (i + 1) / 8, steps[i]); if (i == 0) p.startNewSubPath (a); else p.lineTo (a); p.lineTo (b); }
    }
    else for (int i = 0; i <= 200; ++i) { const auto q = toScreen ((float) i / 200, lfoShapeValue (shape, juce::jmin (0.9999f, (float) i / 200))); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (2, juce::PathStrokeType::curved));
    if (shape == lfoDrawn)
        for (auto& q : pts) { g.setColour (c); g.fillEllipse (Rectangle<float> (8, 8).withCentre (toScreen (q.x, q.y))); g.setColour (colour::screen); g.fillEllipse (Rectangle<float> (3.5f, 3.5f).withCentre (toScreen (q.x, q.y))); }
    if (seenPhase >= 0 && shape != lfoRandom) { g.setColour (colour::glow.withAlpha (0.7f)); g.fillRect (r.getX() + r.getWidth() * seenPhase - 0.75f, r.getY(), 1.5f, r.getHeight()); }
}
LfoPoints LfoView::editable()
{
    const int id = lfo1_shape + index * lfoStride, shape = (int) proc.value (id);
    if (shape != lfoDrawn)
    {
        LfoPoints p;
        switch (shape)
        {
            case 0: p = { { 0, 0, -0.25f }, { 0.25f, 1, 0.25f }, { 0.5f, 0, -0.25f }, { 0.75f, -1, 0.25f }, { 1, 0, 0 } }; break;
            case 1: p = { { 0, 0, 0 }, { 0.25f, 1, 0 }, { 0.75f, -1, 0 }, { 1, 0, 0 } }; break;
            case 2: p = { { 0, 1, 0 }, { 1, -1, 0 } }; break;
            case 3: p = { { 0, -1, 0 }, { 1, 1, 0 } }; break;
            case 4: p = { { 0, 1, 0 }, { 0.5f, 1, 0 }, { 0.5f, -1, 0 }, { 1, -1, 0 } }; break;
            default: p = proc.lfoPoints (index); break;
        }
        proc.setLfoPoints (index, p); proc.setValue (id, (float) lfoDrawn);
    }
    return proc.lfoPoints (index);
}
void LfoView::mouseDown (const juce::MouseEvent& e)
{
    // A press alone changes nothing, so a stray click cannot replace the chosen shape.
    drag = bend = -1;
    if ((int) proc.value (lfo1_shape + index * lfoStride) != lfoDrawn) return;
    const auto p = proc.lfoPoints (index); drag = hit (e.position, p);
    if (drag < 0)
    {
        const float x = fromScreen (e.position, false).x;
        for (int i = 0; i + 1 < (int) p.size(); ++i) if (x >= p[(size_t) i].x && x <= p[(size_t) i + 1].x) { bend = i; bendStart = p[(size_t) i].bend; }
    }
}
void LfoView::mouseDrag (const juce::MouseEvent& e)
{
    auto p = proc.lfoPoints (index); const int n = (int) p.size();
    if (drag >= 0 && drag < n)
    {
        auto q = fromScreen (e.position, ! e.mods.isAltDown());
        q.x = drag == 0 ? 0.0f : drag == n - 1 ? 1.0f : juce::jlimit (p[(size_t) drag - 1].x, p[(size_t) drag + 1].x, q.x);
        q.bend = p[(size_t) drag].bend; p[(size_t) drag] = q;
    }
    else if (bend >= 0 && bend < n - 1)
    {
        const float dir = p[(size_t) bend + 1].y >= p[(size_t) bend].y ? 1.0f : -1.0f;
        p[(size_t) bend].bend = juce::jlimit (-1.0f, 1.0f, bendStart + dir * (float) e.getDistanceFromDragStartY() / 80);
    }
    else return;
    proc.setLfoPoints (index, p); repaint();
}
void LfoView::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto p = editable(); const int h = hit (e.position, p);
    if (h > 0 && h < (int) p.size() - 1) p.erase (p.begin() + h);
    else if (h < 0 && p.size() < 32)
    {
        const auto q = fromScreen (e.position, ! e.mods.isAltDown());
        size_t at = 1; while (at < p.size() - 1 && p[at].x <= q.x) ++at;
        p.insert (p.begin() + (long) at, q);
    }
    drag = bend = -1;
    proc.setLfoPoints (index, p); repaint();
}
void LfoView::tick()
{
    const float ph = proc.liveVoice ? proc.liveLfo[index].load() : -1; const int s = (int) proc.value (lfo1_shape + index * lfoStride);
    // Drawn points are not parameters, so refresh now and then to follow preset changes.
    const auto now = juce::Time::getMillisecondCounter();
    if (ph != seenPhase || s != seenShape || now - lastPaint > 400) { seenPhase = ph; seenShape = s; lastPaint = now; repaint(); }
}
}
