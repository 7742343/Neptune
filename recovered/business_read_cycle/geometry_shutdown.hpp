#pragma once
#include "geometry_cache.hpp"
#include "geometry_ray.hpp"
#include "../memory_batch/memory_batch.hpp"
namespace neptune::business_read_cycle::geometry {
// Two additional registries2A4BA0/2A4C60, distinct from the eight mesh caches.
// Names describe only the observed owned-buffer and nested-table semantics.
struct TransferChunk {Link link;std::uint32_t key,padding;void* data;std::uint64_t retained;};
struct TransferGroup {Link link;std::uint32_t key,padding;Table chunks;};
static_assert(sizeof(TransferChunk)==0x28&&sizeof(TransferGroup)==0x58);
static_assert(offsetof(TransferChunk,data)==0x18&&offsetof(TransferGroup,chunks)==0x18);
void reset_transfer_registry(Table&,const Memory&); //25310, including nested owned buffers
struct Lifecycle {
    std::array<HANDLE,2> workers{}; //2A4948/50
    volatile LONG64 stop_requested=0; //2A4958; worker-visible, final InterlockedAnd64
    void* device=nullptr; //2A4970
    std::array<memory::Scatter,2> reads{}; //2A4998/2A49A8
    std::array<Table,2> transfers{}; //2A4BA0/2A4C60
};
struct ShutdownApi {
    decltype(&WaitForSingleObject) wait;
    decltype(&CloseHandle) close;
    void(*release_scene)(void*);
    void(*release_device)(void*);
};
// Returns false until the existing original Embree loader is actually ready.
bool bind_shutdown(ShutdownApi&) noexcept;
// Original28268. Requires initialized owners and joined-worker semantics;
// never invents successful thread completion or skips nonempty registries.
void shutdown(Lifecycle&,ScenePair&,std::uint8_t& world_valid,std::uint8_t& ready,
              const memory::System&,const Memory&,const ShutdownApi&);
}
