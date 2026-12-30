cmake_minimum_required(VERSION 3.22)
project(LOBOToneDesigner VERSION 1.4.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(LoboToneDesigner
    PRODUCT_NAME "LOBO Tone Designer"
    COMPANY_NAME "LOBO"
    PLUGIN_MANUFACTURER_CODE Lobo
    PLUGIN_CODE LbTD
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(Assets SOURCES
    Assets/background.png Assets/card_noise.png Assets/card_wobble.png Assets/card_distort.png
    Assets/card_digital.png Assets/card_space.png Assets/card_magnetic.png Assets/card_chorus.png
    Assets/card_tremolo.png Assets/card_reverse.png Assets/cap_fader.png Assets/cap_ball.png
    Assets/echo_panel.png Assets/fx_panel.png Assets/cap_knob.png Assets/cap_big.png Assets/screw.png
    Assets/Oswald.ttf Assets/ShareTechMono.ttf)

target_sources(LoboToneDesigner PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(LoboToneDesigner PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(LoboToneDesigner
    PRIVATE Assets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
