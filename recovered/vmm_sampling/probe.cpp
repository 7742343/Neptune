#include "vmm_sampling.hpp"
extern "C" __declspec(dllexport) std::uint32_t vmm_sampling_probe(std::uint64_t handle,std::uint64_t* out,

extern "C" __declspec(dllexport) const char* vmm_sampling_suffix(){return neptune::vmm_sampling::refreshed_suffix();}
