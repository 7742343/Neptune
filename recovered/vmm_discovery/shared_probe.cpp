#include "shared_data.hpp"
using namespace neptune;
// Flat test-only ABI; production keeps the field-labelled SharedData owner.
extern "C" __declspec(dllexport) std::int32_t shared_data_probe(std::uint64_t* words,
        const vmm_discovery::Memory* memory,const recovered::StartupEnvironment* registry){
    vmm_discovery::SharedData state{static_cast<std::uint32_t>(words[0]),static_cast<std::uint32_t>(words[1]),
        static_cast<std::uint32_t>(words[2]),words[3],static_cast<std::uint8_t>(words[4])};
    const auto result=vmm_discovery::read_shared_data(state,*memory,*registry);
    words[0]=state.build;words[1]=state.feature_2e8;words[2]=state.boot_id;
    words[3]=state.startup_time;words[4]=state.cache_valid;return result;
}
extern "C" __declspec(dllexport) std::uint64_t process_read_probe(std::uint32_t kind,std::uint64_t process,
        std::uint16_t* counter,std::uint64_t head,char* name,const vmm_discovery::KernelOffsets* offsets,
        const vmm_discovery::Memory* memory){
    switch(kind){
    case 0:return vmm_discovery::read_field_35c(process,*offsets,*memory);
    case 1:return vmm_discovery::read_field_364(process,*offsets,*memory);
    case 2:return vmm_discovery::read_aligned_field_374(process,*offsets,*memory);
    case 3:vmm_discovery::read_process_name(process,name,*offsets,*memory);return 0;
    case 4:return vmm_discovery::next_process(process,*counter,head,*offsets,*memory);
    default:return 0;
    }
}
