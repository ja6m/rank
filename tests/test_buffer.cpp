// Behaviour of Buffer<T>: construction, deep copies, moves, alignment, errors.
// Allocation counts are tested separately in tests/alloc/.

#include <rank/buffer.hpp>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <type_traits>
#include <utility>

using rank::Buffer;

// --- Compile-time contract ---------------------------------------------------------------

// Moves and swap are noexcept: std::vector<Buffer<T>> relies on this to move,
// not copy, its elements when it grows.
static_assert(std::is_nothrow_default_constructible_v<Buffer<double>>);
static_assert(std::is_nothrow_move_constructible_v<Buffer<double>>);
static_assert(std::is_nothrow_move_assignable_v<Buffer<double>>);
static_assert(std::is_nothrow_swappable_v<Buffer<double>>);
static_assert(std::is_nothrow_destructible_v<Buffer<double>>);

// Copies exist, but can throw (they allocate).
static_assert(std::is_copy_constructible_v<Buffer<double>>);
static_assert(!std::is_nothrow_copy_constructible_v<Buffer<double>>);
static_assert(!std::is_nothrow_copy_assignable_v<Buffer<double>>);

// `Buffer<double> b = 5;` must not compile: the size constructor is explicit.
static_assert(std::is_constructible_v<Buffer<double>, std::size_t>);
static_assert(!std::is_convertible_v<std::size_t, Buffer<double>>);

// Only Element types can be stored.
template <typename T>
concept BufferOf = requires { typename Buffer<T>; };
static_assert(BufferOf<bool>);
static_assert(!BufferOf<int*>);
static_assert(!BufferOf<std::byte>);  // an enum class, not arithmetic

// --- Helpers ------------------------------------------------------------------------------

namespace {

template <typename T>
bool is_aligned(const T* p)
{
    return std::bit_cast<std::uintptr_t>(p) % rank::buffer_alignment == 0;
}

template <typename T>
bool all_equal(const Buffer<T>& b, T value)
{
    return std::ranges::all_of(b, [&](T x) { return x == value; });
}

}  // namespace

// --- Construction ------------------------------------------------------------------------

TEST_CASE("A default-constructed buffer is empty", "[buffer]")
{
    const Buffer<double> b;
    CHECK(b.empty());
    CHECK(b.size() == 0);  // NOLINT(readability-container-size-empty): testing size()
    CHECK(b.data() == nullptr);
    CHECK(b.begin() == b.end());
}

TEST_CASE("A zero-size buffer holds no allocation", "[buffer]")
{
    const Buffer<double> b(0);
    CHECK(b.empty());
    CHECK(b.data() == nullptr);
}

TEMPLATE_TEST_CASE("Buffer(n) value-initializes and aligns to 64 bytes", "[buffer]", bool, char,
                   std::int16_t, int, float, double, long double)
{
    // Odd sizes, so the byte count is not itself a multiple of the alignment.
    for (const std::size_t n : {1U, 3U, 17U, 1001U}) {
        const Buffer<TestType> b(n);
        REQUIRE(b.size() == n);
        CHECK(!b.empty());
        CHECK(is_aligned(b.data()));
        CHECK(all_equal(b, TestType{}));
    }
}

TEST_CASE("Buffer(n, value) fills every element", "[buffer]")
{
    const Buffer<double> b(7, 2.5);
    REQUIRE(b.size() == 7);
    CHECK(all_equal(b, 2.5));
}

TEST_CASE("A size above max_size() throws length_error before allocating", "[buffer]")
{
    CHECK_THROWS_AS(Buffer<double>(Buffer<double>::max_size() + 1), std::length_error);
    // n * sizeof(T) would wrap around to a small number without the check.
    CHECK_THROWS_AS(Buffer<double>(SIZE_MAX / 2 + 1), std::length_error);
}

// --- Copies are deep ---------------------------------------------------------------------

