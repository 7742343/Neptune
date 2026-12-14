#pragma once
#include "../business_read_cycle/geometry_occlusion.hpp"
#include <cstring>

namespace neptune::embree_runtime {
enum class Export:std::size_t {
#define NEPTUNE_EMBREE_EXPORT(name,slot) name,
#include "exports.inc"
#undef NEPTUNE_EMBREE_EXPORT
    count
};
constexpr auto export_count=static_cast<std::size_t>(Export::count);
struct Descriptor {const char* name;std::uint32_t original_slot;};
const std::array<Descriptor,export_count>& descriptors() noexcept;
struct Table {
    std::array<std::uintptr_t,export_count> addresses{};
    template<class Function>Function get(Export symbol)const noexcept {
        static_assert(sizeof(Function)==sizeof(std::uintptr_t));
        Function out;const auto value=addresses[static_cast<std::size_t>(symbol)];
        std::memcpy(&out,&value,sizeof(out));return out;
    }
};
struct LoadResult {HMODULE module=nullptr;DWORD error=0;const char* missing=nullptr;std::uint32_t resolved=0;bool ready=false;};
// Original1590: application directory + "\\embree4.dll", LoadLibraryA,
// then all115 required GetProcAddress calls in their original order. Modules
// remain loaded for process lifetime, as in the original. Never loads LeechCore.
LoadResult load_checked(const char* application_directory);
bool load_original(const char* application_directory); //Missing export: INT29/30000000.
// Unicode filesystem entry for the production package; same export contract.
LoadResult load_checked(const wchar_t* application_directory);
bool load_original(const wchar_t* application_directory);
const Table& exports() noexcept;
bool ready() noexcept;
bool bind_queries(business_read_cycle::geometry::Intersect&,
                  business_read_cycle::geometry::OcclusionApi&) noexcept;
using NewDevice=void*(*)(const char*);
using NewScene=void*(*)(void*);
using Release=void(*)(void*);
using CommitScene=void(*)(void*);
using DeviceError=std::uint32_t(*)(void*);
}
