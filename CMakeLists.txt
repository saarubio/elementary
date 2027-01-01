cmake_minimum_required(VERSION 3.22)

# Must be set before project(): native Apple Silicon build, runs on macOS 11+.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# The single source of truth for the version. JUCE reports it to the host.
project(Elementary VERSION 1.8.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ELEMENTARY_BUILD_STABLE "Build the stable plugin (the one used in real tracks)" ON)
option(ELEMENTARY_BUILD_DEV "Build the dev plugin (installs next to stable, safe to break)" ON)
# The version as testers see it: the git tag at configure time (1.8.0-rc.10), else the version.
execute_process(COMMAND git describe --tags --exact-match
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE ELEMENTARY_TAG
    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(ELEMENTARY_TAG MATCHES "^v${PROJECT_VERSION}")
    string(REGEX REPLACE "^v" "" ELEMENTARY_VERSION_LABEL "${ELEMENTARY_TAG}")
else()
    set(ELEMENTARY_VERSION_LABEL "${PROJECT_VERSION}")
endif()

option(ELEMENTARY_COPY_AFTER_BUILD "Install the plugins into ~/Library after each build" ON)

# JUCE, pinned to an exact tag so every build is reproducible.
include(FetchContent)
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/.deps" CACHE PATH "")
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.17-security
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# Fonts and other resources, compiled into the plugin (shared by both flavours).
juce_add_binary_data(ElementaryResources
    NAMESPACE elementary_resources
    SOURCES
        resources/fonts/JetBrainsMono-Regular.ttf
        resources/fonts/JetBrainsMono-Bold.ttf)

include(cmake/ElementaryPlugin.cmake)

if(ELEMENTARY_BUILD_STABLE)
    elementary_add_plugin(
        TARGET       Elementary
        PRODUCT_NAME "Elementary"
        PLUGIN_CODE  Elm1
        BUNDLE_ID    com.saarubio.elementary
        IS_DEV       0)
endif()

if(ELEMENTARY_BUILD_DEV)
    elementary_add_plugin(
        TARGET       ElementaryDev
        PRODUCT_NAME "Elementary Dev"
        PLUGIN_CODE  ElmD
        BUNDLE_ID    com.saarubio.elementary-dev
        IS_DEV       1)
endif()

option(ELEMENTARY_BUILD_DSP_TESTS "Build offline DSP checks without installing a plugin" OFF)
if(ELEMENTARY_BUILD_DSP_TESTS)
    enable_testing()
    add_executable(ElementaryDspTests
        tests/DspTransitions.cpp
        source/dsp/Engine.cpp
        source/core/FactorModel.cpp)
    target_include_directories(ElementaryDspTests PRIVATE source)
    target_compile_definitions(ElementaryDspTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ElementaryDspTests PRIVATE juce::juce_dsp juce::juce_recommended_warning_flags)
    add_test(NAME DspTransitions COMMAND ElementaryDspTests)
endif()
