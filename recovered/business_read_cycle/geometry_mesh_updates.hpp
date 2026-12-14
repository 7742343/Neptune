#pragma once
#include "geometry_mesh_build.hpp"
namespace neptune::business_read_cycle::geometry {
struct alignas(8) MeshUpdate {std::array<std::uint8_t,200> bytes;};
struct MeshUpdates {MeshUpdate *begin,*end,*capacity;};
static_assert(sizeof(MeshUpdate)==200 && sizeof(MeshUpdates)==24);
//20310 /20738 /25B68: preserves capacity growth, large allocation alignment,
//and copy-before-relocation for an appended record that aliases the vector.
void append_mesh_update(MeshUpdates&,const MeshUpdate&,const Memory&);
enum class MeshUpdateDisposition {deferred,unchanged,queued};
//Existing-mesh branches2BE78..2C237 /2F997..2FD56. Payload ownership is either
//released or transferred to the deferred queue; cache keys are deduplicated.
MeshUpdateDisposition schedule_mesh_update(Mesh&,Shape&,std::uint32_t type,
    std::uint64_t key,std::uint64_t now,Table& scheduled,MeshUpdates&,
    const Memory& nodes,const Memory& payloads);
}
