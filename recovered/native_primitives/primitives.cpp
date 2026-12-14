#include "primitives.hpp"

namespace neptune::recovered {
namespace {

constexpr std::uint32_t rotate_left32(std::uint32_t value,
                                      unsigned int shift) noexcept {
    shift &= 31U;
    return shift == 0U ? value : (value << shift) | (value >> (32U - shift));
}

void store_u32_le(std::uint8_t* out, std::uint32_t value) noexcept {
    out[0] = static_cast<std::uint8_t>(value);
    out[1] = static_cast<std::uint8_t>(value >> 8U);
    out[2] = static_cast<std::uint8_t>(value >> 16U);
    out[3] = static_cast<std::uint8_t>(value >> 24U);
}

}  // namespace

std::uint8_t* mix_valid32_inferred(std::uint64_t value, std::uint8_t* out,
                                 std::uint64_t seed) noexcept {
    if (value == 0U) {
        out[0] = 0;
        return out;
    }

    const auto low = static_cast<std::uint32_t>(value);
    const auto high = static_cast<std::uint32_t>(value >> 32U);
    const auto seed_low = static_cast<std::uint32_t>(seed);
    const auto seed_high = static_cast<std::uint32_t>(seed >> 32U);
    std::uint32_t state = rotate_left32(high, 5U) + (seed_high ^ low);
    for (unsigned int round = 0; round != 4U; ++round) {
        state = (rotate_left32(state, 7U) ^ state) + ((seed_high << round) ^ low);
        state = (rotate_left32(state, 13U) ^ state)
              + (rotate_left32(seed_high, round + 1U) ^ high);
    }
    store_u32_le(out + 4, state ^ seed_low);
    out[0] = 1;
    return out;
}

std::uint32_t hash131_signed_bytes_inferred(const std::uint8_t* data,
                                          std::uint64_t length) noexcept {
    std::uint32_t hash = 0;
    for (std::uint64_t index = 0; index != length; ++index) {
        const std::uint8_t byte = data[index];
        const std::int32_t signed_byte = byte < 0x80U
            ? static_cast<std::int32_t>(byte)
            : static_cast<std::int32_t>(byte) - 256;
        hash = hash * UINT32_C(131) + static_cast<std::uint32_t>(signed_byte);
    }
    return hash;
}

std::uint8_t gf256_multiply_inferred(std::uint8_t a, std::uint8_t b) noexcept {
    std::uint8_t product = 0;
    for (unsigned int round = 0; round != 8U; ++round) {
        if ((b & 1U) != 0U) {
            product = static_cast<std::uint8_t>(product ^ a);
        }
        const bool high_bit = (a & 0x80U) != 0U;
        a = static_cast<std::uint8_t>(static_cast<unsigned int>(a) << 1U);
        if (high_bit) {
            a = static_cast<std::uint8_t>(a ^ 0x1BU);
        }
        b = static_cast<std::uint8_t>(b >> 1U);
    }
    return product;
}

}  // namespace neptune::recovered
