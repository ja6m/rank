// Index and size types shared by every rank container (docs/design.md, "Index types").
#pragma once

#include <cstddef>

namespace rank {

/// Element counts, extents and indices: never negative, and the same type the
/// standard containers use, so standard algorithms need no casts.
using size_type = std::size_t;

/// Strides, offsets and computed linear positions: these can be negative
/// (reversed slices) or zero (broadcasting), so they must be signed.
using index_type = std::ptrdiff_t;

}  // namespace rank
