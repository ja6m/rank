// Compile-time checks for the element-type concepts (docs/design.md, "Element type").
#include <rank/concepts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <complex>
#include <cstddef>
#include <cstdint>

using rank::Arithmetic;
using rank::Element;

TEST_CASE("Element accepts exactly the arithmetic types", "[concepts]")
{
    STATIC_REQUIRE(Element<double>);
    STATIC_REQUIRE(Element<float>);
    STATIC_REQUIRE(Element<std::int8_t>);
    STATIC_REQUIRE(Element<std::uint64_t>);
    STATIC_REQUIRE(Element<bool>);  // masks from comparisons

    STATIC_REQUIRE_FALSE(Element<double*>);
    STATIC_REQUIRE_FALSE(Element<std::byte>);
    STATIC_REQUIRE_FALSE(Element<std::complex<double>>);  // non-goal for v0.1
}

TEST_CASE("Arithmetic is Element minus bool", "[concepts]")
{
    STATIC_REQUIRE(Arithmetic<double>);
    STATIC_REQUIRE(Arithmetic<int>);
    STATIC_REQUIRE(Arithmetic<char>);

    STATIC_REQUIRE_FALSE(Arithmetic<bool>);
    STATIC_REQUIRE_FALSE(Arithmetic<const bool>);
    STATIC_REQUIRE_FALSE(Arithmetic<double*>);
}
