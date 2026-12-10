// Sanitizer canary: a deliberate heap out-of-bounds read.
//
// Usage: rank_canary_heap_overflow <index>
//   index 0..3 -> in bounds, exits 0 (the control run)
//   index 4    -> one past the end; ASan must report heap-buffer-overflow
//
// The index comes from argv so the compiler cannot prove the access is out of
// bounds. Otherwise -Warray-bounds (an error under -Werror) would reject the
// file, or the optimiser could delete the access as UB before ASan sees it.

#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " <index>\n";
        return 2;
    }
    const auto index = static_cast<std::size_t>(std::stoul(argv[1]));

    constexpr std::size_t n = 4;
    const auto data = std::make_unique<int[]>(n);  // value-initialised to 0

    // The bug when index >= n: no bounds check, as in an unchecked operator().
    const int value = data[index];

    std::cout << "data[" << index << "] = " << value << '\n';
    return EXIT_SUCCESS;
}
