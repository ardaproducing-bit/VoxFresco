cmake_minimum_required(VERSION 3.22)
project(VoxFresco VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")

# Use a local JUCE checkout with -DJUCE_PATH=..., otherwise download it.
if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                              GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(VoxFresco
    PRODUCT_NAME "VoxFresco"
    COMPANY_NAME "VoxFresco"
    PLUGIN_MANUFACTURER_CODE Vxfr
    PLUGIN_CODE Vfr1
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    VST3_CATEGORIES Fx
    MICROPHONE_PERMISSION_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(VoxFrescoAssets SOURCES assets/Barlow-Regular.ttf assets/Barlow-SemiBold.ttf)
set_target_properties(VoxFrescoAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(VoxFresco PRIVATE
    Source/Engine/AudioClip.cpp
    Source/Engine/AudioEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/WaveformView.cpp)

target_compile_definitions(VoxFresco PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(VoxFresco
    PRIVATE VoxFrescoAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(VOXFRESCO_TESTS "Build engine tests and the UI snapshot tool" ON)
if(VOXFRESCO_TESTS)
    # Link against the plugin's shared code so tests exercise the shipped objects.
    foreach(tool EngineTests Snapshot)
        add_executable(${tool} Tests/${tool}.cpp)
        target_link_libraries(${tool} PRIVATE VoxFresco)
        target_include_directories(${tool} PRIVATE Source
            $<TARGET_PROPERTY:VoxFresco,INCLUDE_DIRECTORIES>)
        target_compile_definitions(${tool} PRIVATE $<TARGET_PROPERTY:VoxFresco,COMPILE_DEFINITIONS>)
    endforeach()
    enable_testing()
    add_test(NAME engine COMMAND EngineTests)
endif()
