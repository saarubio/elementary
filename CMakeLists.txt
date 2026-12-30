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
