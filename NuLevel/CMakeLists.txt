cmake_minimum_required(VERSION 3.22)
project(NuLevel VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE location (same pattern as NuReel/NuVerb): beside the project, else the
# shared dev-tree checkout. Override: -DJUCE_DIR=...
set(_NULEVEL_DEFAULT_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE")
if(NOT EXISTS "${_NULEVEL_DEFAULT_JUCE}/CMakeLists.txt")
    set(_NULEVEL_DEFAULT_JUCE "/home/hatch/workspace/pro-tools-plugin-src/JUCE")
endif()
set(JUCE_DIR "${_NULEVEL_DEFAULT_JUCE}" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(NULEVEL_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NULEVEL_FORMATS AU)
endif()

set(NULEVEL_VST3_MANIFEST_ARG "")
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    set(NULEVEL_VST3_MANIFEST_ARG VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NuLevel
    ${NULEVEL_VST3_MANIFEST_ARG}
    VERSION 1.0.0
    COMPANY_NAME "NuWorld Inc"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE NuWo
    PLUGIN_CODE NuLv
    FORMATS ${NULEVEL_FORMATS}
    PRODUCT_NAME "NuLevel"
    DESCRIPTION "Vocal gain rider: rides the vocal level toward a target, gently and visibly"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx;Dynamics")

juce_generate_juce_header(NuLevel)

# Face artwork EXTRACTED FROM THE APPROVED STILL by
# Assets/extract_assets.py (knobs, screws, fader plate/thumb, face and
# panel textures — live and bypassed variants) and embedded, following
# the NuReel rebuild approach.
juce_add_binary_data(NuLevelAssets SOURCES
    Assets/face_bg.png
    Assets/face_bg_grey.png
    Assets/knob.png
    Assets/knob_grey.png
    Assets/knob_small.png
    Assets/knob_small_grey.png
    Assets/panel_tex.png
    Assets/panel_tex_grey.png
    Assets/screw.png
    Assets/screw_grey.png
    Assets/fader_plate.png
    Assets/fader_plate_grey.png
    Assets/fader_thumb.png
    Assets/fader_thumb_grey.png)

target_sources(NuLevel PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NuLevel PRIVATE Source)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(NuLevel PRIVATE -include cstring)
endif()

target_compile_definitions(NuLevel PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NuLevel PRIVATE
    NuLevelAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Duke's bench harness.
juce_add_console_app(NuLevelTest PRODUCT_NAME "NuLevelTest")
juce_generate_juce_header(NuLevelTest)
target_sources(NuLevelTest PRIVATE Tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuLevelTest PRIVATE Source)
target_compile_definitions(NuLevelTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuLevelTest PRIVATE
    NuLevelAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Editor snapshot tool for the face pass.
juce_add_console_app(NuLevelShot PRODUCT_NAME "NuLevelShot")
juce_generate_juce_header(NuLevelShot)
target_sources(NuLevelShot PRIVATE Tests/EditorShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuLevelShot PRIVATE Source)
target_compile_definitions(NuLevelShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuLevelShot PRIVATE
    NuLevelAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Offline WAV renderer: raw vs ridden A/B on a level-varying vocal.
juce_add_console_app(NuLevelRender PRODUCT_NAME "NuLevelRender")
juce_generate_juce_header(NuLevelRender)
target_sources(NuLevelRender PRIVATE Tests/RenderMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuLevelRender PRIVATE Source)
target_compile_definitions(NuLevelRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuLevelRender PRIVATE
    NuLevelAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)
