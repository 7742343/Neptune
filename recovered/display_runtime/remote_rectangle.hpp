#pragma once
#include "display_runtime.hpp"
namespace neptune::display {
using MemReadEx=BOOL(WINAPI*)(void*,DWORD,ULONG64,PBYTE,DWORD,PDWORD,ULONG64);
struct RectangleSource {
    void* handle;
    std::uint32_t pid,reserved;
    std::uint64_t root_address;
    std::int32_t first_offset,optional_offset,rectangle_offset;
};
// E9F0C: caller supplies the actual VMMDLL_MemReadEx from the original library.
// This is a real data consumer, not a replacement VMM or an all-zero backend.
bool read_rectangle(RECT&,const RectangleSource&,MemReadEx);
struct ScaleState {RECT display_rectangle,target_rectangle;float x,y;};
struct RenderFailure {
    void* user;
    // Required non-returning original A45BC-equivalent render failure handler.
    void(*fail)(void*,std::uint8_t,std::uint32_t);
};
void update_scale(ScaleState&,const RectangleSource&,MemReadEx,const RenderFailure&); // 79444
}
