#include "vmm_startup.hpp"
extern "C" __declspec(dllexport) void vmm_initialize_probe(
    neptune::memory::Handle* handle,std::uint32_t* language,const char* directory,
    std::uint32_t mmap_exists,const neptune::vmm_startup::InitializationApi* api){
    const neptune::vmm_startup::Arguments arguments(directory,mmap_exists!=0);
    neptune::vmm_startup::initialize(*handle,*language,arguments,*api);
}
