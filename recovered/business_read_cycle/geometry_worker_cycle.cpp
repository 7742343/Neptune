#include "geometry_worker_cycle.hpp"
#include "geometry_shape_stage.hpp"
#include <algorithm>
#include <cmath>
#include <smmintrin.h>
#include <psapi.h>
namespace neptune::business_read_cycle::geometry {
void sample_geometry_worker_clock(){LARGE_INTEGER value{};QueryPerformanceCounter(&value);}
namespace {
void sample_memory(){PROCESS_MEMORY_COUNTERS value{};value.cb=sizeof value;GetProcessMemoryInfo(GetCurrentProcess(),&value,sizeof value);}
void release_vector(void* first,std::size_t bytes,const Memory& memory){
    if(first)memory.release(memory.user,bytes>=0x1000?reinterpret_cast<void**>(first)[-1]:first);
}
void clear_groups(Table& t,const Memory& memory){
    for(auto* p=t.head->next;p!=t.head;){auto& group=*reinterpret_cast<BodyShapes*>(p);
        release_vector(group.begin,group.begin?static_cast<std::size_t>(group.capacity-group.begin)*8:0,memory);
        p=erase_key64(t,p,memory);
    }
}
void destroy_empty(Table& t,const Memory& memory){
    release_vector(t.buckets,static_cast<std::size_t>(t.capacity-t.buckets)*8,memory);memory.release(memory.user,t.head);t={};
}
void clear_temporary(WorkerScratch& s,const Memory& memory){
    clear_worker_table(s.body_requests,WorkerTableKind::key,memory);
    clear_worker_table(s.shape_requests,WorkerTableKind::key,memory);clear_groups(s.body_shapes,memory);
    clear_worker_table(s.pending_bodies,WorkerTableKind::body,memory);clear_worker_table(s.pending_shapes,WorkerTableKind::shape,memory);
    clear_worker_table(s.invalid_shapes,WorkerTableKind::key,memory);clear_worker_table(s.removed_pairs,WorkerTableKind::key,memory);
    s.updates.end=s.updates.begin;clear_worker_table(s.scheduled,WorkerTableKind::key,memory);
}
float snapped(float value){return _mm_cvtss_f32(_mm_round_ps(_mm_div_ss(_mm_set_ss(value),_mm_set_ss(15000.f)),8))*15000.f;}
}
void initialize_geometry_worker_scratch(WorkerScratch& s,const Memory& memory){
    initialize_table(s.shape_expiry,32,memory);initialize_table(s.pair_expiry,56,memory);
    initialize_table(s.body_requests,160,memory);initialize_table(s.shape_requests,208,memory);
    initialize_table(s.body_shapes,48,memory);initialize_table(s.pending_bodies,144,memory);
    initialize_table(s.pending_shapes,480,memory);initialize_table(s.invalid_shapes,24,memory);
    initialize_table(s.removed_pairs,32,memory);initialize_table(s.scheduled,24,memory);initialize_table(s.read_keys,24,memory);
}
void destroy_geometry_worker_scratch(WorkerScratch& s,const Memory& memory){
    clear_temporary(s,memory);clear_worker_table(s.read_keys,WorkerTableKind::key,memory);
    clear_worker_table(s.shape_expiry,WorkerTableKind::shape_expiry,memory);clear_worker_table(s.pair_expiry,WorkerTableKind::pair_expiry,memory);
    clear_retired_mesh_payloads(s.retired_meshes,memory);
    auto free_words=[&](auto& v){release_vector(v.begin,v.begin?static_cast<std::size_t>(v.capacity-v.begin)*sizeof(*v.begin):0,memory);v={};};
    free_words(s.empty_meshes);free_words(s.retired_buffers);free_words(s.retired_meshes);free_words(s.retired_instances);free_words(s.detached);free_words(s.missing);free_words(s.updates);
    Table* tables[]{&s.read_keys,&s.scheduled,&s.removed_pairs,&s.invalid_shapes,&s.pending_shapes,&s.pending_bodies,&s.body_shapes,&s.shape_requests,&s.body_requests,&s.pair_expiry,&s.shape_expiry};
    for(auto* t:tables)destroy_empty(*t,memory);
}
bool bind_geometry_worker_cycle(WorkerCycleApi& api) noexcept{
    return bind_mesh_commit(api.mesh)&&bind_instance_preparation(api.prepare)&&bind_instance_publication(api.publish)&&bind_shape_update(api.update)&&bind_worker_cleanup(api.cleanup);
}
void run_geometry_worker_cycle(WorkerCycleContext& c,std::uint64_t now){
    auto& s=c.scratch;auto& cache=c.cache;const auto& memory=c.nodes;const auto& payload=c.payloads.memory;const auto& api=c.api;
    if(c.dynamic)sample_geometry_worker_clock();
    const std::array<float,3> camera{snapped(c.publication.camera[0]),snapped(c.publication.camera[1]),c.publication.camera[2]};
    const float radius=c.publication.distance_squared,margin=std::sqrt(radius)+35000.f,retirement_radius=margin*margin;
    if(!c.dynamic)sample_geometry_worker_clock();
    clear_temporary(s,memory);bool complete=false;
    const auto count=query_geometry_sources(c.reader,c.roots,c.root_offset,c.dynamic,c.lists);
    if(count){
        if(!c.dynamic)sample_geometry_worker_clock();
        auto pairs=read_geometry_pairs(c.reader,c.lists,count,payload);
        if(!c.dynamic)sample_geometry_worker_clock();
        complete=select_geometry_pairs({s.shape_requests,s.body_shapes,s.shape_expiry,s.pair_expiry,cache.bodies,cache.shapes},
            {pairs.data,pairs.count},c.dynamic,now,camera[0],camera[1],radius,memory);
        payload.release(payload.user,pairs.data);
        if(s.shape_requests.size){
            sample_geometry_worker_clock();
            read_geometry_shapes(c.reader,s.shape_requests);
            sample_geometry_worker_clock();
            validate_geometry_shapes({s.shape_requests,s.shape_expiry,s.invalid_shapes,cache.shapes,s.last_expiry_sweep,c.random_seed},now,memory);
            sample_geometry_worker_clock();
            prepare_geometry_bodies(s.body_requests,s.body_shapes,s.shape_requests,memory);
            sample_geometry_worker_clock();
            if(s.body_requests.size){
                sample_geometry_worker_clock();
                std::array<float,3> origin{};
                if(read_geometry_bodies(c.reader,c.publication.world_member,s.body_requests,origin)){
                    sample_geometry_worker_clock();sample_geometry_worker_clock();
                    prepare_geometry_instances({s.body_requests,s.body_shapes,s.shape_requests,cache.bodies,cache.shapes,s.pending_bodies,s.pair_expiry,s.removed_pairs},
                        c.dynamic,c.publication.world_member!=0,origin,camera[0],camera[1],radius,now,c.random_seed,memory);
                    sample_geometry_worker_clock();sample_geometry_worker_clock();
                    const auto have_meshes=read_geometry_mesh_headers({s.shape_requests,cache.shapes,cache.meshes,s.pending_shapes,s.read_keys},c.reader,now,memory);
                    sample_geometry_worker_clock();
                    if(have_meshes){
                        sample_geometry_worker_clock();
                        read_geometry_mesh_payloads(s.pending_shapes,s.invalid_shapes,c.reader,memory,payload);
                        sample_geometry_worker_clock();sample_geometry_worker_clock();
                        validate_geometry_mesh_payloads({s.pending_shapes,s.invalid_shapes,s.shape_expiry,cache.shapes,cache.meshes,c.transfers},now,memory,c.payloads);
                        sample_geometry_worker_clock();sample_geometry_worker_clock();sample_memory();
                        prepare_geometry_meshes({cache.meshes,cache.shapes,s.pending_shapes,s.scheduled},s.missing,s.updates,c.device,now,memory,payload,api.mesh.build);
                        sample_geometry_worker_clock();sample_memory();
                    }
                }
            }
        }
    }
    select_cached_geometry_instances({cache.bindings,cache.bodies,cache.shapes,s.pending_bodies,s.invalid_shapes,s.removed_pairs},s.detached,s.removal_reasons,complete,now,camera.data(),retirement_radius,memory);
    prepare_geometry_instance_handles({s.pending_bodies,cache.shapes,s.pending_shapes,cache.meshes,s.invalid_shapes,s.removed_pairs},c.device,memory,api.prepare);
    s.retired_instances.end=s.retired_instances.begin;clear_retired_mesh_payloads(s.retired_meshes,memory);s.retired_buffers.end=s.retired_buffers.begin;
    sample_geometry_worker_clock();
    api.cleanup.lock(&c.lock);
    detach_geometry_instances(s.detached,c.scene,s.retired_instances,memory,api.cleanup);
    commit_geometry_mesh_updates(cache.meshes,cache.shapes,cache.bodies,s.updates,s.retired_buffers,c.device,now,memory,payload,api.mesh);
    apply_geometry_shape_updates(s.pending_shapes,cache,s.empty_meshes,s.retired_meshes,memory,api.update);
    publish_geometry_instances(s.pending_bodies,cache.bodies,cache.bindings,c.scene,memory,api.publish);
    api.cleanup.unlock(&c.lock);
    sample_geometry_worker_clock();
    finish_geometry_cache_update(cache,s.pending_shapes,s.pending_bodies,s.retired_instances,s.retired_meshes,s.retired_buffers,memory,payload,api.cleanup);
}
}
