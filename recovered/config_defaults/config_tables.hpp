#pragma once
#include "config_defaults.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace neptune::config {
struct Slot {
    std::uint32_t hash;
    std::uint8_t occupied;
    std::uint8_t width;
    std::uint16_t value;
};
struct Table {
    std::array<Slot,256> slots;
    std::array<std::uint8_t*,256> bindings;
};
static_assert(sizeof(Slot)==8);
static_assert(offsetof(Table,bindings)==0x800);
static_assert(sizeof(Table)==0x1000,"original x64 layout");
struct TableEnvironment {
    void* context;
    // fail_fast must not return; production default is the original INT 29, ECX=0.
    void (*fail_fast)(void*);
    std::uint8_t* (*allocate)(void*,std::size_t);
    void (*release)(void*,std::uint8_t*);
    bool (*read_file)(void*,const char*,void*,std::uint32_t,bool);
    bool (*read_registry)(void*,const char*,void*,std::uint32_t,bool);
    bool (*write_registry)(void*,const char*,const void*,std::uint32_t);
};
[[noreturn]] void original_probe_limit(void*);
// Only occupied bytes are cleared; other bytes retain allocator/caller state.
void clear_occupied(Table&) noexcept;
void insert(Table&,std::uint32_t hash,std::uint8_t* binding,std::uint8_t width,
            const TableEnvironment&);
void apply(const Table&) noexcept;             // A66B4
void capture_values(Table&) noexcept;           // repeated inline body in 9F0B0
bool capture_changed(Table&) noexcept;          // A6704 body before persistence
void flush_changed(Table&,const char*,const TableEnvironment&); // A6704
void merge_slots(Table&,const std::array<Slot,256>&,const TableEnvironment&);
void import_file(Table&,const char*,const TableEnvironment&);  // A80AC
void load_registry(Table&,const char*,const TableEnvironment&);// A818C

struct Tables {
    Table esp;
    std::array<Table,3> ar;
    std::array<Table,4> items;
    Table advanced;
};
// Recreates 480 original registrations and original preset copies; storage is
// supplied by the caller. Ancillary key/selection globals are separate below.
void register_tables(Tables&,Storage&,const TableEnvironment&);
struct PresetSelection {
    std::uint16_t capacity;
    std::uint16_t selected;
    std::uint16_t previous;
    std::uint16_t cycle_key;
    std::uint16_t previous_cycle_key;
};
void initialize_selection(PresetSelection& ar,PresetSelection& items,
                          std::array<std::uint16_t,3>& ar_keys,
                          std::array<std::uint16_t,4>& item_keys,
                          std::uint16_t& ar_key_count,std::uint16_t& item_key_count) noexcept;
} // namespace neptune::config
