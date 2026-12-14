#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace neptune::draw {
struct Point {float x,y;};
static_assert(sizeof(Point)==8);
struct Writer {
    std::uint8_t* cursor; // 2E7F80
    std::uint8_t* end;    // 2E7F88, exclusive
    std::uint8_t** advance; // 2E7F90, normally &cursor; preserve alias contract.
};
// Semantic names are not author symbols. opXX identifies the original command.
void op09(Writer&,const Point&,float,std::uint32_t,std::uint32_t,float); // 7A3B8
void op0a(Writer&,const Point&,float,std::uint32_t,std::uint32_t); // 7A420
void op0e(Writer&,std::uint32_t,const Point&,const Point&,const Point&,std::uint32_t,std::uint8_t,float); // 7A478
void op02(Writer&,const Point&,const Point&,std::uint32_t,float); // 7A508
void op12(Writer&,const Point*,const std::uint32_t*,std::uint32_t,std::uint32_t,std::uint32_t,float); // 7A568
void op06(Writer&,const Point&,const Point&,const Point&,const Point&,std::uint32_t); // 7A638
void op07(Writer&,const Point&,const Point&,std::uint32_t,float,std::uint16_t,float); // 7A6AC
void op08(Writer&,const Point&,const Point&,std::uint32_t,float,std::uint16_t); // 7A72C
void op13(Writer&,const Point&,float,std::uint32_t,std::uint32_t,float); // 7A798
void text(Writer&,const Point&,std::uint32_t,std::uint32_t,std::uint32_t,float,std::uint16_t,const char16_t*); // 7A8B8
void op04(Writer&,const Point&,const Point&,const Point&,std::uint32_t); // 7A9A8

struct Frame {
    std::atomic<std::uint64_t> lock;
    std::uint64_t sequence;
    std::array<std::uint8_t,0x100000> data;
};
static_assert(offsetof(Frame,data)==0x10 && sizeof(Frame)==0x100010);
struct Frames {
    std::array<Frame,3> frames;
    Frame* active;
    Writer writer;
    std::uint64_t sequence;
    std::uint8_t enabled;
};
// Select original oldest unlocked frame. Original all-locked / UINT64_MAX
// fallback selects slot 0 too; caller scheduling is responsible for validity.
void acquire(Frames&) noexcept; // 7AA58
void set_enabled(Frames&,std::uint8_t) noexcept; // 7AA08
void submit(Frames&) noexcept; // 7AA10
} // namespace neptune::draw
