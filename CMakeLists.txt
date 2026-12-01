cmake_minimum_required(VERSION 3.22)

project(SoundMatchSynth VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(SOUNDMATCH_BUILD_TESTS "Build the command-line test program" OFF)
option(SOUNDMATCH_COPY_AFTER_BUILD "Copy plugins to the system plugin folders after building" OFF)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout with -DJUCE_PATH=/path/to/JUCE, otherwise download.
# ---------------------------------------------------------------------------
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(SOUNDMATCH_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SOUNDMATCH_FORMATS AU)
endif()

juce_add_plugin(SoundMatchSynth
    COMPANY_NAME "SoundMatch Audio"
    PRODUCT_NAME "SoundMatch Synth"
    BUNDLE_ID "com.soundmatchaudio.soundmatchsynth"
    PLUGIN_MANUFACTURER_CODE SmAu
    PLUGIN_CODE Smt1
    FORMATS ${SOUNDMATCH_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD ${SOUNDMATCH_COPY_AFTER_BUILD})

set(SOUNDMATCH_SOURCES
    Source/Parameters.cpp
    Source/SynthVoice.cpp
    Source/SoundAnalyzer.cpp
    Source/FactoryPresets.cpp
    Source/PresetManager.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(SoundMatchSynth PRIVATE ${SOUNDMATCH_SOURCES})

set(SOUNDMATCH_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_definitions(SoundMatchSynth PUBLIC ${SOUNDMATCH_DEFINITIONS})

target_link_libraries(SoundMatchSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Tests: a console program that exercises the analyser and the synth engine.
# ---------------------------------------------------------------------------
if(SOUNDMATCH_BUILD_TESTS)
    juce_add_console_app(SoundMatchTests PRODUCT_NAME "SoundMatchTests")
    target_sources(SoundMatchTests PRIVATE Tests/TestMain.cpp ${SOUNDMATCH_SOURCES})
    target_compile_definitions(SoundMatchTests PRIVATE ${SOUNDMATCH_DEFINITIONS} SOUNDMATCH_TESTS=1)
    target_link_libraries(SoundMatchTests
        PRIVATE
            juce::juce_audio_utils
            juce::juce_audio_formats
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
