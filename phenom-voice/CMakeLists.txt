cmake_minimum_required(VERSION 3.22)
project(PhenomVoice VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(JUCE_DIR "" CACHE PATH "A checkout of JUCE 7.0.12. Leave empty to download it.")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 7.0.12 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(MANIFEST TRUE)
if(CMAKE_CROSSCOMPILING)
  set(MANIFEST FALSE)   # the manifest tool would have to run on the target system
endif()

juce_add_plugin(PhenomVoice
  PRODUCT_NAME "Phenom Voice" COMPANY_NAME "Phenom Technology" BUNDLE_ID com.phenomtechnology.phenomvoice
  # These two codes identify the plugin in saved FL Studio projects. Never change them.
  PLUGIN_MANUFACTURER_CODE Phnm PLUGIN_CODE Voic
  FORMATS VST3 IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Fx VST3_AUTO_MANIFEST ${MANIFEST})

juce_add_binary_data(VoiceAssets SOURCES
  assets/BarlowSemiCondensed-Medium.ttf assets/BarlowSemiCondensed-SemiBold.ttf
  assets/logo_160.png assets/logo_320.png assets/logo_640.png)

target_sources(PhenomVoice PRIVATE src/Link.cpp src/Params.cpp src/Voice.cpp src/Looper.cpp src/Wavetable.cpp src/Synth.cpp src/Effects.cpp
  src/Processor.cpp src/Presets.cpp src/Widgets.cpp src/Editor.cpp)
target_compile_definitions(PhenomVoice PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)   # allowed because this source is released under the GPLv3
target_compile_options(PhenomVoice PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-O3 -ffast-math -fno-finite-math-only -Wall -Wextra>)
target_link_libraries(PhenomVoice PRIVATE VoiceAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags)
if(MINGW)
  target_link_options(PhenomVoice_VST3 PRIVATE -static -s)
endif()

option(VOICE_TESTS "Build the offline test program" OFF)
if(VOICE_TESTS)
  target_compile_definitions(PhenomVoice PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)   # lets the tests run timers
  add_executable(voice_test test/test.cpp)
  target_include_directories(voice_test PRIVATE src $<TARGET_PROPERTY:PhenomVoice,INCLUDE_DIRECTORIES>)
  target_compile_definitions(voice_test PRIVATE $<TARGET_PROPERTY:PhenomVoice,COMPILE_DEFINITIONS>)
  target_link_libraries(voice_test PRIVATE PhenomVoice)
endif()
