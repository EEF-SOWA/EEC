include(FetchContent)

# ---------------------------------------------------------------------------
# eon-platform (header-only DSP core). A sibling checkout is preferred when it
# exists. Fetched builds pin a commit, not a tag: v0.1.8 and older lack
# Oversampler::maxBlockSamples(), which ChannelCore needs. Override with
#   -DFETCHCONTENT_SOURCE_DIR_EON_PLATFORM=/path/to/eon-platform
# ---------------------------------------------------------------------------
set(EEC_EON_PLATFORM_REF "0839c2caf38ed5b276206d2df21c1eb10ff8ebde" CACHE STRING "eon-platform git ref for fetched builds")
if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_EON_PLATFORM
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../eon-platform/Dsp/Adaa.h")
    set(FETCHCONTENT_SOURCE_DIR_EON_PLATFORM "${CMAKE_CURRENT_SOURCE_DIR}/../eon-platform")
endif()
if(DEFINED FETCHCONTENT_SOURCE_DIR_EON_PLATFORM)
    message(STATUS "EEC: eon-platform from local tree ${FETCHCONTENT_SOURCE_DIR_EON_PLATFORM}")
endif()
FetchContent_Declare(eon_platform
    GIT_REPOSITORY https://github.com/eefsowa-source/eon-platform.git
    GIT_TAG        ${EEC_EON_PLATFORM_REF})
FetchContent_MakeAvailable(eon_platform)

# ---------------------------------------------------------------------------
# JUCE 8.0.9 (only when the plugins are built). Reuses EON_GOD/JUCE when present.
# ---------------------------------------------------------------------------
if(EEC_BUILD_PLUGINS)
    set(EEC_JUCE_REF "8.0.9" CACHE STRING "JUCE git tag for fetched builds")
    if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_JUCE
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../EON_GOD/JUCE/CMakeLists.txt")
        set(FETCHCONTENT_SOURCE_DIR_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../EON_GOD/JUCE")
    endif()
    if(DEFINED FETCHCONTENT_SOURCE_DIR_JUCE)
        message(STATUS "EEC: JUCE from local tree ${FETCHCONTENT_SOURCE_DIR_JUCE}")
    endif()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${EEC_JUCE_REF}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()
