cmake_minimum_required(VERSION 3.22)

project(GOLUM VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

add_subdirectory(external/JUCE)

option(GOLUM_COPY_PLUGIN "Install the plug-in into the user plug-in folders after building" ON)

juce_add_plugin(Golum
    COMPANY_NAME "Golum"
    BUNDLE_ID "com.golum.synth"
    PLUGIN_MANUFACTURER_CODE Glmx
    PLUGIN_CODE Glm1
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "GOLUM"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${GOLUM_COPY_PLUGIN}
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(Golum PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SynthEngine.cpp
    Source/Params.cpp
    Source/Presets.cpp)

target_include_directories(Golum PRIVATE Source)

target_compile_definitions(Golum PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Golum
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ── Developer tool: offline preset renderer + UI snapshot ────────────────────
option(GOLUM_BUILD_TOOLS "Build the offline render tool" ON)
if(GOLUM_BUILD_TOOLS)
    juce_add_console_app(GolumRender PRODUCT_NAME "golum-render")
    target_sources(GolumRender PRIVATE tools/Render.cpp)
    target_include_directories(GolumRender PRIVATE Source)
    target_compile_definitions(GolumRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="GOLUM")
    target_link_libraries(GolumRender PRIVATE Golum juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
