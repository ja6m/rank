// RANK_ASSERT: precondition checks for unchecked hot-path accessors
// (docs/design.md, "Error reporting").
//
// With NDEBUG undefined (Debug builds) a failed check prints the condition and its
// location, then calls std::abort(). With NDEBUG defined it compiles to nothing:
// the condition is not evaluated.
//
// It aborts instead of throwing so that the functions using it can stay noexcept.
// Under the debug preset, ASan/UBSan then print a stack trace for the abort.
#pragma once

#include <array>
#include <charconv>
#include <cstdio>
#include <cstdlib>

namespace rank::detail {

/// Called by RANK_ASSERT when its condition is false. Never returns.
///
/// Prints "file:line: RANK_ASSERT failed: expr". It uses std::fputs and std::to_chars
/// rather than iostreams or printf: neither needs static initialization, allocates, or
/// takes C varargs, so this is safe to call from anywhere, even inside an allocator.
/// Output errors are ignored on purpose: the process is about to abort regardless.
[[noreturn]] inline void assert_fail(const char* expr, const char* file, int line) noexcept
{
    std::array<char, 16> digits{};  // an int has at most 11 characters
    const auto [end, ec] = std::to_chars(digits.data(), digits.data() + digits.size() - 1, line);
    *end = '\0';  // on failure `end` is the buffer end, which still has room

    static_cast<void>(std::fputs(file, stderr));
    static_cast<void>(std::fputc(':', stderr));
    static_cast<void>(std::fputs(ec == std::errc{} ? digits.data() : "?", stderr));
    static_cast<void>(std::fputs(": RANK_ASSERT failed: ", stderr));
    static_cast<void>(std::fputs(expr, stderr));
    static_cast<void>(std::fputc('\n', stderr));
    static_cast<void>(std::fflush(stderr));
    std::abort();
}

}  // namespace rank::detail

// A function-like macro is unavoidable here: only a macro can turn the condition
// into text (#cond) and capture the caller's __FILE__/__LINE__ while compiling to
// nothing in Release.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#ifdef NDEBUG
// sizeof(cond) names the operands without evaluating them, so variables used only
// in assertions don't trigger -Wunused warnings in Release builds.
#define RANK_ASSERT(cond) static_cast<void>(sizeof(cond))
#else
#define RANK_ASSERT(cond)                                                                          \
    ((cond) ? static_cast<void>(0) : ::rank::detail::assert_fail(#cond, __FILE__, __LINE__))
#endif
// NOLINTEND(cppcoreguidelines-macro-usage)
