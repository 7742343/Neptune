#include "target_image.hpp"
extern "C" __declspec(dllexport) std::int32_t target_image_probe(
    neptune::target_image::State* state,const neptune::vmm_discovery::Memory* memory,
    std::uint64_t base,std::uint8_t* page){
    return neptune::target_image::discover(*state,*memory,base,page);
}
extern "C" __declspec(dllexport) bool target_header_probe(const std::uint8_t* page){
    return neptune::target_image::valid_header(page);
}
