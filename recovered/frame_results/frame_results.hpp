#pragma once
#include "../frame_reads/frame_reads.hpp"

namespace neptune::frame_results {
using State=frame_reads::State;
// Outputs shared with the later business/render consumers. Bit-preserving
// storage is intentional: invalid/short reads retain previous values.
struct Outputs {
    std::uint64_t stamp; // 2876C0
    std::array<std::uint8_t,12> position,rotation; // 2876E0/F0
    std::uint32_t field_of_view; // 209020
    std::uint8_t detail_enabled; // 28769D
    std::uint64_t detail_object; // 2A64C0
};
void world(State&,Outputs&); // 7497C
void camera(State&,Outputs&); // 48548
void status(State&,Outputs&); // 69864
void entity(State&,Outputs&); // 6963C
void detail(State&,Outputs&); // 6A4D0
void controls(State&,Outputs&); // 74568
void primary(State&,Outputs&); // 49E94
void secondary(State&,Outputs&); // 499C4
void selection(State&,Outputs&); // 49BE0
void chains(State&,Outputs&); // 4A468
}
