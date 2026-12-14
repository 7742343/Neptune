#pragma once
#include "../text_geometry/text_geometry.hpp"
#include <cstdint>
namespace neptune::frame {
struct PaletteState {std::int64_t changed_at;std::uint32_t from[4],to[4];std::uint32_t random_seed,reserved;};
struct FrameClock {std::int64_t now,divisor;PaletteState palette;std::uint32_t colors[4];};
struct CounterApi {void* user;std::int64_t(*query)(void*);};
// Signed division and low-64-bit multiplication match B270C. A nonzero
// divisor and a representable signed quotient are the original preconditions.
std::int64_t performance_ticks(std::int64_t counter,std::int64_t divisor); // B270C
void animate_palette(PaletteState&,std::int64_t time,std::uint32_t* four_colors); // B4074
void begin(geometry::Buffers&,FrameClock&,const CounterApi&); // A2C84
struct FpsCounter {
    std::uint32_t frames,reserved;
    std::int64_t last_update,completed;
    std::uint32_t fps,reserved_1c;
};
// A8C0C resets only frames and last_update, not the adjacent fields/padding.
void initialize_fps(FpsCounter&);
void end(FpsCounter&,std::int64_t divisor,const CounterApi&); // A2CCC
float ceiling(float); // A66F4, ROUNDPS immediate 10, scalar consumer.
float floor(float);   // A809C, ROUNDPS immediate 9, scalar consumer.

struct WindowState {std::uint8_t exit_requested,display_changed;};
struct WindowView {std::uint8_t& exit_requested;std::uint8_t& display_changed;};
struct WindowApi {
    void* user;
    void(*post_quit)(void*,std::int32_t);
    void(*set_cursor)(void*,std::uintptr_t);
    std::intptr_t(*default_proc)(void*,std::uintptr_t,std::uint32_t,std::uintptr_t,std::intptr_t);
};
std::intptr_t window_message(WindowState&,const WindowApi&,std::uintptr_t window,std::uint32_t message,std::uintptr_t wparam,std::intptr_t lparam); // A6650
std::intptr_t window_message(WindowView,const WindowApi&,std::uintptr_t,std::uint32_t,std::uintptr_t,std::intptr_t);
#ifdef _WIN32
CounterApi windows_counter() noexcept;
WindowApi windows_messages() noexcept;
#endif
}
