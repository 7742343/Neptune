#include "geometry_startup.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace neptune::business_read_cycle::geometry {
namespace {
void error_callback(void*,std::uint32_t,const char*){} //Original311B4 is RET0.
}
bool bind_geometry_startup(StartupApi& api) noexcept {
    if(!embree_runtime::ready())return false;
    const auto& e=embree_runtime::exports();using E=embree_runtime::Export;
    api={e.get<decltype(api.new_device)>(E::rtcNewDevice),e.get<decltype(api.property)>(E::rtcGetDeviceProperty),
        e.get<decltype(api.error_function)>(E::rtcSetDeviceErrorFunction),e.get<decltype(api.new_scene)>(E::rtcNewScene),
        e.get<decltype(api.scene_quality)>(E::rtcSetSceneBuildQuality),e.get<decltype(api.scene_flags)>(E::rtcSetSceneFlags),
        e.get<decltype(api.commit_scene)>(E::rtcCommitScene),CreateThread};return true;
}
bool initialize_geometry(StartupContext& c,std::int32_t root_offset,void* projection_user,Projection bounded,Projection unbounded){
    c.state.root_offset=root_offset;c.state.projection_user=projection_user;c.state.bounded=bounded;c.state.unbounded=unbounded;
    register_geometry_indices(c.life.transfers,c.memory);
    c.life.device=c.api.new_device(nullptr);
    if(c.api.property(c.life.device,0x22))c.state.packet_width=16;
    else if(c.api.property(c.life.device,0x21))c.state.packet_width=8;
    else if(c.api.property(c.life.device,0x20))c.state.packet_width=4;
    else c.state.packet_width=1;
    c.api.error_function(c.life.device,error_callback,nullptr);
    c.scenes.scenes[0]=c.api.new_scene(c.life.device);
    c.scenes.scenes[1]=c.api.new_scene(c.life.device);
    for(auto* scene:c.scenes.scenes){c.api.scene_quality(scene,0);c.api.scene_flags(scene,1);c.api.commit_scene(scene);}
    c.life.stop_requested=0;
    if(!memory::initialize(&c.life.reads[0],c.vmm,0,0,c.reads))return false;
    if(!memory::initialize(&c.life.reads[1],c.vmm,0,0,c.reads))return false;
    for(unsigned i=0;i<2;++i){auto& cycle=c.workers[i]->cycle;cycle.root_offset=root_offset;cycle.device=c.life.device;cycle.scene=c.scenes.scenes[i];}
    DWORD thread_id=0;
    c.life.workers[0]=c.api.create_thread(nullptr,0,geometry_worker_thread,c.workers[0],0,&thread_id);
    if(!c.life.workers[0])return false;
    c.life.workers[1]=c.api.create_thread(nullptr,0,geometry_worker_thread,c.workers[1],0,&thread_id);
    return c.life.workers[1]!=nullptr;
}
}
