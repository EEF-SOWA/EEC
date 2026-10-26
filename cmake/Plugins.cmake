# Two plugin products share eec_core:
#   EEC      — per-track channel (TMT tolerance + line amp + transformer + sag)
#   EEC Bus  — summing amplifier for the mix bus
# The DEMO edition gets distinct names, codes and bundle IDs so both editions
# can be installed side by side.

if(EEC_EDITION STREQUAL "DEMO")
    set(_suffix " Demo")
    set(_idsuffix ".demo")
    set(_chCode Eecd)
    set(_busCode Eecx)
else()
    set(_suffix "")
    set(_idsuffix "")
    set(_chCode Eecc)
    set(_busCode Eecb)
endif()

function(eec_add_plugin target product code bundle isBus)
    juce_add_plugin(${target}
        COMPANY_NAME "EEF LABs"
        COMPANY_WEBSITE "https://eeflabs.com"
        PLUGIN_MANUFACTURER_CODE EEFL
        PLUGIN_CODE ${code}
        BUNDLE_ID ${bundle}
        PRODUCT_NAME "${product}"
        VERSION ${PROJECT_VERSION}
        FORMATS VST3 AU Standalone
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx Analyzer
        AU_MAIN_TYPE kAudioUnitType_Effect)

    target_sources(${target} PRIVATE
        Source/Plugin/Processor.cpp
        Source/Plugin/Editor.cpp
        Source/UI/EecLookAndFeel.cpp
        Source/UI/Controls.cpp)

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        EEC_IS_BUS=${isBus})

    target_link_libraries(${target}
        PRIVATE
            eec_core
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

eec_add_plugin(EEC     "EEC${_suffix}"     ${_chCode}  "com.eeflabs.eec${_idsuffix}"    0)
eec_add_plugin(EEC_Bus "EEC Bus${_suffix}" ${_busCode} "com.eeflabs.eecbus${_idsuffix}" 1)

# ---------------------------------------------------------------------------
# Offscreen faceplate renderer. Not a product: it exists so the panel can be
# inspected without a host and re-rendered deterministically in CI.
# ---------------------------------------------------------------------------
if(EEC_BUILD_UI_PREVIEW)
    function(eec_add_preview target isBus)
        juce_add_console_app(${target} PRODUCT_NAME "EEC UI Preview")

        target_sources(${target} PRIVATE
            Tools/Preview.cpp
            Source/Plugin/Processor.cpp
            Source/Plugin/Editor.cpp
            Source/UI/EecLookAndFeel.cpp
            Source/UI/Controls.cpp)

        target_compile_definitions(${target} PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JucePlugin_Name="EEC UI Preview"
            EEC_IS_BUS=${isBus})

        target_link_libraries(${target}
            PRIVATE
                eec_core
                juce::juce_audio_utils
            PUBLIC
                juce::juce_recommended_config_flags
                juce::juce_recommended_warning_flags)
    endfunction()

    eec_add_preview(eec_preview_channel 0)
    eec_add_preview(eec_preview_bus 1)
endif()
