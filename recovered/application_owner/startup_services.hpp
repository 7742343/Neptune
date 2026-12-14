#pragma once
#include "native_services.hpp"

namespace neptune::application {
// Real allocator, logging and refresh-notification consumers for the recovered
// E920C/E9AA0 startup stages. No target or successful memory API is supplied.
class StartupServices {
    NativeServices& platform_;
    Owner& application_;
    static void* allocate(void*,std::uint32_t);
    static void release(void*,void*);
    static void keyboard(void*,const char*,std::uint32_t,std::uint32_t,bool,std::int32_t);
    static void cursor(void*,const char*,std::uint32_t,std::uint32_t,bool,bool,std::int32_t);
    static void display(void*,const char*,std::uint32_t,std::uint32_t,bool,bool,std::int32_t);
public:
    StartupServices(NativeServices& platform,Owner& application):platform_(platform),application_(application){}
    static void sampling_notice(void*,vmm_sampling::Notice,std::uint32_t,std::uint32_t);
    static void optimization_notice(void*,vmm_optimization::Notice,double,std::uint32_t);
    static void refresh_failure(void*,std::uint64_t);
    vmm_discovery::InitializationEnvironment discovery_environment();
    std::uint32_t optimize();
    void target_search();
    // Actual failed45A8 caller: status2548, Sleep500, then493B re-enumeration.
    // Does not activate a target or turn a parsing error into success.
    void target_image_wait(std::int32_t result,std::uint64_t target_system_time);
};
}
