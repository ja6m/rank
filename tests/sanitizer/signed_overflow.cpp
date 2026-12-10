// Sanitizer canary: deliberate signed integer overflow (undefined behaviour).
//
// Usage: rank_canary_signed_overflow <addend>
//   addend 0 -> INT_MAX + 0, exits 0 (the control run)
//   addend 1 -> INT_MAX + 1 overflows; UBSan must report it and abort
//
// This checks that UBSan is on and that -fno-sanitize-recover=all is in
// effect. Without it UBSan prints a warning, the program exits 0, and a test
// that hits UB would still pass.

#include <climits>
#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " <addend>\n";
        return 2;
    }
    const int addend = std::stoi(argv[1]);

    const int big = INT_MAX;
    const int sum = big + addend;  // UB when addend > 0

    std::cout << "INT_MAX + " << addend << " = " << sum << '\n';
    return EXIT_SUCCESS;
}
