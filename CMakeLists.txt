cmake_minimum_required(VERSION 3.22)

# JUCE and its dependencies may enable both C and C++ compiler checks.
# Enable both languages so CMake initializes all compile rules correctly.
project(ResonanzMaster VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ResonanzMaster
    COMPANY_NAME "Resonanz Audio"
    PLUGIN_MANUFACTURER_CODE Rsnz
    PLUGIN_CODE RsMa
    FORMATS VST3
    PRODUCT_NAME "Resonanz Master"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Mastering
)

juce_generate_juce_header(ResonanzMaster)

target_sources(ResonanzMaster
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(ResonanzMaster
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(ResonanzMaster
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(MSVC)
    target_compile_options(ResonanzMaster PRIVATE /fp:fast /O2)
endif()
