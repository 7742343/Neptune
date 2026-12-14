#pragma once
#include "../draw_commands/draw_commands.hpp"
#include "../object_name_cache/object_name_cache.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace neptune::business {
// 2A6FD8: 64 inline buckets, with 0x8A8-byte collision nodes. This is local
// decoded object state, not an address in the original executable or a game.
// Fields not yet understood are retained verbatim instead of discarded.
struct Actor {
    std::uint8_t active;
    std::array<std::uint8_t,0x89f> retained;
    Actor* next;
};
static_assert(sizeof(Actor)==0x8a8 && offsetof(Actor,next)==0x8a0);
template<class T>T field(const Actor& actor,std::size_t offset) {
    T out;std::memcpy(&out,reinterpret_cast<const std::uint8_t*>(&actor)+offset,sizeof(out));return out;
}
struct ActorTable {Actor* buckets=nullptr;};
void reset(ActorTable&,const font::RasterMemory&); // 72C20
struct Visitor {void* user;void(*visit)(void*,Actor&);};
struct Predicate {void* user;std::uint8_t(*visit)(void*,Actor&);};
void visit(ActorTable&,const Visitor&); // 72C84, live next/bucket reloads.
void visit_until(ActorTable&,const Predicate&); // 72CE4, stop on nonzero AL.

struct ReadSchedule {
    std::array<std::uint8_t,16> queue{}; // 2A7228
    std::array<std::uint8_t,14> pending{}; // 2A7238
    std::array<std::int64_t,14> requested_at{}; // 2A7250
    std::uint64_t read_position=0,write_position=0; // 2A72C0 / 2A72C8
    std::uint8_t current=15; // 2A5499, 15 means no selected task.
};
inline constexpr std::array<std::int64_t,14> read_periods={
    5000,5000,5000,5000,2000,2000,500,500,500,500,500,500,500,500};
inline constexpr std::array<std::uint32_t,14> read_callback_rvas={
    0x4d254,0x4e3dc,0x4f348,0x4e088,0x53a0c,0x52cb8,0x50f7c,
    0x4f054,0x515b4,0x4d8cc,0x4c4d8,0x4c05c,0x53dcc,0x4ac0c};
using ReadTask=std::uint8_t(*)(void*);
struct ReadTasks {void* user;std::array<ReadTask,14> begin;};
// Full 5164C. Callbacks must be actual task producers; no default successful
// callbacks are supplied. Task bodies remain separate recovery work.
void schedule(ReadSchedule&,std::int64_t now,const ReadTasks&);

struct FrameEntry {
    std::int64_t now=0,last_refresh=0; // 2876B0 / 2A7978
    std::uint8_t suppress_draw=0; // 2A75A6
    std::uint8_t block_a=0,block_b=0; // 20AD40 / 287687
    Actor* selected=nullptr; // 2A6FE0
    std::uint8_t pending=0,ready=0; // 2A6544 / 2A6558
    std::int64_t requested_at=0; // 2A6548
    std::uint64_t previous_object=0; // 2A6550
    std::uint64_t requested_object=0; // 2A4D20
    object_names::Entry* metadata=nullptr; // 2A7578
    std::uint8_t category=0,category_readable=0,category_special=0,category_alternate=0;
    // Above: 2A4D2C / 2A4D29 / 2A4D2A / 2A4D2B.
    std::uint8_t request_phase=0,request_valid=0; // 2A4E91 / 2A4E90
    std::uint8_t identity_block_a=0,identity_block_b=0; // 2A75CE / 28769C
    std::uint32_t selected_identity=0; // 2A7980
    std::uint8_t ready_snapshot=0; // 2A66C0
};
struct EntryApi {
    void* user;
    void(*refresh)(void*,std::uint64_t); // Required real E7FCC adapter.
    object_names::Entry*(*lookup)(void*,std::uint32_t); // Required 72A78.
};
// Production owns only these globals here. The other fields in standalone
// FrameEntry are aliases of the real read/task/hotkey owners, not snapshots.
struct EntryStorage {
    std::int64_t last_refresh=0;
    std::uint8_t pending=0,ready=0;
    std::int64_t requested_at=0;
    std::uint64_t previous_object=0,requested_object=0;
    std::uint8_t category=0,category_readable=0,category_special=0,category_alternate=0;
    std::uint8_t request_phase=0,request_valid=0;
};
struct FrameEntryReferences {
    std::int64_t &now,&last_refresh;
    std::uint8_t &suppress_draw,&block_a,&block_b;
    Actor*& selected;
    std::uint8_t &pending,&ready;
    std::int64_t& requested_at;
    std::uint64_t &previous_object,&requested_object;
    object_names::Entry*& metadata;
    std::uint8_t &category,&category_readable,&category_special,&category_alternate;
    std::uint8_t &request_phase,&request_valid,&identity_block_a,&identity_block_b;
    std::uint32_t& selected_identity;
    std::uint8_t& ready_snapshot;
};
struct FrameEntryView:FrameEntryReferences {
    FrameEntryView(FrameEntryReferences r) noexcept:FrameEntryReferences(r){}
    // Existing isolated tests keep exactly the old FrameEntry layout and ABI.
    FrameEntryView(FrameEntry& s) noexcept:FrameEntryReferences{
        s.now,s.last_refresh,s.suppress_draw,s.block_a,s.block_b,s.selected,
        s.pending,s.ready,s.requested_at,s.previous_object,s.requested_object,
        s.metadata,s.category,s.category_readable,s.category_special,s.category_alternate,
        s.request_phase,s.request_valid,s.identity_block_a,s.identity_block_b,
        s.selected_identity,s.ready_snapshot}{}
};
// Actual [54A52,54C77) entry, not the complete 54A28 function. Keeps refresh
// cadence, real recovered draw-buffer acquisition, object/cache eligibility,
// producer state writes and identity fallback. No server or login dependency.
void begin(FrameEntry&,draw::Frames&,const EntryApi&);
void begin(FrameEntryView,draw::Frames&,const EntryApi&);
}
