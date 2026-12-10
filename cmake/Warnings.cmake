# rank_warnings: an INTERFACE target carrying our strict warning set.
# Link it PRIVATE into our own targets only; third-party code (Catch2, Google
# Benchmark) is not held to -Werror, and consumers of rank::rank never see it.
add_library(rank_warnings INTERFACE)
add_library(rank::warnings ALIAS rank_warnings)

target_compile_options(rank_warnings INTERFACE
    # The baseline required by CLAUDE.md.
    -Wall
    -Wextra
    -Wpedantic
    -Werror

    # Lifetime / object-model mistakes.
    -Wshadow                 # a local hides a member or outer variable
    -Wnon-virtual-dtor       # polymorphic base without a virtual destructor
    -Woverloaded-virtual     # derived overload hides a base virtual
    -Wnull-dereference

    # Numeric hygiene: the bugs a numerics library is most prone to.
    -Wconversion             # double -> float, int64 -> int, ...
    -Wsign-conversion        # std::size_t <-> std::ptrdiff_t in index math
    -Wdouble-promotion       # float silently computed in double
    -Wold-style-cast         # casts must be visible and greppable
    -Wcast-align             # matters once Buffer<T> does aligned allocation

    # Misc.
    -Wimplicit-fallthrough
    -Wformat=2

    # GCC-only checks (Clang has no equivalent flag and would reject them).
    $<$<CXX_COMPILER_ID:GNU>:
        -Wduplicated-cond    # if (a) ... else if (a) ...
        -Wduplicated-branches
        -Wlogical-op         # a && a, x == 1 && x == 2
    >)
