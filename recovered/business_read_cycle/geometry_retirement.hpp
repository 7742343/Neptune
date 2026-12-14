#pragma once
#include "geometry_cache.hpp"
namespace neptune::business_read_cycle::geometry {
struct RetiredMeshPayload {alignas(8) std::array<std::uint8_t,288> bytes;};
struct RetiredMeshPayloads {RetiredMeshPayload *begin,*end,*capacity;};
static_assert(sizeof(RetiredMeshPayload)==288);
void copy_geometry_refs(Table&,const Table&,const Memory&); //1FB9C, deep copy
void copy_mesh_payload(void*,const void*,const Memory&); //24174, deep copies refs
void move_mesh_payload(void*,void*,const Memory&); //24018, moves refs
void destroy_mesh_payload(void*,const Memory&); //24B08, nested refs only
Link* erase_mesh_entry(Table&,Mesh*,const Memory&); //2704C
//20920, including append copies and middle-insertion moves of existing elements.
RetiredMeshPayload* grow_retired_mesh_payloads(RetiredMeshPayloads&,std::size_t index,const void*,const Memory&);
void append_retired_mesh_payload(RetiredMeshPayloads&,const void*,const Memory&);
void clear_retired_mesh_payloads(RetiredMeshPayloads&,const Memory&);
}
