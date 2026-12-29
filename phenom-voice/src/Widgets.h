#pragma once
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace pv
{
namespace colour
{
const juce::Colour chassis { 0xff241116 }, panel { 0xff351c22 }, raised { 0xff4c2a32 }, line { 0xff6a3e47 }, ink { 0xfff7ebdc }, soft { 0xffccaaa2 },
                   screen { 0xff15080c }, grid { 0xff351c22 }, face { 0xff1c0c11 }, neutral { 0xffe0a58e }, record { 0xffff5247 };
const juce::Colour loop[4] { juce::Colour (0xfff5b83d), juce::Colour (0xff6fd3b0), juce::Colour (0xff7fb4ff), juce::Colour (0xfff58bb0) };
}
void screen (juce::Graphics&, juce::Rectangle<float>);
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


// What the microphone has been doing for the last few seconds.
class ScopeView : public juce::Component
{
public:
    explicit ScopeView (Processor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void tick() { if (proc.scopeAt != seen) { seen = proc.scopeAt; repaint(); } }
private:
    Processor& proc; int seen = -1;
};

// One loop's sound. The two handles choose the part that becomes the wavetable.
class LoopView : public juce::Component, public juce::SettableTooltipClient
{
public:
    LoopView (Processor& p, int l) : proc (p), loop (l) { setTooltip ("Drag the handles to choose which part becomes the wavetable"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void tick();
private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (7, 6); }
    Processor& proc; const int loop; std::vector<float> peaks; int seenVersion = -1, seenState = -1, seenWritten = 0; float seen[4] {}; int dragging = -1;
};

// The waves cut from the voice, stacked from first to last. Drag up or down to move through them.
class TableView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit TableView (Processor& p) : proc (p) { setTooltip ("Drag up or down to move through the waves"); }
    void paint (juce::Graphics&) override;
    void resized() override { stack = {}; }
    void mouseDown (const juce::MouseEvent&) override { start = proc.value (tab_pos); proc.param (tab_pos).beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { proc.param (tab_pos).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / 120)); }
    void mouseUp (const juce::MouseEvent&) override { proc.param (tab_pos).endChangeGesture(); }
    void tick();
private:
    juce::Path wave (float place, bool closed) const;
    Processor& proc; Wavetable::Ptr table; juce::Image stack; float shown = 0, start = 0; int seenLoop = -1;
};

// Twelve notes. Lit ones may be played; click to switch one on or off.
class NoteStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit NoteStrip (Processor& p) : proc (p) { setTooltip ("Click a note to allow or leave out"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { proc.toggleNote (juce::jlimit (0, 11, e.x * 12 / getWidth())); tick(); }
    void tick() { const int m = proc.mask() | ((int) proc.value (key) << 12); if (m != seen) { seen = m; repaint(); } }
private:
    Processor& proc; int seen = -1;
};

// Drag this into the playlist, a sampler or another synth to use the sound there.
class DragOut : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragOut (juce::String t, std::function<juce::File()> m) : text (std::move (t)), make (std::move (m)) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { busy = false; }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
private:
    juce::String text; std::function<juce::File()> make; bool busy = false;
};
}
