// Instrumented global operator new / delete for allocation-behaviour tests.
//
// alloc_counter.cpp replaces the global allocation functions for the whole test
// executable, so it lives in its own binary (rank_alloc_tests): the main suite keeps
// ASan's own operator new, which also checks new/delete mismatches.
//
// Usage: snapshot the counters, run *only* the operation under test, snapshot again,
// then assert on the difference. Catch2 macros allocate, so keep them out of the
// measured region.
#pragma once

#include <cstddef>

namespace rank::test {

struct AllocStats
{
    std::size_t allocations = 0;     // successful calls to any operator new
    std::size_t deallocations = 0;   // calls to any operator delete with a non-null pointer
    std::size_t last_alignment = 0;  // alignment of the latest allocation (0 = default new)

    friend AllocStats operator-(const AllocStats& after, const AllocStats& before) noexcept
    {
        return {after.allocations - before.allocations, after.deallocations - before.deallocations,
                after.last_alignment};
    }
};

[[nodiscard]] AllocStats alloc_stats() noexcept;

/// Make the next call to operator new throw std::bad_alloc (one shot).
void fail_next_allocation() noexcept;

/// Cancel a pending fail_next_allocation() that was never triggered.
void clear_allocation_failure() noexcept;

}  // namespace rank::test
