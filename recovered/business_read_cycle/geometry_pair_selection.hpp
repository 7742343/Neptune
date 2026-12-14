#pragma once
#include "geometry_pairs.hpp"
#include <span>
namespace neptune::business_read_cycle::geometry {
struct PairSelection {
    Table& shapes; // local2391C:208-byte request nodes
    Table& bodies; // local23A9C:48-byte body-to-shape-vector nodes
    Table& shape_expiry; // local23B1C:32-byte key/expiry nodes
    Table& pair_expiry; // local2381C:56-byte pair/expiry/position nodes
    Table& cached_bodies; // static2A4C20, dynamic2A4CE0
    Table& cached_shapes; // static2A4B20, dynamic2A4AE0
};
//2A264..2A59A /2DD6C..2E0E3, excluding the caller's pair-buffer release.
// Returns false only when at least one pair has an invalid pointer. An expiry
// cache skip is not an invalid pair; duplicate requests retain existing payload.
bool select_geometry_pairs(PairSelection,std::span<const SourcePair>,bool dynamic,
                           std::uint64_t now,float x,float y,float radius_squared,const Memory&);
}
