#pragma once

#include <array>
#include <cstdint>

// Reconstructed from the captured Neptune1111D native code, not original author
// source. Inferred names and factored interfaces are deliberate. This module
// does not connect the five unresolved protected edges in startup RVA 0xCB30.
namespace neptune::recovered {

using RadarV1Bytes = std::array<std::uint8_t, 23>;
using RadarV2Bytes = std::array<std::uint8_t, 38>;
using ProcessRecordBytes = std::array<std::uint8_t, 16>;

// Inline RVA [0xD6A5,0xD6D4), repeated at [0xD752,0xD781).
// index_bits is interpreted as signed int16; count-1 wraps in 16 bits and is
// then interpreted as signed int16. Negative ORIGINAL indices become zero.
// count==0 is NOT a conventional empty-range clamp: a nonnegative index yields
// 0xFFFF. The returned uint16 is the exact R8W stored by the native blocks.
std::uint16_t clamp_index_bits_inferred(std::uint16_t index_bits,
                                      std::uint16_t count_bits) noexcept;

// Inline RVA [0xE376,0xE3B7). Input and output must not overlap.
// old: enabled[0], address[1..16], port[17..22].
// out: enabled[0], address[1..31], port[32..37].
// Copies all 16 address bytes, then overwrites out[16] with NUL; copies the six
// port bytes, then overwrites out[37] with NUL. Preserves out[17..31] (15 bytes).
// This is the state passed to the registry writer at 0xE3C5, BEFORE the common
// finalization below. It deliberately performs no registry access.
void migrate_radar_v1_to_v2_before_store_inferred(const RadarV1Bytes& old_data,
                                                RadarV2Bytes& out) noexcept;

// Common inline postprocessing RVA [0xE3FE,0xE413), AFTER registry side effects.
// Sets out[31] and out[37] to NUL; preserves every other byte. Consequently a
// complete old-format migration preserves out[17..30] in final in-memory state.
void terminate_radar_v2_strings_inferred(RadarV2Bytes& out) noexcept;

// Observed producers: RVA [0xD971,0xD9D6), [0xFF0E,0xFF53).
// Returns exactly little-endian PID[0..3], name_hash[4..7], time_token[8..15].
// The caller supplies already-observed values: no PID/time/registry APIs here.
// Production name_hash uses ANSI signed-byte hash131 (RVA 0xCA80), already
// restored in ../native_primitives; it is NOT the consumer's UTF-16 hash.
ProcessRecordBytes encode_process_record_inferred(std::uint32_t pid,
                                                  std::uint32_t name_hash,
                                                  std::uint64_t time_token) noexcept;

// Arithmetic slice RVA [0xB2976,0xB298A) of helper 0xB2968. current_token is
// the supplied result of helper 0xB2734; the clock-reading API is not called.
// SUB and NEG wrap mod 2^64. Retains the original INT64_MIN-delta behavior:
// accepted modular deltas are 0, 1, UINT64_MAX, and 0x8000000000000000.
// This bool represents native AL only; native upper RAX bits are not a result.
bool process_token_matches_inferred(std::uint64_t recorded_token,
                                    std::uint64_t current_token) noexcept;

// Single-entry predicate from helper RVA [0xB51C4,0xB5286).
// actual_name is a readable NUL-terminated array of UNSIGNED UTF-16 code units.
// It need not be readable if the PID mismatches or expected_name_hash is zero:
// those paths return before accessing the name, just as the native code does.
// A zero expected hash is a wildcard for a matching PID; otherwise an empty
// name cannot match. Hashing is case-sensitive, h=h*131+unit modulo 2^32;
// no Unicode normalization, surrogate joining, or ANSI conversion is applied.
// Enumerating processes / managing a snapshot handle remains an API boundary.
bool process_entry_matches_inferred(std::uint32_t expected_pid,
                                    std::uint32_t expected_name_hash,
                                    std::uint32_t actual_pid,
                                    const std::uint16_t* actual_name) noexcept;

// Factored composition of the token check and one-entry check used in the
// 0xD951..0xD969 mute_process path (also used for old_version_process).
// This is not an original standalone function and not a snapshot enumerator.
bool process_record_matches_entry_inferred(const ProcessRecordBytes& record,
                                           std::uint64_t current_token,
                                           std::uint32_t actual_pid,
                                           const std::uint16_t* actual_name) noexcept;

}  // namespace neptune::recovered
