#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../memory_batch/memory_batch.hpp"
#include "../display_runtime/remote_rectangle.hpp"
#include <array>
#include <cstdint>
#include <cstring>

namespace neptune::vmm_runtime {
enum class Library {vmm,leechcore};
enum class Export:std::size_t {
#define NEPTUNE_EXPORT(name,slot,required,library) name,
#include "exports.inc"
#undef NEPTUNE_EXPORT
    count
};
constexpr std::size_t export_count=static_cast<std::size_t>(Export::count);
struct Descriptor {const char* name;std::uint32_t original_slot;bool required;Library library;};
const std::array<Descriptor,export_count>& descriptors();
struct Table {
    std::array<std::uintptr_t,export_count> addresses{};
    template<class Function>Function get(Export symbol)const{
        static_assert(sizeof(Function)==sizeof(std::uintptr_t));
        Function function;const auto value=addresses[static_cast<std::size_t>(symbol)];
        std::memcpy(&function,&value,sizeof(function));return function;
    }
};
const Table& exports();
bool ready();

struct LoadResult {
    // Original load-stage encoding: 1<<32 = LC, 2<<32 = VMM; low DWORD error.
    std::uint64_t library_error{};
    DWORD validation_error{}; // null argument / repeated singleton initialization
    const char* missing_required_export{};
    std::uint32_t resolved{},required_resolved{},iat_replacements{};
    bool ready{};
};
// Process-lifetime singleton, as with the original global export slots. A load
// attempt retains loaded modules even on later failure, matching E8010. Call
// once at startup before any producer. No FreeLibrary or CloseAll is implicit.
// B21DC -> slot10B400 was observed dispatching to the real Windows
// InitializeCriticalSectionEx. The thunk preserves its BOOL result and exact
// 0xFFFFFF/0x1000000 arguments, with B1F98's IAT replacement behavior.
// No DLL hash, version, or containing-directory allowlist. Compatibility is
// determined by Windows loading and the original required-export table.
LoadResult load_checked(const wchar_t* directory);
// Same result for DLL/path failure; original fastfail(0x20000000) on missing
// required export. load_checked reports that condition for isolated inspection.
LoadResult load_original(const wchar_t* directory);

// Bind the real seven standard scatter APIs. The custom slots captured at
// 5EB1D8..5EB238 are zero: they remain zero, and memory_batch performs its real
// standard fallback. optimization is NOT forced off or rewritten.
bool bind_memory(memory::System&,std::uint32_t optimization);
display::MemReadEx mem_read_ex();
memory::Refresh refresh_binding(memory::Handle,void*,void(*failed_notice)(void*,std::uint64_t));

// Lowered Win64 signatures for actual exported APIs used at startup/consumer
// boundaries. No implementation of VMM or LeechCore is substituted here.
using Initialize=memory::Handle(*)(std::uint32_t,const char* const*);
using InitializeEx=memory::Handle(*)(std::uint32_t,const char* const*,void**);
using Close=void(*)(memory::Handle);
using CloseAll=void(*)();
using ConfigGet=std::int32_t(*)(memory::Handle,std::uint64_t,std::uint64_t*);
using ConfigSet=std::int32_t(*)(memory::Handle,std::uint64_t,std::uint64_t);
using PidGetFromName=std::int32_t(*)(memory::Handle,const char*,std::uint32_t*);
using ModuleBase=std::uint64_t(*)(memory::Handle,std::uint32_t,const char*);
}
