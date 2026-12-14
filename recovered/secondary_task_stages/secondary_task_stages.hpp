#pragma once
#include "../secondary_tasks/secondary_tasks.hpp"
namespace neptune::secondary_task_stages {
struct State {std::uint32_t end;}; // 2A6F64
void prepare(secondary_tasks::State&,State&,const frame_reads::Reader&); // 4D2E0
void consume(secondary_tasks::State&,State&,const frame_reads::State&,const secondary_tasks::Memory&); // 4D4F4
}
