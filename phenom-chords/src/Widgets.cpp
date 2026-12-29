#include "Widgets.h"
#include <BinaryData.h>

namespace pc
{
using juce::Graphics; using juce::Path; using juce::Rectangle; using juce::Point; using juce::Colour;
static constexpr float pi = juce::MathConstants<float>::pi;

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

//==============================================================================
Dial::Dial (juce::String l, Colour c) : label (std::move (l)), colour (c)
{
    setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, true, 0, 0); setRotaryParameters (-0.75f * pi, 0.75f * pi, true); setMouseDragSensitivity (170); setTitle (label);
}
void Dial::attach (Processor& p, int param)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, specs()[(size_t) param].id, *this);
    show = [param] (float v) { return formatValue (param, v); }; setDoubleClickReturnValue (true, specs()[(size_t) param].def); setTitle (specs()[(size_t) param].name);
}
void Dial::attach (std::function<float()> get, std::function<void (float)> set, float def, std::function<juce::String (float)> text)
{
    setRange (0, 1); read = std::move (get); show = std::move (text); setDoubleClickReturnValue (true, def); setValue (read(), juce::dontSendNotification); onValueChange = [this, set] { set ((float) getValue()); };
}
void Dial::paint (Graphics& g)
{
    const float d = juce::jmin ((float) getHeight() - 15, (float) getWidth() - 6), rad = d / 2; const Point<float> c ((float) getWidth() / 2, rad);
    const float n = (float) valueToProportionOfLength (getValue()), zero = getMinimum() < 0 && std::abs (getMinimum() + getMaximum()) < 0.01 ? 0.5f : 0.0f; auto angle = [] (float x) { return (x * 1.5f - 0.75f) * pi; };
    auto arc = [&] (float a, float b, Colour k) { Path p; p.addCentredArc (c.x, c.y, rad - 2, rad - 2, 0, angle (a), angle (b), true); g.setColour (k); g.strokePath (p, juce::PathStrokeType (3)); };
    arc (0, 1, colour::face); if (std::abs (n - zero) > 0.002f) arc (juce::jmin (zero, n), juce::jmax (zero, n), colour);
    g.setColour (hover ? colour::raised.brighter (0.2f) : colour::raised); g.fillEllipse (Rectangle<float> (rad * 1.36f, rad * 1.36f).withCentre (c));
    g.setColour (colour::ink); g.drawLine ({ c.getPointOnCircumference (rad * 0.2f, angle (n)), c.getPointOnCircumference (rad * 0.58f, angle (n)) }, 2);
    g.setFont (font (13)); g.drawText ((hover || isMouseButtonDown()) && show ? show ((float) getValue()) : label, -6, getHeight() - 14, getWidth() + 12, 14, juce::Justification::centred, false);
}

//==============================================================================
Rectangle<float> NotePicker::key (int pc) const
{
    static const int white[] = { 0, 2, 4, 5, 7, 9, 11 }; const float w = (float) getWidth() / 7, h = (float) getHeight();
    for (int i = 0; i < 7; ++i) if (white[i] == pc) return { (float) i * w + 1, 0, w - 2, h };
    const int after = pc < 5 ? (pc + 1) / 2 : (pc + 2) / 2; return { (float) after * w - w * 0.31f, 0, w * 0.62f, h * 0.6f };
}
int NotePicker::at (Point<float> p) const { for (int n : { 1, 3, 6, 8, 10, 0, 2, 4, 5, 7, 9, 11 }) if (key (n).contains (p)) return n; return -1; }
void NotePicker::mouseDown (const juce::MouseEvent& e) { const int n = at (e.position); if (n >= 0) proc.toggleNote (n); repaint(); }
void NotePicker::paint (Graphics& g)
{
    const auto& s = proc.song(); const bool flats = prefersFlats (s.root, s.scale);
    for (int n : { 0, 2, 4, 5, 7, 9, 11, 1, 3, 6, 8, 10 })
    {
        const auto r = key (n); const bool black = r.getHeight() < (float) getHeight() - 1, on = has (s.notes, n);
        if (black) { g.setColour (colour::panel); g.fillRoundedRectangle (r.expanded (2, 0).withBottom (r.getBottom() + 2), 3); }
        auto c = on ? colour::part[1] : black ? colour::face : colour::ink; if (n == over) c = c.interpolatedWith (colour::part[1], 0.3f);
        g.setColour (c); g.fillRoundedRectangle (r, 3); g.setColour (on || ! black ? colour::face : colour::soft); g.setFont (font (black ? 13.0f : 15.0f, on));
        g.drawText (noteName (n, flats), r.withTop (r.getBottom() - 21), juce::Justification::centred, false);
    }
}

//==============================================================================
void DragChip::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (isMouseOver() ? colour.withAlpha (0.28f) : colour::chassis); g.fillRoundedRectangle (r, 3); g.setColour (colour); g.drawRoundedRectangle (r, 3, 1);
    g.setColour (colour::ink); for (int i = 0; i < 6; ++i) g.fillEllipse (6 + 4.0f * (float) (i % 2), r.getCentreY() - 5 + 4.0f * (float) (i / 2), 2, 2);
    g.setFont (font (13.5f, true)); g.drawText (text, 17, 0, getWidth() - 20, getHeight(), juce::Justification::centredLeft, false);
}
void DragChip::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 5) return;
    started = true; const auto f = make(); if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
}
