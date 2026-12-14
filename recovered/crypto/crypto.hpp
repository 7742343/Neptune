#pragma once
#include <cstdint>

// Reconstructed declarations, not recovered author names. See contract.json.
namespace neptune::recovered::crypto {
using byte = std::uint8_t;

// Buffers must be valid, sufficiently sized, and non-overlapping.
void aes128_expand_key(const byte* key16, byte* expanded176) noexcept; // RVA 0xAD07C
void aes_mix_columns(byte* state16) noexcept;                        // RVA 0xAD3C0
void aes_inverse_mix_columns(byte* state16) noexcept;                // RVA 0xACF4C
void aes_encrypt_round(byte* state16, const byte* key16) noexcept;    // RVA 0xAC9CC
void aes_decrypt_round(byte* state16, const byte* key16) noexcept;    // RVA 0xAC930

// RVA 0xAC72C: IV || AES-128-CBC(PKCS#7-padded input).
// Precondition: 0 <= length <= INT32_MAX-32; allocation succeeds.
// output capacity: 16 + 16 * (length / 16 + 1). Returns bytes written.
std::int32_t aes128_cbc_encrypt_envelope(const byte* input, std::int32_t length,
                                       const byte* key16, const byte* iv16,
                                       byte* output);

// RVA 0xAC520. Returns plaintext length or -1. Accepts only lengths >=32,
// divisible by 16. Input starts with a 16-byte IV. Valid-length inputs write
// length-16 bytes even if padding fails. Output capacity must be length-16.
// IMPORTANT: faithfully preserves the sample's LAST-BYTE-ONLY padding check;
// this is not a hardened or generally recommended cryptographic API.
std::int32_t aes128_cbc_decrypt_envelope(const byte* input, std::int32_t length,
                                       const byte* key16, byte* output) noexcept;

// RVA 0xAD79C. Updates eight uint32 state words with ONE 64-byte block.
// Does not initialize state, pad a message, or return a complete digest.
void sha256_compress(std::uint32_t* state8, const byte* block64) noexcept;
}
