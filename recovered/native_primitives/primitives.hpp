#pragma once

#include <cstdint>

// Reconstructed from Neptune1111D native machine code. Names are inferred;
// these are not recovered original author declarations or a complete program.
namespace neptune::recovered {

// RVA 0x1000. out must address at least 8 writable bytes. Returns out.
// value == 0: writes out[0] = 0 only, preserving out[1..7].
// Otherwise writes out[0] = 1 and a little-endian uint32 at out[4..7];
// out[1..3] is always preserved. No pointer value is used in the calculation.
std::uint8_t* mix_valid32_inferred(std::uint64_t value, std::uint8_t* out,
                                 std::uint64_t seed) noexcept;

// RVA 0xCA80. Reads exactly length bytes; embedded NUL does not terminate it.
// Bytes >= 0x80 contribute their SIGNED int8 value. Arithmetic wraps mod 2^32.
// length == 0 returns 0 without reading data (data may then be null).
std::uint32_t hash131_signed_bytes_inferred(const std::uint8_t* data,
                                          std::uint64_t length) noexcept;

// RVA 0xACEF8. Eight-round polynomial multiplication with 0x1B reduction.
std::uint8_t gf256_multiply_inferred(std::uint8_t a, std::uint8_t b) noexcept;

}  // namespace neptune::recovered
