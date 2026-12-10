#pragma once

// audioEngine Core — fixed-width types and fundamental aliases.
// Header-only, no dependencies beyond the C++ standard library.
#include <cstddef>
#include <cstdint>

namespace ae {

// Fixed-width integers
using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

// Floating point
using f32 = float;
using f64 = double;

// Size / index
using usize = std::size_t;
using isize = std::ptrdiff_t;

// Common audio-domain constants.
inline constexpr f64 kPi = 3.141592653589793238462643383279502884;
inline constexpr f64 kTwoPi = 2.0 * kPi;
inline constexpr f64 kEpsilon = 1e-12;

} // namespace ae