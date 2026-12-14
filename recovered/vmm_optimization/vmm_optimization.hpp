#pragma once
#include "../vmm_sampling/vmm_sampling.hpp"
#include <cstddef>
#include <cstdint>
namespace neptune::vmm_optimization {
enum class Notice:std::uint32_t {sample_short=0,entire_speed=1,segment_speed=2,relative_scale=3};
const char* notice_format(Notice);
struct Api {
    vmm_runtime::ConfigGet get;
    vmm_runtime::ConfigSet set;
    memory::Handle(*initialize)(memory::Handle,std::uint32_t,std::uint32_t);
    std::int32_t(*prepare)(memory::Handle,std::uint64_t,std::uint32_t,void*,std::uint32_t*);
    std::int32_t(*execute)(memory::Handle);
    std::int32_t(*clear)(memory::Handle,std::uint32_t,std::uint32_t);
    void(*close)(memory::Handle);
    void* user;
    void*(*allocate)(void*,std::size_t);
    void(*release)(void*,void*);
    std::uint32_t(*sample)(void*,memory::Handle,std::uint64_t*,std::uint32_t);
    std::int64_t(*clock)(void*);
    void(*wait)(void*,std::uint32_t);
    void(*notice)(void*,Notice,double first,std::uint32_t second);
};
// Complete E920C. Return 2 means fewer than 29 physical samples; 0/1 is the
// original benchmark selection, not a Boolean hardware-readiness result.
// The real API results deliberately are not converted into new early exits.
std::uint32_t optimize(memory::Handle,float& speed,const Api&);
struct Bindings {
    std::uint32_t& random_state;       // session.clock.palette.random_seed, 5EA9E0
    const std::int64_t& clock_divisor; // session.clock.divisor, 28F020
    vmm_sampling::Api sampling;
    void* notice_user;
    void(*notice)(void*,Notice,double,std::uint32_t);
};
// Call after the user-designated original DLLs are loaded. Bindings and its
// referenced application owners must outlive the returned non-owning API.
Api bind(Bindings&);
}
