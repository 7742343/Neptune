#pragma once
#include "geometry_pairs.hpp"
namespace neptune::business_read_cycle::geometry {
struct BodyRequest {Link link;std::uint64_t body,padding;std::array<std::uint8_t,128> data;};
static_assert(sizeof(BodyRequest)==160);
ShapeRequest* zero_shape_request(Table&,std::uint64_t,const Memory&); //211E8
BodyRequest* body_request_entry(Table&,std::uint64_t,const std::array<std::uint8_t,128>&,const Memory&); //2282C+1FB04
void reserve_body_requests(Table&,std::uint64_t,const Memory&); //31144+3107C
//2A9C5..2AA7F /2E50E..2E5C7: clear invalid shape references in place and
// enqueue each body that still owns at least one active shape.
void prepare_geometry_bodies(Table& body_requests,Table& body_shapes,Table& shape_requests,const Memory&);
//2AA92..2AC8A /2E5DA..2E7C7. Optional world-origin word is sampled around
//each112-byte body batch. Ten mismatches or any short origin read fail the
//stage; a short body read is retained for the following per-body validator.
bool read_geometry_bodies(const SourceReader&,const std::uint64_t& world_member,
                          Table& requests,std::array<float,3>& origin);
}
