#pragma once
#include "../auxiliary_tasks/auxiliary_tasks.hpp"
#include "../identity_task_stages/identity_task_stages.hpp"
#include "../startup_environment/startup_environment.hpp"
namespace neptune::auxiliary_task_advance {
using Node=auxiliary_tasks::Node;
using Identity=object_task_reset::LargeNode;
using Memory=read_task_tables::Memory;
struct State {
    std::uint32_t me_hash; // 2A5CC4, persisted only after a changed nonzero value.
    float scale_74; // 2E8E74, original actor initialization multiplies by0.05f.
    std::uint8_t diagnostic; // 28EFF1
};
struct Notice {
    void* user;
    void(*publish)(void*,const char16_t*,std::uint64_t,std::uint32_t);
};
const char16_t* missing_identity_message();
Identity* lookup_id(object_task_reset::State&,std::uint32_t); // 6A540
business::Actor* lookup_actor(business::ActorTable&,std::uint64_t); // 72BDC
void insert_actor(business::ActorTable&,const Node&,float,std::int64_t,const Memory&); // 72D3C
// Full4E438. Uses real6A6A8 identity lookup and6A018 compact/prune. The registry
// writer is the already recovered B2654 binary-setting implementation; no
// login, account, server, target-process or hardware operation is started here.
std::uint8_t advance(auxiliary_tasks::State&,object_task_reset::State&,
                     business::ActorTable&,frame_reads::State&,State&,
                     std::uint8_t& completed,const Memory&,const Notice&,
                     const recovered::StartupEnvironment&);
}
