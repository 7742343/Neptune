#pragma once
#include "../read_tasks/read_tasks.hpp"
#include "../reference_tasks/reference_tasks.hpp"
#include "../object_catalog/object_catalog.hpp"
namespace neptune::basic_task_stages {
struct World {
    std::uint64_t module,object; // 28F060,2A4A10
    struct List {std::uint64_t address;std::int32_t count,capacity;} list; // 2A4A30/38/3C
    std::array<std::uint64_t,2> backup,output; // 2A4A40/50; caller clamps count to two
    std::int32_t count;std::uint8_t diagnostic; // 2A4A64,28EFF1
    const std::uint64_t* module_source=nullptr;
    std::uint64_t image_base()const noexcept{return module_source?*module_source:module;}
};
struct Controls {
    struct List {std::uint64_t address;std::int32_t count;std::uint32_t retained;} list; // 2A5378/80
    std::uint32_t* identifiers;std::int32_t capacity; // 2A5388/90
    std::uint64_t first,second; // 2A5398/A0
};
struct State {World world;Controls controls;std::uint32_t reference_end;}; // 2A6F28
struct Catalog {object_catalog::StateView state;const object_catalog::Remote& remote;const object_catalog::Memory& memory;};
struct Notice {void* user;void(*publish)(void*,const char16_t*,std::int32_t);};
const char16_t* excess_worlds_message();
void prepare_world(read_tasks::State&,State&,const frame_reads::Reader&); // 4E1A8
void consume_world(read_tasks::State&,State&,const Notice&); // 4E230
void prepare_controls(read_tasks::State&,State&,const frame_reads::Reader&); // 4F148
void consume_controls(read_tasks::State&,State&,const Catalog&); // 4F1F8
void prepare_reference(reference_tasks::State&,State&,const frame_reads::Reader&); // 53BA0
void consume_reference(reference_tasks::State&,State&,const Catalog&); // 53CBC
}
