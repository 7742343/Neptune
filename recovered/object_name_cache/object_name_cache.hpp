#pragma once
#include "../font_raster/font_raster.hpp"
#include <cstddef>
#include <cstdint>
namespace neptune::object_names {
// Native 0x30-byte entries. Only fields whose reset semantics are established
// are named; the other fields remain preserved, not fabricated or discarded.
struct Entry {
    std::uint32_t key;
    std::uint8_t valid,kind;
    std::uint16_t reserved_06;
    std::uint64_t reserved_08,reserved_10;
    const char16_t* name;
    const char16_t* secondary_name;
    Entry* next;
};
static_assert(sizeof(Entry)==0x30 && offsetof(Entry,next)==0x28);
struct Cache {
    Entry* buckets;
    Entry sentinel;
    Entry* first;
    Entry* last;
};
enum class Variant { mode1,mode2 };
// 69DF8 / 1500. Existing chains are invalidated, not freed. Inactive buckets'
// chains are deliberately untouched. The caller retains ownership of entries.
void reset(Cache&,Variant,const font::RasterMemory&);
}
