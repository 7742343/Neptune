#pragma once
#include "geometry_cache.hpp"
namespace neptune::business_read_cycle::geometry {
std::pair<Binding*,bool> binding_entry(Table&,std::uint32_t,const Memory&); //20DE8
bool erase_binding_key(Table&,std::uint32_t,const Memory&); //20B44
bool erase_geometry_key(Table&,std::uint64_t,const Memory&); //20CD4
//22EE4: transfers only absent pair nodes. Duplicates remain in source; no
//payload copy, allocation of body nodes, or destructor on transferred nodes.
void merge_geometry_bodies(Table& destination,Table& source,const Memory&);
}
