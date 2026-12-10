#include <rank/rank.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE("version() matches the component constants", "[version]")
{
    const std::string expected = std::to_string(rank::version_major) + '.' +
                                 std::to_string(rank::version_minor) + '.' +
                                 std::to_string(rank::version_patch);
    REQUIRE(rank::version() == expected);
}

TEST_CASE("version() is usable at compile time", "[version]")
{
    // If version() stopped being constexpr, this would fail to compile.
    static_assert(!rank::version().empty());
    STATIC_REQUIRE(rank::version().front() >= '0');
}
