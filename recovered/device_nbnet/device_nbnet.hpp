#pragma once
#include "../device_kmnet/device_kmnet.hpp"
#include "../crypto/crypto.hpp"
#include <array>
namespace neptune::devices::nbnet {
struct State {std::array<std::uint8_t,16> key{};std::array<std::uint8_t,7> command{};};
struct Sender {
    Transport& transport;Exchange& exchange;const Counter& clock;
    const std::array<std::uint8_t,16>& iv; // original 28EFE0, supplied by startup
    decltype(&::sendto) send=&::sendto;
};
struct ParseScratch {std::array<std::uint8_t,136> plaintext;};
// 8344 uses an UNSIGNED comparison after the decrypt return. A negative decrypt
// result is not itself rejected; original first-byte matching is retained.
// Invalid envelope sizes leave original stack scratch indeterminate. Tests can
// supply that incoming scratch explicitly; no universal result is claimed then.
// Caller ensures the decrypted write fits the original 136-byte local buffer.
std::int32_t parse_reply(const State&,const std::uint8_t*,std::int32_t,ParseScratch&); // 8344
std::int32_t check(State&,Transport&,Exchange&,const Counter&,std::uint8_t wait,const DatagramApi& = {}); // 92BC
std::int32_t transmit(State&,const Sender&); // 93FC
// Original credential field is terminated within 8 characters. Bytes after its
// terminator up to byte 7 are NOT cleared; bytes 8..15 become ASCII zeroes.
std::int32_t initialize(State&,const char*,const Sender&); // 92C8
std::int32_t left(State&,std::uint8_t,const Sender&); // 9310
std::int32_t lock_left(State&,std::uint8_t,const Sender&); // 933C
std::int32_t move(State&,std::uint16_t,std::uint16_t,const Sender&); // 935C
std::int32_t right(State&,std::uint8_t,const Sender&); // 9380
std::int32_t wheel(State&,std::uint16_t,const Sender&); // 93AC
}
