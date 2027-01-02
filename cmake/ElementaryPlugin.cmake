# Adds one Elementary plugin flavour (stable or dev) built from the same sources.
#
# The two flavours differ ONLY in identity (name, plugin code, bundle id) and the
# ELEMENTARY_IS_DEV flag, so Cubase sees them as two separate instruments and a
# dev build can never replace the stable one used in real projects.
#
# IDENTITY IS FROZEN: never change PLUGIN_MANUFACTURER_CODE, PLUGIN_CODE,
# BUNDLE_ID or PRODUCT_NAME of the stable flavour. Cubase stores them in every
# project; changing them makes saved tracks lose the plugin. See docs/DAW_COMPATIBILITY.md.

set(ELEMENTARY_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/../source/core/FactorModel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/core/ParameterLayout.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/core/PresetLibrary.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/core/StateSerializer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/dsp/Engine.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/dsp/PatternPlayer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/plugin/ParameterSnapshot.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/plugin/PluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/plugin/FrontPanel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/plugin/PluginEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/plugin/PresetManager.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/About.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/Controls.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/EnvelopeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/KeysPanel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/LevelBar.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/ModPanel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/ModRow.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/KickPanel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/ModScope.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/OscDisplay.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/PerformView.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/PlayStrip.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/PresetBar.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/SeqEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/JamPanel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/SynthView.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/ui/Theme.cpp)

# Which build this is, for the About box (its one file, so a new commit rebuilds only that).
execute_process(COMMAND git log -1 --format=%h
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR} OUTPUT_VARIABLE ELEMENTARY_BUILD_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git log -1 --format=%cs
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR} OUTPUT_VARIABLE ELEMENTARY_BUILD_DATE
    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/../source/ui/About.cpp PROPERTIES COMPILE_DEFINITIONS
    "ELEMENTARY_BUILD_COMMIT=\"${ELEMENTARY_BUILD_COMMIT}\";ELEMENTARY_BUILD_DATE=\"${ELEMENTARY_BUILD_DATE}\"")

# The Lab (measurements and visuals) is compiled into Elementary Dev only: the stable
# plugin used in real tracks never contains it.
set(ELEMENTARY_LAB_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/../source/lab/LabAnalysis.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/lab/LabScore.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../source/lab/LabView.cpp)

function(elementary_add_plugin)
    cmake_parse_arguments(EP "" "TARGET;PRODUCT_NAME;PLUGIN_CODE;BUNDLE_ID;IS_DEV" "" ${ARGN})

    # The app icon (v0.13.1): the dev build wears a DEV tag so the two are told apart in the Dock.
    if(EP_IS_DEV)
        set(icon ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../resources/icon/icon-dev)
    else()
        set(icon ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../resources/icon/icon)
    endif()

    juce_add_plugin(${EP_TARGET}
        COMPANY_NAME                "Saar"
        PRODUCT_NAME                "${EP_PRODUCT_NAME}"
        BUNDLE_ID                   ${EP_BUNDLE_ID}
        PLUGIN_MANUFACTURER_CODE    Saar
        PLUGIN_CODE                 ${EP_PLUGIN_CODE}
        IS_SYNTH                    TRUE
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD     ${ELEMENTARY_COPY_AFTER_BUILD}
        VST3_CATEGORIES             Instrument Synth
        AU_MAIN_TYPE                kAudioUnitType_MusicDevice
        FORMATS                     VST3 AU Standalone
        ICON_BIG                    ${icon}-1024.png
        ICON_SMALL                  ${icon}-512.png)

    target_sources(${EP_TARGET} PRIVATE ${ELEMENTARY_SOURCES})
    if(EP_IS_DEV)
        target_sources(${EP_TARGET} PRIVATE ${ELEMENTARY_LAB_SOURCES})
    endif()
    target_include_directories(${EP_TARGET} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../source)

    target_compile_definitions(${EP_TARGET}
        PUBLIC
            ELEMENTARY_IS_DEV=${EP_IS_DEV}
            ELEMENTARY_VERSION_LABEL="${ELEMENTARY_VERSION_LABEL}"
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(${EP_TARGET}
        PRIVATE
            ElementaryResources
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()
