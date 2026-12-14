#pragma once
#include "geometry_mesh_reads.hpp"
#include "geometry_registration.hpp"
namespace neptune::business_read_cycle::geometry {
bool valid_mesh_indices16(const std::uint16_t*,std::uint32_t count,std::uint32_t maximum); //235A8
bool valid_mesh_indices32(const std::uint32_t*,std::uint32_t count,std::uint32_t maximum); //2360C
std::uint32_t geometry_index_signature(const std::uint16_t*,std::uint16_t count); //23524
const TransferPayload* find_geometry_transfer(const Table&,std::uint32_t key,const std::uint16_t*); //329C8/32A54
struct MeshHeap {Memory memory;void*(*resize)(void*,void*,std::size_t);}; //B4E5C
struct MeshValidationTables {
    Table& pending_shapes;
    Table& invalid_shapes;
    Table& shape_expiry;
    Table& cached_shapes;
    Table& cached_meshes;
    const Table& transfers; //dynamic2A4BA0,static2A4C60
};
//2B9D4..2BD63 /2F4F3..2F882. Includes actual transfer lookup; no success stub.
void validate_geometry_mesh_payloads(MeshValidationTables,std::uint64_t now,
                                     const Memory& nodes,const MeshHeap&);
}
