#pragma once
#include "../auxiliary_tasks/auxiliary_tasks.hpp"
#include "../cluster_tasks/cluster_tasks.hpp"
#include "../secondary_tasks/secondary_tasks.hpp"
#include "../object_catalog/object_catalog.hpp"
namespace neptune::classification_tables {
using Memory=read_task_tables::Memory;
struct Catalog {object_catalog::StateView state;const object_catalog::Remote& remote;const Memory& memory;};
struct Tables {
    frame_reads::State& frame;auxiliary_tasks::State& auxiliary;spatial_tasks::State& spatial;
    cluster_tasks::State& cluster;secondary_tasks::State& secondary;read_task_tables::Primary& primary;
};
void auxiliary(Tables&,std::uint64_t,std::uint8_t,std::uint32_t,const Catalog&); // 6A31C, complete 375A4 constructor
void address(Tables&,std::uint64_t,const Memory&); // 69A24
void spatial(Tables&,std::uint64_t,const Memory&); // 496AC
void cluster(Tables&,std::uint64_t,const Memory&); // 49088
void secondary(Tables&,std::uint64_t,std::uint8_t,const Memory&); // 5488C
void primary(Tables&,std::uint64_t,std::uint8_t,std::uint32_t,const Catalog&); // 743D8, complete 37658 constructor
void dispatch(Tables&,std::uint64_t,std::uint64_t,const Catalog&); // 48184
}
