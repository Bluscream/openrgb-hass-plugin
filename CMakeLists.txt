cmake_minimum_required(VERSION 3.21)

project(OpenRGBHassPlugin VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network WebSockets)

option(HASS_BUILD_TESTS "Build the unit tests" ON)

# OpenRGB plugin API headers (git submodule, pinned to a release tag). Included as
# SYSTEM so warnings inside OpenRGB's headers do not fail our -Werror build.
set(OPENRGB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/OpenRGB")
if(NOT EXISTS "${OPENRGB_DIR}/OpenRGBPluginInterface.h")
    message(FATAL_ERROR "OpenRGB headers missing: run 'git submodule update --init'")
endif()

# Strict warnings for our own code only.
function(hass_strict_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /permissive- /utf-8 /Zc:__cplusplus /external:W0)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Werror
            -Wshadow -Wconversion -Wsign-conversion
            -Wnon-virtual-dtor -Wold-style-cast -Wcast-align
            -Wunused -Woverloaded-virtual -Wdouble-promotion
            -Wformat=2 -Wnull-dereference -Wimplicit-fallthrough)
    endif()
endfunction()

# Pure logic (no OpenRGB types): settings, HA entity parsing, colour mapping,
# command throttling and the WebSocket client. Unit-tested on its own.
add_library(hass_core STATIC
    src/core/Settings.cpp
    src/core/LightInfo.cpp
    src/core/ColorMapping.cpp
    src/core/CommandQueue.cpp
    src/core/HassClient.cpp
)
target_include_directories(hass_core PUBLIC src/core)
target_link_libraries(hass_core PUBLIC Qt6::Core Qt6::Network Qt6::WebSockets)
set_target_properties(hass_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
hass_strict_warnings(hass_core)

# The plugin loaded by OpenRGB. OpenRGB (1.1+) reads API version and Id from the Qt plugin
# metadata ("MetaData" object) before loading the library.
execute_process(COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE HASS_GIT_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
configure_file(src/plugin/plugin.json.in "${CMAKE_CURRENT_BINARY_DIR}/plugin.json" @ONLY)

add_library(OpenRGBHassPlugin MODULE
    src/plugin/HassPlugin.cpp
    src/plugin/LightDevice.cpp
    src/plugin/SettingsWidget.cpp
    src/plugin/DependencyLoader.cpp
)
target_include_directories(OpenRGBHassPlugin PRIVATE src/plugin "${CMAKE_CURRENT_BINARY_DIR}")
set_property(SOURCE src/plugin/HassPlugin.h APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/plugin.json")
target_include_directories(OpenRGBHassPlugin SYSTEM PRIVATE
    "${OPENRGB_DIR}"
    "${OPENRGB_DIR}/RGBController"
    "${OPENRGB_DIR}/dependencies/json"
)
target_compile_definitions(OpenRGBHassPlugin PRIVATE
    HASS_PLUGIN_VERSION="${PROJECT_VERSION}"
)
target_link_libraries(OpenRGBHassPlugin PRIVATE hass_core Qt6::Widgets)
if(WIN32)
    # OpenRGB does not ship Qt WebSockets; the plugin loads its bundled copy itself
    # (src/plugin/DependencyLoader.cpp), so the import must be resolved lazily.
    target_link_options(OpenRGBHassPlugin PRIVATE
        "/DELAYLOAD:Qt6WebSockets$<$<CONFIG:Debug>:d>.dll")
    target_link_libraries(OpenRGBHassPlugin PRIVATE delayimp)
endif()
hass_strict_warnings(OpenRGBHassPlugin)

if(HASS_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(test_name test_lightinfo test_colormapping test_commandqueue test_settings test_sourcesize)
        add_executable(${test_name} tests/${test_name}.cpp)
        target_link_libraries(${test_name} PRIVATE hass_core Qt6::Test)
        target_compile_definitions(${test_name} PRIVATE HASS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        hass_strict_warnings(${test_name})
        add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()

    # Manual, read-only check against a live Home Assistant (not part of ctest).
    add_executable(hass_probe tests/hass_probe.cpp)
    target_link_libraries(hass_probe PRIVATE hass_core)
    hass_strict_warnings(hass_probe)
endif()
