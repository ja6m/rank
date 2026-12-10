// Canary: RANK_ASSERT catches an out-of-range Buffer::operator[] in a checked build.
//
// Usage: rank_assert_buffer_index <index>
//   index 0..3 -> in range; prints the element and exits 0 (the control run)
//   index 4    -> out of range; RANK_ASSERT must print its message and abort
//
// Catch2 has no death tests, so the abort is caught with a SIGABRT handler that exits
// with status 0. CTest then decides from the output alone (PASS_REGULAR_EXPRESSION).
// This target is compiled with NDEBUG undefined in every preset, so it always tests the
// checked path.

#include <rank/buffer.hpp>

#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

namespace {

extern "C" void on_abort(int /*signal*/)
{
    // Only async-signal-safe calls are allowed in a signal handler; _Exit is one.
    std::_Exit(EXIT_SUCCESS);
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " <index>\n";
        return 2;
    }
    if (std::signal(SIGABRT, on_abort) == SIG_ERR) {
        return 3;
    }

    try {
        // From argv, so the compiler cannot see the bad index at compile time.
        const auto index = static_cast<std::size_t>(std::stoul(argv[1]));
        const rank::Buffer<int> b(4, 7);
        std::cout << "b[" << index << "] = " << b[index] << '\n';
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 4;
    }
    return EXIT_SUCCESS;
}
