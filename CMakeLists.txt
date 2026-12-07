cmake_minimum_required(VERSION 3.22)
project(HoverGrid16 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(HoverGrid16
    COMPANY_NAME             "Simon"
    PLUGIN_MANUFACTURER_CODE "Smon"
    PLUGIN_CODE              "Hg16"
    FORMATS                  VST3 Standalone
    PRODUCT_NAME             "HoverGrid16"
    IS_SYNTH                 TRUE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        TRUE
    IS_MIDI_EFFECT           FALSE
    VST3_CATEGORIES          "Instrument"
    COPY_PLUGIN_AFTER_BUILD  FALSE
)

target_sources(HoverGrid16
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp
)

target_compile_features(HoverGrid16 PUBLIC cxx_std_17)

target_compile_definitions(HoverGrid16
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(HoverGrid16
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
)
