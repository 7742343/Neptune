#pragma once
#include "geometry_cache.hpp"
namespace neptune::business_read_cycle::geometry {
//23E48 moves the nested body-reference table; it is not a shallow memcpy or
//a deep copy. Source and destination point at the payload (Shape+32).
void move_shape_payload(void* destination,void* source,const Memory&);
void destroy_shape_payload(void*,const Memory&); //24AA4, nested refs only
std::pair<Shape*,bool> insert_published_shape(Table&,std::uint64_t key,void* payload,const Memory&); //22C64
//2C59C..2C60D /300BB..3012C. Existing shapes remain pending for later updates.
void publish_pending_geometry_shapes(Table& pending,Table& published,const Memory&);
}
