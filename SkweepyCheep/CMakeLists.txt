cmake_minimum_required(VERSION 3.22)

# Windows: link the C++ runtime statically so the plug-in needs no separate runtime installer.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Oldest macOS the plug-in runs on. Must be set before project(), which otherwise fills it in
# with the build machine's own version.
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

project(SkweepyCheep VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)   # universal binary
endif()

# --- sound-engine and MIDI tests (plain C++, no JUCE needed) ------------------
enable_testing()
foreach(test_name EngineTest MidiRouterTest WtTest HybTest StutTest BassTest LoudnessTest LyreTest)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Tests/${test_name}.cpp)
        add_executable(skweepy_${test_name} Tests/${test_name}.cpp)
        target_include_directories(skweepy_${test_name} PRIVATE Source)
        if(MSVC)
            target_compile_options(skweepy_${test_name} PRIVATE /W4)
        else()
            target_compile_options(skweepy_${test_name} PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME ${test_name} COMMAND skweepy_${test_name})
    endif()
endforeach()

option(SKWEEPY_BUILD_PLUGIN "Build the JUCE plug-in (downloads JUCE unless FETCHCONTENT_SOURCE_DIR_JUCE is set)" ON)
if(NOT SKWEEPY_BUILD_PLUGIN)
    return()
endif()

# --- JUCE -----------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

