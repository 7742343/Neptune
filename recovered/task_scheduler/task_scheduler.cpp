#include "task_scheduler.hpp"
#include <cstring>
#include <new>

namespace neptune::task_scheduler {
namespace {
std::int32_t si(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
std::int64_t elapsed(std::int64_t now,std::uint64_t before){auto u=std::uint64_t(now)-before;std::int64_t s;std::memcpy(&s,&u,8);return s;}
bool expired(std::int64_t now,std::uint64_t before){return std::uint64_t(now)-before>2000u;}
template<class T>T large(const object_task_reset::LargeNode& n,std::size_t off){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(&n)+off,sizeof(v));return v;}
void clear_count(read_tasks::ObjectTask& s){s.count_b=0;s.address_a=0;}
}
void finish(business::ReadSchedule& schedule,const Advances& api){
    if(schedule.current==15)return;
    std::uint8_t retain; // Original output is undefined until a completing call.
    if(api.functions[schedule.current](api.user,&retain)){
        // Original reloads current once after the callback.
        const auto completed=schedule.current;
        if(!retain)schedule.requested_at[completed]=0;
        schedule.pending[completed]=0;schedule.current=15;
    }
}
std::uint8_t world(read_tasks::State& tasks,basic_task_stages::State& stage,frame_reads::State& frame,std::uint8_t* retain){
    if(!tasks.world_phase[1]){
        switch(tasks.world_phase[0]){
        case 0:tasks.world_phase[0]=1;return 0;
        case 1:tasks.world_phase[0]=2;return 0;
        case 2:
            tasks.world.object=stage.world.object;tasks.world.count=std::uint32_t(stage.world.count);
            std::memcpy(tasks.world.values.data(),&stage.world.list,16);
            std::memmove(stage.world.backup.data(),stage.world.output.data(),std::size_t(std::int64_t(stage.world.count))*8);
            tasks.world.valid=1;tasks.world_last_reset=std::uint64_t(frame.time.milliseconds);*retain=1;return 1;
        }
    }
    if(expired(frame.time.milliseconds,tasks.world_last_reset)){
        tasks.world.valid=0;tasks.world.values.fill(0);tasks.world.object=0;tasks.world.count=0;
        tasks.world_last_reset=std::uint64_t(frame.time.milliseconds);
    }
    *retain=0;return 1;
}
std::uint8_t controls(read_tasks::State& tasks,basic_task_stages::State& stage,frame_reads::State& frame,std::uint8_t* retain){
    if(!tasks.controls_phase[1]){
        if(!tasks.controls_phase[0]){tasks.controls_phase[0]=1;return 0;}
        if(tasks.controls_phase[0]==1&&stage.controls.first&&stage.controls.second){
            frame.controls.address_a=stage.controls.first;frame.controls.address_b=stage.controls.second;
            tasks.controls_last_reset=std::uint64_t(frame.time.milliseconds);*retain=1;return 1;
        }
    }
    if(expired(frame.time.milliseconds,tasks.controls_last_reset)){
        frame.controls.address_a=0;frame.controls.address_b=0;tasks.controls_last_reset=std::uint64_t(frame.time.milliseconds);
    }
    *retain=0;return 1;
}
void cache_entity_kind(entity_task_stages::State& s,std::uint32_t generation,std::uint64_t address,std::uint8_t kind,const Memory& memory){
    const auto hash=(((address>>3)*0x397f4a7c15ull)>>32)&127u;
    auto* node=s.cache+hash;
    while(node->address&&node->seen>=generation-1u){
        if(node->address==address){
            if(node->kind==kind)node->valid=1;
            else if(node->valid){node->valid=0;node->kind=kind;}
            node->classified=generation;node->seen=generation;return;
        }
        if(!node->next){
            node->next=::new(memory.allocate(memory.user,sizeof(entity_task_stages::CacheEntry))) entity_task_stages::CacheEntry;
            node->next->address=0;node->next->next=nullptr;
        }
        node=node->next;
    }
    node->address=address;node->valid=0;node->kind=kind;node->classified=generation;node->seen=generation;
}
std::uint8_t entity(read_tasks::State& tasks,entity_task_stages::State& stage,frame_reads::State& frame,const classification_tables::Catalog& catalog,std::uint8_t* retain){
    if(tasks.entity.phase[1]){read_tasks::expire_entity(tasks,frame);*retain=0;return 1;}
    switch(tasks.entity.phase[0]){
    case 0:tasks.entity.phase[0]=1;return 0;
    case 1:
        if(stage.mask!=3){
            if(stage.unknown){stage.index=0;tasks.entity.phase[0]=2;return 0;}
            if(!(stage.mask&3))break;
        }
        tasks.entity.phase[0]=3;return 0;
    case 2:
        for(std::uint8_t i=0;i<stage.requests;++i){
            if(!stage.identifiers[i])continue;
            const auto kind=object_catalog::lookup(catalog.state,stage.identifiers[i],catalog.remote,catalog.memory)->kind;
            if(!kind)continue;
            cache_entity_kind(stage,tasks.entity.generation,stage.pending[i],kind,catalog.memory);
            if(kind==7){stage.first=stage.pending[i];stage.mask|=1;}
            else if(kind==8){stage.second=stage.pending[i];stage.mask|=2;}
        }
        if(stage.mask==3){tasks.entity.phase[0]=3;return 0;}
        if(stage.index!=stage.list.count)return 0;
        if(stage.mask&3){tasks.entity.phase[0]=3;return 0;}
        break;
    case 3:
        if(stage.mask&1){tasks.entity.phase[0]=4;return 0;}
        break;
    }
    if(stage.mask&1){frame.entity.object=stage.first;frame.entity.guard=stage.first_result;}
    else{frame.entity.object=0;frame.entity.guard=0;}
    if(stage.mask&2){frame.status.object=stage.second;frame.status.guard=stage.second_result;}
    else{frame.status.object=0;frame.status.guard=0;}
    tasks.entity.last_reset=std::uint64_t(frame.time.milliseconds);*retain=1;return 1;
}
void select_object_count(read_tasks::State& tasks,object_task_reset::State& cache,frame_reads::State& frame){
    auto& s=tasks.object;
    if(si(s.count_a)>0){s.reference=(s.reference&0xffffffff00000000ull)|s.count_a;s.aux_ready=1;return;}
    if(!s.data_valid){s.substate[0]=0;clear_count(s);s.aux_ready=0;s.reference=0;return;}
    if(!s.address_b){clear_count(s);return;}
    auto first=s.value-1u;std::uint32_t second=0;s.reference=0;s.aux_ready=std::uint8_t(si(first)>0);
    if(s.aux_ready)s.reference=first;else first=0;
    const auto before=s.aux_ready;
    // 48725 CMP r9d,200; 4872C JG is signed, after wrapping INC r9d.
    if(si(s.value+1u)<201){
        ++s.aux_ready;
        const auto candidate=s.value+1u;
        if(before)s.reference=(s.reference&0xffffffffu)|(std::uint64_t(candidate)<<32);
        else s.reference=(s.reference&0xffffffff00000000ull)|candidate;
        first=std::uint32_t(s.reference);second=std::uint32_t(s.reference>>32);
    }
    if(s.aux_ready==1){if(si(first)<1){clear_count(s);return;}}
    else{
        if(s.aux_ready!=2){clear_count(s);return;}
        std::uint32_t sum_first=0,sum_second=0;
        for(unsigned i=0;i<128;++i)for(auto* node=cache.large+i;node;node=node->next){
            if(!node->key||!large<std::uint8_t>(*node,0xc))continue;
            const auto team=large<std::uint32_t>(*node,0x48),count=large<std::uint32_t>(*node,0x29);
            if(team==first)sum_first+=count;else if(team==second)sum_second+=count;
        }
        if((sum_first==s.mode)==(sum_second==s.mode)){clear_count(s);return;}
        if(sum_first!=s.mode){s.reference=second;first=second;}
        if(si(first)<1){clear_count(s);return;}
        s.aux_ready=1;
    }
    if(first!=s.count_b){s.count_b=first;s.address_a=std::uint64_t(frame.time.milliseconds);return;}
    if(elapsed(frame.time.milliseconds,s.address_a)>=10000)s.count_a=first;
}
std::uint8_t object(read_tasks::State& tasks,object_task_stages::StateView stage,object_task_reset::State& cache,frame_reads::State& frame,std::uint8_t* retain){
    auto& s=tasks.object;
    if(!s.completed){
        if(s.snapshot[1]||stage.values.count||s.active_mode){++s.completed;return 0;}
    }else if(s.completed==1&&s.snapshot[1]){++s.completed;return 0;}
    if(s.snapshot[0]&&!s.snapshot[1]){
        stage.outer.center={0.f,0.f};stage.outer.radius=0.f;
        const auto extent=static_cast<float>(stage.bounds.get().extent());
        stage.inner.center={extent*0.5f,extent*0.5f};stage.inner.radius=extent*0.7250000238418579f;
    }
    select_object_count(tasks,cache,frame);*retain=1;return 1;
}
std::uint8_t primary(read_task_tables::Primary& tasks,std::uint32_t end,frame_reads::State& frame,const Memory& memory,std::uint8_t* retain){
    if(tasks.active){
        if(!tasks.phase){tasks.phase=1;return 0;}
        if(tasks.phase==1){
            tasks.index=end;
            if(end==std::uint32_t(tasks.due_count)){read_task_tables::compact_primary(tasks,frame,memory);*retain=1;return 1;}
            tasks.phase=0;return 0;
        }
    }
    *retain=1;return 1;
}
std::uint8_t secondary(secondary_tasks::State& tasks,secondary_task_stages::State& stage,frame_reads::State& frame,reference_tasks::State& refs,const Memory& memory,std::uint8_t* retain){
    if(tasks.active){
        if(tasks.phase<2){++tasks.phase;return 0;}
        if(tasks.phase==2){
            tasks.index=stage.end;
            if(stage.end==std::uint32_t(tasks.due_count)){secondary_tasks::compact(tasks,frame,refs,memory);*retain=1;return 1;}
            tasks.phase=0;return 0;
        }
    }
    *retain=1;return 1;
}
std::uint8_t spatial(spatial_tasks::State& tasks,std::uint32_t end,reference_tasks::State& refs,const Memory& memory,std::uint8_t* retain){
    if(tasks.active){
        if(!tasks.phase){tasks.phase=1;return 0;}
        if(tasks.phase==1){
            tasks.index=end;
            if(end==std::uint32_t(tasks.due_count)){spatial_tasks::compact(tasks,refs,memory);*retain=1;return 1;}
            tasks.phase=0;return 0;
        }
    }
    *retain=1;return 1;
}
std::uint8_t reference(reference_tasks::State& tasks,basic_task_stages::State& stage,std::uint8_t* retain){
    if(tasks.active){
        if(!tasks.phase){tasks.phase=1;return 0;}
        if(tasks.phase==1){
            tasks.index=stage.reference_end;
            if(stage.reference_end!=std::uint32_t(tasks.due_count)){tasks.phase=0;return 0;}
            reference_tasks::count(tasks);
        }
    }
    *retain=1;return 1;
}
std::uint8_t split(read_tasks::State& tasks,split_task_stages::State& stage,frame_reads::State& frame,std::uint64_t& last_reset,std::uint8_t* retain){
    auto& t=tasks.split;
    if(t.available){
        if(!t.requests){stage.page_address=stage.list.address;stage.remaining=stage.list.count;stage.page=stage.entries;stage.unknown_count=0;t.requests=1;return 0;}
        if(t.requests==1){
            stage.remaining=si(std::uint32_t(stage.remaining)-std::uint32_t(stage.page_count));
            if(stage.remaining){
                const auto step=std::uint64_t(std::int64_t(stage.page_count))*8u;
                stage.page_address+=step;
                stage.page=reinterpret_cast<std::uint64_t*>(reinterpret_cast<std::uintptr_t>(stage.page)+step);return 0;
            }
            if(si(t.phase)<si(t.batch_size))t.phase=0;
            if(stage.unknown_count){stage.unknown_index=0;t.requests=2;return 0;}
        }else if(t.requests==2&&stage.unknown_end!=stage.unknown_count){stage.unknown_index=stage.unknown_end;return 0;}
        t.count=si(t.index);++frame.cache.generation;last_reset=std::uint64_t(frame.time.milliseconds);*retain=1;return 1;
    }
    if(expired(frame.time.milliseconds,last_reset)){t.count=0;++frame.cache.generation;last_reset=std::uint64_t(frame.time.milliseconds);}
    *retain=0;return 1;
}
}
