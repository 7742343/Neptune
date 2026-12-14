#include "radar_settings.hpp"
#include <new>
extern "C" {
__declspec(dllexport) std::size_t startup_radar_size(){return sizeof(neptune::web_radar::State);}
__declspec(dllexport) void startup_radar_construct(void* state){new(state)neptune::web_radar::State;}
__declspec(dllexport) std::size_t startup_radar_offset(unsigned index){
    using S=neptune::web_radar::State;
    const std::size_t offsets[]={offsetof(S,operation),offsetof(S,saved),offsetof(S,address),offsetof(S,port)};
    return index<4?offsets[index]:SIZE_MAX;
}
__declspec(dllexport) void startup_radar_restore(neptune::web_radar::State* state,const neptune::recovered::StartupEnvironment* environment){
    neptune::startup_local::restore_radar_settings(*state,*environment);
}
}
