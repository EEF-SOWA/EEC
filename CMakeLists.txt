cmake_minimum_required(VERSION 3.22)

project(EEC VERSION 0.1.0 LANGUAGES C CXX)

# EEC — EON Audio analog console summing emulation.
# One "EEC" instance per track (channel) + one "EEC Bus" on the mix bus.
# Instances talk through a lock-free cross-process registry (Source/Link) so
# the load of every channel feeds back into the headroom of the others.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

set(EEC_EDITION "FULL" CACHE STRING "Product edition: FULL (5 characters) or DEMO (2 characters)")
set_property(CACHE EEC_EDITION PROPERTY STRINGS FULL DEMO)
if(NOT EEC_EDITION MATCHES "^(FULL|DEMO)$")
    message(FATAL_ERROR "EEC_EDITION must be FULL or DEMO (got '${EEC_EDITION}')")
endif()

option(EEC_BUILD_PLUGINS "Build the JUCE plugin targets" ON)
option(EEC_BUILD_UI_PREVIEW "Build the offscreen faceplate renderer (needs JUCE)" ON)
option(EEC_BUILD_TESTS "Build the framework-free DSP/registry tests" ON)

include(cmake/Dependencies.cmake)

# ---------------------------------------------------------------------------
# Framework-free core: DSP + link registry. No JUCE here, so the offline tests
# exercise exactly the code the plugins run.
# ---------------------------------------------------------------------------
add_library(eec_core STATIC
    Source/DSP/Tolerance.cpp
    Source/DSP/ChannelCore.cpp
    Source/Link/SharedRegistry.cpp
    Source/Link/BusLink.cpp)
target_include_directories(eec_core PUBLIC Source)
target_link_libraries(eec_core PUBLIC eon_dsp PRIVATE eon_dsp_strict_fp)
if(EEC_EDITION STREQUAL "DEMO")
    target_compile_definitions(eec_core PUBLIC EEC_DEMO=1)
else()
    target_compile_definitions(eec_core PUBLIC EEC_DEMO=0)
endif()
set_target_properties(eec_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(eec_core PRIVATE /W4)
else()
    target_compile_options(eec_core PRIVATE -Wall -Wextra -Wshadow)
endif()

if(EEC_BUILD_PLUGINS)
    include(cmake/Plugins.cmake)
endif()

if(EEC_BUILD_TESTS)
    enable_testing()
    add_executable(eec_tests Tests/TestMain.cpp Tests/DspTests.cpp
                          Tests/RegistryTests.cpp Tests/LinkTests.cpp)
    target_link_libraries(eec_tests PRIVATE eec_core eon_dsp_strict_fp)
    add_test(NAME eec_tests COMMAND eec_tests)
    if(TARGET eec_preview_channel)
        add_test(NAME eec_ui_channel COMMAND eec_preview_channel ui-channel.png)
        add_test(NAME eec_ui_bus COMMAND eec_preview_bus ui-bus.png)
    endif()
endif()
