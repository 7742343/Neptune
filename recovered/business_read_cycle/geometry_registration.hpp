#pragma once
#include "geometry_shutdown.hpp"
namespace neptune::business_read_cycle::geometry {
// Original23DDC writes pointer/count only. The final word is ABI padding,
// copied by22238/22A44 but not initialized by23DDC.
struct TransferPayload {void* data;std::uint32_t count,padding;};
static_assert(sizeof(TransferPayload)==16);
std::pair<TransferGroup*,bool> transfer_group(Table&,std::uint32_t,const Memory&); //21E38
std::pair<TransferChunk*,bool> transfer_chunk(Table&,std::uint32_t,const TransferPayload&,
                                           bool eager,const Memory&); //22238/22A44
void expand_transfer_indices(TransferPayload&,const std::uint16_t*,std::uint16_t,const Memory&); //23DDC
// Original3126C. Both registries must have their original2371C construction.
// Fixed shipped data, native C++ insertion, no original executable/runtime.
void register_geometry_indices(std::array<Table,2>&,const Memory&);
}
