#pragma once
#include "geometry_worker_cycle.hpp"
namespace neptune::business_read_cycle::geometry {
enum class WorkerGate : std::uint32_t {stop,reset,ready};
struct WorkerGateInput {
    std::uint64_t stop,previous_world,world;
    std::uint8_t enabled,world_valid,ready,allow_static,allow_dynamic;
};
// The actual protected atomic stop check is a nondestructive CMPXCHG(0,0).
// Gate byte inputs are nonzero tests, not comparisons with exactly one.
WorkerGate geometry_worker_gate(const WorkerGateInput&,bool dynamic) noexcept;
bool geometry_worker_due(bool dynamic,std::uint64_t now,std::uint64_t last,
                         std::uint8_t render_model) noexcept;
struct WorkerThreadApi {
    decltype(&GetCurrentThread) current_thread=GetCurrentThread;
    decltype(&SetThreadPriority) priority=SetThreadPriority;
    decltype(&Sleep) sleep=Sleep;
    decltype(&GetTickCount64) tick=GetTickCount64;
};
struct WorkerThreadContext {
    WorkerCycleContext& cycle;
    volatile LONG64& stop;
    const volatile std::uint8_t& world_valid;
    const volatile std::uint8_t& render_model;
    const volatile std::uint8_t& diagnostic;
    WorkerThreadApi os{};
};
// Original299C8(dynamic)/2D4C0(static): owns the local scratch lifetime;
// invalid/world-change cleanup+1s idle, original cadence, normal stop cleanup.
// Context, cache, publication and all API owners must outlive this OS thread.
DWORD WINAPI geometry_worker_thread(void*);
}
