#pragma once
#include "geometry_worker_thread.hpp"
#include "geometry_registration.hpp"
namespace neptune::business_read_cycle::geometry {
using Projection=bool(*)(void*,const float*,draw::Point&);
struct StartupState {
    std::int32_t root_offset=0; //2A4940
    std::uint32_t packet_width=0; //2A4944
    void* projection_user=nullptr;
    Projection bounded=nullptr,unbounded=nullptr; //2A4960/68
};
struct StartupApi {
    void*(*new_device)(const char*);
    std::intptr_t(*property)(void*,std::uint32_t);
    void(*error_function)(void*,void(*)(void*,std::uint32_t,const char*),void*);
    void*(*new_scene)(void*);
    void(*scene_quality)(void*,std::uint32_t);
    void(*scene_flags)(void*,std::uint32_t);
    void(*commit_scene)(void*);
    decltype(&CreateThread) create_thread;
};
bool bind_geometry_startup(StartupApi&) noexcept;
struct StartupContext {
    StartupState& state;Lifecycle& life;ScenePair& scenes;
    const memory::Handle& vmm;const memory::System& reads;
    const Memory& memory;const StartupApi& api;
    std::array<WorkerThreadContext*,2> workers;
};
// Original28350. Owns registration/device/scenes, then sequential scatter and
// worker creation. Failure preserves already-created owners, as the original.
bool initialize_geometry(StartupContext&,std::int32_t root_offset,void* projection_user,
                         Projection bounded,Projection unbounded);
}
