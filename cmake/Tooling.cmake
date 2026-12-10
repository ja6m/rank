# Developer tooling: clang-tidy during the build, clang-format targets.

# ---------------------------------------------------------------------------
# clang-tidy
#
# Enabled per target (not via the global CMAKE_CXX_CLANG_TIDY) so that it runs
# on our sources only, never on FetchContent'd third-party code. Checks and
# naming rules live in .clang-tidy; WarningsAsErrors there fails the build.
# ---------------------------------------------------------------------------
option(RANK_CLANG_TIDY "Run clang-tidy on rank's own targets while building" OFF)

if(RANK_CLANG_TIDY)
    find_program(RANK_CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    message(STATUS "rank: clang-tidy enabled (${RANK_CLANG_TIDY_EXE})")
endif()

function(rank_enable_clang_tidy target)
    if(RANK_CLANG_TIDY)
        # clang-tidy parses with Clang's frontend but reuses the real compile
        # command; in a GCC build that includes GCC-only -W flags, which Clang
        # would reject.
        set_target_properties(${target} PROPERTIES
            CXX_CLANG_TIDY "${RANK_CLANG_TIDY_EXE};--extra-arg=-Wno-unknown-warning-option")
    endif()
endfunction()

# ---------------------------------------------------------------------------
# clang-format: `cmake --build --preset debug --target format` rewrites files,
# `--target format-check` fails on any diff (what CI runs).
# ---------------------------------------------------------------------------
find_program(RANK_CLANG_FORMAT_EXE NAMES clang-format)

if(RANK_CLANG_FORMAT_EXE)
    file(GLOB_RECURSE RANK_FORMAT_SOURCES CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/include/*.hpp
        ${PROJECT_SOURCE_DIR}/src/*.cpp
        ${PROJECT_SOURCE_DIR}/tests/*.cpp
        ${PROJECT_SOURCE_DIR}/bench/*.cpp
        ${PROJECT_SOURCE_DIR}/examples/*.cpp)

    add_custom_target(format
        COMMAND ${RANK_CLANG_FORMAT_EXE} -i ${RANK_FORMAT_SOURCES}
        COMMENT "clang-format: rewriting sources"
        VERBATIM)
    add_custom_target(format-check
        COMMAND ${RANK_CLANG_FORMAT_EXE} --dry-run --Werror ${RANK_FORMAT_SOURCES}
        COMMENT "clang-format: checking sources"
        VERBATIM)
endif()
