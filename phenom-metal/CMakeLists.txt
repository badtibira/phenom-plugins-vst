cmake_minimum_required(VERSION 3.22)
project(PhenomMetal VERSION 0.2.0 LANGUAGES C CXX)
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

juce_add_binary_data(MetalAssets SOURCES
  assets/BarlowSemiCondensed-Medium.ttf assets/BarlowSemiCondensed-SemiBold.ttf
  assets/logo_160.png assets/logo_320.png assets/logo_640.png)

# The same source makes a mixer effect and an instrument.
# The plugin codes identify each one in saved FL Studio projects. Never change them.
function(metal_plugin target name code synth category)
  juce_add_plugin(${target}
    PRODUCT_NAME "${name}" COMPANY_NAME "Phenom Technology" BUNDLE_ID com.phenomtechnology.${target}
    PLUGIN_MANUFACTURER_CODE Phnm PLUGIN_CODE ${code}
    FORMATS VST3 IS_SYNTH ${synth} NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES ${category} VST3_AUTO_MANIFEST ${MANIFEST})
  target_sources(${target} PRIVATE src/Link.cpp src/Params.cpp src/Tracker.cpp src/Guitar.cpp src/Engine.cpp src/Effects.cpp src/Wavetable.cpp
    src/Processor.cpp src/Presets.cpp src/Widgets.cpp src/Editor.cpp src/Entry.cpp)
  target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)   # allowed because this source is released under the GPLv3
  target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-O3 -ffast-math -fno-finite-math-only -Wall -Wextra -Wno-misleading-indentation>)
  target_link_libraries(${target} PRIVATE MetalAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)
  if(MINGW)
    target_link_options(${target}_VST3 PRIVATE -static -s)
  endif()
endfunction()
metal_plugin(PhenomMetal "Phenom Metal" Metl FALSE Fx)
metal_plugin(PhenomMetalKeys "Phenom Metal Keys" Mkey TRUE Instrument)

option(METAL_TESTS "Build the offline test program" OFF)
if(METAL_TESTS)
  target_compile_definitions(PhenomMetal PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)   # lets the tests run timers
  add_executable(metal_test test/test.cpp)
  target_include_directories(metal_test PRIVATE src $<TARGET_PROPERTY:PhenomMetal,INCLUDE_DIRECTORIES>)
  target_compile_definitions(metal_test PRIVATE $<TARGET_PROPERTY:PhenomMetal,COMPILE_DEFINITIONS>)
  target_link_libraries(metal_test PRIVATE PhenomMetal)
endif()
