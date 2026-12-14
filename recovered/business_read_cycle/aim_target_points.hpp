#pragma once
#include "business_read_cycle.hpp"
namespace neptune::business_read_cycle {
using AimVector=std::array<float,3>;
struct AimPlane {AimVector origin,first,second,normal;};
static_assert(sizeof(AimPlane)==48);
AimVector bone_world_point(const Actor&,std::uint32_t); //366C8
void construct_ring_plane(AimPlane&,const AimVector&,const AimVector*,std::int32_t); //3DFB8
bool select_visible_bone(const Actor&,AimVector&,std::uint32_t&); //4272C
bool select_visible_ring(const Actor&,AimVector&); //430A0
}
