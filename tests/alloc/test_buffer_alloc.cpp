// Allocation behaviour of Buffer<T> (Phase 1 milestone: "moves don't allocate").
//
// Each test snapshots the global counters around *only* the operation under test;
// see alloc_counter.hpp for why the Catch2 assertions stay outside that region.

#include <rank/buffer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <new>
#include <utility>

#include "alloc_counter.hpp"

using rank::Buffer;
using rank::test::alloc_stats;
using rank::test::AllocStats;

TEST_CASE("Empty buffers never allocate", "[buffer][alloc]")
{
    const AllocStats before = alloc_stats();
    {
        const Buffer<double> a;
        const Buffer<double> b(0);
        const Buffer<double> c(0, 1.0);
    }
    const AllocStats d = alloc_stats() - before;

    CHECK(d.allocations == 0);
    CHECK(d.deallocations == 0);
}

TEST_CASE("A sized buffer makes exactly one aligned allocation and frees it", "[buffer][alloc]")
{
    const AllocStats before = alloc_stats();
    AllocStats after_ctor;
    {
        const Buffer<float> b(1000);
        after_ctor = alloc_stats();
    }
    const AllocStats total = alloc_stats() - before;
    const AllocStats ctor = after_ctor - before;

    CHECK(ctor.allocations == 1);
    CHECK(ctor.last_alignment == rank::buffer_alignment);
    CHECK(total.deallocations == 1);
}

TEST_CASE("Move construction does not allocate", "[buffer][alloc]")
{
    Buffer<double> src(256, 1.0);

    const AllocStats before = alloc_stats();
    const Buffer<double> dst(std::move(src));
    const AllocStats d = alloc_stats() - before;

    CHECK(d.allocations == 0);
    CHECK(d.deallocations == 0);
}

TEST_CASE("Move assignment does not allocate and frees the old target", "[buffer][alloc]")
{
    Buffer<double> src(256, 1.0);
    Buffer<double> dst(64, 2.0);

    const AllocStats before = alloc_stats();
    dst = std::move(src);
    const AllocStats d = alloc_stats() - before;

    CHECK(d.allocations == 0);
    CHECK(d.deallocations == 1);
}

TEST_CASE("swap does not allocate", "[buffer][alloc]")
{
    Buffer<int> a(10, 1);
    Buffer<int> b(20, 2);

    const AllocStats before = alloc_stats();
    swap(a, b);
    const AllocStats d = alloc_stats() - before;

    CHECK(d.allocations == 0);
    CHECK(d.deallocations == 0);
}

TEST_CASE("Copy construction makes exactly one allocation", "[buffer][alloc]")
{
    const Buffer<double> src(128, 3.0);

    const AllocStats before = alloc_stats();
    const Buffer<double> dst(src);  // NOLINT(performance-unnecessary-copy-initialization)
    const AllocStats d = alloc_stats() - before;

    CHECK(d.allocations == 1);
    CHECK(d.last_alignment == rank::buffer_alignment);
}

TEST_CASE("Copy assignment allocates once and frees the old storage", "[buffer][alloc]")
{
    const Buffer<double> src(128, 3.0);
    Buffer<double> dst(16, 4.0);

    const AllocStats before = alloc_stats();
    dst = src;
    const AllocStats d = alloc_stats() - before;

    CHECK(d.allocations == 1);
    CHECK(d.deallocations == 1);
}

TEST_CASE("Copy assignment gives the strong exception guarantee", "[buffer][alloc]")
{
    const Buffer<double> src(128, 3.0);
    Buffer<double> dst(16, 4.0);
    const double* const old_data = dst.data();

    bool threw = false;
    rank::test::fail_next_allocation();
    try {
        dst = src;
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    rank::test::clear_allocation_failure();

    REQUIRE(threw);
    // Unchanged: same storage, same size, same contents.
    CHECK(dst.data() == old_data);
    REQUIRE(dst.size() == 16);
    for (const double x : dst) {
        CHECK(x == 4.0);
    }
}

TEST_CASE("A failed allocation in a constructor leaks nothing", "[buffer][alloc]")
{
    const AllocStats before = alloc_stats();

    bool threw = false;
    rank::test::fail_next_allocation();
    try {
        const Buffer<double> b(100);
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    rank::test::clear_allocation_failure();
    const AllocStats d = alloc_stats() - before;

    CHECK(threw);
    CHECK(d.allocations == 0);
    CHECK(d.deallocations == 0);
}
