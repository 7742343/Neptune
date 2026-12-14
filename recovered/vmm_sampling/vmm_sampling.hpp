#pragma once
#include "../vmm_runtime/vmm_runtime.hpp"
#include <cstddef>
#include <cstdint>
namespace neptune::vmm_sampling {
struct Range {std::uint64_t base,size;};
struct PhysicalMap {
    std::uint32_t reserved[6];std::uint32_t count,retained;Range ranges[1];
};

  
// Complete original E7B74. No hardware success is manufactured: retain four
// refresh attempts, LC fallback, optional real page-read validation and the
// original finite sampling budget. Duplicate sampled pages are preserved.
std::uint32_t sample_pages(memory::Handle,std::uint64_t* output,std::uint32_t wanted,
                           std::uint32_t& random_state,const Api&);
// Use only after load_checked/load_original on the user-designated DLLs.
Api bind(void* notice_user,void(*notice)(void*,Notice,std::uint32_t,std::uint32_t));
}
