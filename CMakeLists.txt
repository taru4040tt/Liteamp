cmake_minimum_required(VERSION 3.22)
project(LiteAmp VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.4
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(LITEAMP_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND LITEAMP_FORMATS AU)
endif()

option(LITEAMP_COPY_AFTER_BUILD "Copy plugin into the system plugin folder after build" OFF)

juce_add_plugin(LiteAmp
  COMPANY_NAME "LiteAudio"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  PLUGIN_MANUFACTURER_CODE Lita
  PLUGIN_CODE Lamp
  FORMATS ${LITEAMP_FORMATS}
  PRODUCT_NAME "LiteAmp"
  VST3_CATEGORIES Fx Distortion
  AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD ${LITEAMP_COPY_AFTER_BUILD})

target_sources(LiteAmp PRIVATE
  Source/AmpDsp.cpp
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

target_compile_definitions(LiteAmp PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(LiteAmp
  PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
