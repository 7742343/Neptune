#pragma once
#include "geometry_sources.hpp"
#include "geometry_cache.hpp"
namespace neptune::business_read_cycle::geometry {
// The source array is shape,body; the cache key is body,shape. The original
// workers explicitly swap the two words before their 280C4 cache lookup.
struct SourcePair {
    std::uint64_t shape,body;
    PairKey cache_key() const {return {body,shape};}
};
static_assert(sizeof(SourcePair)==16);
struct PairBuffer {SourcePair* data;std::uint32_t count;};
// Native ranges 2A154..2A264 / 2DC59..2DD67, entered only after a nonzero
// query_geometry_sources total. Ownership passes to the caller, which releases
// data with the same Memory after the pair/cache scan. No source filtering here.
PairBuffer read_geometry_pairs(const SourceReader&,const SourceLists&,
                               std::uint32_t allocation_count,const Memory&);
}
