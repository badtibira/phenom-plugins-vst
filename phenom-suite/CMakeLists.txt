cmake_minimum_required(VERSION 3.22)
project(PhenomSuite VERSION 1.1.0 LANGUAGES C CXX)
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

juce_add_binary_data(SuiteAssets SOURCES
  assets/BarlowSemiCondensed-Medium.ttf assets/BarlowSemiCondensed-SemiBold.ttf
  assets/logo_160.png assets/logo_320.png assets/logo_640.png)

# The same source makes an instrument and a mixer effect.
# The plugin codes identify each one in saved FL Studio projects. Never change them.
function(suite_plugin target name code synth category)
  juce_add_plugin(${target}
    PRODUCT_NAME "${name}" COMPANY_NAME "Phenom Technology" BUNDLE_ID com.phenomtechnology.${target}
    PLUGIN_MANUFACTURER_CODE Phnm PLUGIN_CODE ${code}
    FORMATS VST3 IS_SYNTH ${synth} NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES ${category} VST3_AUTO_MANIFEST ${MANIFEST})
  target_sources(${target} PRIVATE src/Link.cpp src/Rack.cpp src/Processor.cpp src/Look.cpp src/Editor.cpp src/Entry.cpp)
  target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_PLUGINHOST_VST3=1)   # allowed because this source is released under the GPLv3
  target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-O3 -ffast-math -fno-finite-math-only -Wall -Wextra -Wno-shadow -Wno-misleading-indentation>)
  target_link_libraries(${target} PRIVATE SuiteAssets juce::juce_audio_utils juce::juce_cryptography
    PUBLIC juce::juce_recommended_config_flags)
  if(MINGW)
    target_link_options(${target}_VST3 PRIVATE -static -s)
  endif()
endfunction()
suite_plugin(PhenomSuite "Phenom Suite" Pste TRUE Instrument)
suite_plugin(PhenomSuiteFX "Phenom Suite FX" Pstx FALSE Fx)

option(SUITE_TESTS "Build the offline test program" OFF)
if(SUITE_TESTS)
  target_compile_definitions(PhenomSuite PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)   # lets the tests run timers
  add_executable(suite_test test/test.cpp)
  target_include_directories(suite_test PRIVATE src $<TARGET_PROPERTY:PhenomSuite,INCLUDE_DIRECTORIES>)
  target_compile_definitions(suite_test PRIVATE $<TARGET_PROPERTY:PhenomSuite,COMPILE_DEFINITIONS>)
  target_link_libraries(suite_test PRIVATE PhenomSuite)
  if(MINGW)
    target_link_options(suite_test PRIVATE -static -s)
  endif()
endif()
