cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
project(EazyKeys VERSION 1.9.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# JUCE: usa una copia local si se indica JUCE_DIR, si no la descarga.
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

# Formatos: VST3 siempre; AU en macOS; AAX (Pro Tools) si se indica la ruta del AAX SDK de Avid:
#   cmake ... -DEAZYKEYS_AAX_SDK=/ruta/al/aax-sdk
set(EAZYKEYS_FORMATS VST3 Standalone)   # Standalone = programa que funciona sin DAW
if(APPLE)
    list(APPEND EAZYKEYS_FORMATS AU)   # Logic Pro, GarageBand
endif()
if(EAZYKEYS_AAX_SDK)
    if(EXISTS "${EAZYKEYS_AAX_SDK}/Interfaces/AAX.h")
        juce_set_aax_sdk_path("${EAZYKEYS_AAX_SDK}")
        list(APPEND EAZYKEYS_FORMATS AAX)
        message(STATUS "Eazy Keys: AAX enabled (${EAZYKEYS_AAX_SDK})")
    else()
        message(FATAL_ERROR "EAZYKEYS_AAX_SDK does not point to an AAX SDK: ${EAZYKEYS_AAX_SDK}")
    endif()
endif()

juce_add_plugin(EazyKeys
    COMPANY_NAME "Eazy Audio"
    COMPANY_WEBSITE ""
    BUNDLE_ID "com.eazyaudio.eazykeys"
    PLUGIN_MANUFACTURER_CODE Ezau
    PLUGIN_CODE Ezky
    FORMATS ${EAZYKEYS_FORMATS}
    PRODUCT_NAME "Eazy Keys"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer
    AAX_IDENTIFIER com.eazyaudio.eazykeys
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_AUTO_MANIFEST FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/docs/icon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Eazy Keys listens to the audio input to detect the key and tempo.")

target_sources(EazyKeys PRIVATE
    Source/KeyDetector.cpp
    Source/TempoDetector.cpp
    Source/FileAnalyser.cpp Source/ChordDetector.cpp Source/MelodyDetector.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/EazyLookAndFeel.cpp)

target_include_directories(EazyKeys PRIVATE Source)

# Versión de prueba de 14 días: cmake -DEAZY_TRIAL=ON. EAZY_BUY_URL = página de compra que abre el botón.
option(EAZY_TRIAL "Build the 14-day trial edition" OFF)
set(EAZY_BUY_URL "https://payhip.com" CACHE STRING "Store page opened by the trial's BUY button")
if(EAZY_TRIAL)
    target_compile_definitions(EazyKeys PUBLIC EAZY_TRIAL=1 EAZY_BUY_URL="${EAZY_BUY_URL}")
    add_compile_definitions(EAZY_TRIAL=1 EAZY_BUY_URL="${EAZY_BUY_URL}")
endif()

target_compile_definitions(EazyKeys PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(EazyKeys
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Prueba offline del detector (no forma parte del plugin)
option(EAZYKEYS_BUILD_TESTS "Build detector test" OFF)
if(EAZYKEYS_BUILD_TESTS)
    juce_add_console_app(DetectorTest PRODUCT_NAME "DetectorTest")
    target_sources(DetectorTest PRIVATE tests/DetectorTest.cpp Source/KeyDetector.cpp)
    target_include_directories(DetectorTest PRIVATE Source)
    target_compile_definitions(DetectorTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(DetectorTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(ChordTest PRODUCT_NAME "ChordTest")
    target_sources(ChordTest PRIVATE tests/ChordTest.cpp Source/KeyDetector.cpp Source/TempoDetector.cpp Source/FileAnalyser.cpp Source/ChordDetector.cpp Source/MelodyDetector.cpp)
    target_include_directories(ChordTest PRIVATE Source)
    target_compile_definitions(ChordTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(ChordTest PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_events juce::juce_recommended_config_flags)

    juce_add_console_app(MelodyTest PRODUCT_NAME "MelodyTest")
    target_sources(MelodyTest PRIVATE tests/MelodyTest.cpp Source/MelodyDetector.cpp)
    target_include_directories(MelodyTest PRIVATE Source)
    target_compile_definitions(MelodyTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MelodyTest PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_events juce::juce_recommended_config_flags)

    juce_add_console_app(TempoTest PRODUCT_NAME "TempoTest")
    target_sources(TempoTest PRIVATE tests/TempoTest.cpp Source/TempoDetector.cpp)
    target_include_directories(TempoTest PRIVATE Source)
    target_compile_definitions(TempoTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(TempoTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)
endif()

option(EAZYKEYS_BUILD_SNAPSHOT "Build UI snapshot tool" OFF)
if(EAZYKEYS_BUILD_SNAPSHOT)
    juce_add_console_app(Snapshot PRODUCT_NAME "Snapshot")
    target_sources(Snapshot PRIVATE tests/Snapshot.cpp Source/KeyDetector.cpp Source/TempoDetector.cpp Source/FileAnalyser.cpp Source/ChordDetector.cpp Source/MelodyDetector.cpp Source/PluginProcessor.cpp
                                    Source/PluginEditor.cpp Source/EazyLookAndFeel.cpp)
    target_include_directories(Snapshot PRIVATE Source)
    target_compile_definitions(Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1
        JucePlugin_Name="Eazy Keys" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(Snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(Promo PRODUCT_NAME "Promo")
    target_sources(Promo PRIVATE tests/Promo.cpp Source/KeyDetector.cpp Source/TempoDetector.cpp Source/FileAnalyser.cpp Source/ChordDetector.cpp Source/MelodyDetector.cpp Source/PluginProcessor.cpp
                                    Source/PluginEditor.cpp Source/EazyLookAndFeel.cpp)
    target_include_directories(Promo PRIVATE Source)
    target_compile_definitions(Promo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1
        JucePlugin_Name="Eazy Keys" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(Promo PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(DropDemo PRODUCT_NAME "DropDemo")
    target_sources(DropDemo PRIVATE tests/DropDemo.cpp Source/KeyDetector.cpp Source/TempoDetector.cpp Source/FileAnalyser.cpp Source/ChordDetector.cpp Source/MelodyDetector.cpp Source/PluginProcessor.cpp
                                    Source/PluginEditor.cpp Source/EazyLookAndFeel.cpp)
    target_include_directories(DropDemo PRIVATE Source)
    target_compile_definitions(DropDemo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1
        JucePlugin_Name="Eazy Keys" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(DropDemo PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(Bench PRODUCT_NAME "Bench")
    target_sources(Bench PRIVATE tests/Bench.cpp Source/KeyDetector.cpp Source/TempoDetector.cpp Source/FileAnalyser.cpp Source/ChordDetector.cpp Source/MelodyDetector.cpp Source/PluginProcessor.cpp
                                    Source/PluginEditor.cpp Source/EazyLookAndFeel.cpp)
    target_include_directories(Bench PRIVATE Source)
    target_compile_definitions(Bench PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1
        JucePlugin_Name="Eazy Keys" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(Bench PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
