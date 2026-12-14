#pragma once
#include "geometry_pairs.hpp"
namespace neptune::business_read_cycle::geometry {
Link* shape_expiry_entry(Table&,std::uint64_t,const Memory&); //21A28
Link* invalid_shape_entry(Table&,std::uint64_t,const Memory&); //22420
bool valid_geometry_scale(const void*); //32C98:3 bounded scalars +identity quaternion
bool valid_geometry_pose(const void*); //32CFC:7 bounded scalars, not unit normalization
void read_geometry_shapes(const SourceReader&,Table& requests); //2A5BB..2A620 /2E104..2E169
struct ShapeValidation {
    Table& requests;
    Table& shape_expiry;
    Table& invalid_shapes;
    Table& cached_shapes;
    std::uint64_t& last_expiry_sweep;
    std::uint32_t& random_seed; // original5EA9E0, shared B4E14/B4E40 state
    float x_extent_max=10.0f; // original workerXMM11, observed after originalVM initialization
    float yz_extent_max=5000.0f; // original workerXMM14, same observed value in both workers
};
//2A625..2A9C0 /2E16E..2E509. These ranges have identical semantics.
// Cached requests are skipped; short reads invalidate without scheduling an
// invalid-shape entry, while invalid complete records may schedule that entry.
void validate_geometry_shapes(ShapeValidation,std::uint64_t now,const Memory&);
}
