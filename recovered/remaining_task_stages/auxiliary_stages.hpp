#pragma once
#include "remaining_task_stages.hpp"
namespace neptune::remaining_task_stages {
struct AuxiliaryState {
    std::uint64_t pointer_a,pointer_b; // 2A6DA0/A8
    frame_reads::Record<0x70> shadow; // 2A6DC0..2A6E30; fields mirror node offsets
    std::uint8_t diagnostic; // 28EFF1
};
struct Diagnostic {
    void* user;
    // A77A0 formatted-notification boundary. Message spelling and numeric
    // arguments are those of the original; argc distinguishes its 1-arg form.
    void(*publish)(void*,const char16_t*,std::uint32_t argc,std::uint32_t value,std::uint32_t minimum,std::uint32_t maximum);
};
void prepare_auxiliary(auxiliary_tasks::State&,AuxiliaryState&,const frame_reads::Reader&); // 4E644, task7
void consume_auxiliary(auxiliary_tasks::State&,AuxiliaryState&,frame_reads::State&,
                       const PointerTransform&,const Diagnostic&); // 4E9DC
}
