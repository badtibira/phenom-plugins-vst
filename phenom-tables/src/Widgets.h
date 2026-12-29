#pragma once
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace tf
{
namespace colour
{
const juce::Colour chassis { 0xffd3d0c4 }, panel { 0xffe3e0d6 }, line { 0xffb9b5a6 }, ink { 0xff1d2b2e }, soft { 0xff5b6664 },
                   screen { 0xff142123 }, grid { 0xff29393b }, glow { 0xffdfe8dd },
                   a { 0xffe5573a }, b { 0xff15889a }, neutral { 0xff3f5254 };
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
    Toggle (Processor& p, int param, const juce::String& text, juce::Colour c = colour::a)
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

class TableView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    TableView (Processor& p, int o) : proc (p), osc (o) {}
    void paint (juce::Graphics&) override;
    void resized() override { stack = {}; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void tick();
    void load (const juce::File&);
private:
    juce::Path wave (float position, bool closed) const;
    Processor& proc; const int osc; Wavetable::Ptr table; juce::Image stack;
    float shown = -1, posAtStart = 0; bool dropping = false;
};

class FilterView : public juce::Component
{
public:
    explicit FilterView (Processor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void tick();
private:
    Processor& proc; float seen[6] {};
};

class EnvView : public juce::Component
{
public:
    EnvView (Processor& p, int i) : proc (p), index (i) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void tick();
private:
    void points (juce::Point<float>*) const;
    int hit (juce::Point<float>) const;
    Processor& proc; const int index; int handle = -1; float start[2] {}, seen[5] {};
};

class LfoView : public juce::Component, public juce::SettableTooltipClient
{
public:
    LfoView (Processor& p, int i) : proc (p), index (i) { setTooltip ("Double-click to add or remove a point. Drag points to move them, or drag between them to bend the line."); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { drag = bend = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void tick();
private:
    juce::Point<float> toScreen (float x, float y) const;
    LfoPoint fromScreen (juce::Point<float>, bool snap) const;
    int hit (juce::Point<float>, const LfoPoints&) const;
    LfoPoints editable();       // switches to the drawn shape, starting from the current one
    Processor& proc; const int index; int drag = -1, bend = -1; float bendStart = 0, seenPhase = -1; int seenShape = -1;
    juce::uint32 lastPaint = 0;
};
}
