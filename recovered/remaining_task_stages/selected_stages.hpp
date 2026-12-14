#pragma once
#include "auxiliary_stages.hpp"
namespace neptune::remaining_task_stages {
#pragma pack(push,1)
struct SelectedList {std::uint64_t address;std::int32_t count;};
#pragma pack(pop)
static_assert(sizeof(SelectedList)==12);
struct SelectedItem {
    std::uint64_t metadata;std::uint32_t identifier;
    std::uint8_t kind,cached;std::uint16_t retained_0e;
    std::uint32_t count,retained_14;
};
static_assert(sizeof(SelectedItem)==24);
struct SelectedCache {
    std::uint64_t address;std::uint8_t kind,stable;std::uint16_t retained_0a;
    std::uint32_t generation,changed_generation,retained_14;SelectedCache* next;
};
static_assert(sizeof(SelectedCache)==32);
struct SelectedState {
    std::uint64_t root,equipment,inventory; // 2A6950/58/60
    SelectedList equipment_list;std::int32_t item_end; // 2A6968/70,2A6974
    SelectedList inventory_list;std::int32_t unknown_count; // 2A6978/80/84
    std::array<std::int8_t,20> slot_counts;std::int32_t identifier_index; // 2A6988,2A699C
    std::array<std::int8_t,20> slot_starts;std::int32_t identifier_end; // 2A69A0,2A69B4
    std::int32_t item_count,entry_capacity; // 2A69B8/BC
    std::array<frame_reads::Record<64>,5> equipment_slots; // 2A69C0..2A6B00
    std::uint64_t* entries;SelectedItem* items;std::int32_t item_capacity; // 2A6B18/20/28
    SelectedList weapon_list; // 2A6B90/98
    std::array<SelectedList,3> attached_lists; // 2A6BA0..2A6BC4
    std::array<std::uint64_t,18> attachments,attachment_metadata; // 2A6BD0,2A6C60
    std::array<std::uint32_t,18> attachment_identifiers; // 2A6CF0
    std::array<std::int32_t,3> attachment_counts; // 2A6D38
    std::array<std::uint32_t,3> weapon_identifiers; // 2A6D60
    SelectedCache* cache; // 2A6D88, 128 inline buckets plus collision nodes
    std::int32_t item_index; // 2A5D8C
    std::uint8_t equipment_available,needs_read,inventory_available,weapons_active; // 2A544F/545C/D/E
    std::uint8_t diagnostic;std::int32_t language; // 28EFF1/28EFF4
};
std::uint64_t selected_slot(const SelectedState&,std::uint8_t,std::int32_t); // 44B74
std::uint8_t selected_cache_lookup(read_tasks::State&,SelectedState&,std::uint64_t); // low byte of 54128
void selected_cache_insert(read_tasks::State&,SelectedState&,std::uint64_t,std::uint8_t,const read_task_tables::Memory&); // 54264
void prepare_selected(read_tasks::State&,SelectedState&,const frame_reads::Reader&,const Diagnostic&); // 51B24, phases 0..14
void consume_selected(read_tasks::State&,SelectedState&,const classification_tables::Catalog&,const PointerTransform&); // 522A0, phases 0..14
}
