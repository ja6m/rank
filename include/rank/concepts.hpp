// Concepts that constrain rank's element types (see docs/design.md, "Element type").
#pragma once

#include <concepts>
#include <type_traits>

namespace rank {

/// Anything that can be stored in a Buffer / NDArray: the built-in arithmetic types,
/// including `bool` so that comparisons can produce masks.
///
/// Every such type is trivially copyable, trivially destructible and an
/// implicit-lifetime type. Buffer relies on that: it can copy with memcpy and
/// never has to run destructors.
template <typename T>
concept Element = std::is_arithmetic_v<T>;

/// An Element that supports math operators: everything except `bool`.
template <typename T>
concept Arithmetic = Element<T> && !std::same_as<std::remove_cv_t<T>, bool>;

}  // namespace rank
