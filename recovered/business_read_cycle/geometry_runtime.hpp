#pragma once
#include "geometry_startup.hpp"
namespace neptune::business_read_cycle::geometry {
struct RuntimeOwners {
    Lifecycle& life;Caches& caches;ScenePair& scenes;Publication& publication;
    std::uint8_t& world_valid;SourceRootsView roots;
    const std::uint32_t& pid;const memory::Handle& vmm;
    std::uint32_t& random_seed;const std::uint8_t& render_model;const std::uint8_t& diagnostic;
    const memory::System& reads;const Memory& nodes;const MeshHeap& payloads;
};
// Stable native owner. Construct once at CRT/application initialization; start
// again only after the original shutdown has joined workers. No hidden backend.
class Runtime {
    RuntimeOwners owners_;
    StartupApi startup_api_{};ShutdownApi shutdown_api_{};WorkerCycleApi cycle_api_{};
    std::array<WorkerScratch,2> scratch_{};
    std::array<SourceLists,2> lists_{};
    std::array<SourceReader,2> readers_;
    std::array<WorkerCycleContext,2> cycles_;
    std::array<WorkerThreadContext,2> threads_;
public:
    StartupState startup{};
    explicit Runtime(RuntimeOwners);
    ~Runtime(); // Joined workers and the original shutdown are caller preconditions.
    Runtime(const Runtime&)=delete;Runtime& operator=(const Runtime&)=delete;
    bool start(std::int32_t root_offset,void* projection_user,Projection bounded,Projection unbounded);
    void shutdown();
    bool roots_alias(const std::array<std::uint64_t,2>&,const std::uint32_t&) const noexcept;
};
}
