#pragma once
#include "object_reads.hpp"
#include "../object_catalog/object_catalog.hpp"
namespace neptune::business_read_cycle {
struct ObjectCommitScratch {
    // Original 54A28 local at RBP+1400. compose writes 10 floats, preserving
    // the two padding words; caller retains the remaining byte identities.
    std::array<float,12> transform;
};
std::int32_t find_bone_index(std::uint64_t root,std::uint64_t name,const object_catalog::Remote&); //46DE4
void object_commit(business::FrameEntry&,ObjectState&,ObjectCommitScratch&,const object_catalog::Remote&); //55AC5..55F56
void object_commit(business::FrameEntryView,ObjectState&,ObjectCommitScratch&,const object_catalog::Remote&);
}
