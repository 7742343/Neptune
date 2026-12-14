#pragma once
#include "../memory_batch/memory_batch.hpp"
namespace neptune::business_read_cycle::geometry {
struct SourceRoots {
    std::array<std::uint64_t,2> address{}; //2A4A40/48
    std::uint32_t count=0; //2A4A60, interpreted signed; established producer domain0..2
};
// Aliases the real basic.world.backup and tasks.world.count producer fields.
// There is no second permanent root/count store in the application worker.
struct SourceRootsView {
    const std::array<std::uint64_t,2>& address;
    const std::uint32_t& count;
    SourceRootsView(const SourceRoots& value):address(value.address),count(value.count){}
    SourceRootsView(const std::array<std::uint64_t,2>& a,const std::uint32_t& n):address(a),count(n){}
};
struct SourceLists {
    std::array<std::uint64_t,2> address{}; //static2A4A68; dynamic2A4A80
    std::array<std::uint32_t,2> count{}; //static2A4A78; dynamic2A4A90
};
struct SourceReader {
    memory::Scatter& scatter;
    const memory::System& system;
    const std::uint16_t& option; //2A49C8, read after prepare
    const std::uint32_t& pid; //28F054, read after execute
};
// Original23428/2347C/234D0. Return the actual received count regardless of
// boolean API results; clear follows execute even for a failed/short request.
std::uint32_t read_geometry_block(const SourceReader&,std::uint64_t,std::uint32_t,void*);
std::int32_t prepare_geometry_indices16(const SourceReader&,std::uint64_t,std::uint32_t,void*,std::uint32_t*); //23404
std::int32_t prepare_geometry_indices32(const SourceReader&,std::uint64_t,std::uint32_t,void*,std::uint32_t*); //2340C
std::int32_t prepare_geometry_vertices(const SourceReader&,std::uint64_t,std::uint32_t,void*,std::uint32_t*); //23418
// Original2DB60..2DC42 and2A050..2A142. The signed offset is intentional.
// Failed sources clear only their address; previous count words remain intact.
std::uint32_t query_geometry_sources(const SourceReader&,const SourceRoots&,
                                    std::int32_t root_offset,bool dynamic,SourceLists&);
std::uint32_t query_geometry_sources(const SourceReader&,SourceRootsView,
                                    std::int32_t root_offset,bool dynamic,SourceLists&);
}
