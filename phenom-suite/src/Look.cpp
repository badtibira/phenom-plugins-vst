#include "Look.h"
#include <BinaryData.h>

namespace ps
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
Dial::Dial (Colour c) : colour (c) { setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, true, 0, 0); setRotaryParameters (-0.75f * pi, 0.75f * pi, true); setMouseDragSensitivity (170); }
void Dial::paint (Graphics& g)
{
    const float d = (float) juce::jmin (getHeight(), getWidth()) - 2, rad = d / 2; const Point<float> c ((float) getWidth() / 2, rad + 1); const float n = (float) valueToProportionOfLength (getValue()); auto angle = [] (float x) { return (x * 1.5f - 0.75f) * pi; };
    auto arc = [&] (float a, float b, Colour k) { Path p; p.addCentredArc (c.x, c.y, rad - 2, rad - 2, 0, angle (a), angle (b), true); g.setColour (k); g.strokePath (p, juce::PathStrokeType (4)); };
    const auto k = isEnabled() ? colour : colour::line; arc (0, 1, colour::face); if (n > 0.002f) arc (0, n, k);
    g.setColour (isMouseOver() ? colour::raised.brighter (0.2f) : colour::raised); g.fillEllipse (Rectangle<float> (rad * 1.4f, rad * 1.4f).withCentre (c)); g.setColour (isEnabled() ? colour::ink : colour::soft); g.drawLine ({ c.getPointOnCircumference (rad * 0.24f, angle (n)), c.getPointOnCircumference (rad * 0.6f, angle (n)) }, 2.5f);
}
Fader::Fader (Colour c, bool centre) : colour (c), fromCentre (centre) { setSliderStyle (LinearHorizontal); setTextBoxStyle (NoTextBox, true, 0, 0); setSliderSnapsToMousePosition (false); setMouseDragSensitivity (150); }
void Fader::paint (Graphics& g)
{
    const float w = (float) getWidth(), y = (float) getHeight() / 2, n = (float) valueToProportionOfLength (getValue()), x = 6 + n * (w - 12), from = fromCentre ? w / 2 : 6;
    g.setColour (colour::face); g.fillRoundedRectangle (6, y - 2.5f, w - 12, 5, 2.5f); g.setColour (isEnabled() ? colour : colour::line); g.fillRoundedRectangle (juce::jmin (x, from), y - 2.5f, std::abs (x - from), 5, 2.5f);
    g.setColour (isMouseOverOrDragging() ? juce::Colours::white : colour::ink); g.fillRoundedRectangle (x - 4, y - 9, 8, 18, 2.5f);
}
void Power::paintButton (Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (22, 22); const bool on = getToggleState(); g.setColour (on ? colour : colour::face); g.fillEllipse (r); g.setColour (on ? colour.brighter (0.2f) : over ? colour::ink : colour::line); g.drawEllipse (r.reduced (0.5f), 1.2f);
    const auto c = r.getCentre(); Path p; p.addCentredArc (c.x, c.y + 0.5f, 5, 5, 0, 0.7f, 2 * pi - 0.7f, true); p.startNewSubPath (c.x, c.y - 6.5f); p.lineTo (c.x, c.y - 0.5f); g.setColour (on ? colour::chassis : colour::soft); g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void Small::paintButton (Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool on = getToggleState(); g.setColour (on ? colour : over ? colour::raised.brighter (0.15f) : colour::raised); g.fillRoundedRectangle (r, 3); g.setColour (on ? colour : colour::line); g.drawRoundedRectangle (r, 3, 1);
    g.setColour (on ? colour::chassis : colour::ink);
    if (arrow == 0) { g.setFont (font (14, true)); g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false); return; }
    const auto c = r.getCentre(); Path p; p.startNewSubPath (c.x - 2.5f * arrow, c.y - 5); p.lineTo (c.x + 2.5f * arrow, c.y); p.lineTo (c.x - 2.5f * arrow, c.y + 5); g.strokePath (p, juce::PathStrokeType (1.8f));
}
}
