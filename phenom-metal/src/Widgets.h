#pragma once
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace pm
{
namespace colour
{
// Bare steel with stencil ink; the screens are dark, like an amp's grille.
const juce::Colour chassis { 0xff9da3a3 }, panel { 0xffbcc1be }, raised { 0xffd3d6d1 }, line { 0xff7a8180 }, ink { 0xff16191a }, soft { 0xff3f4747 },
                   screen { 0xff171312 }, grid { 0xff352c29 }, bone { 0xffeee6d6 }, dust { 0xffb3a595 }, face { 0xff868d8d }, rust { 0xffb4331c }, ember { 0xffff7a45 }, sea { 0xff1d6480 }, ice { 0xff6cc6e6 }, moss { 0xff566321 }, acid { 0xffb9cf5c };
}
void screen (juce::Graphics&, juce::Rectangle<float>);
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
};

class Knob : public juce::Slider
{
public:
    Knob (Processor&, int param, juce::String label, juce::Colour);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); }
    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); hover = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { proc.setValue (param, specs[param].def); }
    const int param; bool onDark = false;
private:
    void typeValue();
    Processor& proc; juce::String label; juce::Colour colour; bool hover = false; std::unique_ptr<juce::TextEditor> entry;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class Choice : public juce::ComboBox
{
public:
    Choice (Processor& p, int param, const juce::String& tip = {}) { addItemList (choicesFor (param), 1); setTooltip (tip); setTitle (specs[param].name); attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, specs[param].id, *this); }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (Processor& p, int param, const juce::String& text) : ToggleButton (text), attachment (p.state, specs[param].id, *this) {}
    bool onDark = false;
private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

// The live shape of the sound, held still by starting each picture at a rising edge.
class WaveView : public juce::Component
{
public:
    WaveView (Processor& p, bool outgoing) : proc (p), out (outgoing) {}
    void paint (juce::Graphics&) override;
    void tick();
private:
    Processor& proc; const bool out; float y[300] {}; bool quiet = true; int counter = 0;
};

// The neck of the guitar in the chosen tuning, with the chord being played.
class NeckView : public juce::Component
{
public:
    explicit NeckView (Processor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void tick();
private:
    Processor& proc; int seen = -1; float glow = 0, lit = 0; int strikes = 0;
};

// Sixteen steps. Pick a hit above and paint it in; drag the numbers up or down to move a step's note.
class RiffGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RiffGrid (Processor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void tick();
    int brush = hitChug;
    static void glyph (juce::Graphics&, int hit, juce::Rectangle<float>, juce::Colour);
    static juce::Colour colourOf (int hit);
private:
    static constexpr int lane = 26;
    int cell (const juce::MouseEvent& e) const { return juce::jlimit (0, numSteps - 1, (int) (e.position.x * numSteps / (float) getWidth())); }
    Processor& proc; juce::int64 seen = -1; int over = -1, dragNote = -1, paintWith = -1, startNote = 0;
};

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
