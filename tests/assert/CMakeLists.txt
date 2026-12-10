# RANK_ASSERT canaries: prove that unchecked accessors are checked in Debug builds.
#
# Like the sanitizer canaries, each runs twice: *.control with valid input must exit
# 0, and *.detected with bad input passes only if the assertion message appears.
# NDEBUG is removed for these targets so they test the checked path in every preset.

function(rank_add_assert_canary name source control_arg bad_arg pattern)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE rank::rank rank::warnings)
    target_compile_options(${name} PRIVATE -UNDEBUG)
    rank_enable_clang_tidy(${name})

    add_test(NAME ${name}.control  COMMAND ${name} ${control_arg})
    add_test(NAME ${name}.detected COMMAND ${name} ${bad_arg})
    set_tests_properties(${name}.control ${name}.detected PROPERTIES LABELS assert)
    set_tests_properties(${name}.detected PROPERTIES PASS_REGULAR_EXPRESSION "${pattern}")
endfunction()

rank_add_assert_canary(rank_assert_buffer_index buffer_index.cpp
    3 4 "RANK_ASSERT failed: i < size_")
