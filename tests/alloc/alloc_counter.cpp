#include "alloc_counter.hpp"

#include <cstdlib>
#include <new>

// Replacing the global allocation functions is legal ([replacement.functions]):
// any definition in the program takes precedence over the standard library's.
// They forward to malloc / aligned_alloc, which ASan still intercepts, so leak
// detection keeps working in the debug preset.
//
// The test runner is single-threaded, so plain globals are enough.

namespace {

// Mutable globals are the point of this file: it observes the whole program.
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
rank::test::AllocStats g_stats;
bool g_fail_next = false;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void* counted_alloc(std::size_t size, std::size_t alignment)
{
    if (g_fail_next) {
        g_fail_next = false;
        throw std::bad_alloc{};
    }
    if (size == 0) {
        size = 1;  // operator new must return a unique non-null pointer
    }
    // aligned_alloc requires size to be a multiple of the alignment.
    // NOLINTNEXTLINE(misc-const-correctness): returned as void*, so the pointee can't be const
    void* const p =
        (alignment == 0)
            ? std::malloc(size)  // NOLINT(cppcoreguidelines-no-malloc)
            : std::aligned_alloc(alignment, (size + alignment - 1) / alignment * alignment);
    if (p == nullptr) {
        throw std::bad_alloc{};
    }
    ++g_stats.allocations;
    g_stats.last_alignment = alignment;
    return p;
}

void counted_free(void* p) noexcept
{
    if (p != nullptr) {
        ++g_stats.deallocations;
        std::free(p);  // NOLINT(cppcoreguidelines-no-malloc)
    }
}

}  // namespace

namespace rank::test {

AllocStats alloc_stats() noexcept
{
    return g_stats;
}
void fail_next_allocation() noexcept
{
    g_fail_next = true;
}
void clear_allocation_failure() noexcept
{
    g_fail_next = false;
}

}  // namespace rank::test

// NOLINTBEGIN(misc-use-internal-linkage,readability-inconsistent-declaration-parameter-name)
void* operator new(std::size_t size)
{
    return counted_alloc(size, 0);
}
void* operator new[](std::size_t size)
{
    return counted_alloc(size, 0);
}
void* operator new(std::size_t size, std::align_val_t al)
{
    return counted_alloc(size, static_cast<std::size_t>(al));
}
void* operator new[](std::size_t size, std::align_val_t al)
{
    return counted_alloc(size, static_cast<std::size_t>(al));
}

void operator delete(void* p) noexcept
{
    counted_free(p);
}
void operator delete[](void* p) noexcept
{
    counted_free(p);
}
void operator delete(void* p, std::size_t /*size*/) noexcept
{
    counted_free(p);
}
void operator delete[](void* p, std::size_t /*size*/) noexcept
{
    counted_free(p);
}
void operator delete(void* p, std::align_val_t /*al*/) noexcept
{
    counted_free(p);
}
void operator delete[](void* p, std::align_val_t /*al*/) noexcept
{
    counted_free(p);
}
void operator delete(void* p, std::size_t /*size*/, std::align_val_t /*al*/) noexcept
{
    counted_free(p);
}
void operator delete[](void* p, std::size_t /*size*/, std::align_val_t /*al*/) noexcept
{
    counted_free(p);
}
// NOLINTEND(misc-use-internal-linkage,readability-inconsistent-declaration-parameter-name)
