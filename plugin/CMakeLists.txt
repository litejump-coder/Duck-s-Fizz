cmake_minimum_required(VERSION 3.22)

project(DucksFizzTap VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(DucksFizzTap
    COMPANY_NAME "Ducks Fizz"
    BUNDLE_ID com.ducksfizz.tap
    PLUGIN_MANUFACTURER_CODE Dfzz
    PLUGIN_CODE DfTp
    FORMATS VST3
    PRODUCT_NAME "Ducks Fizz Tap"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Analyzer
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DucksFizzTap PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SpectrumSender.cpp
    Source/MasterMeter.cpp)

target_compile_definitions(DucksFizzTap PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DucksFizzTap
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Self-check for the analysis code (spectrum bands and mastering meter), no DAW needed:
#   cmake -B build -DDFZ_BUILD_TESTS=ON && cmake --build build --target DucksFizzTests
option(DFZ_BUILD_TESTS "Build the analysis self-check" OFF)

if (DFZ_BUILD_TESTS)
    juce_add_console_app(DucksFizzTests PRODUCT_NAME "DucksFizzTests")
    target_sources(DucksFizzTests PRIVATE
        tests/AnalysisTests.cpp
        Source/SpectrumSender.cpp
        Source/MasterMeter.cpp)
    target_compile_definitions(DucksFizzTests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_include_directories(DucksFizzTests PRIVATE Source)
    target_link_libraries(DucksFizzTests PRIVATE juce::juce_core juce::juce_audio_basics juce::juce_dsp
                          PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
