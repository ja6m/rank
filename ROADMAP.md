# rank — Roadmap

A lightweight C++ library for multidimensional arrays and matrices, built from scratch.

- **Timeline:** 14 core weeks (~3 months), weeks 15–20 as buffer (5-month maximum).
- **Pace:** about 8–12 hours a week, part-time.
- **Stack:** C++20 (C++23 where supported), CMake, Clang.

## Ground rules

- Test-driven from day one (Catch2 or GoogleTest).
- ASan and UBSan on in debug builds the whole time.
- Verify linear algebra with identities and residuals, not only hard-coded numbers.
- No external math libraries. NumPy only outside the library, for reference data and benchmarks.

## Progress

| Phase | Weeks | Topic | Status |
| --- | --- | --- | --- |
| 0 | 1 | Foundations and tooling | ☑ |
| 1 | 2–3 | Memory and the owning array | ☐ |
| 2 | 4–5 | Views, slicing, reshape, broadcasting | ☐ |
| 3 | 6–7 | Element-wise math, reductions, expression templates | ☐ |
| 4 | 8–9 | Linear algebra I: products and direct solvers | ☐ |
| 5 | 10–11 | Linear algebra II: orthogonality and eigenvalues | ☐ |
| 6 | 12–13 | Performance engineering | ☐ |
| 7 | 14 | Integration and polish (v0.1) | ☐ |
| — | 15–20 | Buffer and stretch goals | ☐ |

---

## Phase 0 — Foundations and tooling (Week 1)

**Features**
- Repo layout: `include/rank/`, `src/`, `tests/`, `bench/`, `examples/`.
- CMake presets for `Debug+ASan/UBSan`, `Release`, `RelWithDebInfo`.
- Strict warnings (`-Wall -Wextra -Wpedantic -Werror`), clang-format, clang-tidy, CI (GitHub Actions) on GCC and Clang.
- One-page design doc ([`docs/design.md`](docs/design.md)): owning vs. non-owning types, row-major layout, error reporting (exceptions vs. asserts), templated element type with runtime rank.

**C++ focus**
- Header-only vs. compiled trade-offs, namespaces, `constexpr` basics.
- Build hygiene: ODR, include guards / `#pragma once`.

**Milestone**
- [x] CI is green on an empty `rank::version()` test.
- [x] A sanitizer build catches a deliberate out-of-bounds bug (`tests/sanitizer/`, runs in the debug preset).

---

## Phase 1 — Memory and the owning array (Weeks 2–3)

**Features**
- **Week 2:** `Buffer<T>`, a RAII owner of contiguous, 64-byte-aligned memory (`std::aligned_alloc` or `operator new(std::align_val_t)`).
  - Rule of Five by hand; copy assignment with the strong exception guarantee (copy-and-swap).
- **Week 3:** `NDArray<T>` = `Buffer<T>` + `shape` + `strides` + `offset`.
  - Factories: `zeros`, `ones`, `full`, `arange`, `linspace`, `eye`.
  - Variadic `operator()(i, j, …)` and bounds-checked `at()`.
  - `size()`, `ndim()`, `shape()`, printing via `operator<<` or `std::formatter`.

**Linear algebra concepts**
- Row-major strides and the index → offset mapping (`offset + Σ iₖ·strideₖ`).

**C++ focus**
- RAII, Rule of Five vs. Rule of Zero, `noexcept` moves (and why `std::vector` needs them).
- Variadic templates and fold expressions.
- Concepts (`concept Arithmetic`), `[[nodiscard]]`, `explicit`.

**Milestone**
- [ ] Moves don't allocate (counting allocator or instrumented `Buffer`).
- [ ] Copies are deep.
- [ ] `NDArray<double>({3,4,5})` indexes correctly against hand-computed offsets.
- [ ] Zero leaks under ASan.

---

## Phase 2 — Views, slicing, reshape, broadcasting (Weeks 4–5)

**Features**
- **Week 4:** `NDView<T>`, non-owning (pointer + shape + strides), `const` and mutable variants.
  - `Slice{start, stop, step}`, e.g. `a.slice(Slice{0,10,2}, all)`.
  - Zero-copy `transpose()` / `permute()`; `reshape()` zero-copy when contiguous; `is_contiguous()`.
- **Week 5:** NumPy broadcasting (align from the right, size-1 dims get stride 0).
  - Strided N-D iterator satisfying `std::forward_iterator`, so `std::ranges` works on views.

**Linear algebra concepts**
- Transpose as reinterpretation of memory.
- Why non-contiguous views hurt cache performance.

**C++ focus**
- Ownership semantics and dangling views; delete the `NDArray&&` → view conversion.
- Custom iterators and sentinels; iterator concepts.
- `std::span`; compare with C++23 `std::mdspan`.
- Const-correctness across owner and view types.

**Milestone**
- [ ] `a.T().T()` equals `a` with no allocation.
- [ ] `(3,1) + (1,4) → (3,4)` broadcasting matches NumPy.
- [ ] `std::ranges::sort` and `std::accumulate` work on a strided view.
- [ ] A view of a temporary fails to compile (compile-fail test).

---

## Phase 3 — Element-wise math, reductions, expression templates (Weeks 6–7)

**Features**
- **Week 6:** eager `+ - * /`, scalar ops, unary math (`exp`, `sqrt`, `abs`…), comparisons → `NDArray<bool>`.
  - Axis reductions: `sum`, `mean`, `min`, `max`, `argmax`, `prod`.
  - Generic `map` and `reduce` over any callable.
- **Week 7:** expression templates so `d = a + b * c` is one loop with no temporaries.
  - CRTP or concept-constrained lazy nodes; evaluate on assignment.
  - Handle the `auto x = a + b;` dangling pitfall (document it or provide `.eval()`).

