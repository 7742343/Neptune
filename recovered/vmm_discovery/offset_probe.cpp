#include "kernel_offsets.hpp"
extern "C" __declspec(dllexport) int kernel_offsets_probe(neptune::vmm_discovery::KernelOffsets* offsets,std::int32_t build){return neptune::vmm_discovery::configure_kernel_offsets(*offsets,build);}
