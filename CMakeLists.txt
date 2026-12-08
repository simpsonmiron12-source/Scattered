cmake_minimum_required(VERSION 3.22)

# Must be set before project() so it applies to every target on macOS.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(Scattered VERSION 0.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SCATTERED_TESTS   "Build the engine unit tests" ON)
option(SCATTERED_DEVMODE "Developer build: DEV button + in-plugin GUI builder that saves straight into Source/gui/Layout.json" OFF)
option(SCATTERED_CLAP    "Also build a CLAP plugin (needs clap-juce-extensions, downloaded automatically)" OFF)
set(SCATTERED_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to download")

# ---------------------------------------------------------------------------
# JUCE is downloaded automatically the first time you configure (needs git + internet).
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${SCATTERED_JUCE_TAG}
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# Formats: VST3 everywhere, AU on macOS (Logic / GarageBand), Standalone app for testing.
set(SCATTERED_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SCATTERED_FORMATS AU)
endif()

juce_add_plugin(Scattered
    COMPANY_NAME              "OCR Audio"
    BUNDLE_ID                 com.ocraudio.scattered
    ICON_BIG                  "${CMAKE_CURRENT_SOURCE_DIR}/assets/ocr_crown_purple.png"
    PLUGIN_MANUFACTURER_CODE  Ocra
    PLUGIN_CODE               Sct1
    FORMATS                   ${SCATTERED_FORMATS}
    PRODUCT_NAME              "Scattered"
    DESCRIPTION               "Scattered by OCR Audio - grains, heat and rhythm"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES           Fx Distortion Delay Modulation
    AU_MAIN_TYPE              kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD   FALSE)

# Logo + the baked-in GUI layout (edited with DEV MODE), compiled into the plugin
juce_add_binary_data(ScatteredAssets SOURCES assets/ocr_crown_purple.png Source/gui/Layout.json)

target_sources(Scattered PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/gui/Widgets.cpp
    Source/gui/DevMode.cpp
    Source/gui/Widgets2.cpp
    Source/ocr_licensing/OCRLicensing.cpp)

target_include_directories(Scattered PRIVATE Source)

target_compile_definitions(Scattered PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    SCATTERED_DEVMODE=$<BOOL:${SCATTERED_DEVMODE}>)

if(SCATTERED_DEVMODE)
    # Dev builds save the layout straight into this project folder.
    target_compile_definitions(Scattered PUBLIC SCATTERED_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

target_link_libraries(Scattered
    PRIVATE
        ScatteredAssets
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional CLAP build (Bitwig, Reaper, FL Studio 2024+, Studio One 7+)
if(SCATTERED_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        main
        GIT_SUBMODULES_RECURSE ON)
    FetchContent_MakeAvailable(clap-juce-extensions)
    clap_juce_extensions_plugin(TARGET Scattered
        CLAP_ID "com.ocraudio.scattered"
        CLAP_FEATURES audio-effect distortion delay granular stereo)
endif()

# ---------------------------------------------------------------------------
# Engine tests (no JUCE needed)
# ---------------------------------------------------------------------------
if(SCATTERED_TESTS)
    add_executable(ScatteredEngineTests tests/engine_test.cpp)
    target_include_directories(ScatteredEngineTests PRIVATE Source)
    enable_testing()
    add_test(NAME engine COMMAND ScatteredEngineTests)
endif()
