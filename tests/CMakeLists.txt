include(FetchContent)

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.8.1
    GIT_SHALLOW    TRUE
    SYSTEM                 # -isystem: our -Werror set must not judge Catch2's headers
    FIND_PACKAGE_ARGS 3)   # use an installed Catch2 3.x if one exists
FetchContent_MakeAvailable(Catch2)

include(Catch)

add_executable(rank_tests
    test_version.cpp
    test_concepts.cpp
    test_buffer.cpp)
target_link_libraries(rank_tests PRIVATE
    rank::rank
    rank::warnings
    Catch2::Catch2WithMain)
rank_enable_clang_tidy(rank_tests)
catch_discover_tests(rank_tests)

# Allocation-behaviour tests. A separate binary because alloc_counter.cpp replaces the
# global operator new/delete for the whole program (see alloc/alloc_counter.hpp).
add_executable(rank_alloc_tests
    alloc/alloc_counter.cpp
    alloc/test_buffer_alloc.cpp)
target_link_libraries(rank_alloc_tests PRIVATE
    rank::rank
    rank::warnings
    Catch2::Catch2WithMain)
rank_enable_clang_tidy(rank_alloc_tests)
catch_discover_tests(rank_alloc_tests)

# RANK_ASSERT canaries: checked accessors must abort on bad input.
add_subdirectory(assert)

# Deliberately buggy programs; only meaningful in an instrumented build.
if(RANK_SANITIZE)
    add_subdirectory(sanitizer)
endif()
