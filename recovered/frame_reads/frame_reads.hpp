#pragma once
#include "../memory_batch/memory_batch.hpp"
#include "../business_frame/business_frame.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace neptune::frame_reads {
// Names describe recovered use, not unavailable original C++ type names.
struct Timing {std::int64_t milliseconds,fast_ticks,frame_interval;};
struct World {
    std::uint64_t object; // 2A6488
    std::uint8_t scheduled; // 2A5CF7
    std::uint32_t fallback_count,index_a,index_b; // 28774C, 2A64B0/B4
    std::uint64_t pair;std::uint32_t pair_bytes,marker,marker_bytes; // 2A72E0..2A72F0
};
struct Camera {
    std::uint64_t object;std::uint8_t scheduled; // 2A64B8, 2A5D0C
    std::array<std::uint8_t,12> position,rotation; // 2A72F8, 2A7308
    std::uint32_t scalar;std::uint64_t clock; // 2A7314, 2876D8
    std::array<std::uint32_t,4> transferred; // 2A7318..2A7324
};
struct Status {
    std::uint64_t object,guard;std::int64_t last; // 2A64E8/F0, 2A7958
    std::uint8_t due,scheduled,value;std::uint32_t scalar; // 2A549A/B, 2A6531/34
};
struct Entity {
    std::uint64_t object,guard; // 2A64D8/E0
    std::uint8_t disabled,immediate,scheduled,eligible,followup; // 2A6530,2A64F8,2A549D/E/F
    std::int64_t last;std::uint64_t result; // 2A7968,2A6500
};
struct Detail {
    std::uint64_t object;std::int64_t last; // 2A64A8,2A7970
    std::uint8_t scheduled,value; // 2A5CF4/5
    std::uint32_t value_bytes,pointer_bytes;std::uint64_t pointer; // 2A72D0/4/8
};
struct Controls {
    std::uint8_t force,ready_a,ready_b,scheduled; // 28769E,2A66C0/2,2A5CF6
    std::uint64_t address_a,address_b;std::uint32_t value_a,value_b; // 2A5368/70,209008/C
    const std::uint8_t* ready_b_source=nullptr; // canonicalObjectState.current_results[1]
    std::uint8_t ready_b_value() const noexcept{return ready_b_source?*ready_b_source:ready_b;}
};
template<std::size_t N>struct Record {std::array<std::uint8_t,N> bytes;};
// Actual owning-table allocation strides; result consumers also use Secondary
// offsets 0x5C..0x64, which are outside its read-producer-only prefix.
using Primary=Record<0x160>;
using Secondary=Record<0x90>;
template<class T,std::size_t N>T load(const Record<N>& r,std::size_t off){
    T v;std::memcpy(&v,r.bytes.data()+off,sizeof(v));return v;
}
template<class T,std::size_t N>void store(Record<N>& r,std::size_t off,T v){std::memcpy(r.bytes.data()+off,&v,sizeof(v));}
struct CacheNode {std::uint64_t address;std::uint32_t generation,retained;CacheNode* next;};
static_assert(sizeof(CacheNode)==24 && offsetof(CacheNode,next)==16);
struct AddressCache {CacheNode* buckets;std::uint32_t generation;}; // 2A6788,2876C8
bool contains(const AddressCache&,std::uint64_t address); // 6992C
struct Selection {
    std::uint8_t blocked;business::Actor* actor; // 287687,2A6FE0
    std::uint8_t scheduled,phase,ready;std::uint64_t object,result; // 2A542D/E/F,2A6790/8
};
#pragma pack(push,1)
struct PointerChain {
    std::uint64_t root,level1,level2,level3;
    std::uint32_t level3_count;
    std::uint64_t list;
    std::int32_t list_count;
    std::uint64_t last_element;
    std::array<std::uint8_t,12> result;
    std::uint8_t stage;
    std::array<std::uint8_t,3> retained;
};
#pragma pack(pop)
static_assert(sizeof(PointerChain)==0x48 && offsetof(PointerChain,list)==0x24 && offsetof(PointerChain,stage)==0x44);
struct Chains {
    std::uint8_t blocked,available,mode,mask,active; // 291B97,2A5D0F,2A544C/D/E
    std::int64_t last; // 2A6938
    std::array<std::uint64_t,4> roots;std::uint64_t extra_root;std::uint32_t extra_count;
    std::uint32_t source_identity,snapshot_identity; // 2A5D3C,20AD4C
    std::array<std::uint8_t,0x30> result; // 2A67A0
    std::array<PointerChain,5> nodes; // 2A67D0..2A6938
    // Application assembly binds this directly to WebRadar State::connected.
    // The standalone byte remains for isolated original-code differential tests.
    const volatile std::uint8_t* available_source=nullptr;
    void bind_availability(const volatile std::uint8_t& source) noexcept{available_source=&source;}
    std::uint8_t available_value() const noexcept{return available_source?*available_source:available;}
};
struct State {
    Timing time;World world;Camera camera;Status status;Entity entity;Detail detail;Controls controls;
    std::int32_t primary_count,secondary_count; // 2A6E68,2A6F3C
    Primary** primary;Secondary** secondary;Primary* active_primary; // 2A6E98,2A6F70,2A6EA8
    AddressCache cache;Selection selection;Chains chains;
};
struct Reader {memory::Batch& batch;const memory::System& system;};
void world(State&,const Reader&); // 748D8
void camera(State&,const Reader&); // 48458
void status(State&,const Reader&); // 696CC
void entity(State&,const Reader&); // 69524
void detail(State&,const Reader&); // 6A410
void controls(State&,const Reader&); // 744CC
void primary(State&,const Reader&); // 49C40
void secondary(State&,const Reader&); // 49948
void selection(State&,const Reader&); // 49B2C, includes actual 6992C
void chains(State&,const Reader&); // 4A0D8
// This module is the actual per-frame request production, not the task callback
// state machines or remaining large 54A28 consumer. It performs no network I/O.
}
