#include "vmm_optimization.hpp"
extern "C" __declspec(dllexport) std::uint32_t vmm_optimization_probe(neptune::memory::Handle handle,float* speed,const neptune::vmm_optimization::Api* api){return neptune::vmm_optimization::optimize(handle,*speed,*api);}
extern "C" __declspec(dllexport) const char* vmm_optimization_format(std::uint32_t kind){return neptune::vmm_optimization::notice_format(static_cast<neptune::vmm_optimization::Notice>(kind));}