TEST_CASE("Copy construction is deep", "[buffer]")
{
    Buffer<int> a(5, 1);
    Buffer<int> b(a);

    REQUIRE(b.size() == a.size());
    CHECK(b.data() != a.data());
    CHECK(is_aligned(b.data()));
    CHECK(std::ranges::equal(a, b));

    b[0] = 42;
    CHECK(a[0] == 1);  // writing through the copy leaves the original alone
    a[1] = 7;
    CHECK(b[1] == 1);
}

TEST_CASE("Copy of an empty buffer is empty", "[buffer]")
{
    const Buffer<int> a;
    const Buffer<int> b(a);  // NOLINT(performance-unnecessary-copy-initialization)
    CHECK(b.empty());
    CHECK(b.data() == nullptr);
}

TEST_CASE("Copy assignment is deep and handles any size change", "[buffer]")
{
    const Buffer<int> big(10, 3);
    const Buffer<int> small(2, 9);
    Buffer<int> dst(4, 0);

    dst = big;
    REQUIRE(dst.size() == 10);
    CHECK(dst.data() != big.data());
    CHECK(all_equal(dst, 3));

    dst = small;
    REQUIRE(dst.size() == 2);
    CHECK(all_equal(dst, 9));

    dst = Buffer<int>{};
    CHECK(dst.empty());
}

TEST_CASE("Self copy-assignment is a no-op", "[buffer]")
{
    Buffer<int> a(4, 6);
    const Buffer<int>& alias = a;  // via a reference, so the compiler doesn't warn
    a = alias;
    REQUIRE(a.size() == 4);
    CHECK(all_equal(a, 6));
}

// --- Moves steal -------------------------------------------------------------------------

TEST_CASE("Move construction steals the storage and empties the source", "[buffer]")
{
    Buffer<double> a(8, 1.5);
    const double* const p = a.data();

    const Buffer<double> b(std::move(a));

    CHECK(b.data() == p);
    CHECK(b.size() == 8);
    // A moved-from Buffer is documented as empty, not just "valid but unspecified".
    CHECK(a.empty());  // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    CHECK(a.data() == nullptr);
}

TEST_CASE("Move assignment steals the storage and empties the source", "[buffer]")
{
    Buffer<double> a(8, 1.5);
    Buffer<double> b(3, 0.0);
    const double* const p = a.data();

    b = std::move(a);

    CHECK(b.data() == p);
    CHECK(b.size() == 8);
    CHECK(all_equal(b, 1.5));
    CHECK(a.empty());  // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
}

TEST_CASE("Self move-assignment leaves a valid buffer", "[buffer]")
{
    Buffer<int> a(4, 6);
    Buffer<int>& alias = a;
    a = std::move(alias);
    // Valid but unspecified: either unchanged or empty, and never a dangling pointer
    // (ASan would flag a double free when `a` is destroyed).
    CHECK((a.size() == 4 || a.empty()));
    CHECK((a.data() == nullptr) == a.empty());
}

TEST_CASE("swap exchanges storage", "[buffer]")
{
    Buffer<int> a(2, 1);
    Buffer<int> b(5, 2);
    const int* const pa = a.data();
    const int* const pb = b.data();

    swap(a, b);

    CHECK(a.data() == pb);
    CHECK(a.size() == 5);
    CHECK(b.data() == pa);
    CHECK(b.size() == 2);
}

// --- Access --------------------------------------------------------------------------------

TEST_CASE("operator[], data() and iterators see the same elements", "[buffer]")
{
    Buffer<int> b(4);
    for (std::size_t i = 0; i < b.size(); ++i) {
        b[i] = static_cast<int>(i * i);
    }

    const Buffer<int>& cb = b;
    CHECK(cb[3] == 9);
    CHECK(cb.data()[2] == 4);
    CHECK(std::distance(cb.begin(), cb.end()) == 4);
    CHECK(*(cb.cbegin() + 1) == 1);
}
