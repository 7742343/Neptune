#include "primary_task_reset.hpp"
#include <cstring>
namespace neptune::primary_task_reset {
namespace {
template<class V,class N>V get(const N& node,std::size_t offset){V value;std::memcpy(&value,reinterpret_cast<const std::uint8_t*>(&node)+offset,sizeof(value));return value;}
template<class V,class N>void put(N& node,std::size_t offset,V value){std::memcpy(reinterpret_cast<std::uint8_t*>(&node)+offset,&value,sizeof(value));}
template<class N>void simple(N*& owner,unsigned count,std::size_t link,const Memory& m){
    if(!owner){
        owner=static_cast<N*>(m.allocate(m.user,count*sizeof(N)));
        for(unsigned i=0;i<count;++i){put<std::uint64_t>(owner[i],0,0);put<N*>(owner[i],link,nullptr);}
    }else{
        for(unsigned i=0;i<count;++i){
            auto& head=owner[i];auto* next=get<N*>(head,link);
            put<std::uint64_t>(head,0,0);put<N*>(head,link,nullptr);
            while(next){auto* following=get<N*>(*next,link);m.release(m.user,next);next=following;}
        }
    }
}
void clear_cluster(cluster_tasks::Node& node){
    put<std::uint64_t>(node,0,0);put<cluster_tasks::Node*>(node,0xc0,nullptr);
    put<std::uint8_t>(node,0x0f,0);put<std::uint8_t>(node,0x80,0);
    put<std::uint64_t>(node,0x88,0);put<std::uint64_t>(node,0x20,0);put<std::uint32_t>(node,0x40,0);
}
void tracked(identity_task_advance::State& s,const Memory& m,const Threads* threads){
    using Node=identity_task_advance::Tracked;
    if(!s.tracked){
        s.tracked=static_cast<Node*>(m.allocate(m.user,0xb000));std::memset(s.tracked,0,0xb000);
        if(threads){
            const auto handle=threads->create(threads->user,nullptr,0,threads->remote_rank_dispatcher,nullptr,0,nullptr);
            threads->close(threads->user,handle);
        }
        return;
    }
    for(unsigned i=0;i<256;++i){
        auto* node=&s.tracked[i];
        while(node){
            if(!get<std::uint8_t>(*node,0x20))break;
            const auto ready=get<std::uint8_t>(*node,0x21);
            put<std::uint8_t>(*node,0x25,0);put<std::uint8_t>(*node,0x3a,0);put<std::uint8_t>(*node,0x23,0);
            if(ready)put<std::uint8_t>(*node,0x22,1);
            node=get<Node*>(*node,0xa8);
        }
    }
}
void auxiliary(auxiliary_tasks::State& s,identity_task_advance::State& identity,const Memory& m,const Threads* threads){
    tracked(identity,m,threads);s.selected=0;simple(s.buckets,64,0x78,m);
}
void caches(Owners& o,const Memory& m,const Threads* threads){
    reset_split(o.split,m);reset_addresses(o.frame,m);reset_secondary(o.secondary,o.frame,m);
    reset_spatial(o.spatial,m);reset_cluster(o.cluster,m);reset_reference(o.reference,m);
    reset_selected(o.selected,o.tasks,m);auxiliary(o.auxiliary,o.identity,m,threads);
    object_task_reset::reset(o.identity_reset,o.tasks,o.frame,m);
    o.auxiliary.enabled=o.identity_reset.available; // same original byte, 2A5415
    reset_primary(o.primary,o.frame,m);reset_entity(o.entity,o.tasks,m);
}
void roots(Owners& o){
    o.primary_stage.previous_scalars[0]=2.5f;o.frame.world.object=0;
    o.primary_stage.previous_names=0;o.primary_stage.previous_name_count=0;o.tasks.object.object=0;
    o.primary_stage.previous_instance=0;o.frame.detail.object=0;o.primary_stage.previous_root=0;o.tasks.split.root=0;
    o.primary_stage.previous_identifier=0;o.object_stage.bounds=o.default_bounds;
    o.frame.camera.object=0;o.tasks.entity.root=0;o.tasks.controls_root=0;
    o.primary_stage.previous_scalars[1]=-2.5f;o.tasks.object.blocked=1;
}
}
void reset_split(split_task_stages::State& s,const Memory& m){
    if(!s.cache)s.cache=static_cast<split_task_stages::CacheNode*>(m.allocate(m.user,0x20000));
    else for(unsigned i=0;i<4096;++i){
        auto* next=s.cache[i].next;
        while(next){auto* following=next->next;m.release(m.user,next);next=following;}
    }
    // Original is deliberately two-pass and clears only the low 32 value bits.
    for(unsigned i=0;i<4096;++i){put<std::uint32_t>(s.cache[i],0,0);s.cache[i].next=nullptr;}
}
void reset_addresses(frame_reads::State& s,const Memory& m){simple(s.cache.buckets,16,0x10,m);}
void reset_secondary(secondary_tasks::State& s,frame_reads::State& frame,const Memory& m){
    using Node=secondary_tasks::Node;frame.secondary_count=0;s.reference_count=0;
    if(!s.buckets){
        s.buckets=static_cast<Node*>(m.allocate(m.user,0x1200));
        for(unsigned i=0;i<32;++i){put<std::uint64_t>(s.buckets[i],0,0);put<Node*>(s.buckets[i],0x88,nullptr);put<std::uint32_t>(s.buckets[i],0x84,0);}
        return;
    }
    for(unsigned i=0;i<32;++i){
        auto& head=s.buckets[i];auto* next=get<Node*>(head,0x88);const auto capacity=get<std::uint32_t>(head,0x84);
        put<Node*>(head,0x88,nullptr);put<std::uint64_t>(head,0,0);
        if(capacity){m.release(m.user,get<void*>(head,0x78));put<std::uint32_t>(head,0x84,0);}
        while(next){
            auto* following=get<Node*>(*next,0x88);
            if(get<std::uint32_t>(*next,0x84))m.release(m.user,get<void*>(*next,0x78));
            m.release(m.user,next);next=following;
        }
    }
}
void reset_spatial(spatial_tasks::State& s,const Memory& m){s.all_count=0;simple(s.buckets,64,0x40,m);}
void reset_cluster(cluster_tasks::State& s,const Memory& m){
    using Node=cluster_tasks::Node;s.all_count=0;s.reference_count=0;
    if(!s.buckets){
        s.buckets=static_cast<Node*>(m.allocate(m.user,0xc800));
        for(unsigned i=0;i<256;++i){clear_cluster(s.buckets[i]);put<std::uint32_t>(s.buckets[i],0xbc,0);}
        return;
    }
    for(unsigned i=0;i<256;++i){
        auto& head=s.buckets[i];auto* next=get<Node*>(head,0xc0);clear_cluster(head);
        if(get<std::uint32_t>(head,0xbc)){m.release(m.user,get<void*>(head,0x50));put<std::uint32_t>(head,0xbc,0);}
        while(next){
            auto* following=get<Node*>(*next,0xc0);
            if(get<std::uint32_t>(*next,0xbc))m.release(m.user,get<void*>(*next,0x50));
            m.release(m.user,next);next=following;
        }
    }
}
void reset_reference(reference_tasks::State& s,const Memory& m){s.alive=0;simple(s.buckets,2048,0x28,m);}
void reset_selected(remaining_task_stages::SelectedState& s,read_tasks::State& tasks,const Memory& m){
    tasks.selected.generation_a=0;std::memset(s.equipment_slots.data(),0,0x140);
    tasks.selected.generation_b=0;simple(s.cache,128,0x18,m);
}
void reset_primary(read_task_tables::Primary& s,frame_reads::State& frame,const Memory& m){frame.primary_count=0;simple(s.buckets,64,0x158,m);}
void reset_entity(entity_task_stages::State& s,read_tasks::State& tasks,const Memory& m){tasks.entity.generation=0;simple(s.cache,128,0x18,m);}
void reset_tracked(identity_task_advance::State& s,const Memory& m){tracked(s,m,nullptr);}
void reset_auxiliary(auxiliary_tasks::State& s,identity_task_advance::State& identity,const Memory& m){auxiliary(s,identity,m,nullptr);}
void reset_caches(Owners& o,const Memory& m){caches(o,m,nullptr);}
void reset(Owners& o,const Memory& m){caches(o,m,nullptr);roots(o);}
void reset_tracked_original(identity_task_advance::State& s,const Memory& m,const Threads& t){tracked(s,m,&t);}
void reset_auxiliary_original(auxiliary_tasks::State& s,identity_task_advance::State& identity,const Memory& m,const Threads& t){auxiliary(s,identity,m,&t);}
void reset_caches_original(Owners& o,const Memory& m,const Threads& t){caches(o,m,&t);}
void reset_original(Owners& o,const Memory& m,const Threads& t){caches(o,m,&t);roots(o);}
TrackedCounts count_tracked(const identity_task_advance::State& s){
    TrackedCounts counts{};
    for(unsigned i=0;i<256;++i){
        auto* node=&s.tracked[i];
        while(node){
            if(!get<std::uint8_t>(*node,0x20))break;
            if(get<std::uint8_t>(*node,0x23)){
                ++counts.active;
                if(get<std::uint8_t>(*node,0x21)&&!get<std::uint8_t>(*node,0x22))++counts.ready;
                else if(get<std::uint8_t>(*node,0x25)||get<std::uint8_t>(*node,0x3a))++counts.failed_or_backoff;
            }
            node=get<identity_task_advance::Tracked*>(*node,0xa8);
        }
    }
    return counts;
}
}
