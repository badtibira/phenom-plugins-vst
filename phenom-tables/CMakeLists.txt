cmake_minimum_required(VERSION 3.22)
project(PhenomTables VERSION 0.3.0 LANGUAGES C CXX)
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

juce_add_plugin(PhenomTables
  PRODUCT_NAME "Phenom Tables" COMPANY_NAME "Phenom Technology" BUNDLE_ID com.phenomtechnology.phenomtables
  # These two codes identify the plugin in saved FL Studio projects. Never change them.
  PLUGIN_MANUFACTURER_CODE Tdfl PLUGIN_CODE Tid1
  FORMATS VST3 IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Synth VST3_AUTO_MANIFEST ${MANIFEST})

juce_add_binary_data(PhenomAssets SOURCES
  assets/BarlowSemiCondensed-Medium.ttf assets/BarlowSemiCondensed-SemiBold.ttf
  assets/logo_160.png assets/logo_320.png assets/logo_640.png)

target_sources(PhenomTables PRIVATE src/Link.cpp src/Params.cpp src/Wavetable.cpp src/Engine.cpp src/Effects.cpp
  src/Processor.cpp src/Presets.cpp src/Widgets.cpp src/Editor.cpp)
target_compile_definitions(PhenomTables PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)   # allowed because this source is released under the GPLv3
target_compile_options(PhenomTables PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-O3 -ffast-math -fno-finite-math-only -Wall -Wextra>)
target_link_libraries(PhenomTables PRIVATE PhenomAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags)
if(MINGW)
  target_link_options(PhenomTables_VST3 PRIVATE -static -s)
endif()

option(PHENOM_TESTS "Build the offline test program" OFF)
if(PHENOM_TESTS)
  add_executable(phenom_test test/test.cpp)
  target_include_directories(phenom_test PRIVATE src $<TARGET_PROPERTY:PhenomTables,INCLUDE_DIRECTORIES>)
  target_compile_definitions(phenom_test PRIVATE $<TARGET_PROPERTY:PhenomTables,COMPILE_DEFINITIONS>)
  target_link_libraries(phenom_test PRIVATE PhenomTables)
endif()
