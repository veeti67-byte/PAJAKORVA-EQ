cmake_minimum_required(VERSION 3.22)

project(PAJAKORVA_EQ VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
set(FETCHCONTENT_QUIET FALSE)

# JUCE is downloaded automatically during configuration; no separate JUCE install is needed.
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# Images (head, logo, pig knob) are compiled into the plugin as BinaryData.
juce_add_binary_data(PajakorvaAssets SOURCES
    assets/head.png
    assets/logo.png
    assets/pig.png
)
set_target_properties(PajakorvaAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(PAJAKORVA_EQ
    COMPANY_NAME "Pajakorva Audio"
    BUNDLE_ID "audio.pajakorva.eq"
    PLUGIN_MANUFACTURER_CODE Pjkr
    PLUGIN_CODE PjEQ
    PRODUCT_NAME "PAJAKORVA EQ"
    DESCRIPTION "The parametric ear destroyer"
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ
)

target_sources(PAJAKORVA_EQ PRIVATE
    Assets.h
    Biquad.h
    EQGraph.cpp
    EQGraph.h
    LookAndFeel.h
    MemeCharacters.cpp
    MemeCharacters.h
    Parameters.h
    PluginEditor.cpp
    PluginEditor.h
    PluginProcessor.cpp
    PluginProcessor.h
    SpectrumAnalyzer.h
)

target_compile_definitions(PAJAKORVA_EQ PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(PAJAKORVA_EQ PRIVATE
    PajakorvaAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
