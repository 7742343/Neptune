#pragma once
#include "geometry_sources.hpp"
#include "geometry_cache.hpp"
namespace neptune::business_read_cycle::geometry {
void clear_mesh_read_keys(Table&,const Memory&); //27BB4,24-byte key set
struct MeshHeaderTables {
    Table& requests;
    Table& cached_shapes;
    Table& cached_meshes;
    Table& pending_shapes;
    Table& read_keys;
};
//2B287..2B57A /2EDA3..2F099. Reuses the cache according to original
//adaptive delays; deduplicates mesh addresses, reads96/136-byte headers.
std::uint64_t read_geometry_mesh_headers(MeshHeaderTables,const SourceReader&,
                                        std::uint64_t now,const Memory&);
Link* erase_shape_entry(Table&,Shape*,const Memory&); //26E50+24AA4
//2B58D..2B9CA /2F0AC..2F4E9. Validate headers and allocate/read mesh
//payloads. The original heap allocation boundary is distinct from CRT nodes.
void read_geometry_mesh_payloads(Table& pending_shapes,Table& invalid_shapes,
    const SourceReader&,const Memory& nodes,const Memory& payloads);
}