**Linear algebra concepts**
- Hadamard vs. matrix product.
- Pairwise / Kahan summation.

**C++ focus**
- Operator overloading (free functions, hidden friends).
- CRTP, lazy evaluation, `decltype(auto)`, perfect forwarding.
- Reference vs. value capture in expression nodes; lifetime analysis.
- Type promotion with `std::common_type_t`.

**Milestone**
- [ ] Benchmark: expression-template `a + b*c + d` beats eager, with zero extra allocations.
- [ ] Kahan sum of `1e7 × 0.1` is measurably more accurate than naive.

---

## Phase 4 — Linear algebra I: products and direct solvers (Weeks 8–9)

**Features**
- **Week 8:** `dot`, norms (L1, L2, ∞, Frobenius), `outer`, `matvec`.
  - Matmul: naive `ijk` → loop-reordered `ikj` → cache-blocked/tiled.
- **Week 9:** forward/back substitution; LU with partial pivoting → `solve`, `det`, `inv` (document why `solve` beats `inv`); Cholesky for SPD matrices.

**Linear algebra concepts**
- Gaussian elimination as factorization; pivoting and the growth factor.
- Condition numbers (test on Hilbert matrices).
- O(n³) factorization vs. O(n²) triangular solves.

**C++ focus**
- `Matrix<T>` as a constrained 2-D alias/wrapper over `NDArray`.
- `if constexpr`, `std::floating_point`.
- `std::expected` (or a result type) for singular matrices.
- Raw-pointer inner loops with `__restrict`; inspect auto-vectorization in Compiler Explorer.

**Milestone**
- [ ] Blocked matmul ≥ 5× naive on 1024×1024, table in README.
- [ ] `‖PA − LU‖ / ‖A‖ < 1e-12` on random matrices.
- [ ] `solve()` residuals match NumPy.
- [ ] Hilbert-matrix error tracks the condition number.

---

## Phase 5 — Linear algebra II: orthogonality and eigenvalues (Weeks 10–11)

**Features**
- **Week 10:** QR via classical Gram-Schmidt, modified Gram-Schmidt, Householder; `lstsq(A, b)` via QR.
- **Week 11:** power and inverse iteration (Rayleigh quotient); unshifted then Wilkinson-shifted QR algorithm; Jacobi method for symmetric matrices; optional Hessenberg reduction.

**Linear algebra concepts**
- Orthogonality, projections, stability of orthogonal transforms.
- Loss of orthogonality in classical Gram-Schmidt (`‖QᵀQ − I‖`).
- Normal equations vs. QR (squared condition number).
- Convergence rates, shifts, deflation.

**C++ focus**
- Algorithms over sub-block views (`A[k:, k:]`) without copying.
- Structured bindings for `{Q, R}` and `{eigenvalues, eigenvectors}`.
- Iterative-solver APIs with tolerance / max-iteration option structs.

**Milestone**
- [ ] Table of `‖QᵀQ − I‖` for the three QR methods on an ill-conditioned matrix (Householder best).
- [ ] Symmetric eigendecomposition: `‖AV − VΛ‖ < 1e-10`.
- [ ] Demo: polynomial curve fitting with `lstsq`.

---

## Phase 6 — Performance engineering (Weeks 12–13)

**Features**
- **Week 12:** SIMD for matmul and element-wise kernels (intrinsics behind a portable wrapper, or `std::experimental::simd`); register-blocked matmul micro-kernel (GotoBLAS/BLIS style); `std::pmr` pool for temporaries.
- **Week 13:** parallel matmul and reductions (`std::jthread` thread pool or `std::execution::par`); avoid false sharing; profile with `perf`/VTune and plot GFLOP/s vs. theoretical peak.

**Linear algebra concepts**
- Arithmetic intensity and the roofline model.
- Floating-point reassociation in SIMD/parallel reductions; documented tolerances.

**C++ focus**
- `alignas`, aligned allocators, `std::assume_aligned`.
- `std::atomic`, `std::latch`/`std::barrier`, race-free design (TSan).
- Custom allocators and PMR.
- Benchmark rigor: warmup, `DoNotOptimize`, variance.

**Milestone**
- [ ] Single-threaded matmul ≥ 30–50% of NumPy+OpenBLAS GFLOP/s.
- [ ] Scaling shown across 1/2/4/8 threads.
- [ ] TSan clean.

---

## Phase 7 — Integration and polish (Week 14)

**Features**
- API cleanup and consistent naming.
- Doxygen docs; README with benchmark charts.
- Examples: linear regression (lstsq vs. normal equations) and PCA on a real dataset.
- Optional: `.npy` load/save.

**C++ focus**
- Minimal public surface, ABI/header hygiene, `find_package(rank)` CMake export.

**Milestone (v0.1)**
- [ ] Tagged release that a third party can clone, build, and run the PCA example on, matching NumPy.

---

## Buffer and stretch goals (Weeks 15–20)

Catch up on slipped phases first, then pick from:

- [ ] SVD (one-sided Jacobi or Golub–Kahan) → `pinv`, `rank`, low-rank image compression.
- [ ] Sparse CSR matrices + Conjugate Gradient and GMRES.
- [ ] `std::complex<T>` across all decompositions.
- [ ] Fixed-size small matrices (`Matrix<double, 3, 3>`) with `constexpr` and stack storage.
- [ ] Python bindings (pybind11 / nanobind).
- [ ] Automatic differentiation on the expression-template layer.

## References

- *Numerical Linear Algebra*, Trefethen & Bau — Phases 4–5.
- *Matrix Computations*, Golub & Van Loan — algorithm details.
- "Anatomy of High-Performance Matrix Multiplication", Goto & van de Geijn — Phase 6.
- C++23 `std::mdspan` proposal (P0009) — design comparison for Phase 2.
