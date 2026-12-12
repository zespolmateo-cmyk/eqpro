cmake_minimum_required(VERSION 3.22)

project(MateoEQPro VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime: no VC++ redistributable needed
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(MATEO_BUILD_TESTS "Build DSP tests and the UI snapshot tool" OFF)

if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(MEQ_DSP_SOURCES
    Source/EqDsp.cpp
    Source/Analysis.cpp
    Source/Presets.cpp)

set(MEQ_SOURCES
    ${MEQ_DSP_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/LookAndFeel.cpp
    Source/EqGraph.cpp
    Source/Panels.cpp)

set(MEQ_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

juce_add_plugin(MateoEQPro
    COMPANY_NAME "Mateo"
    PLUGIN_MANUFACTURER_CODE Mteo
    PLUGIN_CODE MEqP
    FORMATS VST3
    PRODUCT_NAME "Mateo EQ Pro"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ)

target_sources(MateoEQPro PRIVATE ${MEQ_SOURCES})
target_compile_definitions(MateoEQPro PUBLIC ${MEQ_DEFS})
target_link_libraries(MateoEQPro
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MATEO_BUILD_TESTS)
    juce_add_console_app(MeqDspTests PRODUCT_NAME "MeqDspTests")
    target_sources(MeqDspTests PRIVATE tests/DspTests.cpp ${MEQ_DSP_SOURCES})
    target_compile_definitions(MeqDspTests PRIVATE ${MEQ_DEFS})
    target_link_libraries(MeqDspTests PRIVATE juce::juce_audio_basics juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(MeqSnapshot PRODUCT_NAME "MeqSnapshot")
    target_sources(MeqSnapshot PRIVATE tests/Snapshot.cpp ${MEQ_SOURCES})
    target_compile_definitions(MeqSnapshot PRIVATE ${MEQ_DEFS} MEQ_SNAPSHOT=1)
    target_link_libraries(MeqSnapshot PRIVATE
        juce::juce_audio_processors juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics
        juce::juce_recommended_config_flags)

    # loads the built Mateo EQ Pro.vst3 the way a DAW does
    juce_add_console_app(MeqHostTest PRODUCT_NAME "MeqHostTest")
    target_sources(MeqHostTest PRIVATE tests/HostTest.cpp)
    target_compile_definitions(MeqHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MeqHostTest PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
