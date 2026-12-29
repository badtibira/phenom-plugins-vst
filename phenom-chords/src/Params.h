#pragma once
#include "Song.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace pc
{
// Each part has the same row of settings. Ids are saved in projects: only append.
enum { a_on, a_level, a_pan, a_octave, a_tone, a_attack, a_release, a_drive, a_delay, a_reverb, partParams };
enum { master = partParams * numParts, room, echo, echo_fb, follow, midi_out, numParams };
inline int pp (int part, int param) { return part * partParams + param; }
enum Type { F, I, B, C };
struct Spec { juce::String id, name; Type kind; float lo, hi, def, middle; const char* unit; };
const std::vector<Spec>& specs();
juce::String formatValue (int param, float);
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
