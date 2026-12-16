cmake_minimum_required(VERSION 3.22)
project(RapGeekVox VERSION 0.1.1)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(RapGeekVox
    COMPANY_NAME "RapGeek"
    PLUGIN_MANUFACTURER_CODE Rgvx
    PLUGIN_CODE Rgv1
    FORMATS VST3
    PRODUCT_NAME "Rap Geek Vox"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(RGVAssets SOURCES Assets/manga_bg.jpg Assets/chigiri_face.jpg)

target_sources(RapGeekVox PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_features(RapGeekVox PRIVATE cxx_std_17)
target_compile_definitions(RapGeekVox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(RapGeekVox
    PRIVATE
        RGVAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
