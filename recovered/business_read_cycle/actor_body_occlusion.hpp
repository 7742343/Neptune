#pragma once
#include "actor_body_samples.hpp"
namespace neptune::business_read_cycle {
using ActorBodyPolygons=std::array<BodyPolygon,16>; //0x1840 original stack owner
// Complete3ED60; consumes the original actor ring/joints and live geometry.
void build_actor_body_polygons(const Actor&,float screen_size,const BodyVector& observer,ActorBodyPolygons&,const BodyVector& translation,ActorVisibilityContext&);
}
