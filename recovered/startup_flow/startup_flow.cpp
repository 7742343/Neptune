#include "startup_flow.hpp"

#include <cstddef>

namespace neptune::recovered {
namespace {

constexpr std::int32_t sign_extend16(std::uint16_t bits) noexcept {
    return bits < 0x8000U ? static_cast<std::int32_t>(bits)
                          : static_cast<std::int32_t>(bits) - 65536;
}

void store_u32_le(std::uint8_t* out, std::uint32_t value) noexcept {
    for (unsigned int index = 0; index != 4U; ++index) {
        out[index] = static_cast<std::uint8_t>(value >> (index * 8U));
    }
}

void store_u64_le(std::uint8_t* out, std::uint64_t value) noexcept {
    for (unsigned int index = 0; index != 8U; ++index) {
        out[index] = static_cast<std::uint8_t>(value >> (index * 8U));
    }
}

std::uint32_t load_u32_le(const std::uint8_t* bytes) noexcept {
    std::uint32_t result = 0;
    for (unsigned int index = 0; index != 4U; ++index) {
        result |= static_cast<std::uint32_t>(bytes[index]) << (index * 8U);
    }
    return result;
}

std::uint64_t load_u64_le(const std::uint8_t* bytes) noexcept {
    std::uint64_t result = 0;
    for (unsigned int index = 0; index != 8U; ++index) {
        result |= static_cast<std::uint64_t>(bytes[index]) << (index * 8U);
    }
    return result;
}

}  // namespace

std::uint16_t clamp_index_bits_inferred(std::uint16_t index_bits,
                                      std::uint16_t count_bits) noexcept {
    const auto original = sign_extend16(index_bits);
    const auto limit_bits = static_cast<std::uint16_t>(
        static_cast<std::uint32_t>(count_bits) - UINT32_C(1));
    const auto limit = sign_extend16(limit_bits);
    auto result = original > limit ? limit_bits : index_bits;
    if (original < 0) {
        result = 0;
    }
    return result;
}

void migrate_radar_v1_to_v2_before_store_inferred(const RadarV1Bytes& old_data,
                                                RadarV2Bytes& out) noexcept {
    out[0] = old_data[0];
    for (std::size_t index = 0; index != 16U; ++index) {
        out[1U + index] = old_data[1U + index];
    }
    out[16] = 0;
    for (std::size_t index = 0; index != 6U; ++index) {
        out[32U + index] = old_data[17U + index];
    }
    out[37] = 0;
}

void terminate_radar_v2_strings_inferred(RadarV2Bytes& out) noexcept {
    out[31] = 0;
    out[37] = 0;
}

ProcessRecordBytes encode_process_record_inferred(std::uint32_t pid,
                                                  std::uint32_t name_hash,
                                                  std::uint64_t time_token) noexcept {
    ProcessRecordBytes result{};
    store_u32_le(result.data(), pid);
    store_u32_le(result.data() + 4U, name_hash);
    store_u64_le(result.data() + 8U, time_token);
    return result;
}

bool process_token_matches_inferred(std::uint64_t recorded_token,
                                    std::uint64_t current_token) noexcept {
    const std::uint64_t delta = current_token - recorded_token;
    std::uint64_t candidate = UINT64_C(0) - delta;
    if ((candidate >> 63U) != 0U) {
        candidate = delta;  // CMOVS after NEG, not an overflowing signed abs().
    }
    return (candidate >> 63U) != 0U || candidate <= UINT64_C(1);
}

bool process_entry_matches_inferred(std::uint32_t expected_pid,
                                    std::uint32_t expected_name_hash,
                                    std::uint32_t actual_pid,
                                    const std::uint16_t* actual_name) noexcept {
    if (actual_pid != expected_pid) {
        return false;
    }
    if (expected_name_hash == 0U) {
        return true;
    }
    if (actual_name[0] == 0U) {
        return false;
    }
    std::uint32_t hash = 0;
    for (const std::uint16_t* unit = actual_name; *unit != 0U; ++unit) {
        hash = hash * UINT32_C(131) + static_cast<std::uint32_t>(*unit);
    }
    return hash == expected_name_hash;
}

bool process_record_matches_entry_inferred(const ProcessRecordBytes& record,
                                           std::uint64_t current_token,
                                           std::uint32_t actual_pid,
                                           const std::uint16_t* actual_name) noexcept {
    const auto recorded_token = load_u64_le(record.data() + 8U);
    return process_token_matches_inferred(recorded_token, current_token)
        && process_entry_matches_inferred(load_u32_le(record.data()),
                                          load_u32_le(record.data() + 4U),
                                          actual_pid, actual_name);
}

}  // namespace neptune::recovered
