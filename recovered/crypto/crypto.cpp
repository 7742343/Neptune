#include "crypto.hpp"
#include "tables.hpp"
#include "../native_primitives/primitives.hpp"
#include <cstring>
#include <vector>

namespace neptune::recovered::crypto {
namespace {
byte mul(byte a, byte b) noexcept { return gf256_multiply_inferred(a, b); }
void xor_key(byte* s, const byte* k) noexcept {
    for (int i = 0; i < 16; ++i) s[i] ^= k[i];
}
void substitute(byte* s, const byte* table) noexcept {
    for (int i = 0; i < 16; ++i) s[i] = table[s[i]];
}
void shift_rows(byte* s, bool inverse) noexcept {
    byte before[16];
    std::memcpy(before, s, 16);
    for (int row = 1; row < 4; ++row)
        for (int col = 0; col < 4; ++col)
            s[4 * col + row] = before[4 * ((col + (inverse ? 4 - row : row)) % 4) + row];
}
void encrypt_block(byte* s, const byte* expanded) noexcept {
    xor_key(s, expanded);
    for (int round = 1; round < 10; ++round) aes_encrypt_round(s, expanded + 16 * round);
    substitute(s, tables::sbox);
    shift_rows(s, false);
    xor_key(s, expanded + 160);
}
void decrypt_block(byte* s, const byte* expanded) noexcept {
    xor_key(s, expanded + 160);
    shift_rows(s, true);
    substitute(s, tables::inverse_sbox);
    for (int round = 9; round > 0; --round) aes_decrypt_round(s, expanded + 16 * round);
    xor_key(s, expanded);
}
std::uint32_t ror(std::uint32_t value, unsigned n) noexcept {
    return (value >> n) | (value << (32 - n));
}
}

void aes128_expand_key(const byte* key, byte* out) noexcept {
    std::memcpy(out, key, 16);
    for (int word = 4; word < 44; ++word) {
        byte* current = out + 4 * word;
        std::memcpy(current, current - 4, 4);
        if ((word & 3) == 0) {
            const byte first = current[0];
            current[0] = tables::sbox[current[1]];
            current[1] = tables::sbox[current[2]];
            current[2] = tables::sbox[current[3]];
            current[3] = tables::sbox[first];
            current[0] ^= tables::rcon[word / 4];
        }
        for (int j = 0; j < 4; ++j) current[j] ^= current[j - 16];
    }
}

void aes_mix_columns(byte* s) noexcept {
    for (int i = 0; i < 16; i += 4) {
        const byte a = s[i], b = s[i+1], c = s[i+2], d = s[i+3];
        s[i]   = mul(2,a) ^ mul(3,b) ^ c ^ d;
        s[i+1] = a ^ mul(2,b) ^ mul(3,c) ^ d;
        s[i+2] = a ^ b ^ mul(2,c) ^ mul(3,d);
        s[i+3] = mul(3,a) ^ b ^ c ^ mul(2,d);
    }
}
void aes_inverse_mix_columns(byte* s) noexcept {
    for (int i = 0; i < 16; i += 4) {
        const byte a = s[i], b = s[i+1], c = s[i+2], d = s[i+3];
        s[i]   = mul(14,a) ^ mul(11,b) ^ mul(13,c) ^ mul(9,d);
        s[i+1] = mul(9,a) ^ mul(14,b) ^ mul(11,c) ^ mul(13,d);
        s[i+2] = mul(13,a) ^ mul(9,b) ^ mul(14,c) ^ mul(11,d);
        s[i+3] = mul(11,a) ^ mul(13,b) ^ mul(9,c) ^ mul(14,d);
    }
}
void aes_encrypt_round(byte* s, const byte* key) noexcept {
    substitute(s, tables::sbox);
    shift_rows(s, false);
    aes_mix_columns(s);
    xor_key(s, key);
}
void aes_decrypt_round(byte* s, const byte* key) noexcept {
    xor_key(s, key);
    aes_inverse_mix_columns(s);
    shift_rows(s, true);
    substitute(s, tables::inverse_sbox);
}

std::int32_t aes128_cbc_encrypt_envelope(const byte* input, std::int32_t length,
                                       const byte* key, const byte* iv, byte* output) {
    const std::int32_t pad = 16 - length % 16;
    const std::int32_t padded_size = length + pad;
    std::vector<byte> padded(static_cast<std::size_t>(padded_size), static_cast<byte>(pad));
    if (length) std::memcpy(padded.data(), input, static_cast<std::size_t>(length));
    byte expanded[176];
    aes128_expand_key(key, expanded);
    std::memcpy(output, iv, 16);
    for (std::int32_t offset = 0; offset < padded_size; offset += 16) {
        byte* block = output + 16 + offset;
        const byte* previous = offset == 0 ? iv : block - 16;
        for (int j = 0; j < 16; ++j) block[j] = padded[static_cast<std::size_t>(offset+j)] ^ previous[j];
        encrypt_block(block, expanded);
    }
    return padded_size + 16;
}
std::int32_t aes128_cbc_decrypt_envelope(const byte* input, std::int32_t length,
                                       const byte* key, byte* output) noexcept {
    if (length < 32 || length % 16 != 0) return -1;
    byte expanded[176];
    aes128_expand_key(key, expanded);
    for (std::int32_t offset = 0; offset < length - 16; offset += 16) {
        byte state[16];
        std::memcpy(state, input + offset + 16, 16);
        decrypt_block(state, expanded);
        for (int j = 0; j < 16; ++j) output[offset+j] = state[j] ^ input[offset+j];
    }
    const byte pad = output[length - 17];
    return pad >= 1 && pad <= 16 ? length - 16 - pad : -1;
}

void sha256_compress(std::uint32_t* state, const byte* input) noexcept {
    std::uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        const byte* p = input + 4*i;
        w[i] = (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
               (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
    }
    for (int i = 16; i < 64; ++i) {
        const auto a = w[i-15], b = w[i-2];
        w[i] = w[i-16] + (ror(a,7) ^ ror(a,18) ^ (a>>3)) + w[i-7] +
               (ror(b,17) ^ ror(b,19) ^ (b>>10));
    }
    auto a = state[0], b = state[1], c = state[2], d = state[3];
    auto e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; ++i) {
        const auto t1 = h + (ror(e,6) ^ ror(e,11) ^ ror(e,25)) +
                        ((e & f) ^ (~e & g)) + tables::sha256_k[i] + w[i];
        const auto t2 = (ror(a,2) ^ ror(a,13) ^ ror(a,22)) +
                        ((a & b) ^ (a & c) ^ (b & c));
        h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
    state[4]+=e; state[5]+=f; state[6]+=g; state[7]+=h;
}
}