set(SKWEEPY_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# --- the editor ---------------------------------------------------------------------
# Source/ui only depends on the parameter table and the EditorHost interface, so it can be
# built and rendered on its own with a stub host (skweepy_ui_preview).
include(Source/ui/sources.cmake)
list(TRANSFORM SKWEEPY_UI_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
add_library(skweepy_ui INTERFACE)
target_sources(skweepy_ui INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Parameters.cpp
    ${SKWEEPY_UI_SOURCES})
target_include_directories(skweepy_ui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_ui INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_ui INTERFACE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# Pre-rendered artwork for the celestial view (Assets/, made in Blender: see Assets/ASSETS.md), compiled
# into the plug-in so there are no loose files to install. The contact sheet is for people, not the plug-in.
file(GLOB SKWEEPY_ASSET_FILES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.png
    ${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.jpg)
list(FILTER SKWEEPY_ASSET_FILES EXCLUDE REGEX "contact\\.png$")
if(SKWEEPY_ASSET_FILES)
    juce_add_binary_data(skweepy_assets NAMESPACE SkweepyAssets HEADER_NAME SkweepyAssets.h SOURCES ${SKWEEPY_ASSET_FILES})
    target_link_libraries(skweepy_ui INTERFACE skweepy_assets)
    target_compile_definitions(skweepy_ui INTERFACE SKWEEPY_HAS_ASSETS=1)
endif()

juce_add_console_app(skweepy_ui_preview PRODUCT_NAME "skweepy_ui_preview")
target_sources(skweepy_ui_preview PRIVATE Tools/UiPreview.cpp)
target_link_libraries(skweepy_ui_preview PRIVATE skweepy_ui)

if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginProcessor.cpp)
    return()   # editor-only checkout
endif()

# --- the plug-in ----------------------------------------------------------------------
add_library(skweepy_core INTERFACE)
target_sources(skweepy_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/PresetManager.cpp)
target_link_libraries(skweepy_core INTERFACE skweepy_ui)

option(SKWEEPY_LTO "Link-time optimisation (slow to link; use for release builds)" OFF)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_core INTERFACE juce::juce_recommended_lto_flags)
endif()

# VST3 everywhere (plus a standalone app). An Audio Unit can be added on macOS with
# -DSKWEEPY_AU=ON, but don't install both formats for Ableton Live: Live treats them differently
# (it opens an AU that supports MPE in MPE mode).
option(SKWEEPY_AU "Also build an Audio Unit (macOS)" OFF)
set(SKWEEPY_FORMATS VST3 Standalone)
if(APPLE AND SKWEEPY_AU)
    list(APPEND SKWEEPY_FORMATS AU)
endif()

juce_add_plugin(SkweepyCheep
    PRODUCT_NAME "Skweepy Cheep"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.cheep"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkCh
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(SkweepyCheep PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(SkweepyCheep PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(SkweepyCheep PRIVATE skweepy_core)

# Tools: render the real editor to a PNG, and run the whole plug-in headlessly (checks + audio demos).
juce_add_console_app(skweepy_snapshot PRODUCT_NAME "skweepy_snapshot")
target_sources(skweepy_snapshot PRIVATE Tools/Snapshot.cpp)
target_link_libraries(skweepy_snapshot PRIVATE skweepy_core)

juce_add_console_app(skweepy_plugin_check PRODUCT_NAME "skweepy_plugin_check")
target_sources(skweepy_plugin_check PRIVATE Tools/PluginCheck.cpp)
target_link_libraries(skweepy_plugin_check PRIVATE skweepy_core)
add_test(NAME PluginCheck COMMAND skweepy_plugin_check)

# --- Kiwibird: the second plug-in (wavetable synth) -------------------------------------------------------------
add_library(skweepy_wt_core INTERFACE)
target_sources(skweepy_wt_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/WtParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/WtProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/ui/WtEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/ui/KiwiLook.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/ui/KiwiWidgets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/ui/KiwiDisplays.cpp)
target_include_directories(skweepy_wt_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_wt_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_wt_core INTERFACE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_wt_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Kiwibird
    PRODUCT_NAME "Kiwibird"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.kiwibird"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkWt
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Kiwibird PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(Kiwibird PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(Kiwibird PRIVATE skweepy_wt_core)

juce_add_console_app(skweepy_wt_check PRODUCT_NAME "skweepy_wt_check")
target_sources(skweepy_wt_check PRIVATE Tools/WtCheck.cpp)
target_link_libraries(skweepy_wt_check PRIVATE skweepy_wt_core)
add_test(NAME WtCheck COMMAND skweepy_wt_check)

# --- Bittern: the third plug-in (a mono bass synth for wind controllers: analog, wavetable and FM) --------------------
add_library(skweepy_bass_core INTERFACE)
target_sources(skweepy_bass_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/bass/BassParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/bass/BassProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/bass/ui/BassEditor.cpp)
target_include_directories(skweepy_bass_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_bass_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_bass_core INTERFACE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_bass_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Bittern
    PRODUCT_NAME "Bittern"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.bittern"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkBt
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Bittern PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(Bittern PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(Bittern PRIVATE skweepy_bass_core)

juce_add_console_app(skweepy_bass_check PRODUCT_NAME "skweepy_bass_check")
target_sources(skweepy_bass_check PRIVATE Tools/BassCheck.cpp)
target_link_libraries(skweepy_bass_check PRIVATE skweepy_bass_core)
add_test(NAME BassCheck COMMAND skweepy_bass_check)

# --- Mockingbird: the fourth plug-in (two sounds cut into cycles, pitch curve, amp curve and attack; a hybrid of them) ---
add_library(skweepy_hyb_core INTERFACE)
target_sources(skweepy_hyb_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/hyb/HybParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/hyb/HybProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/hyb/ui/HybEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/ui/KiwiLook.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/wt/ui/KiwiWidgets.cpp)
target_include_directories(skweepy_hyb_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_hyb_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_hyb_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_hyb_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Mockingbird
    PRODUCT_NAME "Mockingbird"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.mockingbird"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkMk
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Mockingbird PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(Mockingbird PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(Mockingbird PRIVATE skweepy_hyb_core)

juce_add_console_app(skweepy_hyb_check PRODUCT_NAME "skweepy_hyb_check")
target_sources(skweepy_hyb_check PRIVATE Tools/HybCheck.cpp)
target_link_libraries(skweepy_hyb_check PRIVATE skweepy_hyb_core)
add_test(NAME HybCheck COMMAND skweepy_hyb_check)

# --- Woodpecker: the fifth plug-in, an effect (a beat repeater: stutter, refresh, the moves, and 24 small effects) ---
add_library(skweepy_stut_core INTERFACE)
target_sources(skweepy_stut_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stut/StutParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stut/StutProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/stut/ui/StutEditor.cpp)
target_include_directories(skweepy_stut_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_stut_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_stut_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_stut_core INTERFACE juce::juce_recommended_lto_flags)
endif()

# an effect: no standalone app (it needs a sound going in)
set(SKWEEPY_FX_FORMATS ${SKWEEPY_FORMATS})
list(REMOVE_ITEM SKWEEPY_FX_FORMATS Standalone)
juce_add_plugin(Woodpecker
    PRODUCT_NAME "Woodpecker"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.woodpecker"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkWp
    FORMATS ${SKWEEPY_FX_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_link_libraries(Woodpecker PRIVATE skweepy_stut_core)

juce_add_console_app(skweepy_stut_check PRODUCT_NAME "skweepy_stut_check")
target_sources(skweepy_stut_check PRIVATE Tools/StutCheck.cpp)
target_link_libraries(skweepy_stut_check PRIVATE skweepy_stut_core)
add_test(NAME StutCheck COMMAND skweepy_stut_check)

# --- Magpipes: the sixth plug-in (a wavetable synth with Massive X's kind of layout: 2 wavetable oscillators with ten modes, 2 phase-mod
#     oscillators, 2 noises, 3 inserts, 9 filters, feedback, 8 modulators, 3 performers, 4 trackers, 16 macros, a 32-slot matrix, 3 effects,
#     breath for wind controllers) ---------------------------------------------------------------------------------------------------
add_library(skweepy_magpipes_core INTERFACE)
target_sources(skweepy_magpipes_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/star/StarParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/star/StarProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/star/ui/StarEditor.cpp)
target_include_directories(skweepy_magpipes_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_magpipes_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_magpipes_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_magpipes_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Magpipes
    PRODUCT_NAME "Magpipes"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.magpipes"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkMg
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Magpipes PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(Magpipes PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(Magpipes PRIVATE skweepy_magpipes_core)

juce_add_console_app(skweepy_magpipes_check PRODUCT_NAME "skweepy_magpipes_check")
target_sources(skweepy_magpipes_check PRIVATE Tools/MagpipesCheck.cpp)
target_link_libraries(skweepy_magpipes_check PRIVATE skweepy_magpipes_core)
add_test(NAME MagpipesCheck COMMAND skweepy_magpipes_check)

# --- Songbird: the seventh plug-in (voice to MIDI, like Dubler 2: pitch to notes in a key and scale, chords, pitch bend,
#     loudness / brightness / vowel to controllers, beatbox sounds to 8 trainable trigger pads, a small built-in sound) --------------
add_library(skweepy_songbird_core INTERFACE)
target_sources(skweepy_songbird_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/song/SongParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/song/SongProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/song/ui/SongEditor.cpp)
target_include_directories(skweepy_songbird_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_songbird_core INTERFACE ${SKWEEPY_DEFINITIONS} JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(skweepy_songbird_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_songbird_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Songbird
    PRODUCT_NAME "Songbird"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.songbird"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkSb
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Songbird listens to your voice (or your horn) to turn it into MIDI notes."
    VST3_CATEGORIES Fx Tools
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Songbird PRIVATE Source/StandaloneApp.cpp)
# the app listens to the microphone from the start (JUCE's stock app mutes the input to avoid feedback; Songbird's output is
# its own small synth, not the voice, unless Dry Voice is turned up)
target_compile_definitions(Songbird PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 SKWEEPY_STANDALONE_LISTENS=1)
target_link_libraries(Songbird PRIVATE skweepy_songbird_core)

juce_add_console_app(skweepy_songbird_check PRODUCT_NAME "skweepy_songbird_check")
target_sources(skweepy_songbird_check PRIVATE Tools/SongbirdCheck.cpp)
target_link_libraries(skweepy_songbird_check PRIVATE skweepy_songbird_core)
add_test(NAME SongbirdCheck COMMAND skweepy_songbird_check)

# --- Lyrebird: an effect rack (8 slots in a chain; any of 62 effects or 31 defects, sounds of broken gear, in any slot) ---
add_library(skweepy_lyre_core INTERFACE)
target_sources(skweepy_lyre_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/lyre/LyreParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/lyre/LyreProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/lyre/ui/LyreEditor.cpp)
target_include_directories(skweepy_lyre_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_lyre_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_lyre_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_lyre_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Lyrebird
    PRODUCT_NAME "Lyrebird"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.lyrebird"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkLy
    FORMATS ${SKWEEPY_FX_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_link_libraries(Lyrebird PRIVATE skweepy_lyre_core)

juce_add_console_app(skweepy_lyre_check PRODUCT_NAME "skweepy_lyre_check")
target_sources(skweepy_lyre_check PRIVATE Tools/LyreCheck.cpp)
target_link_libraries(skweepy_lyre_check PRIVATE skweepy_lyre_core)
add_test(NAME LyreCheck COMMAND skweepy_lyre_check)
if(MSVC)                                                     # symbols, so a crash on Windows prints a readable stack
    target_compile_options(skweepy_lyre_check PRIVATE /Zi)
    target_link_options(skweepy_lyre_check PRIVATE /DEBUG)
endif()

# --- Nightjar: the ninth plug-in (an FM synth with FM8's kind of features: 6 FM operators plus a saturator/noise operator and a
#     filter operator, an 8x8 FM matrix with feedback, 32 DX7 algorithms and DX7 .syx import, 10 envelopes of up to 16 points with
#     tempo sync, key-level curves, 2 LFOs, 12 mod slots, a 32-step arpeggiator, 4-corner morphing, easy macros, 8 Lyrebird effect
#     slots, MIDI learn, mutate / per-section randomise, a scope and spectrum) ---------------------------------------------------
add_library(skweepy_nightjar_core INTERFACE)
target_sources(skweepy_nightjar_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/nj/NjParameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/nj/NjProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/nj/ui/NjEditor.cpp)
target_include_directories(skweepy_nightjar_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(skweepy_nightjar_core INTERFACE ${SKWEEPY_DEFINITIONS})
target_link_libraries(skweepy_nightjar_core INTERFACE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SKWEEPY_LTO)
    target_link_libraries(skweepy_nightjar_core INTERFACE juce::juce_recommended_lto_flags)
endif()

juce_add_plugin(Nightjar
    PRODUCT_NAME "Nightjar"
    COMPANY_NAME "Skweepy"
    BUNDLE_ID "audio.skweepy.nightjar"
    PLUGIN_MANUFACTURER_CODE Skwp
    PLUGIN_CODE SkNj
    FORMATS ${SKWEEPY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Nightjar PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(Nightjar PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(Nightjar PRIVATE skweepy_nightjar_core)

juce_add_console_app(skweepy_nightjar_check PRODUCT_NAME "skweepy_nightjar_check")
target_sources(skweepy_nightjar_check PRIVATE Tools/NightjarCheck.cpp)
target_link_libraries(skweepy_nightjar_check PRIVATE skweepy_nightjar_core)
add_test(NAME NightjarCheck COMMAND skweepy_nightjar_check)

# The check tools keep several whole plug-in processors as local variables in main(). MSVC reserves the stack for all of them when
# main() starts, which overflows Windows' 1 MB default stack (Linux and macOS give 8 MB): give the tools 16 MB on Windows.
if(MSVC)
    foreach(tool skweepy_plugin_check skweepy_wt_check skweepy_bass_check skweepy_hyb_check skweepy_stut_check skweepy_magpipes_check
                 skweepy_songbird_check skweepy_lyre_check skweepy_nightjar_check)
        target_link_options(${tool} PRIVATE /STACK:16777216)
    endforeach()
endif()
