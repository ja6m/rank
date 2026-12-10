// Buffer<T>: the RAII owner of a contiguous, 64-byte-aligned block of elements
// (docs/design.md, "Ownership" and "Memory").
//
// Buffer is the storage layer under NDArray. It knows nothing about shapes: it is a
// fixed-size, heap-allocated array with value semantics, written with an explicit
// Rule of Five so that every ownership transfer is visible in one place.
#pragma once

#include <rank/assert.hpp>
#include <rank/concepts.hpp>
#include <rank/types.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

namespace rank {

/// Alignment, in bytes, of every Buffer allocation: one cache line on x86-64 and most
/// ARM64 chips, and the width of an AVX-512 register.
inline constexpr std::size_t buffer_alignment = 64;

/// A fixed-size, heap-allocated, 64-byte-aligned array of `T` that owns its memory.
///
/// - Copies are deep and allocate; copy assignment gives the strong exception guarantee.
/// - Moves are noexcept, never allocate, and leave the source empty.
/// - An empty Buffer holds no allocation: `data() == nullptr`.
template <Element T>
class Buffer
{
public:
    using value_type = T;
    using size_type = rank::size_type;
    using difference_type = rank::index_type;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;

    // --- Construction and the Rule of Five ---------------------------------------------

    /// An empty buffer. Does not allocate.
    Buffer() noexcept = default;

    /// `n` value-initialized (zero) elements. Throws std::length_error if
    /// `n > max_size()`, std::bad_alloc if the allocation fails.
    explicit Buffer(size_type n)
        : data_(allocate(n))
        , size_(n)
    {
        // Elements of an Element type are implicit-lifetime objects, so the
        // allocation already created them (C++20, [intro.object]/10); they just have
        // indeterminate values. This sets them to T{} and compiles to a memset.
        std::uninitialized_value_construct_n(data_, size_);
    }

    /// `n` copies of `value`.
    Buffer(size_type n, const T& value)
        : data_(allocate(n))
        , size_(n)
    {
        std::uninitialized_fill_n(data_, size_, value);
    }

    /// Deep copy: a new allocation holding the same elements.
    Buffer(const Buffer& other)
        : data_(allocate(other.size_))
        , size_(other.size_)
    {
        // Element types are trivially copyable, so a byte copy is a valid element copy.
        // memcpy with a null pointer is UB even for zero bytes, hence the guard.
        if (size_ != 0) {
            std::memcpy(data_, other.data_, size_ * sizeof(T));
        }
    }

    /// Steals `other`'s storage and leaves it empty. Never allocates.
    Buffer(Buffer&& other) noexcept
        : data_(std::exchange(other.data_, nullptr))
        , size_(std::exchange(other.size_, 0))
    {}

    /// Strong exception guarantee, by copy-and-swap: all the work that can throw (the
    /// allocation in the copy constructor) happens before `*this` is touched. If it
    /// throws, `*this` is unchanged. Otherwise a noexcept swap commits the result and
    /// the temporary frees the old storage.
    ///
    /// Copy-and-swap would survive self-assignment on its own (it copies, then swaps
    /// the copy in); the identity check just skips that pointless allocate-and-copy.
    Buffer& operator=(const Buffer& other)
    {
        if (this != &other) {
            Buffer tmp(other);
            swap(*this, tmp);
        }
        return *this;
    }

    /// Takes `other`'s storage, frees ours, and leaves `other` empty. Never allocates.
    ///
    /// Written as move-and-swap so that self-move-assignment is harmless: `tmp`
    /// takes the storage and the swap hands it straight back. The obvious
    /// "free mine, then take theirs" order would free the storage it is about to
    /// take, leaving a dangling pointer behind.
    Buffer& operator=(Buffer&& other) noexcept
    {
        Buffer tmp(std::move(other));
        swap(*this, tmp);
        return *this;
    }

    ~Buffer() { deallocate(data_, size_); }

    /// Exchanges the storage of two buffers. Never allocates. A hidden friend: found
    /// only by argument-dependent lookup, which is what `std::swap`-style calls
    /// (`using std::swap; swap(a, b);`) and std::is_nothrow_swappable use.
    friend void swap(Buffer& a, Buffer& b) noexcept
    {
        std::swap(a.data_, b.data_);
        std::swap(a.size_, b.size_);
    }

    // --- Size ---------------------------------------------------------------------------

    [[nodiscard]] size_type size() const noexcept { return size_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

    /// The largest supported element count. It keeps the byte count, and so every
    /// element offset, representable as std::ptrdiff_t (docs/design.md, "Memory").
    [[nodiscard]] static constexpr size_type max_size() noexcept
    {
        return static_cast<size_type>(PTRDIFF_MAX) / sizeof(T);
    }

    // --- Element access -----------------------------------------------------------------

    /// Unchecked access: RANK_ASSERT in Debug builds, no check in Release.
    [[nodiscard]] T& operator[](size_type i) noexcept
    {
        RANK_ASSERT(i < size_);
        return data_[i];
    }
    [[nodiscard]] const T& operator[](size_type i) const noexcept
    {
        RANK_ASSERT(i < size_);
        return data_[i];
    }

    /// Pointer to the first element; nullptr when empty. 64-byte aligned otherwise.
    [[nodiscard]] T* data() noexcept { return data_; }
    [[nodiscard]] const T* data() const noexcept { return data_; }

    // --- Iterators (raw pointers: contiguous iterators for free) ---------------------

    [[nodiscard]] iterator begin() noexcept { return data_; }
    [[nodiscard]] iterator end() noexcept { return data_ + size_; }
    [[nodiscard]] const_iterator begin() const noexcept { return data_; }
    [[nodiscard]] const_iterator end() const noexcept { return data_ + size_; }
    [[nodiscard]] const_iterator cbegin() const noexcept { return data_; }
    [[nodiscard]] const_iterator cend() const noexcept { return data_ + size_; }

private:
    /// Storage for `n` elements, or nullptr for `n == 0`. The size is checked before
    /// the multiplication `n * sizeof(T)`, which could otherwise wrap around to a small
    /// number and allocate a buffer far smaller than requested.
    [[nodiscard]] static T* allocate(size_type n)
    {
        if (n == 0) {
            return nullptr;
        }
        if (n > max_size()) {
            throw std::length_error("rank::Buffer: requested size exceeds max_size()");
        }
        return static_cast<T*>(::operator new(n * sizeof(T), std::align_val_t{buffer_alignment}));
    }

    /// Frees storage from allocate(). It must call an *aligned* operator delete to
    /// match the aligned operator new.
    ///
    /// The sized form also passes the byte count, which lets ASan check it. But the
    /// standard library only declares it when sized deallocation is enabled, which
    /// __cpp_sized_deallocation reports. GCC and Clang >= 19 enable it by default,
    /// Clang <= 18 does not. Without it, fall back to the unsized aligned form.
    static void deallocate(T* p, [[maybe_unused]] size_type n) noexcept
    {
        if (p != nullptr) {
#ifdef __cpp_sized_deallocation
            ::operator delete(p, n * sizeof(T), std::align_val_t{buffer_alignment});
#else
            ::operator delete(p, std::align_val_t{buffer_alignment});
#endif
        }
    }

    // Invariant: data_ == nullptr exactly when size_ == 0.
    T* data_ = nullptr;
    size_type size_ = 0;
};

}  // namespace rank
