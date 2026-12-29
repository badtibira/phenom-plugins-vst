#include "Processor.h"
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ps::Processor (JucePlugin_IsSynth != 0); }
