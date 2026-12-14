cmake_minimum_required(VERSION 3.22)
project(B34T VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
# Static MSVC runtime: the .vst3 works without the VC++ redistributable installed
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    # keep symbols (a separate .pdb) so a crash in a host can be traced to a line
    add_compile_options("$<$<CONFIG:Release>:/Zi>")
    add_link_options("$<$<CONFIG:Release>:/DEBUG>" "$<$<CONFIG:Release>:/OPT:REF>" "$<$<CONFIG:Release>:/OPT:ICF>")
endif()

# Use a local JUCE checkout if JUCE_DIR is given, otherwise download it.
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(BT_FORMATS VST3 AU)
else()
    set(BT_FORMATS VST3)
endif()

set(BT_SOURCES source/PluginProcessor.cpp source/PluginEditor.cpp)
set(BT_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1)
# Headless Linux CI/dev boxes may lack some X11 extension headers; these are optional for us.
if(UNIX AND NOT APPLE)
    set(BT_LINUX_DEFS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0)
endif()

# PLUGIN_CODE and PLUGIN_MANUFACTURER_CODE must never change, or saved projects lose the plugin.
juce_add_plugin(B34T
    COMPANY_NAME "B34T"
    PLUGIN_MANUFACTURER_CODE B34t
    PLUGIN_CODE Bt34
    FORMATS ${BT_FORMATS}
    PRODUCT_NAME "B34T"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(B34T PRIVATE ${BT_SOURCES})
target_include_directories(B34T PRIVATE engine source)
target_compile_definitions(B34T PUBLIC ${BT_DEFS} ${BT_LINUX_DEFS})
target_link_libraries(B34T
    PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
# Link-time optimisation is left off on Windows: it was implicated in a crash-on-click in FL Studio.
if(NOT WIN32)
    target_link_libraries(B34T PUBLIC juce::juce_recommended_lto_flags)
endif()

# ---- headless test harness and renderer (not part of the plugin build)
option(BT_BUILD_TESTS "Build the headless test app and renderer" OFF)
if(BT_BUILD_TESTS)
    target_compile_definitions(B34T PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)
    juce_add_console_app(B34TTest PRODUCT_NAME "B34TTest")
    target_sources(B34TTest PRIVATE tests/PluginTest.cpp ${BT_SOURCES})
    target_include_directories(B34TTest PRIVATE engine source)
    target_compile_definitions(B34TTest PRIVATE ${BT_DEFS} ${BT_LINUX_DEFS}
        JucePlugin_Name="B34TTest" JUCE_MODAL_LOOPS_PERMITTED=1)
    if(UNIX AND NOT APPLE)
        target_link_libraries(B34TTest PRIVATE X11) # the test keeps an X connection open (see main)
    endif()
    target_link_libraries(B34TTest PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)

    add_executable(B34TRender tools/render.cpp)
    target_include_directories(B34TRender PRIVATE engine)
endif()
