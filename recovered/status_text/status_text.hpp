#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace neptune::status_text {
using CodeUnit = std::uint16_t;
struct State {
    std::array<CodeUnit, 256> buffer;       // original RVA 0x2E87E8
    const CodeUnit* const* selected_table; // 0x2E89E8
    std::uint32_t source_tag;              // 0x2E89F0
    std::uint64_t first_line_bytes;        // 0x2E8E00, including two extra bytes
    std::uint8_t update_pending;           // 0x2E8201
};
struct Inputs {
    std::int32_t language;                 // 0x28EFF4, signed table index
    std::uint32_t source_tag;              // 0x28F018, meaning not inferred
};
struct Lock {
    void* context;
    void (*enter)(void*);
    void (*leave)(void*);
};

// Original 0xAB010. Caller supplies readable, nonoverlapping code units.
void assign(State&, const CodeUnit* text, std::uint64_t length);
// Original 0xAAF2C. Table index must be valid, as in the original caller.
// Inputs are read AFTER enter returns; a null selected string changes no state.
void publish(State&, const CodeUnit* const* table, const Inputs&, const Lock&);
} // namespace neptune::status_text
