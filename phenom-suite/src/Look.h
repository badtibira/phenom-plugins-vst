#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace ps
{
namespace colour
{
const juce::Colour chassis { 0xff12151d }, panel { 0xff1c212d }, raised { 0xff2a3142 }, line { 0xff3b445a }, ink { 0xfff1ede6 }, soft { 0xffa0a8ba }, screen { 0xff0c0e14 }, face { 0xff0e1118 }, copper { 0xffd3a07c }, electric { 0xff3fb8f5 }, warn { 0xffff8f7a };
}
juce::Font font (float size, bool bold = false);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (15); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return font (15); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (15); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

struct Dial : juce::Slider { explicit Dial (juce::Colour); void paint (juce::Graphics&) override; juce::Colour colour; };
struct Fader : juce::Slider { Fader (juce::Colour, bool fromCentre); void paint (juce::Graphics&) override; juce::Colour colour; bool fromCentre; };
struct Power : juce::Button { explicit Power (juce::Colour c) : Button ("On"), colour (c) { setClickingTogglesState (true); } void paintButton (juce::Graphics&, bool, bool) override; juce::Colour colour; };
struct Small : juce::Button { Small (const juce::String& t, juce::Colour c, int a = 0) : Button (t), colour (c), arrow (a) { setButtonText (t); } void paintButton (juce::Graphics&, bool, bool) override; juce::Colour colour; int arrow; };
}
