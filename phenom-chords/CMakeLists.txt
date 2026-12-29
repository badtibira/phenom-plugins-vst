cmake_minimum_required(VERSION 3.22)
project(PhenomChords VERSION 0.2.0 LANGUAGES C CXX ASM)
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

juce_add_plugin(PhenomChords
  PRODUCT_NAME "Phenom Chords" COMPANY_NAME "Phenom Technology" BUNDLE_ID com.phenomtechnology.phenomchords
  # These two codes identify the plugin in saved FL Studio projects. Never change them.
  PLUGIN_MANUFACTURER_CODE Phnm PLUGIN_CODE Pcho
  FORMATS VST3 IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT TRUE
  VST3_CATEGORIES Instrument Synth VST3_AUTO_MANIFEST ${MANIFEST})

juce_add_binary_data(ChordsAssets SOURCES
  assets/BarlowSemiCondensed-Medium.ttf assets/BarlowSemiCondensed-SemiBold.ttf
  assets/logo_160.png assets/logo_320.png assets/logo_640.png)

set_source_files_properties(src/Content.S PROPERTIES
  COMPILE_DEFINITIONS "CONTENT_FILE=\"${CMAKE_CURRENT_SOURCE_DIR}/assets/instruments.bin\""
  OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/instruments.bin)
target_sources(PhenomChords PRIVATE src/Content.S src/Theory.cpp src/Types.cpp src/Song.cpp src/Link.cpp src/Params.cpp src/Wavetable.cpp src/Sounds.cpp
  src/SoundFont.cpp src/Sampler.cpp src/Effects.cpp src/Processor.cpp src/Widgets.cpp src/Editor.cpp)
target_compile_definitions(PhenomChords PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)   # allowed because this source is released under the GPLv3
target_compile_options(PhenomChords PRIVATE $<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang>:-O3 -ffast-math -fno-finite-math-only -Wall -Wextra>)
target_link_libraries(PhenomChords PRIVATE ChordsAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags)
if(MINGW)
  target_link_options(PhenomChords_VST3 PRIVATE -static -s)
endif()

option(CHORDS_TESTS "Build the offline test program" OFF)
if(CHORDS_TESTS)
  add_executable(chords_test test/test.cpp)
  target_include_directories(chords_test PRIVATE src $<TARGET_PROPERTY:PhenomChords,INCLUDE_DIRECTORIES>)
  target_compile_definitions(chords_test PRIVATE $<TARGET_PROPERTY:PhenomChords,COMPILE_DEFINITIONS>)
  target_link_libraries(chords_test PRIVATE PhenomChords)
endif()
