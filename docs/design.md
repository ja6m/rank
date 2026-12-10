# rank — Design

This page records the core design of `rank` and why it was chosen. Code that touches `Buffer`, `NDArray`,
`NDView` or `Matrix` must follow it. To suggest a decision change, update this document first (add or amend an entry
in the [decision log](#decision-log)); then change the code.

## Types at a glance

| Type | Owns memory? | Copy | Layout | Phase |
| --- | --- | --- | --- | --- |
| `Buffer<T>` | yes, unique | deep | flat, contiguous, 64-byte aligned | 1 |
| `NDArray<T>` | yes, through a `Buffer<T>` | deep | row-major, contiguous, offset 0 | 1 |
| `NDView<T>` / `NDView<const T>` | no | shallow (copies the pointer) | any strides, any offset | 2 |
| `Matrix<T>` | yes | deep | a 2-D `NDArray` | 4 |

**Owning** means the object's destructor frees the memory. A **view** only points at memory someone else owns.

## Element type

Elements are constrained by two concepts in [`include/rank/concepts.hpp`](../include/rank/concepts.hpp):

- `Element<T>`: any built-in arithmetic type, **including `bool`**, so that comparisons can return masks
  (`NDArray<bool>`). These types are trivially copyable and trivially destructible, and you can create them
  implicitly. That is why `Buffer` can copy with `memcpy` and never has to run destructors.
- `Arithmetic<T>`: `Element<T>` without `bool`. Math operators and linear algebra require it, and the
  decompositions additionally require `std::floating_point<T>`.

The element type is a template parameter; the **rank (number of dimensions) is a runtime value**. Code built on
`NDArray<double>` handles vectors, matrices and 5-D tensors without being instantiated once per rank, much as
NumPy does. The cost is that a dimension mismatch is a runtime error, not a compile error. Fixed-size
compile-time shapes are a stretch goal (see ROADMAP).

`NDArray<bool>` stores one `bool` per byte. There is no bit-packing (as in `std::vector<bool>`), because
bit-packing would break `T&` access and pointer-based kernels.

`std::complex<T>` is out of scope for now (stretch goal). It is not arithmetic, so a separate concept will admit
it.

## Ownership

1. **Unique ownership, value semantics.** Copying a `Buffer` or `NDArray` copies the elements (a **deep
   copy**). There is no reference counting and no copy-on-write. This is unlike NumPy, where `b = a` shares
   memory. In `rank`, sharing is explicit: you ask for a view.
2. **Moves are `noexcept` and never allocate.** A move transfers the pointer and leaves the source empty
   (`size() == 0`, `data() == nullptr`). `std::vector<NDArray<T>>` relies on `noexcept` moves: without them it
   copies elements when it grows.
3. **Copy assignment gives the strong exception guarantee.** If it throws (only `std::bad_alloc` is possible),
   the target is unchanged. It is implemented by allocating the new storage before releasing the old.
4. **Views are non-owning and never allocate.** An `NDView` is a pointer plus a layout (below). Creating,
   copying, transposing or slicing a view touches no heap memory. The counting allocator in
   [`tests/alloc/`](../tests/alloc/) checks this.
5. **No view of a temporary.** An owner's view-producing members are `&`-qualified, and the `&&` overloads are
   `= delete`d. That makes `auto v = make_array().view();` a compile error, not a dangling pointer.
   A compile-fail test covers it (Phase 2).
6. **Views do not extend lifetimes.** A view of a named owner dangles if the owner is destroyed or its storage is
   replaced, like a `std::span` or an iterator. This is documented, not prevented: preventing it would require
   shared ownership, which conflicts with decision 1.
7. **Const-correctness follows `std::span`.** `NDView<const T>` is read-only. `NDView<T>` converts implicitly to
   `NDView<const T>`, never the other way. A `const NDArray<T>&` hands out only `NDView<const T>`.

## Memory

- `Buffer<T>` allocates with `::operator new(bytes, std::align_val_t{buffer_alignment})` and frees with the
  matching aligned `operator delete`. `buffer_alignment` is **64 bytes**: one cache line on x86-64 and most
  ARM64 chips, and the width of an AVX-512 register. Aligned data lets Phase 6 SIMD kernels use aligned
  loads.
- **Zero elements means no allocation**: `data()` is `nullptr`.
- New elements are **value-initialized** (zeros). An uninitialized-storage constructor for performance-critical
  temporaries is deferred until a benchmark shows it is needed.
- `max_size()` is bounded so that the byte count fits in `std::ptrdiff_t` (`PTRDIFF_MAX / sizeof(T)`).
  Requests above it throw `std::length_error` *before* any allocation. This bound also guarantees that every
  element offset fits in a `std::ptrdiff_t` (see [Index types](#index-types)).

## Layout

An array or view describes its elements with a **layout**: `ndim`, `shape`, `strides`, `offset`. `NDArray`
and `NDView` share one internal `detail::Layout` type, so the index math is written once.

- **Shape** is the extent of each dimension, e.g. `{3, 4}` for 3 rows × 4 columns.
- **Strides** say how many *elements* (not bytes, unlike NumPy) to step in memory when an index grows by one
  along each dimension.
- **Offset** is the position, in elements from `data()`, of element `(0, 0, …)`.

Element `(i₀, …, iₙ₋₁)` is at

```
data()[offset + Σₖ iₖ · strides[k]]
```

**Row-major (C order) is the default and the only layout an owner has.** For shape `(d₀, …, dₙ₋₁)` the
row-major strides are `strides[n−1] = 1` and `strides[k] = strides[k+1] · d[k+1]`; for shape `{3, 4}` that is
`{4, 1}`. The last index varies fastest, so a row is contiguous in memory.

Invariants:

- **`NDArray`**: strides are always the row-major strides of its shape, and its offset is always 0. Operations
  that produce other layouts (transpose, strided slices, broadcasting) return **views**. To get an owner back,
  materialize the view: `NDArray<T>(view)` copies into a fresh contiguous array.
- **`NDView`**: strides may be any value.
  - **Negative** strides come from reversed slices (`Slice{…, step = -1}`); the offset then points at
    the last element in memory.
  - **Zero** strides come from broadcasting: a size-1 dimension repeats without copying. A view with a zero
    stride aliases elements with itself, so **broadcast views are read-only** (`NDView<const T>`).
- **Rank 0** (`ndim == 0`, empty shape) is a scalar with `size() == 1`. **Zero extents** are allowed: a
  `{3, 0}` array has `size() == 0` and allocates nothing.

**The shape is stored inline, not on the heap.** The layout keeps shape and strides in fixed arrays of
`max_ndim = 8` entries plus a count. A `std::vector` would allocate on every view, transpose and reshape, which
breaks the "views never allocate" rule (and the Phase 2 milestone `a.T().T()` with no allocation). 8 dimensions
covers everything in the roadmap. Asking for more throws `std::length_error`.

## Index types

| Quantity | Type | Why |
| --- | --- | --- |
| element counts, `size()`, extents in `shape` | `std::size_t` (`rank::size_type`) | matches `std::vector`/`std::span`, so standard algorithms need no casts |
| indices passed to `operator()`, `at()` | `std::size_t` | never negative; `at()` checks `i < extent` only |
| `strides`, `offset`, computed linear positions | `std::ptrdiff_t` (`rank::index_type`) | strides can be negative or zero |

The two types meet in exactly one function (`detail::Layout::linear_index`), which converts each index to
`std::ptrdiff_t` once. The conversion is safe because `max_size()` keeps every extent below `PTRDIFF_MAX`. With
`-Wconversion -Wsign-conversion` as errors, any other mix of signed and unsigned is a compile error, which is
deliberate.

Python-style negative indices (`a(-1)`) are **not** supported in `operator()` / `at()`. They would require signed
indices everywhere and a branch in every access. Negative `start`/`stop` in `Slice` is a Phase 2 decision.

## Error reporting

Three kinds of error, three mechanisms:

| Kind | Example | Mechanism |
| --- | --- | --- |
| **Programmer error at an API boundary** | shape mismatch in `a + b`, invalid reshape, `at()` out of range, too many dimensions | exception |
| **Programmer error on a hot path** | out-of-range index in unchecked `operator()` / `operator[]` | `RANK_ASSERT`: checked in Debug, nothing in Release |
| **Numerical failure** in valid input | singular matrix in `solve`, eigen-iteration not converging | result type (no exception) |

Exceptions used:

- `std::out_of_range`: `at()` with a bad index.
- `rank::shape_error` (derives from `std::invalid_argument`): incompatible shapes, failed broadcast, bad
  reshape. The message names both shapes.
- `std::length_error`: size above `max_size()`, size-product overflow, more than `max_ndim` dimensions.
- `std::bad_alloc`: allocation failure, passed through unchanged.

`RANK_ASSERT(cond)` prints the condition, file and line, then calls `std::abort()`. It is enabled when `NDEBUG` is
not defined. It aborts instead of throwing so that unchecked accessors can stay `noexcept` and cost nothing in
Release. The debug preset's ASan/UBSan build then gives a stack trace at the bad access.

For numerical failure the caller is expected to handle the outcome, so it is part of the return type and not an
exception. The mechanism is `std::expected<T, rank::LinalgError>` when the standard library provides it
(`__cpp_lib_expected`), otherwise a minimal `rank::Expected` with the same interface. The exact shape is settled
in Phase 4, when the first solver needs it.

## Library structure

- **Header-only** (`rank` is a CMake `INTERFACE` target). Templates must live in headers anyway; `src/` is
  reserved for non-template code if any appears.
- Public API in namespace `rank`, headers in `include/rank/`; `<rank/rank.hpp>` includes everything.
  Implementation details live in `rank::detail` and are not part of the API.
- Headers use `#pragma once`. Every compiler we target supports it.
- No global mutable state. As with standard containers, concurrent `const` access to one array is safe, and any
  write needs external synchronization.

## Relation to `std::mdspan`

C++23 `std::mdspan` is the standard non-owning multidimensional view. `NDView` deliberately overlaps with it,
for learning and for comparison in Phase 2. The differences:

- `mdspan` takes rank and layout as template parameters, while `NDView` decides both at runtime.
- `mdspan` has no owner type, while `NDView` pairs with `NDArray`.
- Broadcasting, slicing and NumPy-style semantics are `rank`'s own.

## Decision log

Each entry is final unless a later entry replaces it. Format: ID, date, decision, reason.

| ID | Date | Decision | Reason |
| --- | --- | --- | --- |
| D1 | 2026-12-09 | Element type is a template parameter, constrained by `Element` / `Arithmetic`; `bool` allowed as storage only | Masks from comparisons; trivial types allow `memcpy` and no destructors |
| D2 | 2026-12-09 | Rank is a runtime value | One code path for every rank, NumPy-like; fixed-size shapes deferred to stretch goals |
| D3 | 2026-12-09 | Unique ownership with deep copies; sharing only through explicit views | Predictable lifetimes and costs; no refcount overhead |
| D4 | 2026-12-09 | Moves `noexcept`, non-allocating; copy assignment strongly exception-safe | Efficient `std::vector` growth; no half-assigned arrays |
| D5 | 2026-12-09 | View-producing members on rvalue owners are deleted | Turns the most common dangling view into a compile error |
| D6 | 2026-12-09 | 64-byte aligned allocation; zero-size buffers do not allocate | Cache line and AVX-512 width; cheap empty arrays |
| D7 | 2026-12-09 | Row-major; `NDArray` always contiguous with offset 0; other layouts are views | One simple invariant for owners; all layout tricks in one place |
| D8 | 2026-12-09 | Strides and offset in elements, as `std::ptrdiff_t`; sizes, extents and indices as `std::size_t` | Negative and zero strides; standard-library-compatible sizes; one conversion point |
| D9 | 2026-12-09 | Shape and strides stored inline, `max_ndim = 8` | Views and reshapes never allocate |
| D10 | 2026-12-09 | Exceptions for API misuse, `RANK_ASSERT` for unchecked access, a result type for numerical failure | Each error goes to the code that can act on it; zero cost in Release hot loops |
| D11 | 2026-12-09 | Header-only `INTERFACE` library, `#pragma once` | Templates live in headers; simple consumption |

## Open questions

These are decided in the phase that first needs them:

- Negative `start`/`stop` in `Slice` and the spelling of "all" (Phase 2).
- Expression-template node lifetime: capture by reference with `.eval()`, or by value (Phase 3).
- Type promotion for mixed-type operations, e.g. `int + double` (Phase 3).
- The exact result type for numerical failure (Phase 4).
- `Matrix<T>`: a wrapper class or a constrained alias over `NDArray<T>` (Phase 4).
