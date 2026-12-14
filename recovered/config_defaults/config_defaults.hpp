#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace neptune::config {
// Field identity is the original RVA; semantic names remain in the descriptor
// index. These are recreated data objects, never addresses into an old EXE.
struct Storage {
    std::array<std::uint8_t, 0x2a1> values;  // original [2A60E0,2A6381)
    std::array<std::uint8_t, 0x1c> sharing; // original [29F860,29F87C)
    // The application binds the actual position-sharing owner before any
    // configuration initialization. The array remains for isolated callers.
    std::uint8_t* sharing_source=nullptr;
    std::uint8_t* sharing_data() noexcept {return sharing_source?sharing_source:sharing.data();}
    const std::uint8_t* sharing_data() const noexcept {return sharing_source?sharing_source:sharing.data();}
    std::uint8_t* at(std::uint32_t rva);
    template<std::size_t N> void put(std::uint32_t rva, std::uint64_t value) {
        static_assert(N == 1 || N == 2 || N == 4 || N == 8);
        auto* p=at(rva);
        for(std::size_t i=0;i<N;++i) p[i]=static_cast<std::uint8_t>(value>>(i*8));
    }
};
using PaletteRead = std::uint32_t (*)(void*, std::int32_t);
struct Inputs {
    float scale_78;      // original 2E8E78
    float font_size_84;  // original 2E8E84
    float font_size_8c;  // original 2E8E8C
    void* palette_context;
    PaletteRead read_palette;
};
// Returned uint32 is the incidental original EAX at the two non-void
// reconstruction boundaries. Native callers do not consume it.
std::uint32_t reset_advanced(Storage&, const Inputs&);
void reset_ar(Storage&, const Inputs&);
std::uint32_t reset_esp(Storage&, const Inputs&);
void reset_items(Storage&, const Inputs&);
} // namespace neptune::config
