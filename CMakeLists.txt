cmake_minimum_required(VERSION 3.22)
set(SUNMASTER_VERSION "0.1.0" CACHE STRING "Plugin version, major.minor.patch (the release workflow sets it from the git tag)")
project(SunMaster VERSION ${SUNMASTER_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(SUNMASTER_BUILD_PLUGIN "Build the JUCE plugin (VST3/AU/AAX/Standalone)" ON)
option(SUNMASTER_BUILD_TESTS  "Build the headless DSP tests" ON)
set(AAX_SDK_PATH "" CACHE PATH "Path to the Avid AAX SDK (enables the AAX format when set)")

# ---- DSP core: plain C++17, no JUCE ---------------------------------------
add_library(sunmaster_core STATIC
    Source/Core/SpectrumAccumulator.cpp
    Source/Core/MatchFilter.cpp)
target_include_directories(sunmaster_core PUBLIC Source/Core)

if(SUNMASTER_BUILD_TESTS)
    enable_testing()
    add_executable(sunmaster_tests tests/test_core.cpp)
    target_link_libraries(sunmaster_tests PRIVATE sunmaster_core)
    add_test(NAME core COMMAND sunmaster_tests)
endif()

# ---- Plugin ----------------------------------------------------------------
if(SUNMASTER_BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)

    set(FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND FORMATS AU)
    endif()
    if(AAX_SDK_PATH)
        juce_set_aax_sdk_path("${AAX_SDK_PATH}")
        list(APPEND FORMATS AAX)
    endif()

    juce_add_plugin(SunMaster
        COMPANY_NAME "SunMaster"
        PLUGIN_MANUFACTURER_CODE Snmr
        PLUGIN_CODE Smat
        FORMATS ${FORMATS}
        PRODUCT_NAME "SunMaster Match"
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon.png"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        VST3_CATEGORIES Fx EQ Mastering
        AAX_CATEGORY AAX_ePlugInCategory_EQ
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(SunMaster PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp)

    target_compile_definitions(SunMaster PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_MP3AUDIOFORMAT=1          # decode MP3 references on every OS
        JUCE_DISPLAY_SPLASH_SCREEN=0)   # allowed because SunMaster Match is AGPLv3 (see LICENSE)

    target_link_libraries(SunMaster
        PRIVATE
            sunmaster_core
            juce::juce_audio_utils
            juce::juce_audio_formats
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    if(SUNMASTER_BUILD_TESTS)
        juce_add_console_app(sunmaster_plugin_test PRODUCT_NAME "sunmaster_plugin_test")
        target_sources(sunmaster_plugin_test PRIVATE
            tests/test_plugin.cpp Source/Plugin/PluginProcessor.cpp Source/Plugin/PluginEditor.cpp)
        target_include_directories(sunmaster_plugin_test PRIVATE Source/Plugin)
        target_compile_definitions(sunmaster_plugin_test PRIVATE
            JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
        target_link_libraries(sunmaster_plugin_test PRIVATE
            sunmaster_core juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
            juce::juce_recommended_config_flags)
        add_test(NAME plugin COMMAND sunmaster_plugin_test)

        # renders the editor to PNG files:  sunmaster_render_ui <output-dir>
        juce_add_console_app(sunmaster_render_ui PRODUCT_NAME "sunmaster_render_ui")
        target_sources(sunmaster_render_ui PRIVATE
            tests/render_ui.cpp Source/Plugin/PluginProcessor.cpp Source/Plugin/PluginEditor.cpp)
        target_include_directories(sunmaster_render_ui PRIVATE Source/Plugin)
        target_compile_definitions(sunmaster_render_ui PRIVATE
            JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
        target_link_libraries(sunmaster_render_ui PRIVATE
            sunmaster_core juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
            juce::juce_recommended_config_flags)
    endif()
endif()
