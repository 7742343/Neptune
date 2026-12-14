#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace neptune::business_read_cycle::trajectory {
// The first 0x5c bytes are copied from the current frame's launch record.
// Keep their original byte layout; simulation and drawing share these slots.
struct Request {std::array<std::uint8_t,0x5c> bytes;};
struct Slot {
    Request request;
    std::array<std::uint8_t,0x19c8> computed;
    std::uint8_t initialized,active; //+1A24/+1A25
    std::array<std::uint8_t,2> padding;
};
static_assert(sizeof(Slot)==0x1a28);
static_assert(offsetof(Slot,initialized)==0x1a24);
struct Slots {std::array<Slot,4> entries;}; //2D23E0..2D8C80
void clear(Slots&) noexcept; //74C38, only the two flag bytes in each slot
bool any(const Slots&) noexcept; //74C58, first nonzero active byte
void enqueue(Slots&,const Request&) noexcept; //74DD4
}
