#pragma once
#include "../frame_reads/frame_reads.hpp"
#include <array>
#include <cstdint>
namespace neptune::business_read_cycle {
struct MotionRecord {
    std::int64_t timestamp;
    std::array<float,3> position;
    std::uint32_t retained;
};
struct MotionHistory {
    std::uint64_t identity;
    std::int64_t first_timestamp,last_timestamp;
    std::uint32_t retained_18;
    std::array<float,3> initial_position,velocity;
    std::array<std::uint8_t,512> valid;
    std::uint32_t retained_234;
    std::array<MotionRecord,512> records;
};
static_assert(sizeof(MotionRecord)==24 && offsetof(MotionRecord,position)==8);
static_assert(sizeof(MotionHistory)==0x3238 && offsetof(MotionHistory,initial_position)==0x1c && offsetof(MotionHistory,velocity)==0x28 && offsetof(MotionHistory,valid)==0x34 && offsetof(MotionHistory,records)==0x238);
// Complete 3ED4. Independent original owners at 28A9C0 (selected actor) and
// 287780 (aim target) use this same layout. It does not erase stale records or
// padding, and clearing identity alone intentionally retains the velocity.
void update_motion(MotionHistory&,std::uint64_t identity,std::int64_t timestamp,const std::array<float,3>& position);
// [56AE4,56B1E), called only after select_actor succeeded. Timestamp conversion
// is the original CVTTSS2SI r8,xmm1 (64 bits), not the decompiler's uint32 cast.
void update_selected_motion(MotionHistory&,const frame_reads::State&);
}
