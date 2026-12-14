#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace neptune::memory {
using Handle=std::uintptr_t;
// Original 16-byte scatter owner, not a fake VMM or DMA backend.
struct Scatter {Handle handle;std::uint32_t kind,requested_kind;};
static_assert(sizeof(Scatter)==16 && offsetof(Scatter,kind)==8);
// Lowered Win64 call boundaries recovered from the caller. The binding layer
// supplies real VMM/custom functions. In particular, standard ExecuteRead's
// adapter ignores the caller's extra flags argument; custom mode consumes it.
struct Operations {
    Handle(*initialize)(Handle,std::uint32_t,std::uint32_t);
    std::int32_t(*clear)(Handle,std::uint32_t,std::uint32_t);
    void(*close)(Handle);
    std::int32_t(*execute)(Handle);
    std::int32_t(*execute_read)(Handle,std::uint32_t);
    std::int32_t(*prepare_read)(Handle,std::uint64_t,std::uint32_t,void*,std::uint32_t*);
    std::int32_t(*prepare_write)(Handle,std::uint64_t,const void*,std::uint32_t);
};
struct System {
    std::uint32_t optimization; // Original 5E8EE0, interpreted as nonzero.
    std::array<Operations,2> operations;
    std::int32_t(*convert)(Handle,Handle*,std::uint32_t); // 5EB230
    // Production binds the one live UI-owned5E8EE0. Explicit component inputs
    // retain the scalar above; copying a System does not snapshot the owner.
    const void* optimization_user=nullptr;
    std::uint32_t(*read_optimization)(const void*)=nullptr;
    std::uint32_t current_optimization()const noexcept{
        return read_optimization?read_optimization(optimization_user):optimization;
    }
};
std::int32_t clear(Scatter*,std::uint32_t pid,std::uint32_t flags,const System&); // E76E4
void close(Scatter*,const System&); // E771C
void update_mode(Scatter*,const System&); // E7764
std::int32_t execute(Scatter*,const System&); // E77FC
std::int32_t execute_read(Scatter*,std::uint32_t flags,const System&); // E784C
bool initialize(Scatter*,Handle,std::uint32_t pid,std::uint32_t flags,const System&); // E78A8
std::int32_t prepare_read(Scatter*,std::uint64_t,std::uint32_t,void*,std::uint32_t*,const System&); // E7968
std::int32_t prepare_write(Scatter*,std::uint64_t,const void*,std::uint32_t,const System&); // E79A8

struct Batch {Scatter scatter;std::uint32_t count;}; // 287688 / 287698
// Original request wrappers increment count even if scatter/prepare is absent
// or fails. Do not substitute a count of successful OS/API requests.
std::int32_t read_u8(Batch&,std::uint64_t,void*,const System&); // 339F0
std::int32_t read_u32(Batch&,std::uint64_t,void*,const System&); // 33A24
std::int32_t read_48(Batch&,std::uint64_t,void*,const System&); // 33A54
std::int32_t read_106(Batch&,std::uint64_t,void*,const System&); // 33A84
std::int32_t read_12(Batch&,std::uint64_t,void*,const System&); // 33AB4
std::int32_t read_56(Batch&,std::uint64_t,void*,const System&); // 33AE4
std::int32_t read_u64(Batch&,std::uint64_t,void*,const System&); // 33B14
std::int32_t read_u64_array(Batch&,std::uint64_t,std::uint32_t count,void*,const System&); // 33B44
std::int32_t read_element48(Batch&,std::uint64_t,std::uint64_t index,void*,const System&); // 33B78
std::int32_t read_byte_at(Batch&,std::uint64_t,std::uint64_t index,void*,const System&); // 33BB0
struct Refresh {
    Handle vmm;
    std::int32_t(*config_set)(Handle,std::uint64_t,std::uint64_t);
    void* user;
    void(*failed_notice)(void*,std::uint64_t);
};
void refresh(const Refresh&,std::uint64_t option); // E7FCC, value is exactly 0.
}
