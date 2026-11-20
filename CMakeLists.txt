cmake_minimum_required(VERSION 3.22)
project(MasterChain VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE sa stiahne automaticky (alebo zadaj -DJUCE_DIR=cesta/k/JUCE)
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(MasterChain
    COMPANY_NAME "MojeStudio"
    PLUGIN_MANUFACTURER_CODE Mjst
    PLUGIN_CODE Mch1
    FORMATS VST3 Standalone
    PRODUCT_NAME "MasterChain"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Mastering Dynamics)

target_sources(MasterChain PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SpectrumAnalyzer.cpp)

target_compile_definitions(MasterChain PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MasterChain
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline testy: cmake -B build -DMASTERCHAIN_TESTS=ON && cmake --build build --target MasterChainTests
option(MASTERCHAIN_TESTS "Build offline test harness" OFF)
if(MASTERCHAIN_TESTS)
    juce_add_console_app(MasterChainTests PRODUCT_NAME "MasterChainTests")
    target_sources(MasterChainTests PRIVATE tests/PluginTests.cpp)
    target_include_directories(MasterChainTests PRIVATE Source)
    target_compile_definitions(MasterChainTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="MasterChain")
    target_link_libraries(MasterChainTests PRIVATE MasterChain juce::juce_audio_utils juce::juce_dsp)
endif()
