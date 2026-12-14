#pragma once
#include "kernel_offsets.hpp"
#include "../memory_batch/memory_batch.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <cstdint>

namespace neptune::vmm_discovery {
using Read=std::int32_t(*)(memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t,std::uint32_t*,std::uint64_t);
struct Memory {
    memory::Handle handle; // view of the application's one 28F038 owner
    std::uint32_t pid;     // original 5EB124
    Read read;
};
struct SharedData {
    std::uint32_t build;          //5EB128, raw DWORD including sign bit
    std::uint32_t feature_2e8;    //5EB130, raw KUSER_SHARED_DATA +2E8
    std::uint32_t boot_id;        //5EB344
    std::uint64_t startup_time;   //5EB350
    std::uint8_t cache_valid;     //5EB11E, independent of the function result
};
// Complete C9420: -1 API failure, -2 nonexact byte count, otherwise 0.
// Failure leaves SharedData untouched. Registry deletion/read order is original.
std::int32_t read_shared_data(SharedData&,const Memory&,const recovered::StartupEnvironment&);

// E7210 / E7260 use the API result, not an added exact-byte-count test.
std::uint32_t read_field_35c(std::uint64_t,const KernelOffsets&,const Memory&);
std::uint32_t read_field_364(std::uint64_t,const KernelOffsets&,const Memory&);
std::uint64_t read_aligned_field_374(std::uint64_t,const KernelOffsets&,const Memory&); //E72B0
char* read_process_name(std::uint64_t,char output[16],const KernelOffsets&,const Memory&); //E7310
// E70D0: process-list iteration, including counter rollover and head sentinel.
std::uint64_t next_process(std::uint64_t,std::uint16_t& counter,std::uint64_t head,
                           const KernelOffsets&,const Memory&);
}
