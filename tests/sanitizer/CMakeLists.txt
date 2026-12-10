# Sanitizer canaries (Phase 0 milestone): prove that the debug preset really
# catches memory errors and UB, instead of assuming it does.
#
# Each canary runs twice:
#   *.control  valid input. It must exit 0, which shows the program is not
#              broken for some unrelated reason.
#   *.detected buggy input. It passes only if the sanitizer's report appears
#              in the output.
#
# PASS_REGULAR_EXPRESSION makes CTest ignore a non-zero exit code, but not a
# crash: a SIGABRT still counts as "Subprocess aborted". The debug test preset
# sets abort_on_error=1 (useful for real tests, since it gives core dumps and
# debugger stops), so the detected runs override it. The sanitizer then reports
# and exits with status 1, and the regex alone decides.

function(rank_add_canary name source control_arg bad_arg pattern)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE rank::warnings)

    add_test(NAME ${name}.control  COMMAND ${name} ${control_arg})
    add_test(NAME ${name}.detected COMMAND ${name} ${bad_arg})
    set_tests_properties(${name}.detected PROPERTIES
        PASS_REGULAR_EXPRESSION "${pattern}"
        ENVIRONMENT "ASAN_OPTIONS=abort_on_error=0;UBSAN_OPTIONS=halt_on_error=1:abort_on_error=0"
        LABELS sanitizer)
    set_tests_properties(${name}.control PROPERTIES LABELS sanitizer)
endfunction()

rank_add_canary(rank_canary_heap_overflow heap_overflow.cpp
    0 4 "AddressSanitizer: heap-buffer-overflow")

rank_add_canary(rank_canary_signed_overflow signed_overflow.cpp
    0 1 "runtime error: signed integer overflow")
