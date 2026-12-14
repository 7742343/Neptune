#pragma once
#include "../memory_batch/memory_batch.hpp"
#include <array>
#include <atomic>
#include <cstdint>
namespace neptune::peripheral_reads {
// Recovered E963C state. These are local read-buffer producers, not login or
// server authentication. Field names are inferred from their observed use.
struct State {
    std::uint8_t force,mode,layout,read_flag4,read_flagf0,read_flag00,read_flag05;
    float frame_interval;
    std::int64_t last,last_query;
    std::uint64_t source,pointer_source,buffer_counter,query_base;
    std::uint32_t query_offset,query_status;
    std::uint8_t due,buffer_scheduled,pointer_scheduled,query_scheduled,phase;
    std::array<std::uint8_t,0x100> buffers; // 5EAFD0..5EB0D0
    std::array<std::uint64_t,2> pointer_result; // 2E8E58/60
    std::uint32_t query_result; // 2859C0
    std::uint32_t buffer_bytes,pointer_bytes,query_bytes; // 5EB110/4/8
    // Application owner binds the one original 2E8203 used by producer and
    // render pacing. mode remains only standalone-component storage.
    const std::atomic<std::uint8_t>* canonical_mode=nullptr;
    // E963C and E9840 read the same original globals as the menu, devices
    // and target discovery. Production owns those values elsewhere; bind
    // them once and read at the original use sites, not a per-frame snapshot.
    const std::uint8_t* canonical_force=nullptr;       // 28DC93
    const std::uint8_t* canonical_layout=nullptr;      // 2E86C8
    const std::uint8_t* canonical_read_flag4=nullptr;  // 2E8204
    const std::uint8_t* canonical_read_flagf0=nullptr; // 2E81F0
    const std::uint8_t* canonical_read_flag00=nullptr; // 2E8200
    const std::uint64_t* canonical_query_base=nullptr; // 28F058
    const std::uint32_t* canonical_query_offset=nullptr; // 5EB364
    std::uint8_t mode_value() const noexcept {
        return canonical_mode?canonical_mode->load(std::memory_order_seq_cst):mode;
    }
    std::uint8_t force_value() const noexcept {return canonical_force?*canonical_force:force;}
    std::uint8_t layout_value() const noexcept {return canonical_layout?*canonical_layout:layout;}
    std::uint8_t read_flag4_value() const noexcept {return canonical_read_flag4?*canonical_read_flag4:read_flag4;}
    std::uint8_t read_flagf0_value() const noexcept {return canonical_read_flagf0?*canonical_read_flagf0:read_flagf0;}
    std::uint8_t read_flag00_value() const noexcept {return canonical_read_flag00?*canonical_read_flag00:read_flag00;}
    std::uint64_t query_base_value() const noexcept {return canonical_query_base?*canonical_query_base:query_base;}
    std::uint32_t query_offset_value() const noexcept {return canonical_query_offset?*canonical_query_offset:query_offset;}
};
// Returns the number of requests attempted, without modifying Batch::count.
// The real 54A28 caller assigns this result to its shared request count.
std::uint32_t prepare(State&,memory::Scatter*,std::int64_t now,const memory::System&);
// 5EAFD0..5EB090: three 64-byte samples; 5EB090..5EB0D0: temporary
// phase-1 read. The E9E80 stable-key buffer starts at 5EB0D0 and is NOT
// part of this 256-byte scatter output. Bind samples to interaction::Keys;
// retain a separate temporary block so phase-1 reads cannot overwrite stable.
struct Buffers {std::uint8_t* samples;std::uint8_t* temporary;};
inline Buffers buffers(State& s) noexcept{return {s.buffers.data(),s.buffers.data()+192};}
std::uint32_t prepare(State&,Buffers,memory::Scatter*,std::int64_t now,const memory::System&);
}
