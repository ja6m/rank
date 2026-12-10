cmake_minimum_required(VERSION 3.25)

project(rank
    VERSION 0.0.1
    DESCRIPTION "A lightweight C++ library for multidimensional arrays and matrices"
    LANGUAGES CXX)

# Only build tests by default when rank is the top-level project, so that a
# consumer doing add_subdirectory(rank) doesn't inherit our test suite.
option(RANK_BUILD_TESTS "Build the rank unit tests" ${PROJECT_IS_TOP_LEVEL})
option(RANK_SANITIZE    "Instrument the whole build with ASan + UBSan" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # for clang-tidy / clangd

# Language requirements are a property of the project, not of a preset, so a
# plain `cmake -B build` gets the same -std=c++20 (not gnu++20) as the presets.
# Only set them when top-level: a parent project may choose a newer standard.
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

# ---------------------------------------------------------------------------
# Sanitizers: applied globally (including third-party code such as Catch2) so
# that every translation unit agrees on the instrumentation.
# ---------------------------------------------------------------------------
if(RANK_SANITIZE)
    add_compile_options(
        -fsanitize=address,undefined
        -fno-sanitize-recover=all   # make UBSan abort, so tests actually fail
        -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

include(cmake/Warnings.cmake)
include(cmake/Tooling.cmake)

# ---------------------------------------------------------------------------
# The library: header-only for now (INTERFACE target). Templates force most of
# the code into headers anyway; src/ is reserved for any non-template parts.
# ---------------------------------------------------------------------------
configure_file(cmake/version.hpp.in
               ${PROJECT_BINARY_DIR}/include/rank/version.hpp
               @ONLY)

add_library(rank INTERFACE)
add_library(rank::rank ALIAS rank)
target_compile_features(rank INTERFACE cxx_std_20)
target_include_directories(rank INTERFACE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>)

if(RANK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
