#pragma once
#include "geometry_body_stage.hpp"
namespace neptune::business_read_cycle::geometry {
Link* pair_expiry_entry(Table&,PairKey,const Memory&); //22020:56-byte node
Link* removed_pair_entry(Table&,PairKey,const Memory&); //22600:32-byte node; allocates before lookup
struct InstanceTables {
    Table& body_requests;
    Table& body_shapes;
    Table& shape_requests;
    Table& cached_bodies;
    Table& cached_shapes;
    Table& pending_bodies;
    Table& pair_expiry;
    Table& removed_pairs;
};
//2AC94..2B27D /2E7D1..2ED99. Mutates body translation only after valid full
//reads, compares existing poses, scales instance matrices and queues removals.
void prepare_geometry_instances(InstanceTables,bool dynamic,bool shifted,
    const std::array<float,3>& origin,float x,float y,float radius_squared,
    std::uint64_t now,std::uint32_t& random_seed,const Memory&);
}
