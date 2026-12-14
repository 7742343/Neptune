#pragma once
#include "../frame_reads/frame_reads.hpp"
namespace neptune::frame_followup {
struct State {
    std::uint8_t status_due; // 2A549C
    std::int64_t status_last; // 2A7960
    std::uint32_t status_scalar; // 2A6538
    std::array<std::uint32_t,2> status_position; // 2A653C/40
    std::array<std::uint8_t,0x28> entity_data; // 2A6508..2A6530
};
void prepare_status(frame_reads::State&,State&,const frame_reads::Reader&); // 697A4
void prepare_entity(frame_reads::State&,State&,const frame_reads::Reader&); // 695F4
void consume_status(frame_reads::State&,State&); // 69890
void consume_entity(frame_reads::State&,State&); // 6967C
}
