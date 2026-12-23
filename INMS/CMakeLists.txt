cmake_minimum_required(VERSION 3.22)
project(NeedSpace VERSION 2.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(Checks Checks.cpp)
enable_testing()
add_test(NAME EngineChecks COMMAND Checks)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(NeedSpace
    COMPANY_NAME "I Need My Space"
    BUNDLE_ID "audio.inms.imager"
    PLUGIN_MANUFACTURER_CODE Inms
    PLUGIN_CODE Ins2
    FORMATS VST3
    VST3_CATEGORIES Fx Spatial
    COPY_PLUGIN_AFTER_BUILD FALSE
    PRODUCT_NAME "I Need My Space")
target_sources(NeedSpace PRIVATE Plugin.cpp Engine.h)
target_compile_definitions(NeedSpace PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(NeedSpace PRIVATE juce::juce_audio_processors juce::juce_gui_basics PUBLIC juce::juce_recommended_config_flags)
