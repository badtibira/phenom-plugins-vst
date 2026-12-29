#pragma once
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace pl
{
namespace colour
{
const juce::Colour chassis { 0xff14262b }, panel { 0xff1c3338 }, raised { 0xff28454b }, line { 0xff365860 }, ink { 0xfff0e9d8 }, soft { 0xff9db2ae },
                   screen { 0xff0c191d }, grid { 0xff1d343a }, face { 0xff0f1f24 }, neutral { 0xff8fb0ad };
const juce::Colour layer[4] { juce::Colour (0xffff7a5c), juce::Colour (0xfff4b942), juce::Colour (0xff52c8dc), juce::Colour (0xffa3d36c) };
}
juce::Colour sourceColour (int source);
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
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getAlertWindowMessageFont() override { return font (15); }
};

// A knob tied to one parameter. Drop a modulation source on it to connect the two; drag the small
// dot beside it to change how strongly it is modulated.
class Knob : public juce::Slider, public juce::DragAndDropTarget
{
public:
    Knob (Processor&, int param, juce::String label, juce::Colour);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); hover = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return dest > 0 && d.description.toString().startsWith ("source:"); }
    void itemDragEnter (const SourceDetails&) override { over = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { over = false; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void tick();        // called by the editor's timer
    void setLabel (const juce::String& t) { if (t != label) { label = t; repaint(); } }
    const int param;
private:
    juce::Rectangle<float> dial() const;
    juce::Rectangle<float> dot() const;
    int firstSlot() const;
    void menu();
    void typeValue();
    Processor& proc; const int dest; juce::String label; juce::Colour colour;
    bool hover = false, over = false, dragAmount = false; float amountAtStart = 0, lastLive = -1; int lastSlotHash = 0;
    std::unique_ptr<juce::TextEditor> entry;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class Choice : public juce::ComboBox
{
public:
    Choice (Processor& p, int param)
    {
        addItemList (choicesFor (param), 1);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, specs[param].id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (Processor& p, int param, const juce::String& text, juce::Colour c = colour::neutral)
        : ToggleButton (text), attachment (p.state, specs[param].id, *this) { setColour (tickColourId, c); }
private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

// A chip that can be dragged onto any knob, and optionally clicked to show its page.
class SourceChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceChip (int s, juce::String t) : source (s), text (std::move (t)) { setTooltip ("Drag onto a knob to modulate it"); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (onClick && ! e.mouseWasDraggedSinceMouseDown()) onClick(); }
    std::function<void()> onClick; bool selected = true;
private:
    int source; juce::String text;
};

// An envelope drawn from four parameters in a row: attack, decay, sustain, release.
class EnvView : public juce::Component
{
public:
    EnvView (Processor& p, int firstParam, juce::Colour c) : proc (p), base (firstParam), colour (c) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void tick();
private:
    void points (juce::Point<float>*) const;
    int hit (juce::Point<float>) const;
    int timeParam() const { return base + (handle == 1 ? 0 : handle == 2 ? 1 : 3); }
    Processor& proc; const int base; const juce::Colour colour; int handle = -1; float start[2] {}, seen[4] {};
};

class LfoView : public juce::Component
{
public:
    LfoView (Processor& p, int i) : proc (p), index (i) {}
    void paint (juce::Graphics&) override;
    void tick();
private:
    Processor& proc; const int index; float seenPhase = -1; int seenShape = -1;
};

// The outline of a layer's sound, with a marker that shows where it is being read.
class SoundView : public juce::Component
{
public:
    SoundView (Processor& p, int l) : proc (p), layer (l) {}
    void paint (juce::Graphics&) override;
    void tick();
private:
    Processor& proc; const int layer; Sound::Ptr sound; bool busy = false; float seen[6] {};
};

// The pad that blends the four layers. Drag the orb, or let its motion carry it.
class OrbView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OrbView (Processor& p) : proc (p) { setTooltip ("Drag to blend the four layers. Double-click to centre."); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { proc.setValue (orb_x, 0.5f); proc.setValue (orb_y, 0.5f); }
    void tick();
private:
    juce::Rectangle<float> pad() const { return getLocalBounds().toFloat().reduced (12); }
    juce::Point<float> place (float x, float y) const { const auto r = pad(); return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() }; }
    Processor& proc; std::vector<juce::Point<float>> trail; float hash = -1;
};

class StepView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepView (Processor& p) : proc (p) { setTooltip ("Drag to set how hard each step plays. Pull one to the bottom for a rest."); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { edit (e); }
    void mouseDrag (const juce::MouseEvent& e) override { edit (e); }
    void tick();
private:
    void edit (const juce::MouseEvent&);
    Processor& proc; float hash = -1;
};
}
