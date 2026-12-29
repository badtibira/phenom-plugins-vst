#include "Processor.h"
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new pm::Processor (JucePlugin_IsSynth != 0); }
