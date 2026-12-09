cmake_minimum_required(VERSION 3.22)

# MBDX7 - emulazione hardware del DX7 per lo studio MBStudio91, solo uso personale.
# Motore: VDX7 di chiaccona (GPL v3, https://github.com/chiaccona/VDX7), in core/.
# Il firmware e le cartucce Yamaha NON sono nel repository: si caricano a runtime dalla cartella ROM.
project(MBDX7 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

include(FetchContent)
set(JUCE_DIR "" CACHE PATH "Percorso di una copia locale di JUCE")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# libsamplerate (BSD 2): converte i 49096 Hz del DX7 alla frequenza della DAW
set(LIBSAMPLERATE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LIBSAMPLERATE_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
# CMake 4 non accetta piu' il minimo 3.1 dichiarato da libsamplerate 0.2.2
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_Declare(libsamplerate
    GIT_REPOSITORY https://github.com/libsndfile/libsamplerate.git
    GIT_TAG 0.2.2
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(libsamplerate)

# Nucleo dell'emulazione (VDX7 adattato)
add_library(mbdx7_core STATIC
    core/dx7.cc core/HD6303R.cc core/HD6303R_inst.cc core/Synth.cc core/RomStore.cc)
target_include_directories(mbdx7_core PUBLIC core)
# M_PI e le altre costanti di <cmath> anche con il compilatore Microsoft
target_compile_definitions(mbdx7_core PUBLIC _USE_MATH_DEFINES)
target_link_libraries(mbdx7_core PUBLIC samplerate)
if(MSVC)
    target_compile_options(mbdx7_core PRIVATE /W1 /wd4244 /wd4267 /wd4305)
else()
    target_compile_options(mbdx7_core PRIVATE -w)
endif()

# Prova offline: avvia il firmware, suona tre note e scrive un WAV
add_executable(mbdx7_render tools/render.cpp)
target_link_libraries(mbdx7_render PRIVATE mbdx7_core)

set(MBDX7_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MBDX7_FORMATS AU)
endif()

juce_add_plugin(MBDX7
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.mbdx7"
    PRODUCT_NAME "MBDX7"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mdx7
    FORMATS ${MBDX7_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/mbdx7_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(MBDX7)

target_sources(MBDX7 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/AlgorithmChart.cpp)

target_compile_definitions(MBDX7 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(MBDX7
    PRIVATE
        mbdx7_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Prova del pannello senza DAW (solo per lo sviluppo, non va nelle release)
option(MBDX7_SNAPSHOT "Compila lo strumento di prova del pannello" OFF)
if(MBDX7_SNAPSHOT)
    juce_add_gui_app(MBDX7Snapshot PRODUCT_NAME "MBDX7 Snapshot")
    mbstudio_ui_add(MBDX7Snapshot)
    target_sources(MBDX7Snapshot PRIVATE tools/snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/AlgorithmChart.cpp)
    target_compile_definitions(MBDX7Snapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="MBDX7" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=0)
    target_link_libraries(MBDX7Snapshot PRIVATE mbdx7_core juce::juce_audio_utils)
endif()
