#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include "../draw_commands/draw_commands.hpp"

namespace neptune::notifications {
struct Entry {
    char16_t* text;
    std::uint32_t bytes;
    std::uint8_t pending;
    std::uint8_t padding[3];
    std::uint64_t time;
};
static_assert(sizeof(Entry)==0x18 && offsetof(Entry,time)==0x10);
struct State {
    std::atomic<std::uint64_t> lock{0}; // 2E7FA8
    std::uint32_t next=0,allocated=0;  // 2E0D68 / 2E0D6C
    std::array<Entry,20> entries{};    // 2E8000
    std::uint64_t now=0;              // 2E7F60, original clock units
    std::uint8_t pending=0;           // 2E81F0
};
// Queue ownership stays in State; the clock and 2E81F0 may be bound directly
// to the render owner. Existing standalone State and exported probes retain
// their layouts. No once-per-frame time or login-mode snapshot is required.
struct View {
    std::atomic<std::uint64_t>& lock;
    std::uint32_t &next,&allocated;
    std::array<Entry,20>& entries;
    const std::uint64_t& now;
    const std::uint8_t& pending;
};
inline View view(State& s) noexcept{return {s.lock,s.next,s.allocated,s.entries,s.now,s.pending};}
struct MemoryApi {
    void* context;
    char16_t* (*allocate)(void*,std::size_t); // B46F0: nonreturning on failure
    void (*release)(void*,char16_t*);         // B4DD4
    void (*sleep)(void*,std::uint32_t);       // Sleep(milliseconds)
};
struct Style {
    float right;        // 2E8E68
    float text_size;    // 2E8E84
    float line_spacing;// 2E8E94
    std::uint32_t foreground; // original theme +0x14
    std::uint32_t background; // original theme +0x10
};
// These are the original graphics consumers, not test substitutes. Concrete
// font/rasterizer integration is a separate recovery module still in progress.
struct RenderApi {
    void* context;
    float (*measure)(void*,float,const char16_t*,std::int64_t,bool); // A2D1C
    void (*rectangle)(void*,const draw::Point&,const draw::Point&,std::uint32_t,float,std::uint16_t); // A1D20
    void (*text)(void*,const draw::Point&,std::uint32_t,std::uint32_t,std::uint32_t,float,const char16_t*,std::uint32_t,std::uint16_t); // A2450
};
void push(State&,const MemoryApi&,const char16_t*,const std::uint64_t*); // A77A0
void render_entry(State&,std::uint32_t index,std::uint32_t& row,const MemoryApi&,const Style&,const RenderApi&); // 78008
void render(State&,const MemoryApi&,const Style&,const RenderApi&); // A7718
void push(View,const MemoryApi&,const char16_t*,const std::uint64_t*);
void render_entry(View,std::uint32_t,std::uint32_t&,const MemoryApi&,const Style&,const RenderApi&);
void render(View,const MemoryApi&,const Style&,const RenderApi&);
struct ConfigBinding {State* state;MemoryApi memory;};
// Bind to LocalStore::notification_context / notify. Existing configuration
// text is passed as the original format string (the recovered labels have no %).
void notify_config(void*,const char16_t*);
}
