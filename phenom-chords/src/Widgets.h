#pragma once
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace pc
{
namespace colour
{
const juce::Colour chassis { 0xff14262b }, panel { 0xff1c3338 }, raised { 0xff28454b }, line { 0xff365860 }, ink { 0xfff0e9d8 }, soft { 0xff9db2ae },
                   screen { 0xff0c191d }, grid { 0xff1d343a }, face { 0xff0f1f24 }, neutral { 0xff8fb0ad };
const juce::Colour part[4] { juce::Colour (0xffff7a5c), juce::Colour (0xfff4b942), juce::Colour (0xff52c8dc), juce::Colour (0xffa3d36c) };
}
juce::Font font (float size, bool bold = false);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (14); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return font (15); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (14); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Font getAlertWindowMessageFont() override { return font (15); }
};

// A round control. Tied to a parameter, or to any value through get and set.
class Dial : public juce::Slider
{
public:
    Dial (juce::String label, juce::Colour);
    void attach (Processor&, int param);
    void attach (std::function<float()> get, std::function<void (float)> set, float def, std::function<juce::String (float)> text);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); hover = false; repaint(); }
    void tick() { if (read && ! isMouseButtonDown()) setValue (read(), juce::dontSendNotification); }
private:
    juce::String label; juce::Colour colour; bool hover = false; std::function<juce::String (float)> show; std::function<float()> read;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (Processor& p, int param, const juce::String& text, juce::Colour c) : ToggleButton (text), attachment (p.state, specs()[(size_t) param].id, *this) { setColour (tickColourId, c); }
private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

// One octave of keys for choosing notes.
class NotePicker : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit NotePicker (Processor& p) : proc (p) { setTooltip ("Click the notes you want in your song"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int n = at (e.position); if (n != over) { over = n; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
private:
    juce::Rectangle<float> key (int pc) const;
    int at (juce::Point<float>) const;
    Processor& proc; int over = -1;
};

// Drag this onto a channel in FL Studio to drop the notes there.
class DragChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragChip (juce::String t, juce::Colour c, std::function<juce::File()> f) : text (std::move (t)), colour (c), make (std::move (f)) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;
private:
    juce::String text; juce::Colour colour; std::function<juce::File()> make; bool started = false;
};
}
