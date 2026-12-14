#pragma once
#include "../business_frame/business_frame.hpp"
#include "../frame_results/frame_results.hpp"
#include "../pointer_transform/pointer_transform.hpp"
#include <array>
#include <cstdint>

namespace neptune::business_read_cycle {
// Only the data absent from existing FrameEntry is owned here. The fields
// requested_object/category_readable/request_phase/request_valid/pending and
// previous_object/ready_snapshot remain live references to FrameEntry.
struct ObjectState {
    std::array<std::uint8_t,0x160> requested_prefix; //2A4D30..2A4E90
    std::array<std::uint8_t,0x44e> requested_suffix; //2A4E92..2A52E0
    std::array<std::uint8_t,0x167> previous_config; //2A6559..2A66C0
    std::array<std::uint8_t,0xa2> current_results; //2A66C1..2A6763
    std::uint8_t selector_option; //2A6134
    std::uint64_t decoder_available; //2A6940
    std::uint8_t requested_ready_byte; //2A4D28; retained source byte of publication block
    std::array<std::uint8_t,3> requested_padding; //2A4D2D..2A4D30
    std::uint8_t request_retries; //2A7A94
    const std::uint8_t* selector_option_source=nullptr;
    std::uint8_t selector_option_value() const noexcept{return selector_option_source?*selector_option_source:selector_option;}
};
// Exact inline regions of54A28, excluding the adjacent visitor/table calls.
void object_prepare_first(business::FrameEntry&,ObjectState&,const frame_reads::Reader&); //54CE1..54FF0
void object_consume_first(business::FrameEntry&,ObjectState&,const pointer_transform::Program&); //55130..55496
void object_prepare_second(business::FrameEntry&,ObjectState&,const frame_reads::Reader&); //554B9..5564D
void object_consume_second(business::FrameEntry&,ObjectState&,const frame_results::Outputs&); //55695..55929
// The production overloads share the exact algorithm, but address canonical
// globals through references rather than copying between independent states.
void object_prepare_first(business::FrameEntryView,ObjectState&,const frame_reads::Reader&);
void object_consume_first(business::FrameEntryView,ObjectState&,const pointer_transform::Program&);
void object_prepare_second(business::FrameEntryView,ObjectState&,const frame_reads::Reader&);
void object_consume_second(business::FrameEntryView,ObjectState&,const frame_results::Outputs&);
}
