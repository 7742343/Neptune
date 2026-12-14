#pragma once
#include "../object_task_reset/object_task_reset.hpp"
#include "../read_task_tables/read_task_tables.hpp"
namespace neptune::identity_task_stages {
using Memory=read_task_tables::Memory;using Node=object_task_reset::LargeNode;
struct RemoteList {std::uint64_t address;std::int32_t count;};
struct State {
    RemoteList objects,text; // 2A5CC8/CD0,2A5CE8/CF0
    std::uint64_t* entries;std::int32_t count,capacity,index; // 2A5CF8,2A5D00/04/6C
    std::array<RemoteList,3> strings; // 2A5D10/20/30
    Node temporary;Node* cached;Node* output; // 2A5D90,2A60D0/8
    std::uint8_t diagnostic,restrict_mode; // 28EFF1,291B96
};
struct Notice {void* user;void(*publish)(void*,const char16_t*,const char16_t*);};
const char16_t* invalid_message();const char16_t* unknown_message();
Node* lookup(object_task_reset::State&,std::uint64_t); // 6A6A8
Node* insert(object_task_reset::State&,std::uint64_t,const Memory&); // 6A868
void prepare(object_task_reset::State&,read_tasks::State&,State&,const frame_reads::Reader&,const Memory&); // 50474
void consume(object_task_reset::State&,read_tasks::State&,frame_reads::State&,State&,const Memory&,const Notice&); // 50930
}
