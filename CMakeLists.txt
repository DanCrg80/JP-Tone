cmake_minimum_required(VERSION 3.22)

project(MyEffect VERSION 1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)

# Points directly to your local JUCE 9 installation
add_subdirectory(/Volumes/Programming/JUCE JUCE)

juce_add_plugin(MyEffect
    COMPANY_NAME "Daniel Craighead"
    PRODUCT_NAME "JP-Tone"
    PLUGIN_MANUFACTURER_CODE DaCr
    PLUGIN_CODE DCFX
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    FORMATS VST3 Standalone
)

target_sources(MyEffect
    PRIVATE
        Source/BinaryData.cpp
        Source/BinaryData.h
        Source/FactoryPresets.cpp
        Source/FactoryPresets.h
        Source/icon.png
        Source/PluginEditor_FX.cpp
        Source/PluginEditor_FX.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/PluginProcessor_FX.cpp
        Source/PluginProcessor_FX.h
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PresetBar.cpp
        Source/PresetBar.h
        Source/Style.h
        Source/ToneControl.cpp
        Source/ToneControl.h
)

target_compile_definitions(MyEffect
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(MyEffect
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)